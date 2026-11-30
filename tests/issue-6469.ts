// #6469, four of its items:
// 2: the Rotate buttons' tooltips showed the menu's "&" ("Rotate &Left")
// 4: Close Other Tabs (or Left / Right) from a command left the tab bar blank:
//    the strip rebuilt its tabs and was never repainted
// 5: Go To Home Page and New Tab were missing from the command palette
// 6: the thumbnails sidebar drew only whole rows, leaving the strip below empty
// 7: a click in the thumbnails sidebar drew the keyboard's dotted focus ring
//
// Run: bun tests/issue-6469.ts [--no-build]

import { writeFileSync } from "node:fs";
import { ControlClient, ControlCommand } from "./control.ts";
import { cmdId, makePdf, pollUntil, runStandalone, SETTINGS_FILE, tmpPath, USE_NG } from "./util.ts";
import { findChildByClass, killAndWait, launchControlled, moveTestCursor, sendCommand } from "./win-automation.ts";
import {
  clientToScreen,
  getClientRect,
  getWindowRect,
  MK_LBUTTON,
  moveWindow,
  packCoords,
  postMessage,
  readWindowDCRow,
  sendMessage,
  VK_DOWN,
  WM_KEYDOWN,
  WM_LBUTTONDOWN,
  WM_LBUTTONUP,
} from "./winapi.ts";

const TABS_CLASS = "SumatraTabsCtrlClass";
// a blank strip is one color; tabs add their labels and backgrounds
const MIN_TAB_COLORS = 3;
// the focus ring is a dashed line one pixel inside the list's bottom edge
const RING_INSET_DY = 2;
const MIN_RING_PIXELS = 20;
const MAX_NO_RING_PIXELS = 2;

// dark pixels where the thumbnails list draws the bottom of its focus ring
function ringPixels(hwnd: number): number {
  const rc = getClientRect(hwnd);
  const row = readWindowDCRow(hwnd, 0, rc.bottom - rc.top - RING_INSET_DY, rc.right - rc.left);
  const isDark = (c: number) => (c & 0xff) < 128 && ((c >> 8) & 0xff) < 128 && ((c >> 16) & 0xff) < 128;
  return row.filter(isDark).length;
}

// the ring follows the keyboard: shown when the panel takes the focus from a
// command and on Up / Down, not after a click
async function checkThumbnailsFocusRing(client: ControlClient, frame: number): Promise<void> {
  sendCommand(frame, cmdId("CmdToggleThumbnails"));
  const state = async () => String((await client.request(ControlCommand.TestSidebarThumbnails, []))[1] ?? "");
  const shown = await pollUntil(state, (s) => /thumbnails=1 .*rects=1:\d+,\d+,[1-9]/.test(s), {
    error: (s) => `issue-6469: the thumbnails didn't show: ${s}`,
  });
  const hwnd = +/hwnd=(\d+)/.exec(shown)![1]!;
  // SolokPDF draws no dotted focus outline on lists: the selection shows the focus
  if (SETTINGS_FILE === "SolokPDF-settings.txt") {
    if (!/ dotted=0/.test(shown)) throw new Error(`issue-6469: SolokPDF showed a focus ring: ${shown}`);
    const page = +/current=(\d+)/.exec(shown)![1]!;
    postMessage(hwnd, WM_KEYDOWN, VK_DOWN, 0);
    const moved = await pollUntil(state, (s) => +/current=(\d+)/.exec(s)![1]! > page, {
      error: (s) => `issue-6469: Down didn't move the thumbnails: ${s}`,
    });
    if (!/ dotted=0/.test(moved)) throw new Error(`issue-6469: Down showed a focus ring: ${moved}`);
    return;
  }
  await pollUntil(
    () => ringPixels(hwnd),
    (n) => n >= MIN_RING_PIXELS,
    { error: (n) => `issue-6469: no focus ring after showing the thumbnails (${n} pixels)` },
  );

  const r = /rects=1:(\d+),(\d+),\d+,\d+/.exec(shown)!;
  const pt = { x: +r[1]! + 20, y: +r[2]! + 20 };
  // SetCapture injects a WM_MOUSEMOVE at the real cursor: keep it where we click
  const screen = clientToScreen(hwnd, pt.x, pt.y);
  await moveTestCursor(screen.x, screen.y, client);
  sendMessage(hwnd, WM_LBUTTONDOWN, MK_LBUTTON, packCoords(pt.x, pt.y));
  sendMessage(hwnd, WM_LBUTTONUP, 0, packCoords(pt.x, pt.y));
  await pollUntil(
    () => ringPixels(hwnd),
    (n) => n <= MAX_NO_RING_PIXELS,
    { error: (n) => `issue-6469: a click left the focus ring on (${n} pixels)` },
  );

  postMessage(hwnd, WM_KEYDOWN, VK_DOWN, 0);
  await pollUntil(
    () => ringPixels(hwnd),
    (n) => n >= MIN_RING_PIXELS,
    { error: (n) => `issue-6469: Down didn't bring the focus ring back (${n} pixels)` },
  );
}

async function checkTooltips(client: ControlClient): Promise<void> {
  const raw = String((await client.request(ControlCommand.TestToolbarButtons, []))[1] ?? "");
  const withAmp = raw.split("\n").filter((l) => /^idx=.* text=.*&/.test(l));
  if (withAmp.length > 0) {
    throw new Error(`issue-6469: tooltips with '&':\n${withAmp.join("\n")}`);
  }
}

async function checkPalette(client: ControlClient): Promise<void> {
  for (const cmd of ["CmdGoToHomePage", "CmdNewTab"]) {
    const raw = String((await client.request(ControlCommand.TestCommandVisibility, [cmd, "palette"]))[1] ?? "");
    if (!/vis=show/.test(raw)) {
      throw new Error(`issue-6469: ${cmd} isn't in the command palette: ${raw.trim()}`);
    }
  }
}

// the strip as the screen has it: PrintWindow would paint it afresh and hide the bug
function tabColors(tabs: number): number {
  const rc = getClientRect(tabs);
  const row = readWindowDCRow(tabs, 0, Math.floor((rc.bottom - rc.top) / 2), rc.right - rc.left);
  return new Set(row).size;
}

// enough pages that the thumbnails don't fit; widths 600.. keep them apart
const MANY_PAGES = 40;

function thumbnailRows(state: string) {
  const entries = state.split(" rects=")[1] ?? "";
  const rects = [...entries.matchAll(/\d+:-?\d+,(-?\d+),\d+,(\d+);/g)];
  return [...new Map(rects.filter((r) => +r[2]! > 0).map((r) => [+r[1]!, +r[2]!]))];
}

function thumbnailBottom(state: string): number {
  return Number(/viewportBottom=(\d+)/.exec(state)?.[1]);
}

// a row cut by the sidebar's bottom edge is drawn, so its thumbnails have a rect
async function checkPartialRow(): Promise<void> {
  const pdf = tmpPath("issue-6469-many.pdf");
  writeFileSync(pdf, makePdf(MANY_PAGES, 600, 0, 0), "latin1");
  const { proc, client, frame } = await launchControlled(["-view", "single page", pdf]);
  try {
    await client.waitForRenderIdle();
    sendCommand(frame, cmdId("CmdToggleThumbnails"));
    const state = async () => String((await client.request(ControlCommand.TestSidebarThumbnails, []))[1] ?? "");
    const shown = await pollUntil(state, (s) => /thumbnails=1 /.test(s) && thumbnailRows(s).length >= 2, {
      error: (s) => `issue-6469: the first two thumbnail rows didn't show: ${s}`,
    });
    const rows = thumbnailRows(shown);
    const fullHeight = rows[0]![1];
    const rowTop = rows[1]![0];
    const target = rowTop + Math.floor(fullHeight / 2);
    const rc = getWindowRect(frame);
    moveWindow(frame, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top + target - thumbnailBottom(shown));
    await pollUntil(
      state,
      (s) =>
        thumbnailBottom(s) === target &&
        thumbnailRows(s).some(([y, height]) => y === rowTop && height === target - rowTop),
      { error: (s) => `issue-6469: the second thumbnail row wasn't clipped at ${target}: ${s}` },
    );
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

export async function testit(): Promise<void> {
  if (USE_NG) {
    console.log("SKIP issue-6469: orig's toolbar and tab strip");
    return;
  }
  const files = ["a", "b", "c"].map((n) => {
    const p = tmpPath(`issue-6469-${n}.pdf`);
    writeFileSync(p, makePdf(2, 600, 0, 0), "latin1");
    return p;
  });
  const { proc, client, frame } = await launchControlled(files);
  try {
    await client.waitForRenderIdle();
    await checkTooltips(client);
    await checkPalette(client);

    const tabs = findChildByClass(frame, TABS_CLASS);
    if (!tabs) {
      throw new Error("issue-6469: no tab strip");
    }
    await pollUntil(
      () => tabColors(tabs),
      (n) => n >= MIN_TAB_COLORS,
      { error: (n) => `issue-6469: the tab strip isn't drawn before closing (${n} colors)` },
    );
    sendCommand(frame, cmdId("CmdCloseOtherTabs"));
    await pollUntil(
      async () => (await client.request(ControlCommand.TestCurrentTab, []))[1],
      () => true,
    );
    await pollUntil(
      () => tabColors(tabs),
      (n) => n >= MIN_TAB_COLORS,
      { error: (n) => `issue-6469: Close Other Tabs left the tab strip blank (${n} colors)` },
    );
    await checkThumbnailsFocusRing(client, frame);
  } finally {
    client.close();
    await killAndWait(proc);
  }
  await checkPartialRow();
  console.log("issue-6469: OK");
}

if (import.meta.main) {
  await runStandalone(testit);
}
