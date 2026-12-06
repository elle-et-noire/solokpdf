// Floating surfaces (command palette, find bar, toolbar drop-down) carry one
// shared drop shadow, the window class's CS_DROPSHADOW (kFloatingClassStyle).
// On Light's white canvas a raised card is white too; without the shadow only
// its 1 px outline set it apart.
//
// Run: bun tests/floating-shadow.ts [--no-build]

import { writeFileSync } from "node:fs";
import { ControlCommand } from "./control.ts";
import { cmdId, makeBlankPdf, pollUntil, runStandalone, tmpPath, USE_NG, writeAppdata } from "./util.ts";
import {
  findChildByClass,
  killAndWait,
  launchControlled,
  moveTestCursor,
  sendCommand,
  waitForPalette,
} from "./win-automation.ts";
import {
  CS_DROPSHADOW,
  clientToScreen,
  findTopWindow,
  getClassStyle,
  isWindowVisible,
  MK_RBUTTON,
  packCoords,
  sendMessage,
  WM_KEYDOWN,
  WM_RBUTTONDOWN,
  WM_RBUTTONUP,
} from "./winapi.ts";

const VK_ESCAPE = 0x1b;

function checkShadow(name: string, hwnd: number): void {
  if (!hwnd) throw new Error(`floating-shadow: no ${name}`);
  if (!(getClassStyle(hwnd) & CS_DROPSHADOW)) throw new Error(`floating-shadow: the ${name} has no drop shadow`);
}

async function shownTop(pid: number, cls: string, what: string): Promise<number> {
  return await pollUntil(
    () => findTopWindow(pid, cls),
    (h) => h !== 0 && isWindowVisible(h),
    { error: `floating-shadow: the ${what} did not show` },
  );
}

export async function testit(): Promise<void> {
  if (USE_NG) {
    console.log("floating-shadow: ng draws its popups with gpui; skipped");
    return;
  }
  const pdf = tmpPath("floating-shadow.pdf");
  writeFileSync(pdf, makeBlankPdf(2), "latin1");
  const appdata = writeAppdata("floating-shadow", "Theme = Light\nToolbar = show\nRestoreSession = false\n");
  const { proc, client, frame } = await launchControlled(["-appdata", appdata, pdf]);
  try {
    await client.waitForRenderIdle();
    await client.setNotificationsEnabled(false);
    const pid = proc.pid!;

    sendCommand(frame, cmdId("CmdCommandPalette"));
    const { palette, edit } = await waitForPalette(client, frame);
    checkShadow("command palette", palette);
    sendMessage(edit, WM_KEYDOWN, VK_ESCAPE, 0);

    sendCommand(frame, cmdId("CmdFindFirst"));
    checkShadow("find bar", await shownTop(pid, "SumatraFindBar", "find bar"));
    sendCommand(frame, cmdId("CmdFindFirst"));

    // right-clicking Zoom In opens its drop-down at once
    const raw = String((await client.request(ControlCommand.TestToolbarButtons, []))[1]);
    const m = new RegExp(`^idx=\\d+ cmd=${cmdId("CmdZoomIn")} hidden=0 rect=(\\d+),(\\d+),(\\d+),(\\d+)`, "m").exec(
      raw,
    );
    if (!m) throw new Error(`floating-shadow: no Zoom In button: ${raw}`);
    const [x0, y0, x1, y1] = m.slice(1).map(Number) as [number, number, number, number];
    const toolbar = findChildByClass(frame, "SUMATRA_VIRT_TOOLBAR");
    const x = Math.floor((x0 + x1) / 2);
    const y = Math.floor((y0 + y1) / 2);
    const s = clientToScreen(toolbar, x, y);
    await moveTestCursor(s.x, s.y);
    sendMessage(toolbar, WM_RBUTTONDOWN, MK_RBUTTON, packCoords(x, y));
    sendMessage(toolbar, WM_RBUTTONUP, 0, packCoords(x, y));
    checkShadow("toolbar drop-down", await shownTop(pid, "SumatraToolbarHoverMenu", "toolbar drop-down"));
  } finally {
    await client.quit().catch(() => {});
    client.close();
    await killAndWait(proc);
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
