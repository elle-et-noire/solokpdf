// A narrow AI Chat panel shrinks or wraps controls wider than it, such as an
// attached PDF's row at 200%, instead of clipping them at the panel's edge (ADR-024).
// The frame is wide enough for the panel beside the document (ADR-042).
//
// Run: bun tests/ai-chat-narrow-wrap.ts [--no-build]

import { writeFileSync } from "node:fs";
import { join } from "node:path";
import { cmdId, makePdf, pollUntil, runStandalone, USE_NG, writeAppdata } from "./util.ts";
import { addChatPdf, chatPdfRows } from "./ai-chat-ui.ts";
import { killAndWait, launchControlled, sendCommandSync } from "./win-automation.ts";
import {
  enumChildWindows,
  ES_MULTILINE,
  getClassName,
  getParentWindow,
  getWindowLong,
  getWorkArea,
  GWL_STYLE,
} from "./winapi.ts";

function chatPanel(frame: number): number {
  let input = 0;
  enumChildWindows(frame, (hwnd) => {
    if (getClassName(hwnd) === "Edit" && getWindowLong(hwnd, GWL_STYLE) & ES_MULTILINE) input = hwnd;
    return !input;
  });
  return input ? getParentWindow(input) : 0;
}

const kDpi = 200;
// px: narrower than a PDF row's buttons at kDpi
const kChatDx = 150;
// px: room for the document's 480 DIP and the panel's 150 DIP beside it at kDpi
const kFrameDx = 1400;

function overflowing(raw: string): { panelDx: number; over: string[] } {
  const root = /^layout path=aiChat kind=\w+ visibility=0 rect=-?\d+,-?\d+,(\d+),/m.exec(raw);
  const panelDx = root ? +root[1]! : 0;
  const over: string[] = [];
  for (const m of raw.matchAll(/^layout path=(aiChat\/\S+) kind=(\w+) visibility=0 rect=(-?\d+),-?\d+,(\d+),/gm)) {
    if (+m[3]! + +m[4]! > panelDx) over.push(`${m[1]} ${m[2]} ${m[3]}+${m[4]}`);
  }
  return { panelDx, over };
}

export async function testit(): Promise<void> {
  if (USE_NG) {
    console.log("SKIP ai-chat-narrow-wrap: Win32 layout");
    return;
  }
  const appdata = writeAppdata(
    "ai-chat-narrow-wrap",
    `ShowToc = false\nAIChatSidebarDx = ${kChatDx}\nRestoreSession = false\n`,
  );
  const pdf = join(appdata, "a.pdf");
  writeFileSync(pdf, makePdf(2, 601, 0, 0), "latin1");
  const { proc, client, frame } = await launchControlled(
    ["-appdata", appdata, "-window-pos", `${kFrameDx}x700@0x0`, pdf],
    {
      env: { SUMATRA_DPI_OVERRIDE: String(kDpi) },
    },
  );
  try {
    await client.waitForRenderIdle();
    await client.setNotificationsEnabled(false);
    sendCommandSync(frame, cmdId("CmdAIChatWithCustomAPI"));
    const panel = await pollUntil(() => chatPanel(frame), Boolean, { error: "ai-chat-narrow-wrap: no chat panel" });
    await addChatPdf(client, frame, panel, pdf);
    await pollUntil(
      async () => (await chatPdfRows(client, panel)).length,
      (n) => n === 1,
      {
        error: "ai-chat-narrow-wrap: the PDF row did not show",
      },
    );
    const got = await pollUntil(
      async () => overflowing((await client.layout()).raw),
      (r) => r.panelDx > 0 && r.over.length === 0,
      { error: (r) => `ai-chat-narrow-wrap: past the ${r.panelDx}px panel: ${r.over.join(", ")}` },
    );
    if (got.panelDx > kChatDx) {
      const work = getWorkArea();
      if (work.right - work.left >= kFrameDx) throw new Error(`ai-chat-narrow-wrap: panel ${got.panelDx}px wide`);
      console.log(`SKIP ai-chat-narrow-wrap: work area under ${kFrameDx}px, the panel is under the document`);
      return;
    }
    console.log(`ai-chat-narrow-wrap: OK (panel ${got.panelDx}px)`);
  } finally {
    await client.quit().catch(() => {});
    client.close();
    await killAndWait(proc);
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
