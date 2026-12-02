// #6199: Home list reading progress follows its row when scrolling.
import { copyFileSync, mkdirSync, rmSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { ControlClient, ControlCommand, withControlledSumatra } from "./control";
import { SETTINGS_FILE, EXE, ROOT, runStandalone, tmpPath, USE_NG } from "./util";
import { findCanvas, waitForFrame } from "./win-automation";
import { sendMessage } from "./winapi";

const WM_VSCROLL = 0x0115;
const SB_LINEDOWN = 1;
const SB_LINEUP = 0;

type Row = { y: number; progressY: number | undefined; progress: string; path: string };

async function homeListRows(client: ControlClient): Promise<Row[]> {
  const deadline = Date.now() + 20_000;
  for (;;) {
    const res = await client.request(ControlCommand.TestHomeListRows, []);
    const exitCode = res[0] as number;
    const out = String(res[1] ?? "");
    if (exitCode === 0) {
      const rows: Row[] = [];
      const row =
        /^row=\d+ size='[^']*' sizeRect=-?\d+,(-?\d+),-?\d+,-?\d+ progress='([^']*)' path=(.*)$(?:\nprogressRect=-?\d+,(-?\d+),-?\d+,-?\d+$)?/gm;
      for (const m of out.matchAll(row)) {
        rows.push({
          y: Number(m[1]),
          progress: m[2]!,
          path: m[3]!,
          progressY: m[4] !== undefined ? Number(m[4]) : undefined,
        });
      }
      return rows;
    }
    if (exitCode !== 2) {
      throw new Error(`issue-6199: TestHomeListRows failed: ${out}`);
    }
    if (Date.now() > deadline) {
      throw new Error(`issue-6199: home page never painted its list: ${out}`);
    }
    await new Promise((resolve) => setTimeout(resolve, 100));
  }
}

function settingsFor(
  dir: string,
  showProgress: boolean,
  files: { path: string; pageNo: string; pageCount: number }[],
): string {
  const states = files
    .map(
      (f) =>
        `\t[\n\t\tFilePath = ${f.path}\n\t\tPageNo = ${f.pageNo}\n\t\tPageCount = ${f.pageCount}\n\t\tOpenCount = 3\n\t]`,
    )
    .join("\n");
  return `UiLanguage = en
CheckForUpdates = false
RestoreSession = false
RememberOpenedFiles = true
HomePageViewMode = list
ShowHomePageReadingProgress = ${showProgress ? "true" : "false"}
FileStates [
${states}
]
`;
}

async function rowsFor(
  dir: string,
  showProgress: boolean,
  files: { path: string; pageNo: string; pageCount: number }[],
): Promise<Row[]> {
  writeFileSync(join(dir, SETTINGS_FILE), settingsFor(dir, showProgress, files));
  return withControlledSumatra(
    EXE,
    async (client, proc) => {
      const rows = await homeListRows(client);
      if (showProgress && !USE_NG) {
        const canvas = findCanvas(await waitForFrame(proc.pid));
        if (!canvas || !rows[0]) {
          throw new Error("issue-6199: Home list was not ready to scroll");
        }
        sendMessage(canvas, WM_VSCROLL, SB_LINEDOWN, 0);
        const scrolled = await homeListRows(client);
        if (scrolled.length !== rows.length || !scrolled[0] || scrolled[0].y >= rows[0].y) {
          throw new Error("issue-6199: Home list did not scroll down");
        }
        const misaligned = scrolled.find((row) => row.progress && row.progressY !== row.y);
        if (misaligned) {
          throw new Error(`issue-6199: progress did not move with its row: ${JSON.stringify(misaligned)}`);
        }
        sendMessage(canvas, WM_VSCROLL, SB_LINEUP, 0);
        const restored = await homeListRows(client);
        if (restored[0]?.y !== rows[0].y || restored[0].progressY !== rows[0].y) {
          throw new Error(`issue-6199: progress did not return with its row: ${JSON.stringify(restored[0])}`);
        }
      }
      return rows;
    },
    ["-appdata", dir, "-window-pos", "900x600@40x40"],
  );
}

export async function testit(): Promise<void> {
  const dir = tmpPath("issue-6199");
  rmSync(dir, { recursive: true, force: true });
  mkdirSync(dir, { recursive: true });

  const src = join(ROOT, "ext", "a-zlib", "zlib.3.pdf");
  const pdf = join(dir, "book.pdf");
  const ebook = join(dir, "ebook.pdf");
  copyFileSync(src, pdf);
  copyFileSync(src, ebook);

  const files = [
    { path: pdf, pageNo: "12", pageCount: 62 },
    { path: ebook, pageNo: "bm:3:5:20", pageCount: 0 },
  ];
  if (!USE_NG) {
    for (let i = 0; i < 20; i++) {
      const path = join(dir, `book-${i}.pdf`);
      copyFileSync(src, path);
      files.push({ path, pageNo: "1", pageCount: 62 });
    }
  }

  const on = await rowsFor(dir, true, files);
  const pdfRow = on.find((r) => r.path.toLowerCase() === pdf.toLowerCase());
  const ebookRow = on.find((r) => r.path.toLowerCase() === ebook.toLowerCase());
  if (!pdfRow || pdfRow.progress !== "12/62") {
    throw new Error(`issue-6199: want progress 12/62 for ${pdf}, got ${JSON.stringify(on)}`);
  }
  if (!ebookRow || ebookRow.progress !== "3:5/20") {
    throw new Error(`issue-6199: want progress 3:5/20 for ${ebook}, got ${JSON.stringify(on)}`);
  }

  const off = await rowsFor(dir, false, files);
  if (off.some((r) => r.progress !== "")) {
    throw new Error(`issue-6199: progress still shown when setting is off: ${JSON.stringify(off)}`);
  }
  console.log("issue-6199: list progress 12/62 and 3:5/20, hidden when off");
}

if (import.meta.main) {
  await runStandalone(testit);
}
