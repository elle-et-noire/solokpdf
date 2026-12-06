// Find Annotation (issue #6086): the annotation filter used to be a search box
// on the main toolbar that crowded out the other buttons. It now lives in the
// sidebar's Annotations view (ADR-038; ng: the floating Annotations window),
// which Find Annotation opens and closes.
//
// Covers: the toggle, the list and its keyboard nav, Esc, click (ng: and
// double-click), multi-select and Delete.

import { mkdirSync, rmSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { ControlClient, ControlCommand } from "./control";
import { APP_NAME, assemblePdf, cmdId, runStandalone, SLOW_BUILD_FACTOR, tmpPath, USE_NG } from "./util";
import {
  captureWindowToPng,
  clientToScreen,
  enumChildWindows,
  getClassName,
  getClientRect,
  getFocusedHwnd,
  getMenuItemCount,
  getMenuItemId,
  getMenuItemText,
  getPopupMenuHandle,
  isWindowVisible,
  sendMessage,
  sendText,
  sleep,
  VK_DELETE,
  VK_DOWN,
  VK_ESCAPE,
  WM_KEYDOWN,
  MK_CONTROL,
} from "./winapi";
import {
  clickAt,
  choosePopupCommand,
  findChildByClass,
  killAndWait,
  launchControlled,
  openContextMenu,
  pressEscape,
  pressKey,
  sendCommand,
  sendCommandSync,
  waitForContextMenu,
  prepareAnnotEditing,
} from "./win-automation";

const TOOLBAR_CLASS = "SUMATRA_VIRT_TOOLBAR";
const CANVAS_CLASS = "SUMATRA_PDF_CANVAS";

type FilterState = {
  // orig: the sidebar view; ng: the floating window
  visible: boolean;
  nAll: number;
  nVisible: number;
  sel: number;
  deleteEnabled: boolean;
  discardEnabled: boolean;
  saveEnabled: boolean;
  nSel: number;
  panel: number;
  search: number;
  cards: { x: number; y: number }[];
  raw: string;
};

function makePdf(): string {
  const objs = [
    "<< /Type /Catalog /Pages 2 0 R >>",
    "<< /Type /Pages /Count 1 /Kids [3 0 R] >>",
    "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] /Annots [4 0 R 5 0 R] >>",
    "<< /Type /Annot /Subtype /Highlight /P 3 0 R /Rect [72 680 220 710] " +
      "/QuadPoints [72 710 220 710 72 680 220 680] /C [1 1 0] /CA 0.5 " +
      "/Contents (alpha unique comment) >>",
    "<< /Type /Annot /Subtype /Text /P 3 0 R /Rect [72 50 92 70] /C [1 0 0] " + "/Contents (beta other note) >>",
  ];
  return assemblePdf(objs);
}

function parseFilter(dump: string): FilterState | null {
  const m = /annotFilter (?:float|sidebar)Visible=(\d+)(?: floatRect=\S+)? nAll=(\d+) nVisible=(\d+) sel=(-?\d+)/.exec(
    dump,
  );
  if (!m) {
    return null;
  }
  return {
    visible: m[1] === "1",
    nAll: +m[2]!,
    nVisible: +m[3]!,
    sel: +m[4]!,
    deleteEnabled: /deleteEnabled=1/.test(dump),
    discardEnabled: /discardEnabled=1/.test(dump),
    saveEnabled: /saveEnabled=1/.test(dump),
    nSel: +(/nSel=(-?\d+)/.exec(dump)?.[1] ?? -1),
    panel: +(/ panel=(\d+)/.exec(dump)?.[1] ?? 0),
    search: +(/ search=(\d+)/.exec(dump)?.[1] ?? 0),
    // card centers in the panel's client coordinates
    cards: [...dump.matchAll(/^annotCard i=\d+ .* rect=(-?\d+),(-?\d+),(\d+),(\d+) /gm)].map((c) => ({
      x: +c[1]! + (+c[3]! >> 1),
      y: +c[2]! + (+c[4]! >> 1),
    })),
    raw: dump,
  };
}

async function toolbarDump(client: ControlClient): Promise<string> {
  const res = await client.request(ControlCommand.TestToolbarButtons, []);
  return String(res[1] ?? "");
}

async function waitFilter(
  client: ControlClient,
  pred: (s: FilterState) => boolean,
  timeoutMs = 4000,
): Promise<FilterState> {
  // an asan build is slow enough that the un-scaled waits ran out
  const deadline = Date.now() + timeoutMs * SLOW_BUILD_FACTOR;
  let last: FilterState | null = null;
  let raw = "";
  while (Date.now() < deadline) {
    raw = await toolbarDump(client);
    last = parseFilter(raw);
    if (last && pred(last)) {
      return last;
    }
    await sleep(50);
  }
  // the arrow function's source names the condition that never came true
  throw new Error(`annot-filter-toolbar: filter state never matched: ${pred}\n${raw}`);
}

// The list caret moves as soon as the arrow key lands, but selecting that
// annotation on the page is debounced (kSelectionDebounceMs). Poll for it: a
// fixed wait just past the debounce is not enough on a slow (asan) build.
async function waitPageSelected(client: ControlClient, what: string): Promise<string> {
  const deadline = Date.now() + 5000 * SLOW_BUILD_FACTOR;
  let markup = "";
  for (;;) {
    markup = String((await client.request(ControlCommand.TestMarkupAnnots, []))[1] ?? "");
    if (/state selected=1 /.test(markup)) {
      return markup;
    }
    if (Date.now() > deadline) {
      throw new Error(`annot-filter-toolbar: ${what}\n${markup}`);
    }
    await sleep(50);
  }
}

// Focus moves on its own schedule, and getFocusedHwnd() reads it across
// processes: one read right after the key can catch the old owner (or nothing).
async function waitFocusedClass(frame: number, want: string, what: string): Promise<number> {
  const deadline = Date.now() + 4000 * SLOW_BUILD_FACTOR;
  let cls = "none";
  for (;;) {
    const hwnd = getFocusedHwnd(frame);
    cls = hwnd ? getClassName(hwnd) : "none";
    if (hwnd && cls === want) {
      return hwnd;
    }
    if (Date.now() > deadline) {
      throw new Error(`annot-filter-toolbar: ${what} (class=${cls})`);
    }
    await sleep(50);
  }
}

async function annotAction(client: ControlClient, args: (string | number)[]): Promise<string> {
  const res = await client.request(ControlCommand.TestAnnotFilter, args);
  const raw = String(res[1] ?? "");
  if (res[0] !== 0) {
    throw new Error(`annot-filter-toolbar: TestAnnotFilter ${args.join(" ")}: ${raw}`);
  }
  return raw;
}

// The filter edit is an input hit in the annotlist tool window. Keys clear
// the text only while that edit has the host focus.
async function annotListState(client: ControlClient): Promise<string> {
  return String((await client.request(ControlCommand.TestToolWindow, ["state", "annotlist"]))[1] ?? "");
}

// filterFocused also requires the native window to be key. The edit having
// the gpui focus is what sends Escape to the filter.
async function focusFilterEdit(client: ControlClient): Promise<void> {
  const deadline = Date.now() + 4000 * SLOW_BUILD_FACTOR;
  let last = "";
  while (Date.now() < deadline) {
    last = String((await client.request(ControlCommand.TestToolWindow, ["layout", "annotlist"]))[1] ?? "");
    const hit = /hit rect=(-?\d+),(-?\d+),(-?\d+),(-?\d+) click=\d+ input=1/.exec(last);
    if (hit) {
      const x = Math.floor(+hit[1]! + +hit[3]! / 2);
      const y = Math.floor(+hit[2]! + +hit[4]! / 2);
      const clicked = String(
        (await client.request(ControlCommand.TestToolWindow, ["input", "annotlist", "click", x, y, 0, 0]))[1] ?? "",
      );
      if (clicked.startsWith("ERR") || clicked === "NOTREADY") {
        throw new Error(`annot-filter-toolbar: filter click: ${clicked}`);
      }
      const focused = Date.now() + 2000 * SLOW_BUILD_FACTOR;
      let state = "";
      while (Date.now() < focused) {
        state = await annotListState(client);
        if (/ edit=1/.test(state)) {
          return;
        }
        await sleep(40);
      }
      throw new Error(`annot-filter-toolbar: filter edit did not focus\n${state}`);
    }
    await sleep(50);
  }
  throw new Error(`annot-filter-toolbar: filter input not in layout\n${last}`);
}

async function ngAnnotFilter(client: ControlClient, frame: number): Promise<void> {
  await prepareAnnotEditing(client);
  const closed = await toolbarDump(client);
  if (/annotFilter floatVisible=1/.test(closed)) {
    throw new Error(`annot-filter-toolbar: annotation list opened without being asked for\n${closed}`);
  }

  sendCommandSync(frame, cmdId("CmdFindAnnotation"));
  let st = await waitFilter(client, (s) => s.visible && s.nAll >= 2, 8000);
  if (st.discardEnabled || st.saveEnabled) {
    throw new Error(`annot-filter-toolbar: save/discard should be disabled with no changes\n${st.raw}`);
  }
  const opened = String((await client.request(ControlCommand.TestToolWindow, ["state", "annotlist"]))[1] ?? "");
  if (!opened.startsWith("OK size=")) {
    throw new Error(`annot-filter-toolbar: annotation list window not visible\n${opened}`);
  }

  await focusFilterEdit(client);
  await annotAction(client, ["key", VK_DOWN, 0]);
  await waitFilter(client, (s) => s.sel >= 0);
  await waitPageSelected(client, "arrow did not select annotation on the page");
  await waitFilter(client, (s) => s.deleteEnabled);

  await annotAction(client, ["set", "unique"]);
  await waitFilter(client, (s) => s.nVisible === 1 && s.visible);

  await annotAction(client, ["key", VK_ESCAPE, 0]);
  await waitFilter(client, (s) => s.nVisible >= 2 && s.visible);
  await annotAction(client, ["key", VK_ESCAPE, 0]);
  const left = Date.now() + 4000 * SLOW_BUILD_FACTOR;
  let state = "";
  let raw = "";
  for (;;) {
    raw = await toolbarDump(client);
    state = await annotListState(client);
    const st = parseFilter(raw);
    if (st?.visible && /listFocused=0/.test(raw) && / edit=0/.test(state)) {
      break;
    }
    if (Date.now() > left) {
      throw new Error(`annot-filter-toolbar: Esc with an empty filter did not focus the document\n${state}\n${raw}`);
    }
    await sleep(50);
  }

  await annotAction(client, ["click", 0]);
  await waitFilter(client, (s) => s.sel >= 0);
  await annotAction(client, ["dblclick", 0]);
  await waitPageSelected(client, "double-click did not select the annotation");

  await waitFilter(client, (s) => s.nSel >= 1 && s.deleteEnabled);
  await annotAction(client, ["click", 1, 1]);
  await waitFilter(client, (s) => s.nSel >= 2);
  await annotAction(client, ["key", VK_DELETE, 0]);
  await waitFilter(client, (s) => s.nAll === 0 && s.nSel === 0 && !s.deleteEnabled);

  sendCommandSync(frame, cmdId("CmdFindAnnotation"));
  await waitFilter(client, (s) => !s.visible);
}

export async function testit(): Promise<void> {
  const dir = tmpPath("annot-filter-toolbar");
  rmSync(dir, { recursive: true, force: true });
  mkdirSync(dir, { recursive: true });
  const pdf = join(dir, "annots.pdf");
  writeFileSync(pdf, makePdf(), "latin1");

  const { proc, client, frame } = await launchControlled(["-view", "single page", "-zoom", "fit page", pdf]);
  try {
    await client.waitForRenderIdle();
    await client.setNotificationsEnabled(false);
    if (USE_NG) {
      await ngAnnotFilter(client, frame);
      return;
    }
    await prepareAnnotEditing(client);

    // the main toolbar no longer carries a filter box (#6086)
    const toolbar = findChildByClass(frame, TOOLBAR_CLASS);
    if (!toolbar) {
      throw new Error("annot-filter-toolbar: no toolbar");
    }
    captureWindowToPng(toolbar, join(dir, "toolbar.png"));
    let nEdits = 0;
    enumChildWindows(toolbar, (hwnd) => {
      if (getClassName(hwnd) === "Edit" && isWindowVisible(hwnd)) {
        nEdits++;
      }
      return true;
    });
    if (nEdits > 1) {
      throw new Error(`annot-filter-toolbar: toolbar still has a filter box (${nEdits} edits)`);
    }
    if ((await waitFilter(client, () => true)).visible) {
      throw new Error("annot-filter-toolbar: annotation list opened without being asked for");
    }

    // Find Annotation opens the sidebar's Annotations view with its search focused
    sendCommand(frame, cmdId("CmdFindAnnotation"));
    let st = await waitFilter(client, (s) => s.visible && s.nAll >= 2 && s.search !== 0, 8000);
    const panel = st.panel;
    const edit = st.search;
    const editRc = getClientRect(edit);
    await clickAt(edit, Math.floor(editRc.right / 2), Math.floor(editRc.bottom / 2), 200);

    // Down moves into the cards; a click takes the keyboard back to the search
    sendMessage(edit, WM_KEYDOWN, VK_DOWN, 0);
    st = await waitFilter(client, (s) => s.sel >= 0);
    await waitPageSelected(client, "arrow did not select annotation on the page");
    await clickAt(edit, Math.floor(editRc.right / 2), Math.floor(editRc.bottom / 2), 200);

    sendText(edit, "unique");
    st = await waitFilter(client, (s) => s.nVisible === 1 && s.visible);

    await pressEscape(edit);
    st = await waitFilter(client, (s) => s.nVisible >= 2 && s.visible);
    await pressEscape(edit);
    await waitFocusedClass(frame, CANVAS_CLASS, "Esc with an empty filter did not focus the canvas");

    // a click on a card selects the annotation on the page
    st = await waitFilter(client, (s) => s.cards.length >= 2);
    await clickAt(panel, st.cards[0]!.x, st.cards[0]!.y);
    st = await waitFilter(client, (s) => s.sel >= 0);
    await waitPageSelected(client, "a click did not select the annotation");

    st = await waitFilter(client, (s) => s.nSel >= 1 && s.cards.length >= 2);
    await clickAt(panel, st.cards[1]!.x, st.cards[1]!.y, 200, MK_CONTROL);
    st = await waitFilter(client, (s) => s.nSel >= 2);
    if (APP_NAME === "SolokPDF") {
      const pt = clientToScreen(panel, st.cards[0]!.x, st.cards[0]!.y);
      openContextMenu(panel, pt.x, pt.y);
      const popup = await waitForContextMenu(2500, panel);
      const menu = getPopupMenuHandle(popup);
      const labels = Array.from({ length: getMenuItemCount(menu) }, (_, i) => getMenuItemText(menu, i));
      const del = labels.indexOf("Delete 2 annotations");
      if (
        !labels.includes("Go to Annotation Page") ||
        del < 0 ||
        !choosePopupCommand(popup, getMenuItemId(menu, del))
      ) {
        throw new Error(`annotation context menu has the wrong row actions: ${labels.join(", ")}`);
      }
    } else {
      await pressKey(panel, VK_DELETE, 400);
    }
    st = await waitFilter(client, (s) => s.nAll === 0 && s.nSel === 0);

    // Find Annotation focuses the search; with it focused, closes the view
    sendCommand(frame, cmdId("CmdFindAnnotation"));
    await waitFocusedClass(frame, "Edit", "Find Annotation did not focus the search");
    sendCommand(frame, cmdId("CmdFindAnnotation"));
    st = await waitFilter(client, (s) => !s.visible);
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
