// A frame too narrow for AI Chat beside the document (480 DIP) and the sidebar
// puts the chat under the document, the sidebar staying on the left (ADR-042).
// The chat keeps its draft and focus across the switch, its splitter height is
// saved, and widening the frame puts it back beside, with hysteresis at the edge.
// Its controls keep their padding from the window's edges, the splitter shows
// only on hover, and a transcript read to its end stays there as the panel shrinks.
//
// Run: bun tests/side-panels-narrow.ts [--no-build]

import { readFileSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { type ControlClient, ControlCommand, type LayoutRect } from "./control.ts";
import { cmdId, makePdf, pollUntil, runStandalone, SETTINGS_FILE, USE_NG, writeAppdata } from "./util.ts";
import { killAndWait, launchControlled, moveTestCursor, sendCommandSync } from "./win-automation.ts";
import {
  captureWindowPixels,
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
// 100%: the hosted runner's 1024x768 desktop fits every frame below
const kDpi = 100;
const scale = (dip: number) => Math.round((dip * kDpi) / 100);
// frame client width for AI Chat beside: the document's 480 DIP, chat and sidebar at
// their 150 DIP minimum, two 5 px splitters; back beside only 48 DIP past it
const kBesideDx = scale(480) + 2 * scale(150) + 2 * 5;
const kHysteresisDx = scale(48);
// px: the frame and the chat under it, tall enough for the chat's controls and a drag either way
const kFrameDy = 700;
const kChatDy = 280;
const kDragDy = 40;
// room between the chat panel's edges and its controls (kSidebarPadX)
const kChatPadDip = 6;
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
  moveWindow(frame, work.left, work.top, dx + extra, kFrameDy);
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

// the bar between the document and the chat under it, at its center
async function chatSplitter(client: ControlClient): Promise<{ x: number; y: number }> {
  const bar = (await client.layout()).nodes.find(
    (n) => n.kind === "virtCtrlSplitter" && n.visibility === 0 && n.rect.dx > 4 * n.rect.dy,
  );
  if (!bar) throw new Error(`${kTag}: no splitter above the chat`);
  return { x: bar.rect.x + Math.floor(bar.rect.dx / 2), y: bar.rect.y + Math.floor(bar.rect.dy / 2) };
}

async function mouse(client: ControlClient, frame: number, msg: number, keys: number, x: number, y: number) {
  const s = clientToScreen(frame, x, y);
  await moveTestCursor(s.x, s.y, client);
  sendMessage(frame, msg, keys, packCoords(x, y));
}

// drags the bar between the document and the chat under it up by dy
async function dragChatSplitter(client: ControlClient, frame: number, dy: number): Promise<void> {
  const { x, y } = await chatSplitter(client);
  await mouse(client, frame, WM_LBUTTONDOWN, MK_LBUTTON, x, y);
  await mouse(client, frame, WM_MOUSEMOVE, MK_LBUTTON, x, y - dy);
  await mouse(client, frame, WM_LBUTTONUP, 0, x, y - dy);
}

function framePixel(frame: number, x: number, y: number): number {
  const shot = captureWindowPixels(frame);
  if (!shot) throw new Error(`${kTag}: could not capture the frame`);
  const i = (y * shot.w + x) * 4;
  return (shot.data[i + 2]! << 16) | (shot.data[i + 1]! << 8) | shot.data[i]!;
}

// The bar draws no line at rest and takes the hover color under the cursor (ADR-028)
async function checkSplitterHover(client: ControlClient, frame: number, chat: LayoutRect): Promise<void> {
  const { x, y } = await chatSplitter(client);
  await mouse(client, frame, WM_MOUSEMOVE, 0, x, chat.y + Math.floor(chat.dy / 2));
  const panel = framePixel(frame, x, chat.y + 1);
  const rest = await pollUntil(
    () => framePixel(frame, x, y),
    (c) => c === panel,
    { error: (c) => `${kTag}: the bar at rest is #${c.toString(16)}, the panel #${panel.toString(16)}` },
  );
  await mouse(client, frame, WM_MOUSEMOVE, 0, x, y);
  await pollUntil(
    () => framePixel(frame, x, y),
    (c) => c !== rest,
    { error: `${kTag}: the bar has no hover feedback` },
  );
  await mouse(client, frame, WM_MOUSEMOVE, 0, x, chat.y + Math.floor(chat.dy / 2));
}

// Every chat control keeps kChatPadDip from the panel's edges, which below the
// document are the window's right and bottom edges
function checkChatPadding(raw: string, chat: LayoutRect, frame: number): void {
  const client = getClientRect(frame);
  const right = client.right - client.left;
  const bottom = client.bottom - client.top;
  if (Math.abs(chat.x + chat.dx - right) > 1 || Math.abs(chat.y + chat.dy - bottom) > 1)
    throw new Error(`${kTag}: the chat ${JSON.stringify(chat)} is not at the window's edge ${right}x${bottom}`);
  const pad = scale(kChatPadDip);
  const hidden = new Set<string>();
  const containers = /^(vbox|hbox|wrap|overlay|padding|scrollBox|spacer)$/;
  for (const m of raw.matchAll(
    /^layout path=(aiChat\/\S+) kind=(\w+) visibility=(\d+) rect=(-?\d+),(-?\d+),(\d+),(\d+)/gm,
  )) {
    const [, path, kind, vis] = m;
    const parent = path!.slice(0, path!.lastIndexOf("/"));
    if (vis !== "0" || hidden.has(parent)) {
      hidden.add(path!);
      continue;
    }
    const [x, y, dx, dy] = [+m[4]!, +m[5]!, +m[6]!, +m[7]!];
    if (containers.test(kind!) || dx === 0 || dy === 0) continue;
    if (x < pad || y < pad || chat.dx - (x + dx) < pad || chat.dy - (y + dy) < pad)
      throw new Error(`${kTag}: ${path} ${kind} ${x},${y},${dx},${dy} is within ${pad}px of the chat's edge`);
  }
}

// a transcript longer than the panel, scrolled to its end
async function fillTranscript(client: ControlClient): Promise<void> {
  const script =
    "for (let i = 0; i < 200; i++) { const p = document.createElement('p'); p.textContent = 'line ' + i;" +
    " document.querySelector('#chat').appendChild(p); } document.scrollingElement.scrollTop = 1e9; true";
  await pollUntil(
    () => client.request(ControlCommand.TestAIChat, ["eval", script]),
    ([status]) => status === 0,
    { timeoutMs: 15000, error: ([, res]) => `${kTag}: the chat page did not load: ${res}` },
  );
}

async function transcriptLeft(client: ControlClient): Promise<number> {
  const script = "(v => v.scrollHeight - v.clientHeight - v.scrollTop)(document.scrollingElement)";
  const [status, res] = await client.request(ControlCommand.TestAIChat, ["eval", script]);
  if (status !== 0) throw new Error(`${kTag}: ${res}`);
  return Number(res);
}

export async function testit(): Promise<void> {
  if (USE_NG) {
    console.log(`SKIP ${kTag}: Win32 layout`);
    return;
  }
  const work = getWorkArea();
  if (work.right - work.left < kBesideDx + kHysteresisDx + 80 || work.bottom - work.top < kFrameDy) {
    throw new Error(`${kTag}: the work area is under ${kBesideDx + kHysteresisDx + 80}x${kFrameDy}px`);
  }
  const appdata = writeAppdata(
    kTag,
    `ShowToc = true\nSidebarDx = 260\nRestoreSession = false\nAIChatPanelDy = ${kChatDy}\n`,
  );
  const pdf = join(appdata, "toc.pdf");
  writeFileSync(pdf, makePdf(3, 601, 2, 0), "latin1");
  const { proc, client, frame } = await launchControlled(
    ["-appdata", appdata, "-window-pos", `900x${kFrameDy}@0x0`, pdf],
    {
      env: { SUMATRA_DPI_OVERRIDE: String(kDpi), SOLOKPDF_TEST_CHAT_EVAL: "1" },
      saveSettings: true,
    },
  );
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
    const narrow = await place(client);
    checkChatPadding(narrow.raw, narrow.chat, frame);
    await checkSplitterHover(client, frame, narrow.chat);

    // a shorter panel keeps a transcript read to its end at the end
    await fillTranscript(client);
    await dragChatSplitter(client, frame, -kDragDy);
    const shrunk = await pollUntil(
      async () => (await place(client)).chat.dy,
      (dy) => Math.abs(dy - before + kDragDy) <= 2,
      { error: (dy) => `${kTag}: dragging the splitter ${kDragDy}px down left the chat ${dy}px (was ${before}px)` },
    );
    await pollUntil(
      () => transcriptLeft(client),
      (left) => left <= 1,
      { error: (left) => `${kTag}: the shorter chat left ${left}px of the transcript below its end` },
    );

    await dragChatSplitter(client, frame, kDragDy);
    const dragged = await pollUntil(
      async () => (await place(client)).chat.dy,
      (dy) => Math.abs(dy - shrunk - kDragDy) <= 2,
      { error: (dy) => `${kTag}: dragging the splitter ${kDragDy}px up left the chat ${dy}px (was ${shrunk}px)` },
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
