// The sidebar and its Thumbnails view: a command or a view icon switching the
// one panel's view (ADR-027; ng still stacks panels), a click going to a page
// and a drag not moving pages (that is Merge PDF's job). Each page of the
// test PDF has a unique width (601, 602, ...) so the page order can be read back.
//
// Run: bun tests/sidebar-thumbnails.ts [--no-build]

import { mkdirSync, rmSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { ControlClient, ControlCommand } from "./control.ts";
import { IS_MAC } from "./host.ts";
import { USE_NG, cmdId, makePdf, runStandalone, tmpPath } from "./util.ts";
import {
  captureWindowPixels,
  clientToScreen,
  getFocusedHwnd,
  MK_LBUTTON,
  packCoords,
  postMessage,
  sendMessage,
  setProcessDpiAware,
  readWindowDCRow,
  sleep,
  VK_DOWN,
  VK_NEXT,
  VK_TAB,
  VK_UP,
  WM_KEYDOWN,
  WM_LBUTTONDOWN,
  WM_LBUTTONUP,
  WM_MOUSEMOVE,
} from "./winapi.ts";
import {
  moveTestCursor,
  killAndWait,
  launchControlled,
  sendCommand,
  sendCommandSync,
  prepareAnnotEditing,
} from "./win-automation.ts";

type Rect = { x: number; y: number; dx: number; dy: number };
type View = "bookmarks" | "thumbnails" | "favorites";
const views: View[] = ["bookmarks", "thumbnails", "favorites"];
// orig's fourth and fifth view icons, Signatures and Layers, are off: the test
// document isn't signed and has no layers
const NO_SIG = USE_NG ? "" : "00";
const WINDOW_POS = "900x700@20x0";
type Panel = {
  hwnd: number;
  visible: boolean;
  view: View;
  // per view icon, in order Bookmarks, Thumbnails, Favorites
  enabled: string;
  selected: string;
  iconRects: Rect[];
};
type Sidebar = {
  // the panel showing the thumbnails, else the top one
  hwnd: number;
  thumbnails: boolean;
  current: number;
  rendered: number;
  // the one panel; ng's top one
  top: Panel;
  middle?: Panel;
  bottom?: Panel;
  rects: Map<number, Rect>;
  raw: string;
};

function parseRect(s: string): Rect {
  const [x, y, dx, dy] = s.split(",").map(Number);
  return { x: x!, y: y!, dx: dx!, dy: dy! };
}

// e.g. 1234,1,thumbnails,111,010:2,2,22,22;26,2,22,22;50,2,22,22
function parsePanel(s: string): Panel {
  const [head, rects] = s.split(":");
  const [hwnd, visible, view, enabled, selected] = head!.split(",");
  return {
    hwnd: +hwnd!,
    visible: visible === "1",
    view: view as View,
    enabled: enabled!,
    selected: selected!,
    iconRects: rects!.split(";").map(parseRect),
  };
}

async function sidebar(client: ControlClient): Promise<Sidebar> {
  const res = await client.request(ControlCommand.TestSidebarThumbnails, []);
  const raw = String(res[1] ?? "");
  const m =
    /hwnd=(\d+) thumbnails=(\d) count=\d+ current=(\d+) rendered=(\d+) ring=\d(?: dotted=\d)? (?:panel|top)=(\S+)(?: middle=(\S+))?(?: bottom=(\S+))? (?:viewportBottom=\d+ )?rects=(\S*)/.exec(
      raw,
    );
  if (res[0] !== 0 || !m) {
    throw new Error(`sidebar-thumbnails: TestSidebarThumbnails: ${raw}`);
  }
  const rects = new Map<number, Rect>();
  for (const part of m[8]!.split(";").filter(Boolean)) {
    const [page, coords] = part.split(":");
    rects.set(+page!, parseRect(coords!));
  }
  return {
    hwnd: +m[1]!,
    thumbnails: m[2] === "1",
    current: +m[3]!,
    rendered: +m[4]!,
    top: parsePanel(m[5]!),
    middle: m[6] ? parsePanel(m[6]) : undefined,
    bottom: m[7] ? parsePanel(m[7]) : undefined,
    rects,
    raw,
  };
}

// what the panels show, e.g. "thumbnails" or "-" for orig's one panel; ng's
// "thumbnails/-": top shows thumbnails, bottom is hidden; a visible middle
// panel goes between them: "bookmarks/favorites/thumbnails"
function panels(s: Sidebar): string {
  const one = (p: Panel) => (p.visible ? p.view : "-");
  if (!s.bottom) {
    return one(s.top);
  }
  if (s.middle?.visible) {
    return `${one(s.top)}/${one(s.middle)}/${one(s.bottom)}`;
  }
  return `${one(s.top)}/${one(s.bottom)}`;
}

// sidebar windows the layout shows; orig has had one since ADR-027
async function visibleSidebarPanels(client: ControlClient): Promise<string[]> {
  const layout = await client.layout();
  const names = ["sidebar", "sidebarTop", "sidebarMiddle", "sidebarBottom"];
  return names.filter((n) => layout.items[n]?.visible);
}

async function waitFor(what: string, f: () => Promise<boolean>) {
  const deadline = Date.now() + 5000;
  while (!(await f())) {
    if (Date.now() > deadline) {
      throw new Error(`sidebar-thumbnails: ${what}`);
    }
    await sleep(50);
  }
}

async function widths(client: ControlClient): Promise<string> {
  const res = await client.request(ControlCommand.TestPageInfo, []);
  return /widths=([\d,]+)/.exec(String(res[1] ?? ""))?.[1] ?? "";
}

// a point inside page's thumbnail, fx / fy of the way across / down
function pointIn(s: Sidebar, page: number, fx: number, fy: number): { x: number; y: number } {
  const r = s.rects.get(page);
  if (!r || r.dx <= 0) {
    throw new Error(`sidebar-thumbnails: page ${page}'s thumbnail isn't visible: ${s.raw}`);
  }
  return { x: Math.round(r.x + r.dx * fx), y: Math.round(r.y + r.dy * fy) };
}

async function mouse(hwnd: number, msg: number, mk: number, pt: { x: number; y: number }) {
  // Keep app cursor reads at the message point.
  const screen = clientToScreen(hwnd, pt.x, pt.y);
  await moveTestCursor(screen.x, screen.y);
  sendMessage(hwnd, msg, mk, packCoords(pt.x, pt.y));
}

async function clickPt(hwnd: number, pt: { x: number; y: number }, mk = 0) {
  await mouse(hwnd, WM_LBUTTONDOWN, MK_LBUTTON | mk, pt);
  await mouse(hwnd, WM_LBUTTONUP, mk, pt);
}

async function click(s: Sidebar, page: number, mk = 0) {
  await clickPt(s.hwnd, pointIn(s, page, 0.5, 0.5), mk);
}

// the current page's frame, as a COLORREF off the screen: the scrollbar thumb
// color, Light's EdgeColor #c0c0c0 (the settings next to the debug exe)
function isFrameColor(c: number): boolean {
  const r = c & 0xff;
  const g = (c >> 8) & 0xff;
  const b = (c >> 16) & 0xff;
  const near = (v: number) => Math.abs(v - 0xc0) <= 8;
  return near(r) && near(g) && near(b);
}

// Whether the screen shows the current page's thumbnail framed on both sides.
// Read from the window DC, not PrintWindow (which paints afresh): a view switch
// that doesn't repaint leaves the bookmarks tree on screen
function bgraBlue(data: Uint8Array, i: number): boolean {
  const b = data[i]!;
  const g = data[i + 1]!;
  const r = data[i + 2]!;
  return r < 60 && g > 90 && g < 150 && b > 180;
}

function frameOnScreen(s: Sidebar): boolean {
  if (IS_MAC) {
    return false;
  }
  const r = s.rects.get(s.current);
  if (!r || r.dx <= 0) {
    return false;
  }
  const edge = 8;
  // ng paints in the frame, not a panel window DC
  if (USE_NG) {
    const shot = captureWindowPixels(s.hwnd);
    if (!shot) {
      return false;
    }
    const y = r.y + Math.floor(r.dy / 2);
    const blueAt = (x: number) => {
      if (x < 0 || y < 0 || x >= shot.w || y >= shot.h) {
        return false;
      }
      return bgraBlue(shot.data, (y * shot.w + x) * 4);
    };
    const left = Array.from({ length: edge }, (_, d) => blueAt(r.x - 2 + d)).some(Boolean);
    const right = Array.from({ length: edge }, (_, d) => blueAt(r.x + r.dx + 2 - d)).some(Boolean);
    return left && right;
  }
  const row = readWindowDCRow(s.hwnd, r.x - 2, r.y + Math.floor(r.dy / 2), r.dx + 4);
  return row.slice(0, edge).some(isFrameColor) && row.slice(-edge).some(isFrameColor);
}

// clicks a panel's view icon
async function clickIcon(panel: () => Promise<Panel>, view: View) {
  // a panel that just changed reports its icons a layout later
  let p = await panel();
  await waitFor(`the ${view} icon isn't visible`, async () => {
    p = await panel();
    return p.iconRects[views.indexOf(view)]!.dx > 0;
  });
  const r = p.iconRects[views.indexOf(view)]!;
  await clickPt(p.hwnd, { x: r.x + Math.floor(r.dx / 2), y: r.y + Math.floor(r.dy / 2) });
}

// ng's stacked panels: a command opens its view in the first free panel, a
// view icon swaps the panels' views
async function ngStackedPanels(
  client: ControlClient,
  frame: number,
  want: (what: string, layout: string) => Promise<void>,
): Promise<void> {
  // a command opens its view in the first free panel: the top one, the
  // bottom one, then the middle one. The document has bookmarks, so they
  // show on opening
  await want("the bookmarks didn't show on opening", "bookmarks/-");
  sendCommand(frame, cmdId("CmdToggleThumbnails"));
  await want("Thumbnails didn't show in the bottom panel", "bookmarks/thumbnails");
  let s = await sidebar(client);
  if (s.bottom!.enabled !== `111${NO_SIG}` || s.bottom!.selected !== `010${NO_SIG}`) {
    throw new Error(`sidebar-thumbnails: want all view icons, Thumbnails selected: ${s.raw}`);
  }
  sendCommand(frame, cmdId("CmdToggleBookmarks"));
  await want("Bookmarks didn't hide the top panel", "-/thumbnails");
  sendCommand(frame, cmdId("CmdToggleBookmarks"));
  await want("Bookmarks didn't show in the top panel", "bookmarks/thumbnails");
  sendCommand(frame, cmdId("CmdFavoriteToggle"));
  await want("Favorites didn't show in the middle panel", "bookmarks/favorites/thumbnails");
  s = await sidebar(client);
  if (s.middle!.selected !== `001${NO_SIG}`) {
    throw new Error(`sidebar-thumbnails: want Favorites selected in the middle panel: ${s.raw}`);
  }
  // the middle panel's icons swap views like the others
  await clickIcon(async () => (await sidebar(client)).middle!, "thumbnails");
  await want("clicking Thumbnails in the middle panel didn't swap", "bookmarks/thumbnails/favorites");
  await clickIcon(async () => (await sidebar(client)).middle!, "favorites");
  await want("clicking Favorites in the middle panel didn't swap back", "bookmarks/favorites/thumbnails");
  // closing the top panel moves the middle one's view up
  sendCommand(frame, cmdId("CmdToggleBookmarks"));
  await want("hiding Bookmarks didn't move Favorites to the top", "favorites/thumbnails");
  sendCommand(frame, cmdId("CmdToggleBookmarks"));
  await want("Bookmarks didn't show in the middle panel", "favorites/bookmarks/thumbnails");
  sendCommand(frame, cmdId("CmdToggleBookmarks"));
  await want("Bookmarks didn't hide the middle panel", "favorites/thumbnails");

  // clicking an icon switches the panel's view; the other panel's view swaps
  await clickIcon(async () => (await sidebar(client)).top, "bookmarks");
  await want("clicking Bookmarks didn't show Bookmarks", "bookmarks/thumbnails");
  await clickIcon(async () => (await sidebar(client)).top, "thumbnails");
  await want("clicking Thumbnails on top didn't swap the panels", "thumbnails/bookmarks");
  if (IS_MAC) {
    console.log("SKIP sidebar-thumbnails frame pixels: macOS has no window DC");
  } else {
    await waitFor("clicking Thumbnails didn't repaint the sidebar", async () => frameOnScreen(await sidebar(client)));
  }
  s = await sidebar(client);
  if (s.hwnd !== s.top.hwnd || s.top.selected !== `010${NO_SIG}` || s.bottom!.selected !== `100${NO_SIG}`) {
    throw new Error(`sidebar-thumbnails: after the swap: ${s.raw}`);
  }
  await clickIcon(async () => (await sidebar(client)).bottom!, "thumbnails");
  await want("clicking Thumbnails in the bottom panel didn't swap back", "bookmarks/thumbnails");
  if (!IS_MAC) {
    await waitFor("the thumbnails didn't repaint in the bottom panel", async () =>
      frameOnScreen(await sidebar(client)),
    );
  }
  sendCommand(frame, cmdId("CmdToggleBookmarks"));
  await want("Bookmarks again didn't hide the top panel", "-/thumbnails");
}

export async function testit(): Promise<void> {
  setProcessDpiAware();
  const dir = tmpPath("sidebar-thumbnails");
  rmSync(dir, { recursive: true, force: true });
  mkdirSync(dir, { recursive: true });
  const pdf = join(dir, "doc.pdf");
  writeFileSync(pdf, makePdf(4, 601, 3, 0), "latin1");

  const { proc, client, frame } = await launchControlled(["-window-pos", WINDOW_POS, "-view", "single page", pdf]);
  try {
    await client.waitForRenderIdle();
    await client.setNotificationsEnabled(false);

    const want = async (what: string, layout: string) => {
      await waitFor(`${what}: want ${layout}`, async () => panels(await sidebar(client)) === layout).catch(
        async (e) => {
          throw new Error(`${e.message}: ${(await sidebar(client)).raw}`);
        },
      );
    };

    if (USE_NG) {
      await ngStackedPanels(client, frame, want);
    } else {
      // one panel (ADR-027): a command or an icon switches its view, the
      // command of the view it shows closes it. The document has bookmarks, so
      // they show on opening
      await waitFor("the bookmarks didn't show on opening", async () => {
        const top = (await sidebar(client)).top;
        return top.visible && top.view === "bookmarks";
      });
      sendCommand(frame, cmdId("CmdToggleThumbnails"));
      // never two panels at once; read off the layout, so it holds for any build
      await waitFor("Thumbnails didn't show", async () => /thumbnails=1/.test((await sidebar(client)).raw));
      await client.waitForRenderIdle();
      await sleep(200);
      const shown = await visibleSidebarPanels(client);
      if (shown.length !== 1) {
        throw new Error(`sidebar-thumbnails: want one sidebar panel, got ${shown.join(", ")}`);
      }
      await want("Thumbnails didn't replace Bookmarks", "thumbnails");
      let s = await sidebar(client);
      if (s.top.enabled !== `111${NO_SIG}` || s.top.selected !== `010${NO_SIG}`) {
        throw new Error(`sidebar-thumbnails: want all view icons, Thumbnails selected: ${s.raw}`);
      }
      sendCommand(frame, cmdId("CmdToggleBookmarks"));
      await want("Bookmarks didn't replace Thumbnails", "bookmarks");
      sendCommand(frame, cmdId("CmdToggleBookmarks"));
      await want("Bookmarks didn't close the sidebar", "-");
      sendCommand(frame, cmdId("CmdToggleBookmarks"));
      await want("Bookmarks didn't open the sidebar", "bookmarks");
      sendCommand(frame, cmdId("CmdFavoriteToggle"));
      await want("Favorites didn't replace Bookmarks", "favorites");
      s = await sidebar(client);
      if (s.top.selected !== `001${NO_SIG}`) {
        throw new Error(`sidebar-thumbnails: want Favorites selected: ${s.raw}`);
      }

      // clicking an icon switches the view
      await clickIcon(async () => (await sidebar(client)).top, "thumbnails");
      await want("clicking Thumbnails didn't show Thumbnails", "thumbnails");
      if (IS_MAC) {
        console.log("SKIP sidebar-thumbnails frame pixels: macOS has no window DC");
      } else {
        await waitFor("clicking Thumbnails didn't repaint the sidebar", async () =>
          frameOnScreen(await sidebar(client)),
        );
      }
      s = await sidebar(client);
      if (s.hwnd !== s.top.hwnd || s.top.selected !== `010${NO_SIG}`) {
        throw new Error(`sidebar-thumbnails: after the switch: ${s.raw}`);
      }
      await clickIcon(async () => (await sidebar(client)).top, "bookmarks");
      await want("clicking Bookmarks didn't show Bookmarks", "bookmarks");
      sendCommand(frame, cmdId("CmdToggleThumbnails"));
      await want("Thumbnails didn't replace Bookmarks again", "thumbnails");
    }

    // shown again to take the focus
    sendCommand(frame, cmdId("CmdToggleThumbnails"));
    await want("Thumbnails didn't hide", USE_NG ? "-/-" : "-");
    sendCommand(frame, cmdId("CmdToggleThumbnails"));
    await want("Thumbnails didn't show again", USE_NG ? "thumbnails/-" : "thumbnails");
    await waitFor("no thumbnail rendered", async () => (await sidebar(client)).rendered > 0);

    // With the keyboard in the panel (ring drawn), Up / Down go through the
    // pages and every other key goes to the canvas. Tab moves to the canvas
    // (no ring) and, going around, back to the panel.
    let s = await sidebar(client);
    const hwndPanel = s.hwnd;
    const ringOn = async () => /ring=1/.test((await sidebar(client)).raw);
    const panelFocused = async () => (IS_MAC || getFocusedHwnd(frame) === hwndPanel) && (await ringOn());
    await waitFor("showing Thumbnails didn't focus them", panelFocused);
    const currentIs = (n: number) => async () => (await sidebar(client)).current === n;
    await waitFor("the document isn't on page 1", currentIs(1));
    postMessage(hwndPanel, WM_KEYDOWN, VK_DOWN, 0);
    await waitFor("Down didn't go to thumbnail 2", currentIs(2));
    postMessage(hwndPanel, WM_KEYDOWN, VK_UP, 0);
    await waitFor("Up didn't go to thumbnail 1", currentIs(1));
    // the canvas turns one page; the thumbnails would jump a screenful
    postMessage(hwndPanel, WM_KEYDOWN, VK_NEXT, 0);
    await waitFor("Page Down didn't reach the canvas", currentIs(2));
    if (!(await panelFocused())) {
      throw new Error("sidebar-thumbnails: a key for the canvas took the focus from the panel");
    }
    postMessage(hwndPanel, WM_KEYDOWN, VK_TAB, 0);
    await waitFor(
      "Tab didn't move to the canvas",
      async () => (IS_MAC || getFocusedHwnd(frame) === frame) && !(await ringOn()),
    );
    await waitFor("Tab didn't come back to the panel", async () => {
      if (await panelFocused()) {
        return true;
      }
      postMessage(getFocusedHwnd(frame), WM_KEYDOWN, VK_TAB, 0);
      await sleep(150);
      return false;
    });

    // Bring page 3 into view, then click it from page 2.
    sendCommandSync(frame, cmdId("CmdGoToNextPage"));
    await waitFor("page 3 did not enter the thumbnails viewport", async () => (await sidebar(client)).current === 3);
    sendCommandSync(frame, cmdId("CmdGoToPrevPage"));
    await waitFor("page 2 did not return", async () => (await sidebar(client)).current === 2);

    // a click goes to the page
    s = await sidebar(client);
    await click(s, 3);
    await waitFor("a click on page 3 didn't go there", async () => (await sidebar(client)).current === 3);
    // the clicked page keeps its thin frame and gets a spaced selection ring
    if (IS_MAC) {
      console.log("SKIP sidebar-thumbnails selection border: macOS has no window DC");
    } else {
      await waitFor("the click didn't frame page 3", async () => frameOnScreen(await sidebar(client)));
      s = await sidebar(client);
      const r3 = s.rects.get(3)!;
      if (USE_NG) {
        const shot = captureWindowPixels(s.hwnd);
        const y = r3.y + Math.floor(r3.dy / 2);
        const px = (dx: number) => {
          const x = r3.x - 12 + dx;
          const i = (y * shot!.w + x) * 4;
          return (shot!.data[i + 2]! << 16) | (shot!.data[i + 1]! << 8) | shot!.data[i]!;
        };
        const bg = px(0);
        if (![8, 9, 10].every((dx) => px(dx) === bg)) {
          throw new Error("sidebar-thumbnails: the current page has a selection border");
        }
      } else {
        const row = readWindowDCRow(s.hwnd, r3.x - 12, r3.y + Math.floor(r3.dy / 2), 12);
        if (row.slice(1, 6).some((c) => c !== row[0]) || !row.slice(7, 12).some((c) => c !== row[0])) {
          throw new Error(
            `sidebar-thumbnails: the current page lacks a spaced selection ring: ${row.map((c) => c.toString(16))}`,
          );
        }
      }
    }

    // dragging a page doesn't move it, even with the annotations loaded
    await prepareAnnotEditing(client);
    s = await sidebar(client);
    const from = pointIn(s, 2, 0.5, 0.5);
    const to = pointIn(s, 3, 0.9, 0.9);
    await mouse(s.hwnd, WM_LBUTTONDOWN, MK_LBUTTON, from);
    await mouse(s.hwnd, WM_MOUSEMOVE, MK_LBUTTON, to);
    await mouse(s.hwnd, WM_LBUTTONUP, 0, to);
    if ((await widths(client)) !== "601,602,603,604") {
      throw new Error("sidebar-thumbnails: dragging a thumbnail moved pages");
    }

    sendCommand(frame, cmdId("CmdToggleThumbnails"));
    await want("Thumbnails didn't hide the sidebar", USE_NG ? "-/-" : "-");
    console.log("sidebar-thumbnails: OK");
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
