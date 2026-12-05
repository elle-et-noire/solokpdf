// PDF Script's panes don't wrap: one whose lines are wider than it shows has a
// sideways scroll mark in its frame's bottom, like the vertical one (ADR-024).
// Dragging the mark scrolls the text, a press beside it pages; a pane whose
// lines fit has no mark.
//
// Run: bun tests/pdf-script-hscroll-mark.ts [--no-build]

import { mkdirSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { cmdId, makePdf, pollUntil, runStandalone, tmpPath, USE_NG, writeAppdata } from "./util.ts";
import { killAndWait, launchControlled, sendCommand } from "./win-automation.ts";
import {
  captureWindowPixels,
  captureWindowToPng,
  clientToScreen,
  enumChildWindows,
  enumWindows,
  ES_MULTILINE,
  getClassName,
  getWindowLong,
  getWindowPid,
  getWindowRect,
  getWindowText,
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
const HTHSCROLL = 6;
const ES_AUTOHSCROLL = 0x0080;
const ES_READONLY = 0x0800;
const EM_POSFROMCHAR = 0x00d6;

// the script pane: PDF Script's editable no-wrap field
function scriptPane(dialog: number): number {
  let pane = 0;
  enumChildWindows(dialog, (hwnd) => {
    const style = getWindowLong(hwnd, GWL_STYLE);
    const noWrap = (style & ES_MULTILINE) !== 0 && (style & ES_AUTOHSCROLL) !== 0;
    if (getClassName(hwnd) === "Edit" && isWindowVisible(hwnd) && noWrap && !(style & ES_READONLY)) pane = hwnd;
    return !pane;
  });
  return pane;
}

// the first char's x in the client: smaller once the text scrolled sideways
function textX(pane: number): number {
  const pos = Number(sendMessage(pane, EM_POSFROMCHAR, 0, 0));
  return (pos << 16) >> 16;
}

// the mark in the frame's bottom strip: the row whose run of pixels differs from
// the frame's fill at the strip's left end, before the track starts
function findMark(pane: number): { y: number; left: number; right: number } | null {
  const cap = captureWindowPixels(pane, "window");
  if (!cap) return null;
  const at = (x: number, y: number) => {
    const i = (y * cap.w + x) * 4;
    return [cap.data[i]!, cap.data[i + 1]!, cap.data[i + 2]!];
  };
  let best: { y: number; left: number; right: number } | null = null;
  for (let y = cap.h - 12; y < cap.h - 2; y++) {
    const fill = at(4, y);
    const differs = (p: number[]) =>
      Math.abs(p[0]! - fill[0]!) + Math.abs(p[1]! - fill[1]!) + Math.abs(p[2]! - fill[2]!) >= 30;
    let left = -1;
    let right = -1;
    for (let x = 5; x < cap.w - 16; x++) {
      if (!differs(at(x, y))) continue;
      if (left < 0) left = x;
      right = x;
    }
    if (left < 0 || right - left < 8 || right - left > cap.w * 0.9) continue;
    if (!best || right - left > best.right - best.left) best = { y, left, right };
  }
  return best;
}

function hitTest(pane: number, x: number, y: number): number {
  const wr = getWindowRect(pane);
  return Number(sendMessage(pane, WM_NCHITTEST, 0, packCoords(wr.left + x, wr.top + y)));
}

export async function testit(): Promise<void> {
  if (USE_NG) {
    console.log("SKIP pdf-script-hscroll-mark: ng has its own dialogs");
    return;
  }
  const appdata = writeAppdata("pdf-script-hscroll-mark", "RestoreSession = false\nCheckForUpdates = false\n");
  const pdf = join(appdata, "doc.pdf");
  writeFileSync(pdf, makePdf(2, 601, 0, 0), "latin1");
  const { proc, client, frame } = await launchControlled(["-appdata", appdata, pdf]);
  try {
    await client.waitForRenderIdle();
    sendCommand(frame, cmdId("CmdRunPDFScript"));
    // created hidden and shown once every control exists, as tests/pdf-script.ts waits for it
    const dialog = await pollUntil(
      () => {
        let found = 0;
        enumWindows((h) => {
          const mine = getWindowPid(h) === proc.pid && isWindowVisible(h);
          if (mine && getWindowText(h) === "Run PDF Script") found = h;
          return !found;
        });
        return found;
      },
      Boolean,
      { error: "PDF Script did not open" },
    );
    const pane = await pollUntil(() => scriptPane(dialog), Boolean, { error: "PDF Script's script pane missing" });

    // lines that fit: no mark
    sendText(pane, "x = 1");
    await sleep(300);
    const wr = getWindowRect(pane);
    const [w, h] = [wr.right - wr.left, wr.bottom - wr.top];
    if (findMark(pane)) throw new Error("a pane whose lines fit shows a sideways mark");
    if (hitTest(pane, w >> 1, h - 3) === HTHSCROLL) throw new Error("a pane whose lines fit hit-tests as a scroll bar");

    // a line 4x as wide as the pane
    sendText(pane, "let s = " + "abcdefghij ".repeat(Math.ceil(w / 20)) + ";");
    await sleep(300);
    const mark = await pollUntil(
      () => findMark(pane),
      (m) => m !== null,
      { error: "no sideways mark on an overflowing pane" },
    );
    const shots = tmpPath("theme-unify4");
    mkdirSync(shots, { recursive: true });
    captureWindowToPng(dialog, join(shots, "pdf-script-hscroll.png"));
    const x = Math.floor((mark!.left + mark!.right) / 2);
    const hit = hitTest(pane, x, mark!.y);
    if (hit !== HTHSCROLL) throw new Error(`the sideways mark isn't a scroll bar to the mouse: hit test ${hit}`);

    // drag it a third of the pane to the right
    const x0 = textX(pane);
    postMessage(pane, WM_NCLBUTTONDOWN, HTHSCROLL, packCoords(wr.left + x, wr.top + mark!.y));
    const origin = clientToScreen(pane, 0, 0);
    const to = packCoords(wr.left + x + Math.floor(w / 3) - origin.x, wr.top + mark!.y - origin.y);
    postMessage(pane, WM_MOUSEMOVE, MK_LBUTTON, to);
    postMessage(pane, WM_LBUTTONUP, 0, to);
    await sleep(300);
    const x1 = textX(pane);
    if (x1 >= x0) throw new Error(`dragging the sideways mark did not scroll (text x ${x0} -> ${x1})`);
    const moved = findMark(pane);
    if (!moved || moved.left <= mark!.left) throw new Error(`the mark did not follow: ${JSON.stringify(moved)}`);

    // a press left of the mark pages back
    postMessage(pane, WM_NCLBUTTONDOWN, HTHSCROLL, packCoords(wr.left + moved.left - 4, wr.top + moved.y));
    await sleep(300);
    const x2 = textX(pane);
    if (x2 <= x1) throw new Error(`a press beside the mark did not page (text x ${x1} -> ${x2})`);
    console.log(`pdf-script-hscroll-mark: OK (text x ${x0} -> ${x1} -> ${x2})`);
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
