import assert from "node:assert/strict";
import { ptr } from "bun:ffi";
import type { ControlClient, VirtCtrlInfo } from "./control.ts";
import { cmdId, pollUntil } from "./util.ts";
import { choosePopupCommand, clickAt, moveTestCursor, waitForContextMenu } from "./win-automation.ts";
import {
  CB_GETCOUNT,
  CB_GETLBTEXT,
  CB_SETCURSEL,
  CBN_SELCHANGE,
  clientToScreen,
  enumChildWindows,
  ES_MULTILINE,
  findTopWindow,
  getControlText,
  getClassName,
  getMenuItemCount,
  getMenuItemId,
  getMenuItemText,
  getPopupMenuHandle,
  getWindowLong,
  getWindowPid,
  getWindowRect,
  getWindowText,
  GWL_STYLE,
  isWindowVisible,
  MK_LBUTTON,
  postMessage,
  sendMessage,
  VK_ESCAPE,
  WM_COMMAND,
  WM_KEYDOWN,
  WM_LBUTTONDOWN,
  WM_LBUTTONUP,
  WM_MOUSEMOVE,
} from "./winapi.ts";

const BM_CLICK = 0x00f5;
const kNewSession = "+ New Session";

function comboItems(combo: number): string[] {
  return Array.from({ length: Number(sendMessage(combo, CB_GETCOUNT, 0, 0)) }, (_, i) => {
    const value = Buffer.alloc(1024);
    const count = Number(sendMessage(combo, CB_GETLBTEXT, i, ptr(value)));
    return value.toString("utf16le", 0, count * 2);
  });
}

function sessionCombo(panel: number): number {
  let combo = 0;
  enumChildWindows(panel, (hwnd) => {
    if (getClassName(hwnd) !== "ComboBox" || comboItems(hwnd)[0] !== kNewSession) return true;
    combo = hwnd;
    return false;
  });
  if (!combo) throw new Error("Missing chat conversation dropdown");
  return combo;
}

// the conversation dropdown's items after its "+ New Session" entry, and the selected one
export function chatSessions(panel: number): { items: string[]; selected: string } {
  const combo = sessionCombo(panel);
  return { items: comboItems(combo).slice(1), selected: getControlText(combo) };
}

// picks a conversation by name, or "+ New Session"
export function selectChatSession(panel: number, name: string): void {
  const combo = sessionCombo(panel);
  const idx = comboItems(combo).indexOf(name);
  if (idx < 0) throw new Error("Missing conversation " + name);
  sendMessage(combo, CB_SETCURSEL, idx, 0);
  sendMessage(panel, WM_COMMAND, CBN_SELCHANGE << 16, combo);
}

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

async function clickVirt(client: ControlClient, panel: number, target: VirtCtrlInfo): Promise<void> {
  const x = target.rect.x + Math.floor(target.rect.dx / 2);
  const y = target.rect.y + Math.floor(target.rect.dy / 2);
  const point = (y << 16) | (x & 0xffff);
  const screen = clientToScreen(panel, x, y);
  await moveTestCursor(screen.x, screen.y, client);
  sendMessage(panel, WM_MOUSEMOVE, 0, point);
  sendMessage(panel, WM_LBUTTONDOWN, MK_LBUTTON, point);
  postMessage(panel, WM_LBUTTONUP, 0, point);
}

export async function clickChatSourceButton(client: ControlClient, panel: number, label: string): Promise<void> {
  const target = (await client.virtTree()).find(
    (row) => row.hwnd === panel && row.name === label && row.rect.dx > 0 && row.rect.dy > 0,
  );
  assert.ok(target, `Missing ${label}`);
  await clickVirt(client, panel, target);
}

// an attached PDF's toggles, as named in AIChatPanel.cpp
export type ChatPdfOption = "path" | "page-no" | "text" | "image";

export type ChatPdfRow = {
  name: VirtCtrlInfo;
  // a hidden option (Path for Custom AI) is missing
  options: Partial<Record<ChatPdfOption, VirtCtrlInfo & { on: boolean }>>;
  remove?: VirtCtrlInfo;
};

// the attached PDFs' rows, top to bottom
export async function chatPdfRows(client: ControlClient, panel: number): Promise<ChatPdfRow[]> {
  const ctrls = (await client.virtTree()).filter((r) => r.hwnd === panel && r.rect.dx > 0 && r.rect.dy > 0);
  const names = ctrls.filter((r) => r.name === "pdf-name").sort((a, b) => a.rect.y - b.rect.y);
  return names.map((name) => {
    const cy = name.rect.y + (name.rect.dy >> 1);
    const inRow = ctrls.filter((r) => r.rect.y <= cy && cy < r.rect.y + r.rect.dy);
    const options: ChatPdfRow["options"] = {};
    for (const r of inRow) {
      const m = /^(path|page-no|text|image):(on|off)$/.exec(r.name);
      if (m) options[m[1] as ChatPdfOption] = { ...r, on: m[2] === "on" };
    }
    return { name, options, remove: inRow.find((r) => r.name === "remove-pdf") };
  });
}

async function chatPdfRow(client: ControlClient, panel: number, n: number): Promise<ChatPdfRow> {
  const rows = await chatPdfRows(client, panel);
  const row = rows[n];
  assert.ok(row, `Missing PDF row ${n} of ${rows.length}`);
  return row;
}

// on / off, or undefined when the option is hidden
export async function chatPdfOption(
  client: ControlClient,
  panel: number,
  n: number,
  option: ChatPdfOption,
): Promise<boolean | undefined> {
  return (await chatPdfRow(client, panel, n)).options[option]?.on;
}

// clicks option of PDF n; a disabled one stays as it was
export async function clickChatPdfOption(
  client: ControlClient,
  panel: number,
  n: number,
  option: ChatPdfOption,
): Promise<void> {
  const target = (await chatPdfRow(client, panel, n)).options[option];
  assert.ok(target, `PDF row ${n} has no ${option}`);
  await clickVirt(client, panel, target);
}

// turns option of PDF n on or off and waits for it to take
export async function toggleChatPdfOption(
  client: ControlClient,
  panel: number,
  n: number,
  option: ChatPdfOption,
): Promise<void> {
  const was = await chatPdfOption(client, panel, n, option);
  await clickChatPdfOption(client, panel, n, option);
  await pollUntil(
    () => chatPdfOption(client, panel, n, option),
    (on) => on === !was,
    { error: `${option} of PDF ${n} did not turn ${was ? "off" : "on"}` },
  );
}

export async function removeChatPdf(client: ControlClient, panel: number, n: number): Promise<void> {
  const rows = await chatPdfRows(client, panel);
  const remove = rows[n]?.remove;
  assert.ok(remove, `Missing × of PDF row ${n}`);
  await clickVirt(client, panel, remove);
  await pollUntil(
    async () => (await chatPdfRows(client, panel)).length,
    (count) => count === rows.length - 1,
    { error: `PDF row ${n} was not removed` },
  );
}

// the page range field of PDF n, shown while page numbers, text or images are on
export async function chatPdfRange(client: ControlClient, panel: number, n: number): Promise<number> {
  const { name } = await chatPdfRow(client, panel, n);
  const origin = clientToScreen(panel, 0, 0);
  const cy = origin.y + name.rect.y + (name.rect.dy >> 1);
  let range = 0;
  enumChildWindows(panel, (hwnd) => {
    if (!isWindowVisible(hwnd) || getClassName(hwnd) !== "Edit" || getWindowLong(hwnd, GWL_STYLE) & ES_MULTILINE)
      return true;
    const r = getWindowRect(hwnd);
    if (r.top <= cy && cy < r.bottom) range = hwnd;
    return !range;
  });
  assert.ok(range, `PDF row ${n} shows no page range`);
  return range;
}

export async function addChatPdf(_client: ControlClient, frame: number, _panel: number, path: string): Promise<void> {
  postMessage(frame, WM_COMMAND, cmdId("CmdAIChatAddPdf"), 0);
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
