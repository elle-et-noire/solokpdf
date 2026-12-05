// AI Chat's input shows its scroll position as a mark in its frame (ADR-024);
// dragging the mark scrolls the lines.
//
// Run: bun tests/chat-input-scroll-mark.ts [--no-build]

import { writeFileSync } from "node:fs";
import { join } from "node:path";
import { cmdId, makePdf, pollUntil, runStandalone, USE_NG, writeAppdata } from "./util.ts";
import { killAndWait, launchControlled, sendCommandSync } from "./win-automation.ts";
import {
  captureWindowPixels,
  clientToScreen,
  enumChildWindows,
  ES_MULTILINE,
  getClassName,
  getWindowLong,
  getWindowRect,
  GWL_STYLE,
  isWindowVisible,
  MK_LBUTTON,
  packCoords,
  postMessage,
  sendMessage,
  sendText,
  sleep,
  WM_LBUTTONUP,
  WM_MOUSEMOVE,
} from "./winapi.ts";

const WM_NCHITTEST = 0x0084;
const WM_NCLBUTTONDOWN = 0x00a1;
const HTVSCROLL = 7;
const EM_GETFIRSTVISIBLELINE = 0x00ce;
const EM_SETSEL = 0x00b1;
const EM_SCROLLCARET = 0x00b7;

function chatInput(frame: number): number {
  let input = 0;
  enumChildWindows(frame, (hwnd) => {
    const multiline = (getWindowLong(hwnd, GWL_STYLE) & ES_MULTILINE) !== 0;
    if (isWindowVisible(hwnd) && getClassName(hwnd) === "Edit" && multiline) input = hwnd;
    return !input;
  });
  return input;
}

// the mark in the frame's right strip: its column and rows, found as the
// strip column whose few differing pixels stand out from the track
function findMark(input: number): { x: number; top: number; bottom: number } | null {
  const cap = captureWindowPixels(input, "window");
  if (!cap) return null;
  const at = (x: number, y: number) => {
    const i = (y * cap.w + x) * 4;
    return [cap.data[i]!, cap.data[i + 1]!, cap.data[i + 2]!];
  };
  const track = at(cap.w - 12, cap.h - 4);
  const differs = (p: number[]) =>
    Math.abs(p[0]! - track[0]!) + Math.abs(p[1]! - track[1]!) + Math.abs(p[2]! - track[2]!) >= 30;
  // the mark's column has the longest such run; frame corners leave a pixel or two
  let best: { x: number; top: number; bottom: number } | null = null;
  for (let x = cap.w - 2; x > cap.w - 14; x--) {
    let top = -1;
    let bottom = -1;
    for (let y = 4; y < cap.h - 4; y++) {
      if (!differs(at(x, y))) continue;
      if (top < 0) top = y;
      bottom = y;
    }
    if (top < 0 || bottom - top >= cap.h / 2) continue;
    if (!best || bottom - top > best.bottom - best.top) best = { x, top, bottom };
  }
  return best;
}

export async function testit(): Promise<void> {
  if (USE_NG) {
    console.log("SKIP chat-input-scroll-mark: ng has its own chat panel");
    return;
  }
  const appdata = writeAppdata("chat-input-scroll-mark", "RestoreSession = false\nCheckForUpdates = false\n");
  const pdf = join(appdata, "doc.pdf");
  writeFileSync(pdf, makePdf(3, 601, 0, 0), "latin1");
  const { proc, client, frame } = await launchControlled(["-appdata", appdata, pdf], {
    startupDiagnosticsDir: "C:/work/solokpdf/tests/tmp/markdiag",
  });
  try {
    await client.waitForRenderIdle();
    sendCommandSync(frame, cmdId("CmdAIChatWithCustomAPI"));
    const input = await pollUntil(() => chatInput(frame), Boolean, { error: "chat input missing" });
    const lines = Array.from({ length: 40 }, (_, i) => `line ${i + 1}`);
    sendText(input, lines.join(String.fromCharCode(13, 10)));
    sendMessage(input, EM_SETSEL, 0, 0);
    sendMessage(input, EM_SCROLLCARET, 0, 0);
    await sleep(300);

    const wr = getWindowRect(input);
    const mark = await pollUntil(
      () => findMark(input),
      (m) => m !== null,
      { error: "no scroll mark drawn" },
    );
    const x = mark!.x;
    const y = Math.floor((mark!.top + mark!.bottom) / 2);
    const hit = Number(sendMessage(input, WM_NCHITTEST, 0, packCoords(wr.left + x, wr.top + y)));
    if (hit !== HTVSCROLL) throw new Error(`the scroll mark isn't a scroll bar to the mouse: hit test ${hit}`);

    // drag it half the field down
    const dragDy = Math.floor((wr.bottom - wr.top) / 2);
    postMessage(input, WM_NCLBUTTONDOWN, HTVSCROLL, packCoords(wr.left + x, wr.top + y));
    const origin = clientToScreen(input, 0, 0);
    const to = packCoords(wr.left + x - origin.x, wr.top + y + dragDy - origin.y);
    postMessage(input, WM_MOUSEMOVE, MK_LBUTTON, to);
    postMessage(input, WM_LBUTTONUP, 0, to);
    await sleep(300);
    const first = Number(sendMessage(input, EM_GETFIRSTVISIBLELINE, 0, 0));
    if (first <= 0)
      throw new Error(`dragging the scroll mark did not scroll (first line ${first}, mark ${JSON.stringify(mark)})`);
    const moved = findMark(input);
    if (!moved || moved.top <= mark!.top) throw new Error(`the mark did not follow: ${JSON.stringify(moved)}`);
    console.log(`chat-input-scroll-mark: OK (first line ${first}, mark ${mark!.top} -> ${moved.top})`);
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
