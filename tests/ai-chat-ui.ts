import assert from "node:assert/strict";
import type { ControlClient } from "./control.ts";
import { pollUntil } from "./util.ts";
import { choosePopupCommand, clickAt, moveTestCursor, waitForContextMenu } from "./win-automation.ts";
import {
  clientToScreen,
  enumChildWindows,
  findTopWindow,
  getControlText,
  getClassName,
  getMenuItemCount,
  getMenuItemId,
  getMenuItemText,
  getPopupMenuHandle,
  getWindowPid,
  getWindowText,
  MK_LBUTTON,
  postMessage,
  sendMessage,
  VK_ESCAPE,
  WM_KEYDOWN,
  WM_LBUTTONDOWN,
  WM_LBUTTONUP,
  WM_MOUSEMOVE,
} from "./winapi.ts";

const BM_CLICK = 0x00f5;

export async function chatButton(client: ControlClient, panel: number, label: string) {
  const button = (await client.virtTree()).find(
    (row) => row.hwnd === panel && row.kind === "virtCtrlIconButton" && row.name === label,
  );
  if (!button) throw new Error("Missing chat button: " + label);
  return button.rect;
}

export async function clickChatButton(client: ControlClient, panel: number, label: string): Promise<void> {
  const { x, y, dx, dy } = await chatButton(client, panel, label);
  await clickAt(panel, x + (dx >> 1), y + (dy >> 1), 0, 0, client);
}

export async function openChatDetails(client: ControlClient, panel: number): Promise<number> {
  const { x, y, dx, dy } = await chatButton(client, panel, "Details…");
  const cx = x + (dx >> 1);
  const cy = y + (dy >> 1);
  const screen = clientToScreen(panel, cx, cy);
  await moveTestCursor(screen.x, screen.y, client);
  const point = (cy << 16) | (cx & 0xffff);
  sendMessage(panel, WM_MOUSEMOVE, 0, point);
  sendMessage(panel, WM_LBUTTONDOWN, MK_LBUTTON, point);
  postMessage(panel, WM_LBUTTONUP, 0, point);
  return pollUntil(
    () => {
      const dialog = findTopWindow(getWindowPid(panel), "#32770");
      return dialog && getWindowText(dialog) === "AI Chat send details" ? dialog : 0;
    },
    Boolean,
    { error: "Chat details did not open" },
  );
}

export async function checkChatUsage(client: ControlClient, panel: number, expected: string): Promise<void> {
  const dialog = await openChatDetails(client, panel);
  const findClose = () => {
    let close = 0;
    enumChildWindows(dialog, (hwnd) => {
      if (getClassName(hwnd) !== "Button") return true;
      const caption = getControlText(hwnd);
      if (caption && caption !== "Diagnostics…" && caption !== "Working folder…") close = hwnd;
      return !close;
    });
    return close;
  };
  const close = await pollUntil(findClose, Boolean, { error: "Chat details did not show a Close button" });
  try {
    // Task Dialog content is exposed through UI Automation, not WM_GETTEXT.
    const script = `
      $ErrorActionPreference = 'Stop'
      Add-Type -AssemblyName UIAutomationClient,UIAutomationTypes
      $root = [System.Windows.Automation.AutomationElement]::FromHandle([IntPtr]${dialog})
      $scope = [System.Windows.Automation.TreeScope]::Descendants
      $all = [System.Windows.Automation.Condition]::TrueCondition
      foreach ($element in $root.FindAll($scope, $all)) { $element.Current.Name }
    `;
    const result = Bun.spawnSync(["powershell.exe", "-NoProfile", "-NonInteractive", "-Command", script], {
      timeout: 10_000,
    });
    if (result.exitCode !== 0) throw new Error("Chat details UI Automation failed: " + result.stderr.toString());
    if (!result.stdout.toString().includes(expected)) {
      throw new Error("Chat details did not show " + expected + ": " + result.stdout.toString());
    }
  } finally {
    postMessage(close, BM_CLICK, 0, 0);
    await pollUntil(() => findTopWindow(getWindowPid(panel), "#32770") !== dialog, Boolean, {
      error: "Chat details did not close",
    });
  }
}

export async function clickChatSourceButton(client: ControlClient, panel: number, label: string): Promise<void> {
  const target = (await client.virtTree()).find(
    (row) => row.hwnd === panel && row.name === label && row.rect.dx > 0 && row.rect.dy > 0,
  );
  assert.ok(target, `Missing ${label}`);
  const x = target.rect.x + Math.floor(target.rect.dx / 2);
  const y = target.rect.y + Math.floor(target.rect.dy / 2);
  const point = (y << 16) | (x & 0xffff);
  const screen = clientToScreen(panel, x, y);
  await moveTestCursor(screen.x, screen.y, client);
  sendMessage(panel, WM_MOUSEMOVE, 0, point);
  sendMessage(panel, WM_LBUTTONDOWN, MK_LBUTTON, point);
  postMessage(panel, WM_LBUTTONUP, 0, point);
}

export async function addChatPdf(client: ControlClient, frame: number, panel: number, path: string): Promise<void> {
  await clickChatSourceButton(client, panel, "add-pdf");
  const popup = await waitForContextMenu(3000, frame);
  assert.ok(popup, "PDF picker did not open");
  const menu = getPopupMenuHandle(popup);
  for (let i = 0; i < getMenuItemCount(menu); i++) {
    if (getMenuItemText(menu, i).toLowerCase() !== path.toLowerCase()) continue;
    assert.ok(choosePopupCommand(popup, getMenuItemId(menu, i)));
    await pollUntil(
      () => waitForContextMenu(100, frame),
      (hwnd) => !hwnd,
    );
    return;
  }
  postMessage(popup, WM_KEYDOWN, VK_ESCAPE, 0);
  throw new Error(`Missing PDF ${path}`);
}
