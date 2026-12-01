import type { ControlClient } from "./control.ts";
import { pollUntil } from "./util.ts";
import { clickAt, moveTestCursor } from "./win-automation.ts";
import {
  clientToScreen,
  enumChildWindows,
  findTopWindow,
  getControlText,
  getClassName,
  getWindowPid,
  getWindowText,
  MK_LBUTTON,
  postMessage,
  sendMessage,
  WM_LBUTTONDOWN,
  WM_LBUTTONUP,
  WM_MOUSEMOVE,
} from "./winapi.ts";

const BM_CLICK = 0x00f5;

export async function chatButton(client: ControlClient, panel: number, label: string) {
  const button = (await client.virtTree()).find(
    (row) => row.hwnd === panel && row.kind === "virtCtrlButton" && (row.text === label || row.name === label),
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
      if (caption && caption !== "Diagnostics…") close = hwnd;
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
