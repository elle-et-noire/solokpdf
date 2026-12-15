// A narrow AI Chat panel shrinks or wraps controls wider than it, such as an
// attached PDF's row at 150%, instead of clipping them at the panel's edge (ADR-024).
// The frame is wide enough for the panel beside the document (ADR-042).
//
// Run: bun tests/ai-chat-narrow-wrap.ts [--no-build]

import { writeFileSync } from "node:fs";
import { join } from "node:path";
import { cmdId, makeOneLinePdf, pollUntil, runStandalone, USE_NG, writeAppdata } from "./util.ts";
import { chatPdfRows, clickChatSourceButton } from "./ai-chat-ui.ts";
import { killAndWait, launchControlled, sendCommandSync } from "./win-automation.ts";
import {
  enumChildWindows,
  ES_MULTILINE,
  getClassName,
  getControlText,
  getParentWindow,
  getWindowLong,
  getWorkArea,
  GWL_STYLE,
} from "./winapi.ts";

function chatInput(frame: number): number {
  let input = 0;
  enumChildWindows(frame, (hwnd) => {
    if (getClassName(hwnd) === "Edit" && getWindowLong(hwnd, GWL_STYLE) & ES_MULTILINE) input = hwnd;
    return !input;
  });
  return input;
}

const kDpi = 150;
// px: narrower than a PDF row's buttons at kDpi
const kChatDx = 150;
// px: room for the document's 480 DIP and the panel's 150 DIP beside it at kDpi,
// within the hosted runner's 1024 px desktop
const kFrameDx = 1000;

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
  const work = getWorkArea();
  if (work.right - work.left < kFrameDx) throw new Error(`ai-chat-narrow-wrap: work area under ${kFrameDx}px`);
  const appdata = writeAppdata(
    "ai-chat-narrow-wrap",
    `ShowToc = false\nAIChatSidebarDx = ${kChatDx}\nRestoreSession = false\n`,
  );
  const pdf = join(appdata, "a.pdf");
  const quote = "A quote for the question";
  writeFileSync(pdf, makeOneLinePdf(quote));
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
    const input = await pollUntil(() => chatInput(frame), Boolean, { error: "ai-chat-narrow-wrap: no chat input" });
    const panel = getParentWindow(input);
    await clickChatSourceButton(client, panel, "add-pdf");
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
    if (got.panelDx > kChatDx) throw new Error(`ai-chat-narrow-wrap: panel ${got.panelDx}px wide`);
    sendCommandSync(frame, cmdId("CmdSelectCurrentPage"));
    sendCommandSync(frame, cmdId("CmdAIChatAddQuote"));
    await pollUntil(
      () => getControlText(input),
      (text) => text.includes(`a.pdf · page 1`) && text.includes(`> ${quote}`),
      { error: (text) => `The quoted text and page were not added to the draft: ${text}` },
    );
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
