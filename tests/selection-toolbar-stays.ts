// Any action on the floating selection toolbar hides it. Copy keeps the text
// selection, shows "Copied to clipboard", and the toolbar only comes back once
// the selection changes. Underline consumes the selection: it
// turns it into an annotation, so the selection and its toolbar go away and
// the new annotation is not selected, so reading goes on (ADR-031).
// Selecting a highlight color also applies it and updates the preset.
// Other markup actions are in the selection context menu in SolokPDF.
//
// Run: bun tests/selection-toolbar-stays.ts [--no-build]

import { mkdirSync, rmSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { ControlClient, ControlCommand } from "./control.ts";
import {
  APP_NAME,
  cmdId,
  pollUntil,
  runStandalone,
  SLOW_BUILD_FACTOR,
  tmpPath,
  makeTextPdf,
  SETTINGS_FILE,
  USE_NG,
} from "./util.ts";
import {
  choosePopupCommand,
  clickAt,
  findCanvas,
  killAndWait,
  launchControlled,
  moveTestCursor,
  openContextMenu,
  sendCommandSync,
  pressVKey,
  waitForContextMenu,
} from "./win-automation.ts";
import {
  clientToScreen,
  findTopWindow,
  getMenuItemChecked,
  getMenuItemCount,
  getMenuItemId,
  getMenuItemText,
  getPopupMenuHandle,
  getWindowRect,
  isWindowVisible,
  MK_LBUTTON,
  packCoords,
  postChar,
  postMessage,
  sleep,
  VK_ESCAPE,
  WM_KEYDOWN,
  WM_LBUTTONDOWN,
  WM_LBUTTONUP,
} from "./winapi.ts";

const VK_END = 0x23;
const VK_LEFT = 0x25;
const LINE = "The quick brown fox jumps over the lazy dog";

function writeAppData(dir: string): string {
  rmSync(dir, { recursive: true, force: true });
  mkdirSync(dir, { recursive: true });
  writeFileSync(
    join(dir, SETTINGS_FILE),
    [
      "RestoreSession = false",
      "CheckForUpdates = false",
      "ShowToc = false",
      "SelectionToolbar = true",
      "Annotations [",
      "  HighlightColor = #ffff00",
      "  PresetColors = #ffff00 #8bf05d",
      "]",
      "",
    ].join("\n"),
  );
  return dir;
}

function parseExpanded(raw: string): string {
  const m = /^expanded=(.*)$/m.exec(raw);
  if (!m) {
    throw new Error(`selection-toolbar-stays: no expanded= in:\n${raw}`);
  }
  return m[1]!.trim();
}

function toolbarVisible(raw: string): boolean {
  return /^visible=1$/m.test(raw);
}

async function toolbarDump(client: ControlClient): Promise<string> {
  return String((await client.request(ControlCommand.TestSelectionToolbar, []))[1] ?? "");
}

async function waitForToolbarVisible(client: ControlClient): Promise<string> {
  const deadline = Date.now() + 4000 * SLOW_BUILD_FACTOR;
  let raw = "";
  while (Date.now() < deadline) {
    raw = await toolbarDump(client);
    if (toolbarVisible(raw)) {
      return raw;
    }
    await sleep(40);
  }
  throw new Error(`selection-toolbar-stays: selection toolbar did not appear\n${raw}`);
}

async function selectedText(client: ControlClient): Promise<string> {
  const raw = String((await client.request(ControlCommand.TestSelectionVars, ["${selection}"]))[1] ?? "");
  return parseExpanded(raw);
}

async function waitForSelectionGone(client: ControlClient): Promise<void> {
  const deadline = Date.now() + 4000 * SLOW_BUILD_FACTOR;
  let got = "";
  while (Date.now() < deadline) {
    got = await selectedText(client);
    if (got === "") {
      return;
    }
    await sleep(25);
  }
  throw new Error(`selection-toolbar-stays: selection is still '${got}' after creating the annotation`);
}

async function waitForSelection(client: ControlClient, want: string): Promise<string> {
  const deadline = Date.now() + 4000 * SLOW_BUILD_FACTOR;
  let got = "";
  let raw = "";
  while (Date.now() < deadline) {
    raw = String((await client.request(ControlCommand.TestSelectionVars, ["${selection}"]))[1] ?? "");
    got = parseExpanded(raw);
    if (got === want) {
      return got;
    }
    await sleep(25);
  }
  throw new Error(`selection-toolbar-stays: selected text is '${got}', want '${want}'\n${raw}`);
}

async function clickToolbar(client: ControlClient, cmdName: string): Promise<void> {
  const res = await client.request(ControlCommand.TestSelectionToolbar, [cmdName]);
  const raw = String(res[1] ?? "");
  if (res[0] !== 0 || !/^OK$/m.test(raw)) {
    throw new Error(`selection-toolbar-stays: click ${cmdName} failed (${res[0]}): ${raw}`);
  }
}

async function waitForMarkup(client: ControlClient, re: RegExp, what: string): Promise<void> {
  const deadline = Date.now() + 4000 * SLOW_BUILD_FACTOR;
  let raw = "";
  while (Date.now() < deadline) {
    raw = String((await client.request(ControlCommand.TestMarkupAnnots, []))[1] ?? "");
    if (re.test(raw)) {
      return;
    }
    await sleep(25);
  }
  throw new Error(`selection-toolbar-stays: ${what} was not created\n${raw}`);
}

type Rect = { x: number; y: number; dx: number; dy: number };
const center = (r: Rect) => ({ x: r.x + (r.dx >> 1), y: r.y + (r.dy >> 1) });

// the color dots on the bar, in its client coordinates
function colorDots(raw: string): { color: string; tooltip: string; rect: Rect }[] {
  const tips = new Map<string, string>();
  for (const m of raw.matchAll(/^button=(\d+) cmd=\d+ kind=color icon=\d+,\d+ tooltip=(.*)$/gm)) {
    tips.set(m[1]!, m[2]!);
  }
  return [...raw.matchAll(/^buttonAt=(\d+) overflow=0 rect=(\d+),(\d+),(\d+),(\d+) color=(#\w+)$/gm)].map((m) => ({
    color: m[6]!,
    tooltip: tips.get(m[1]!) ?? "",
    rect: { x: +m[2]!, y: +m[3]!, dx: +m[4]!, dy: +m[5]! },
  }));
}

// Opens the ⌄ menu with a posted click: the menu's loop would block a sent one.
async function openOverflow(
  client: ControlClient,
  bar: number,
  frame: number,
): Promise<{ popup: number; labels: string[] }> {
  const raw = await toolbarDump(client);
  const m = /^overflowButton rect=(\d+),(\d+),(\d+),(\d+)$/m.exec(raw);
  if (!m) {
    throw new Error(`selection-toolbar-stays: no ⌄ button\n${raw}`);
  }
  const p = center({ x: +m[1]!, y: +m[2]!, dx: +m[3]!, dy: +m[4]! });
  const screen = clientToScreen(bar, p.x, p.y);
  await moveTestCursor(screen.x, screen.y, client);
  postMessage(bar, WM_LBUTTONDOWN, MK_LBUTTON, packCoords(p.x, p.y));
  postMessage(bar, WM_LBUTTONUP, 0, packCoords(p.x, p.y));
  const popup = await waitForContextMenu(3000, frame);
  if (!popup) {
    throw new Error("selection-toolbar-stays: the ⌄ button showed no menu");
  }
  const menu = getPopupMenuHandle(popup);
  const labels = Array.from({ length: getMenuItemCount(menu) }, (_, i) => getMenuItemText(menu, i));
  return { popup, labels };
}

// Copy, the colors, then ⌄ with the rest; Underline picked from ⌄
async function underlineFromOverflow(client: ControlClient, bar: number, frame: number): Promise<void> {
  const raw = await toolbarDump(client);
  if (!raw.includes(`button=0 cmd=${cmdId("CmdCopySelection")} kind=icon `)) {
    throw new Error(`selection-toolbar-stays: Copy is not first\n${raw}`);
  }
  const dots = colorDots(raw);
  if (APP_NAME !== "SolokPDF" && (dots.length < 2 || dots[0]!.tooltip !== "Highlight: Yellow")) {
    throw new Error(`selection-toolbar-stays: no color dots named for their color\n${raw}`);
  }
  const { popup, labels } = await openOverflow(client, bar, frame);
  const names = ["Underline", "Squiggly", "Strike Out"];
  for (const want of names) {
    if (!labels.some((label) => label.split("\t")[0] === want)) {
      postMessage(popup, WM_KEYDOWN, VK_ESCAPE, 0);
      throw new Error(`selection-toolbar-stays: ⌄ menu lacks ${want}: ${labels.join(", ")}`);
    }
  }
  if (!choosePopupCommand(popup, cmdId("CmdCreateAnnotUnderline"))) {
    throw new Error("selection-toolbar-stays: could not pick Underline");
  }
}

async function highlightWithColor(client: ControlClient, bar: number, frame: number): Promise<void> {
  await client.seedTextSelection(1, 0, 8);
  let raw = await waitForToolbarVisible(client);
  let color: string;
  if (APP_NAME === "SolokPDF") {
    const button = new RegExp(`^button=(\\d+) cmd=${cmdId("CmdCreateAnnotHighlight")} kind=icon `, "m").exec(raw);
    const r = new RegExp(`^buttonAt=${button?.[1]} overflow=0 rect=(\\d+),(\\d+),(\\d+),(\\d+) `, "m").exec(raw);
    if (!r) throw new Error(`selection-toolbar-stays: highlight button missing\n${raw}`);
    const p = { x: +r[1]! + +r[3]! - 3, y: +r[2]! + (+r[4]! >> 1) };
    const screen = clientToScreen(bar, p.x, p.y);
    await moveTestCursor(screen.x, screen.y, client);
    postMessage(bar, WM_LBUTTONDOWN, MK_LBUTTON, packCoords(p.x, p.y));
    postMessage(bar, WM_LBUTTONUP, 0, packCoords(p.x, p.y));
    const popup = await waitForContextMenu(3000, frame);
    if (!popup) throw new Error("selection-toolbar-stays: highlight colors did not open");
    const menu = getPopupMenuHandle(popup);
    const green = Array.from({ length: getMenuItemCount(menu) }, (_, i) => i).find(
      (i) => getMenuItemText(menu, i) === "Green",
    );
    if (green === undefined || !choosePopupCommand(popup, getMenuItemId(menu, green)))
      throw new Error("selection-toolbar-stays: could not pick Green");
    color = "#8bf05d";
  } else {
    const dot = colorDots(raw)[1]!;
    const p = center(dot.rect);
    await clickAt(bar, p.x, p.y, 200, 0, client);
    color = dot.color;
  }
  const hex = color.slice(1).toLowerCase();
  const highlight = new RegExp(`^type=Highlight [^\n]*\ncolor=#(?:ff)?${hex}$`, "mi");
  await waitForMarkup(client, highlight, `${color} highlight`);
  raw = await toolbarDump(client);
  if (!new RegExp(`^highlightColor=${color}$`, "mi").test(raw)) {
    throw new Error(`selection-toolbar-stays: color choice did not set the highlight color\n${raw}`);
  }
}

export async function testit(): Promise<void> {
  const pdf = tmpPath("selection-toolbar-stays.pdf");
  writeFileSync(pdf, makeTextPdf(LINE));
  const dir = writeAppData(tmpPath("selection-toolbar-stays-appdata"));

  const { proc, client, frame } = await launchControlled(["-appdata", dir, pdf]);
  try {
    await client.waitForRenderIdle();
    await client.setNotificationsEnabled(false);

    sendCommandSync(frame, cmdId("CmdSelectTextViaKeyboard"));
    const startDeadline = Date.now() + 4000 * SLOW_BUILD_FACTOR;
    let dump = "";
    while (Date.now() < startDeadline) {
      dump = String((await client.request(ControlCommand.TestSelectTextKeyboard, []))[1] ?? "");
      if (/active=1/.test(dump)) {
        break;
      }
      await sleep(25);
    }
    if (!/active=1/.test(dump)) {
      throw new Error(`selection-toolbar-stays: keyboard selection did not start\n${dump}`);
    }

    await postChar(frame, "v");
    while (Date.now() < startDeadline) {
      dump = String((await client.request(ControlCommand.TestSelectTextKeyboard, []))[1] ?? "");
      if (/visual=1/.test(dump)) {
        break;
      }
      await sleep(25);
    }
    if (!/visual=1/.test(dump)) {
      throw new Error(`selection-toolbar-stays: visual mode did not start\n${dump}`);
    }

    pressVKey(frame, VK_END);
    await waitForSelection(client, LINE);
    await waitForToolbarVisible(client);
    if (APP_NAME === "SolokPDF" && !USE_NG) {
      const bar = findTopWindow(proc.pid!, "SumatraSelectionToolbar");
      const rc = getWindowRect(bar);
      openContextMenu(bar, rc.left + 3, rc.top + 3);
      const popup = await waitForContextMenu(2000, frame);
      const menu = getPopupMenuHandle(popup);
      if (
        getMenuItemText(menu, 0) !== "Show Selection Toolbar" ||
        !getMenuItemChecked(menu, 0) ||
        getMenuItemText(menu, 1) !== "Configure Selection Toolbar Buttons..."
      )
        throw new Error("selection toolbar menu lacks display and button controls");
      postMessage(popup, WM_KEYDOWN, VK_ESCAPE, 0);
      await pollUntil(() => !isWindowVisible(popup), Boolean);
    }

    await client.setNotificationsEnabled(true);
    await clickToolbar(client, "CmdCopySelection");
    let afterCopy = await toolbarDump(client);
    if (toolbarVisible(afterCopy)) {
      throw new Error(`selection-toolbar-stays: Copy left the selection toolbar up\n${afterCopy}`);
    }
    if (!/^notif=Copied to clipboard$/m.test(afterCopy)) {
      throw new Error(`selection-toolbar-stays: Copy did not show 'Copied to clipboard'\n${afterCopy}`);
    }
    await client.setNotificationsEnabled(false);
    if ((await selectedText(client)) !== LINE) {
      throw new Error(`selection-toolbar-stays: Copy cleared the selection`);
    }
    // repaints re-show the toolbar for a selection; not for the one just acted on
    await sleep(800 * SLOW_BUILD_FACTOR);
    afterCopy = await toolbarDump(client);
    if (toolbarVisible(afterCopy)) {
      throw new Error(`selection-toolbar-stays: toolbar came back for the same selection\n${afterCopy}`);
    }

    // a changed selection gets the toolbar again
    pressVKey(frame, VK_LEFT);
    await waitForSelection(client, LINE.slice(0, -1));
    await waitForToolbarVisible(client);

    const bar = USE_NG ? 0 : findTopWindow(proc.pid!, "SumatraSelectionToolbar");
    if (USE_NG) {
      await clickToolbar(client, "CmdCreateAnnotUnderline");
    } else if (APP_NAME === "SolokPDF") {
      // The selected text in makeTextPdf is at PDF coordinates (72, 700).
      const point = await client.request(ControlCommand.TestCurrentPdf, ["widget-cursor", 1, 90, 792 - 705]);
      const match = /pt=(-?\d+),(-?\d+)/.exec(String(point[1]));
      if (!match) throw new Error(`selection point unavailable: ${point[1]}`);
      const canvas = findCanvas(frame);
      const screen = clientToScreen(canvas, +match[1]!, +match[2]!);
      await moveTestCursor(screen.x, screen.y, client);
      openContextMenu(canvas, screen.x, screen.y);
      const popup = await waitForContextMenu(3000, frame);
      if (!popup || !choosePopupCommand(popup, cmdId("CmdCreateAnnotUnderline"))) {
        throw new Error("selection context menu lacks Underline");
      }
    } else {
      await underlineFromOverflow(client, bar, frame);
    }
    await waitForMarkup(client, /^type=Underline /m, "underline");
    await waitForSelectionGone(client);
    const afterUnderline = await toolbarDump(client);
    if (toolbarVisible(afterUnderline)) {
      throw new Error(`selection-toolbar-stays: Underline left the selection toolbar up\n${afterUnderline}`);
    }
    const markup = String((await client.request(ControlCommand.TestMarkupAnnots, []))[1] ?? "");
    if (!/state selected=0 /.test(markup)) {
      throw new Error(`selection-toolbar-stays: the new underline was selected\n${markup}`);
    }

    // Picking a color highlights in that color and makes it the highlight color.
    if (!USE_NG) {
      await highlightWithColor(client, bar, frame);
    }

    sendCommandSync(frame, cmdId("CmdDiscardChanges"));
    await client.waitForRenderIdle();
    console.log("selection-toolbar-stays: OK");
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
