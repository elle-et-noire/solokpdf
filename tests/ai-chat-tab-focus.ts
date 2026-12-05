// Tab and Shift+Tab in AI Chat's input move the focus to the next and previous
// control instead of typing a tab (ADR-024 follow-up); the panel's controls
// are part of the frame's Tab ring.
//
// Run: bun tests/ai-chat-tab-focus.ts [--no-build]

import { writeFileSync } from "node:fs";
import { join } from "node:path";
import { ControlCommand, type ControlClient } from "./control.ts";
import { cmdId, makePdf, pollUntil, runStandalone, USE_NG, writeAppdata } from "./util.ts";
import { activateTestFrame, clickAt, killAndWait, launchControlled, sendCommandSync } from "./win-automation.ts";
import {
  enumChildWindows,
  ES_MULTILINE,
  getClassName,
  getFocusedHwnd,
  getWindowLong,
  GWL_STYLE,
  isWindowVisible,
  postMessage,
  sendMessage,
  sleep,
  VK_TAB,
  WM_GETTEXTLENGTH,
  WM_KEYDOWN,
} from "./winapi.ts";

function chatInput(frame: number): number {
  let input = 0;
  enumChildWindows(frame, (hwnd) => {
    const multiline = (getWindowLong(hwnd, GWL_STYLE) & ES_MULTILINE) !== 0;
    if (isWindowVisible(hwnd) && getClassName(hwnd) === "Edit" && multiline) input = hwnd;
    return !input;
  });
  return input;
}

// posted, so the key takes the message loop's path, as a typed one does
async function tab(client: ControlClient, from: number, back: boolean): Promise<void> {
  if (back) await client.request(ControlCommand.TestFocusState, ["shift-down"]);
  postMessage(from, WM_KEYDOWN, VK_TAB, 0);
  await sleep(200);
  if (back) await client.request(ControlCommand.TestFocusState, ["shift-up"]);
}

export async function testit(): Promise<void> {
  if (USE_NG) {
    console.log("SKIP ai-chat-tab-focus: ng has its own chat panel");
    return;
  }
  const appdata = writeAppdata("ai-chat-tab-focus", "RestoreSession = false\nCheckForUpdates = false\n");
  const pdf = join(appdata, "doc.pdf");
  writeFileSync(pdf, makePdf(3, 601, 0, 0), "latin1");
  const { proc, client, frame } = await launchControlled(["-appdata", appdata, pdf]);
  try {
    await client.waitForRenderIdle();
    sendCommandSync(frame, cmdId("CmdAIChatWithCustomAPI"));
    const input = await pollUntil(() => chatInput(frame), Boolean, { error: "chat input missing" });
    await activateTestFrame(client);
    if (getFocusedHwnd(frame) !== input) await clickAt(input, 10, 10);
    if (getFocusedHwnd(frame) !== input) throw new Error("chat input did not take the focus");

    await tab(client, input, false);
    const next = getFocusedHwnd(frame);
    const typed = Number(sendMessage(input, WM_GETTEXTLENGTH, 0, 0));
    if (typed !== 0) throw new Error(`Tab typed into the chat input (${typed} chars)`);
    if (next === input || !next) throw new Error(`Tab kept the focus in the chat input (focus=${next})`);

    await tab(client, next, true);
    if (getFocusedHwnd(frame) !== input) {
      throw new Error(`Shift+Tab did not return to the chat input (focus=${getFocusedHwnd(frame)})`);
    }
    await tab(client, input, true);
    const prev = getFocusedHwnd(frame);
    if (prev === input || prev === next) throw new Error(`Shift+Tab did not move back (focus=${prev})`);
    console.log(`ai-chat-tab-focus: OK (next=${getClassName(next)} prev=${prev ? getClassName(prev) : "-"})`);
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
