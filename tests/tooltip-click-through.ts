// A tooltip never covers the cursor, and a click on it reaches the control
// below. AI Chat's send button sits at the bottom right of a window that fills
// the work area, where a tip below the cursor doesn't fit: clamped into the
// work area it landed on the cursor and took the click meant for the button.
//
// Run: bun tests/tooltip-click-through.ts [--no-build]

import { writeFileSync } from "node:fs";
import { join } from "node:path";
import { cmdId, makePdf, pollUntil, runStandalone, USE_NG, writeAppdata } from "./util.ts";
import { killAndWait, launchControlled, moveTestCursor, sendCommandSync } from "./win-automation.ts";
import {
  clientToScreen,
  enumWindows,
  getClassName,
  getWindowPid,
  getWindowRect,
  getWorkArea,
  isWindowVisible,
  packCoords,
  sendMessage,
  windowFromPoint,
} from "./winapi.ts";

const WM_SETCURSOR = 0x0020;
const WM_NCHITTEST = 0x0084;
const WM_MOUSEMOVE = 0x0200;
const HTCLIENT = 1;
const HTTRANSPARENT = -1;

type Box = { x: number; y: number; dx: number; dy: number };

// the chat panel's lowest icon button (send), in frame client coordinates
function sendButton(raw: string): Box | null {
  const panel = /^item name=aiChat visible=1 rect=(-?\d+),(-?\d+),/m.exec(raw);
  if (!panel) return null;
  let best: Box | null = null;
  for (const m of raw.matchAll(
    /^layout path=aiChat\/\S+ kind=virtCtrlIconButton visibility=0 rect=(-?\d+),(-?\d+),(\d+),(\d+)$/gm,
  )) {
    const b = { x: +panel[1]! + +m[1]!, y: +panel[2]! + +m[2]!, dx: +m[3]!, dy: +m[4]! };
    if (b.dx > 0 && (!best || b.y > best.y)) best = b;
  }
  return best;
}

function visibleTip(pid: number): number {
  let tip = 0;
  enumWindows((hwnd) => {
    if (getWindowPid(hwnd) !== pid || !isWindowVisible(hwnd) || getClassName(hwnd) !== "tooltips_class32") return true;
    const r = getWindowRect(hwnd);
    if (r.right - r.left <= 8 || r.bottom - r.top <= 8) return true;
    tip = hwnd;
    return false;
  });
  return tip;
}

export async function testit(): Promise<void> {
  if (USE_NG) {
    console.log("SKIP tooltip-click-through: ng draws its tooltips with gpui");
    return;
  }
  const wa = getWorkArea();
  const appdata = writeAppdata("tooltip-click-through", "RestoreSession = false\nShowToc = false\n");
  const pdf = join(appdata, "a.pdf");
  writeFileSync(pdf, makePdf(2, 601, 0, 0), "latin1");
  const pos = `${wa.right - wa.left}x${wa.bottom - wa.top}@${wa.left}x${wa.top}`;
  const { proc, client, frame } = await launchControlled(["-appdata", appdata, "-window-pos", pos, pdf]);
  try {
    await client.waitForRenderIdle();
    await client.setNotificationsEnabled(false);
    sendCommandSync(frame, cmdId("CmdAIChatWithCustomAPI"));
    const button = await pollUntil(async () => sendButton((await client.layout()).raw), Boolean, {
      error: "tooltip-click-through: AI Chat's send button did not show",
    });
    // its lower edge: the tip clamped up from below the cursor landed right there
    const at = clientToScreen(frame, button!.x + (button!.dx >> 1), button!.y + button!.dy - 3);
    const host = windowFromPoint(at.x, at.y);
    const local = { x: at.x - clientToScreen(host, 0, 0).x, y: at.y - clientToScreen(host, 0, 0).y };
    await moveTestCursor(at.x, at.y, client);
    sendMessage(host, WM_MOUSEMOVE, 0, packCoords(local.x, local.y));
    sendMessage(host, WM_SETCURSOR, host, packCoords(HTCLIENT, WM_MOUSEMOVE));

    const tip = await pollUntil(() => visibleTip(proc.pid!), Boolean, {
      error: "tooltip-click-through: the send button's tooltip did not show",
    });
    const r = getWindowRect(tip);
    const tipRect = JSON.stringify({ r, cursor: at, workArea: wa });
    if (at.x >= r.left && at.x < r.right && at.y >= r.top && at.y < r.bottom) {
      throw new Error(`tooltip-click-through: the tip covers the cursor: ${tipRect}`);
    }
    if (r.left < wa.left || r.top < wa.top || r.right > wa.right || r.bottom > wa.bottom) {
      throw new Error(`tooltip-click-through: the tip leaves the work area: ${tipRect}`);
    }
    // a click anywhere on it goes to the window below
    const hit = sendMessage(tip, WM_NCHITTEST, 0, packCoords((r.left + r.right) >> 1, (r.top + r.bottom) >> 1));
    if (Number(BigInt.asIntN(32, BigInt(hit))) !== HTTRANSPARENT) {
      throw new Error(`tooltip-click-through: the tip takes mouse input (hit test ${hit})`);
    }
    console.log(`tooltip-click-through: OK ${tipRect}`);
  } finally {
    await client.quit().catch(() => {});
    client.close();
    await killAndWait(proc);
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
