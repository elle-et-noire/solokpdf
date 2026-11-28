import { strict as assert } from "node:assert";
import { writeFileSync } from "node:fs";
import { cmdId, loadPng, pngPixel, pollUntil, runStandalone, tmpPath, USE_NG, writeAppdata } from "./util";
import {
  choosePopupCommand,
  killAndWait,
  launchControlled,
  moveTestCursor,
  openContextMenu,
  sendCommandSync,
  waitForContextMenu,
} from "./win-automation";
import {
  captureWindowToPng,
  clientToScreen,
  enumWindows,
  getMenuItemId,
  getPopupMenuHandle,
  getWindowPid,
  getWindowRect,
  getWindowText,
  isWindowVisible,
  packCoords,
  postMessage,
  readMenuTree,
  sendMessage,
  VK_ESCAPE,
  WM_KEYDOWN,
  WM_RBUTTONDOWN,
  WM_RBUTTONUP,
} from "./winapi";

const kFirst = [18, 52, 86];
const kSecond = [205, 120, 144];

function swatch(hwnd: number, rgb: number[]) {
  const png = tmpPath("color-context-menu.png");
  assert.ok(captureWindowToPng(hwnd, png), "could not capture color dialog");
  const image = loadPng(png);
  for (let y = 0; y < image.h; y += 3) {
    for (let x = 0; x < image.w; x += 3) {
      if (pngPixel(image, x, y).every((channel, i) => channel === rgb[i])) {
        const window = getWindowRect(hwnd);
        return { x: window.left + x, y: window.top + y };
      }
    }
  }
  return null;
}

function colorDialog(pid: number): number {
  let dialog = 0;
  enumWindows((hwnd) => {
    if (getWindowPid(hwnd) !== pid || !isWindowVisible(hwnd) || getWindowText(hwnd) !== "Change Background Color") {
      return true;
    }
    dialog = hwnd;
    return false;
  });
  return dialog;
}

export async function testit(): Promise<void> {
  if (USE_NG) return;
  const file = tmpPath("color-context-menu.txt");
  writeFileSync(file, "Color context menu");
  const appdata = writeAppdata("color-context-menu", "UiLanguage = en\nCustomColors = #123456 #cd7890\n");
  const { proc, client, frame } = await launchControlled(["-appdata", appdata, file]);
  try {
    await client.waitForRenderIdle();
    sendCommandSync(frame, cmdId("CmdChangeBackgroundColor"));
    const dialog = await pollUntil(() => colorDialog(proc.pid!), Boolean, { error: "color dialog did not open" });
    const first = swatch(dialog, kFirst);
    assert.ok(first && swatch(dialog, kSecond), "custom colors not visible");

    const openMenu = async (input: "context message" | "right button") => {
      if (input === "right button") {
        await moveTestCursor(first.x, first.y, client);
        const origin = clientToScreen(dialog, 0, 0);
        const lp = packCoords(first.x - origin.x, first.y - origin.y);
        sendMessage(dialog, WM_RBUTTONDOWN, 0, lp);
        postMessage(dialog, WM_RBUTTONUP, 0, lp);
      } else {
        openContextMenu(dialog, first.x, first.y);
      }
      const popup = await waitForContextMenu(1500, frame);
      assert.ok(popup, "right-click on custom color did not open a menu");
      return popup;
    };
    let popup = await openMenu("context message");
    let menu = getPopupMenuHandle(popup);
    assert.deepEqual(
      readMenuTree(menu).map((item) => item.text),
      ["Remove this color"],
    );
    postMessage(popup, WM_KEYDOWN, VK_ESCAPE, 0);
    await pollUntil(() => !isWindowVisible(popup), Boolean);
    assert.ok(swatch(dialog, kFirst), "Esc removed the custom color");

    popup = await openMenu("right button");
    menu = getPopupMenuHandle(popup);
    assert.ok(choosePopupCommand(popup, getMenuItemId(menu, 0)));
    await pollUntil(() => !swatch(dialog, kFirst), Boolean, { error: "the selected custom color remained" });
    assert.ok(swatch(dialog, kSecond), "removing the first custom color removed the second");
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

if (import.meta.main) await runStandalone(testit);
