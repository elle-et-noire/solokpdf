// A frame too narrow for AI Chat beside the document (480 DIP) and the sidebar
// puts the chat under the document, the sidebar staying on the left (ADR-042).
// The chat keeps its draft and focus across the switch, its splitter height is
// saved, and widening the frame puts it back beside, with hysteresis at the edge.
//
// Run: bun tests/side-panels-narrow.ts [--no-build]

import { readFileSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { type ControlClient, ControlCommand, type LayoutRect } from "./control.ts";
import { cmdId, makePdf, pollUntil, runStandalone, SETTINGS_FILE, USE_NG, writeAppdata } from "./util.ts";
import { killAndWait, launchControlled, moveTestCursor, sendCommandSync } from "./win-automation.ts";
import {
  clientToScreen,
  enumChildWindows,
  ES_MULTILINE,
  getClassName,
  getClientRect,
  getControlText,
  getWindowLong,
  getWindowRect,
  getWorkArea,
  GWL_STYLE,
  isWindowVisible,
  MK_LBUTTON,
  moveWindow,
  packCoords,
  sendMessage,
  sendText,
  WM_LBUTTONDOWN,
  WM_LBUTTONUP,
  WM_MOUSEMOVE,
} from "./winapi.ts";

const kTag = "side-panels-narrow";
const kDpi = 150;
const scale = (dip: number) => Math.round((dip * kDpi) / 100);
// frame client width for AI Chat beside: the document's 480 DIP, chat and sidebar at
// their 150 DIP minimum, two 5 px splitters; back beside only 48 DIP past it
const kBesideDx = scale(480) + 2 * scale(150) + 2 * 5;
const kHysteresisDx = scale(48);
const kDragDy = 60;
const kDraft = "draft that survives the move";

type Place = { sidebar: boolean; place: "below" | "beside" | "hidden"; chat: LayoutRect; raw: string };

async function place(client: ControlClient): Promise<Place> {
  const layout = await client.layout();
  const canvas = layout.items["canvas"]!.rect;
  const chatItem = layout.items["aiChat"];
  const chat = chatItem?.rect ?? { x: 0, y: 0, dx: 0, dy: 0 };
  let where: Place["place"] = "hidden";
  const near = (a: number, b: number) => Math.abs(a - b) <= 2;
  if (chatItem?.visible && chat.y >= canvas.y + canvas.dy && near(chat.x, canvas.x) && near(chat.dx, canvas.dx)) {
    where = "below";
  } else if (chatItem?.visible && chat.x >= canvas.x + canvas.dx && near(chat.y, canvas.y)) {
    where = "beside";
  }
  return { sidebar: !!layout.items["sidebar"]?.visible, place: where, chat, raw: layout.raw };
}

async function want(client: ControlClient, what: string, where: Place["place"]): Promise<Place> {
  return await pollUntil(
    () => place(client),
    (p) => p.sidebar && p.place === where,
    {
      error: (p) =>
        `${kTag}: ${what}: want the sidebar and chat ${where}, got sidebar=${p.sidebar} ${p.place}\n${p.raw}`,
    },
  );
}

// the frame's client area this wide
function resizeClient(frame: number, dx: number): void {
  const outer = getWindowRect(frame);
  const client = getClientRect(frame);
  const extra = outer.right - outer.left - (client.right - client.left);
  const work = getWorkArea();
  moveWindow(frame, work.left, work.top, dx + extra, 700);
}

function chatInput(frame: number): number {
  let input = 0;
  enumChildWindows(frame, (hwnd) => {
    const multiline = getWindowLong(hwnd, GWL_STYLE) & ES_MULTILINE;
    if (isWindowVisible(hwnd) && getClassName(hwnd) === "Edit" && multiline) input = hwnd;
    return !input;
  });
  return input;
}

async function focusName(client: ControlClient): Promise<string> {
  const res = await client.request(ControlCommand.TestFocusState, [""]);
  return /focus=(\S+)/.exec(String(res[1]))?.[1] ?? "";
}

// drags the bar between the document and the chat under it up by dy
async function dragChatSplitter(client: ControlClient, frame: number, dy: number): Promise<void> {
  const bar = (await client.layout()).nodes.find(
    (n) => n.kind === "virtCtrlSplitter" && n.visibility === 0 && n.rect.dx > 4 * n.rect.dy,
  );
  if (!bar) throw new Error(`${kTag}: no splitter above the chat`);
  const x = bar.rect.x + Math.floor(bar.rect.dx / 2);
  const y = bar.rect.y + Math.floor(bar.rect.dy / 2);
  const mouse = async (msg: number, keys: number, at: number) => {
    const s = clientToScreen(frame, x, at);
    await moveTestCursor(s.x, s.y, client);
    sendMessage(frame, msg, keys, packCoords(x, at));
  };
  await mouse(WM_LBUTTONDOWN, MK_LBUTTON, y);
  await mouse(WM_MOUSEMOVE, MK_LBUTTON, y - dy);
  await mouse(WM_LBUTTONUP, 0, y - dy);
}

export async function testit(): Promise<void> {
  if (USE_NG) {
    console.log(`SKIP ${kTag}: Win32 layout`);
    return;
  }
  const work = getWorkArea();
  if (work.right - work.left < kBesideDx + kHysteresisDx + 80) {
    throw new Error(`${kTag}: the work area is under ${kBesideDx + kHysteresisDx + 80}px`);
  }
  const appdata = writeAppdata(kTag, "ShowToc = true\nSidebarDx = 260\nRestoreSession = false\n");
  const pdf = join(appdata, "toc.pdf");
  writeFileSync(pdf, makePdf(3, 601, 2, 0), "latin1");
  const { proc, client, frame } = await launchControlled(["-appdata", appdata, "-window-pos", "900x700@0x0", pdf], {
    env: { SUMATRA_DPI_OVERRIDE: String(kDpi) },
    saveSettings: true,
  });
  let quit = false;
  try {
    await client.waitForRenderIdle();
    await client.setNotificationsEnabled(false);
    resizeClient(frame, kBesideDx - 300);
    sendCommandSync(frame, cmdId("CmdAIChatWithCustomAPI"));
    const below = await want(client, "a narrow frame", "below");

    const input = await pollUntil(() => chatInput(frame), Boolean, { error: `${kTag}: no chat input` });
    sendText(input, kDraft);
    const focus = await focusName(client);

    resizeClient(frame, kBesideDx + kHysteresisDx + 40);
    await want(client, "a wide frame", "beside");
    if (getControlText(input) !== kDraft) throw new Error(`${kTag}: the draft became '${getControlText(input)}'`);
    if ((await focusName(client)) !== focus) throw new Error(`${kTag}: focus moved from ${focus}`);

    // within the hysteresis the chat stays where it is
    resizeClient(frame, kBesideDx + 20);
    await Bun.sleep(300);
    await want(client, "a frame just wide enough", "beside");
    resizeClient(frame, kBesideDx - 20);
    await want(client, "a frame just too narrow", "below");
    resizeClient(frame, kBesideDx + 40);
    await Bun.sleep(300);
    await want(client, "a frame within the hysteresis", "below");

    resizeClient(frame, kBesideDx - 300);
    const before = (await want(client, "a narrow frame again", "below")).chat.dy;
    if (Math.abs(before - below.chat.dy) > 2) throw new Error(`${kTag}: chat height ${below.chat.dy} became ${before}`);
    await dragChatSplitter(client, frame, kDragDy);
    const dragged = await pollUntil(
      async () => (await place(client)).chat.dy,
      (dy) => Math.abs(dy - before - kDragDy) <= 2,
      { error: (dy) => `${kTag}: dragging the splitter ${kDragDy}px up left the chat ${dy}px (was ${before}px)` },
    );
    await client.quit();
    quit = true;
    const saved = /^AIChatPanelDy = (\d+)$/m.exec(readFileSync(join(appdata, SETTINGS_FILE), "utf8"))?.[1];
    if (Math.abs(Number(saved) - dragged) > 2)
      throw new Error(`${kTag}: saved AIChatPanelDy ${saved}, shown ${dragged}`);
    console.log(`${kTag}: OK`);
  } finally {
    if (!quit) await client.quit().catch(() => {});
    client.close();
    await killAndWait(proc);
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
