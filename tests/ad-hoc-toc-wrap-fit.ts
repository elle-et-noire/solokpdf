// Wrapped bookmark titles (ADR-024): each row is as tall as its title drawn by
// the backend that paints it, so no line is clipped, and a title runs up to
// the chrome's control gap before the page-number column.
import { mkdirSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { assemblePdf, runStandalone, SETTINGS_FILE, tmpPath } from "./util.ts";
import { killAndWait, launchControlled } from "./win-automation.ts";
import { captureWindowToPng, findChildWindow, sendMessage, sleep } from "./winapi.ts";

const TEST_STATE = 0x8000 + 102;
const kRows = 0;
const kSetDpi = 9;
const kTitleGap = 24;
const kTitleOverflow = 25;
const kDpis = [96, 144];
// kCtrlGapDip in src/gui/win/ChromeCtrl.h
const kGapDip = 4;

const kTitles = [
  "A chapter title long enough to need several lines in a narrow sidebar of the reader",
  "Supercalifragilisticexpialidocious_and_more_without_any_break",
  "Short",
  "Results and a discussion of what they could mean for the reader and beyond",
];

function makePdf(): string {
  const n = kTitles.length;
  const first = 3 + n + 1;
  const objs = [
    `<< /Type /Catalog /Pages 2 0 R /Outlines ${3 + n} 0 R >>`,
    `<< /Type /Pages /Kids [${kTitles.map((_, i) => `${3 + i} 0 R`).join(" ")}] /Count ${n} >>`,
    ...kTitles.map(() => "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 300 400] >>"),
    `<< /Type /Outlines /First ${first} 0 R /Last ${first + n - 1} 0 R /Count ${n} >>`,
    ...kTitles.map((t, i) => {
      const prev = i > 0 ? ` /Prev ${first + i - 1} 0 R` : "";
      const next = i < n - 1 ? ` /Next ${first + i + 1} 0 R` : "";
      return `<< /Title (${t}) /Parent ${3 + n} 0 R${prev}${next} /Dest [${3 + i} 0 R /Fit] >>`;
    }),
  ];
  return assemblePdf(objs);
}

export async function testit(): Promise<void> {
  const dir = tmpPath("toc-wrap-fit");
  mkdirSync(dir, { recursive: true });
  const pdf = join(dir, "toc.pdf");
  writeFileSync(pdf, makePdf(), "latin1");
  writeFileSync(join(dir, SETTINGS_FILE), `Theme = Light\nShowToc = true\nShowFavorites = false\nSidebarDx = 200\n`);
  const { proc, client, frame } = await launchControlled(["-appdata", dir, pdf]);
  const errors: string[] = [];
  try {
    await client.waitForRenderIdle();
    let tree = 0;
    for (let i = 0; i < 200 && !tree; i++) {
      tree = findChildWindow(frame, "SumatraVirtualBookmarksTree");
      if (!tree) await sleep(50);
    }
    if (!tree) throw new Error("virtual TOC host unavailable");
    const state = (field: number, value = 0) =>
      Number(BigInt.asIntN(64, BigInt(sendMessage(tree, TEST_STATE, field, value))));
    if (state(kRows) !== kTitles.length) throw new Error(`want ${kTitles.length} rows, got ${state(kRows)}`);

    for (const dpi of kDpis) {
      state(kSetDpi, dpi);
      await sleep(150);
      captureWindowToPng(tree, join(dir, `tree-${dpi}.png`));
      const maxGap = Math.round((kGapDip * dpi) / 96);
      for (let row = 0; row < kTitles.length; row++) {
        const gap = state(kTitleGap, row);
        const overflow = state(kTitleOverflow, row);
        const label = `${dpi} dpi row ${row}`;
        console.log(`${label}: gap ${gap} px, overflow ${overflow} px`);
        if (overflow > 0) errors.push(`${label}: the drawn title runs ${overflow} px past its row`);
        if (gap < 0 || gap > maxGap)
          errors.push(`${label}: title ends ${gap} px before the page column, want 0-${maxGap}`);
      }
    }
  } finally {
    client.close();
    await killAndWait(proc);
  }
  if (errors.length) throw new Error(errors.join("\n"));
}

if (import.meta.main) {
  await runStandalone(testit);
}
