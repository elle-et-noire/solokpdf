// Edit PDF mode: Ctrl+X (CmdCutAnnotation) copies an annotation and marks it
// for deletion; the original goes away when the copy is pasted, so the cut
// annotation moves instead of being duplicated (issue #5222). A second paste
// is a plain copy: only the first one consumes the cut, and the copy is dated
// now rather than inheriting the original's date.

import { mkdirSync, rmSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { ControlClient, ControlCommand } from "./control.ts";
import { assemblePdf, cmdId, runStandalone, SETTINGS_FILE, shortcutLabel, tmpPath, USE_NG } from "./util.ts";
import {
  clientToScreen,
  getClientRect,
  getMenuItemCount,
  getMenuItemId,
  getPopupMenuHandle,
  getSubMenu,
  packCoords,
  postMessage,
  readMenuTree,
  sendMessage,
  sleep,
  MK_RBUTTON,
  VK_ESCAPE,
  WM_COMMAND,
  WM_KEYDOWN,
  WM_MOUSEMOVE,
  WM_RBUTTONDOWN,
  WM_RBUTTONUP,
  type MenuItem,
} from "./winapi.ts";
import {
  choosePopupCommand,
  moveTestCursor,
  clickAt,
  findCanvas,
  killAndWait,
  launchControlled,
  openContextMenu,
  openPopupSubmenu,
  pressKey,
  sendCommandSync,
  waitForContextMenu,
} from "./win-automation.ts";

type Square = { x: number; y: number; dx: number; dy: number };
type MarkupState = { raw: string; selected: boolean; annotations: number; squares: Square[] };

function makePdf(extra?: "highlight"): string {
  const annotationRefs = extra ? "4 0 R 5 0 R" : "4 0 R";
  const objs = [
    "<< /Type /Catalog /Pages 2 0 R >>",
    "<< /Type /Pages /Count 1 /Kids [3 0 R] >>",
    `<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] /Annots [${annotationRefs}] >>`,
    "<< /Type /Annot /Subtype /Square /P 3 0 R /Rect [72 420 192 540] /C [1 0 0] /IC [1 1 0.6] /BS << /W 2 >> " +
      "/T (Ada) /M (D:20200101000000Z) >>",
  ];
  if (extra) {
    objs.push(
      "<< /Type /Annot /Subtype /Highlight /P 3 0 R /Rect [280 450 350 470] /C [1 1 0] " +
        "/QuadPoints [280 470 350 470 280 450 350 450] >>",
    );
  }
  return assemblePdf(objs);
}

function parseSquares(raw: string): Square[] {
  const out: Square[] = [];
  const re = /type=Square[^\n]*screen=(-?\d+),(-?\d+),(-?\d+),(-?\d+)/g;
  for (const m of raw.matchAll(re)) {
    out.push({ x: +m[1]!, y: +m[2]!, dx: +m[3]!, dy: +m[4]! });
  }
  return out;
}

async function markupState(client: ControlClient): Promise<MarkupState> {
  const deadline = Date.now() + 5_000;
  let raw = "";
  for (;;) {
    const res = await client.request(ControlCommand.TestMarkupAnnots, []);
    raw = String(res[1] ?? "");
    const count = /annotations=(\d+)/.exec(raw);
    const state = /state selected=(\d+)/.exec(raw);
    if (res[0] === 0 && count && state) {
      return {
        raw,
        selected: state[1] === "1",
        annotations: +count[1]!,
        squares: parseSquares(raw),
      };
    }
    if (Date.now() > deadline) {
      throw new Error(`annot-cut-paste: could not read markup state\n${raw}`);
    }
    await sleep(50);
  }
}

// Selecting shows editing UI and can refit the page. Retry at the new center.
async function selectSquare(client: ControlClient, canvas: number): Promise<{ state: MarkupState; square: Square }> {
  const deadline = Date.now() + 5_000;
  for (;;) {
    let state = await markupState(client);
    const square = state.squares[0];
    if (state.squares.length === 1 && square && square.dx > 0 && square.dy > 0) {
      await clickAt(canvas, square.x + Math.floor(square.dx / 2), square.y + Math.floor(square.dy / 2), 0);
      state = await markupState(client);
      if (state.selected && state.squares.length === 1) {
        return { state, square: state.squares[0]! };
      }
    }
    if (Date.now() > deadline) {
      throw new Error(`annot-cut-paste: could not select the square\n${state.raw}`);
    }
    await sleep(50);
  }
}

// poll until the page holds `want` annotations, else report what it holds
async function waitForAnnotCount(client: ControlClient, want: number, what: string) {
  const deadline = Date.now() + 5_000;
  for (;;) {
    const state = await markupState(client);
    if (state.annotations === want && state.squares.length === want) {
      return state;
    }
    if (Date.now() > deadline) {
      throw new Error(
        `annot-cut-paste: ${what} (annotations=${state.annotations} squares=${state.squares.length}, want ${want})\n${state.raw}`,
      );
    }
    await sleep(50);
  }
}

async function waitForDeselection(client: ControlClient): Promise<void> {
  const deadline = Date.now() + 5_000;
  for (;;) {
    const state = await markupState(client);
    if (!state.selected) {
      return;
    }
    if (Date.now() > deadline) {
      throw new Error(`annot-cut-paste: Escape did not deselect the annotation\n${state.raw}`);
    }
    await sleep(50);
  }
}

// ng's menu is a gpui popup, not an HMENU. Same rows as the menu bar dump:
// path, kind, command, disabled, checked, title, accelerator.
function menuFromDump(raw: string): MenuItem[] {
  const root: MenuItem[] = [];
  const byPath = new Map<string, MenuItem>();
  for (const line of raw.split("\n")) {
    if (!line) {
      continue;
    }
    const p = line.split("\t");
    if (p.length < 6 || p[1] === "-") {
      continue;
    }
    const path = p[0]!;
    const item: MenuItem = { text: p[5] ?? "" };
    if (p[1] === "S") {
      item.items = [];
    }
    if (p[3] === "1") {
      item.disabled = true;
    }
    if (p[6]) {
      item.accel = p[6];
    }
    byPath.set(path, item);
    const dot = path.lastIndexOf(".");
    const parent = dot < 0 ? undefined : byPath.get(path.slice(0, dot));
    if (parent?.items) {
      parent.items.push(item);
    } else {
      root.push(item);
    }
  }
  return root;
}

// the page context menu at a client point of the canvas, then dismiss it
async function contextMenuAt(client: ControlClient, canvas: number, x: number, y: number): Promise<MenuItem[]> {
  if (USE_NG) {
    const res = await client.request(ControlCommand.TestContextMenuAt, [x, y]);
    const raw = String(res[1] ?? "");
    if (res[0] !== 0) {
      throw new Error(`annot-cut-paste: could not read the context menu\n${raw}`);
    }
    return menuFromDump(raw);
  }
  const s = clientToScreen(canvas, x, y);
  openContextMenu(canvas, s.x, s.y);
  const popup = await waitForContextMenu(3000);
  if (!popup) {
    return [];
  }
  const hmenu = getPopupMenuHandle(popup);
  const items = hmenu ? readMenuTree(hmenu) : [];
  postMessage(popup, WM_KEYDOWN, VK_ESCAPE, 0);
  await sleep(150);
  return items;
}

async function editMenuAt(client: ControlClient, canvas: number, x: number, y: number, cmd: number): Promise<number> {
  const pt = clientToScreen(canvas, x, y);
  await moveTestCursor(pt.x, pt.y, client);
  const lp = packCoords(x, y);
  sendMessage(canvas, WM_RBUTTONDOWN, MK_RBUTTON, lp);
  postMessage(canvas, WM_RBUTTONUP, 0, lp);
  const popup = await waitForContextMenu(3000);
  const menu = getPopupMenuHandle(popup);
  for (let i = 0; i < getMenuItemCount(menu); i++) {
    if (getMenuItemId(menu, i) === cmd) return popup;
    const sub = getSubMenu(menu, i);
    for (let j = 0; j < getMenuItemCount(sub); j++) {
      if (getMenuItemId(sub, j) === cmd) return openPopupSubmenu(popup, i);
    }
  }
  throw new Error(`annot-cut-paste: command ${cmd} was missing from the annotation menu`);
}

function findMenuItem(items: MenuItem[], text: string): MenuItem | null {
  for (const it of items) {
    if (it.text === text) {
      return it;
    }
    const found = it.items ? findMenuItem(it.items, text) : null;
    if (found) {
      return found;
    }
  }
  return null;
}

// The hover card shows the annotation's date. It is not shown for the selected
// annotation, so deselect first.
async function hoverDate(client: ControlClient, frame: number, canvas: number, x: number, y: number): Promise<string> {
  await pressKey(frame, VK_ESCAPE, 0);
  await waitForDeselection(client);
  const s = clientToScreen(canvas, x, y);
  await moveTestCursor(s.x, s.y);
  sendMessage(canvas, WM_MOUSEMOVE, 0, packCoords(x, y));
  const deadline = Date.now() + 5_000;
  for (;;) {
    const raw = String((await client.request(ControlCommand.TestMarkupAnnots, []))[1] ?? "");
    const m = /date=(\d{4})-\d{2}-\d{2}/.exec(raw);
    if (m) {
      return m[1]!;
    }
    if (Date.now() > deadline) {
      throw new Error(`annot-cut-paste: no hover card date at ${x},${y}
${raw}`);
    }
    await sleep(60);
  }
}

// Ctrl+C / Ctrl+V are bound to CmdCopySelection / CmdPasteClipboardImage,
// which hand off to the annotation commands; the menu still has to advertise
// the key the user presses.
function requireAccel(items: MenuItem[], text: string, accel: string): void {
  const it = findMenuItem(items, text);
  if (!it) {
    throw new Error(`annot-cut-paste: "${text}" is not in the page context menu`);
  }
  if (it.accel !== accel) {
    throw new Error(`annot-cut-paste: "${text}" shows shortcut "${it.accel ?? ""}", want "${accel}"`);
  }
}

function requireEnabled(items: MenuItem[], text: string): void {
  const it = findMenuItem(items, text);
  if (!it) {
    throw new Error(`annot-cut-paste: "${text}" is not in the page context menu`);
  }
  if (it.disabled) {
    throw new Error(`annot-cut-paste: "${text}" is disabled in the page context menu`);
  }
}

function requireUnavailable(items: MenuItem[], text: string, where: string): void {
  const item = findMenuItem(items, text);
  if (item && !item.disabled) throw new Error(`annot-cut-paste: ${text} targeted the selection from ${where}`);
}

async function checkHighlightTarget(dir: string, appdata: string): Promise<void> {
  const pdf = join(dir, "square-and-highlight.pdf");
  writeFileSync(pdf, makePdf("highlight"), "latin1");
  const { proc, frame, client } = await launchControlled(["-appdata", appdata, "-zoom", "fit page", pdf]);
  try {
    await client.waitForRenderIdle();
    sendCommandSync(frame, cmdId("CmdToggleEditPDF"));
    const canvas = findCanvas(frame);
    const { state } = await selectSquare(client, canvas);
    const highlight = /type=Highlight[^\n]*\n[^\n]*\n[^\n]*\nscreen=(-?\d+),(-?\d+),(\d+),(\d+)/.exec(state.raw);
    if (!highlight) throw new Error(`annot-cut-paste: no highlight bounds\n${state.raw}`);
    const x = +highlight[1]! + Math.floor(+highlight[3]! / 2);
    const y = +highlight[2]! + Math.floor(+highlight[4]! / 2);
    const menu = await contextMenuAt(client, canvas, x, y);
    requireUnavailable(menu, "Cut Annotation", "a highlight");
    requireUnavailable(menu, "Copy Annotation", "a highlight");
    requireEnabled(menu, "Delete Annotation");
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

export async function testit(): Promise<void> {
  const dir = tmpPath("annot-cut-paste");
  rmSync(dir, { recursive: true, force: true });
  mkdirSync(dir, { recursive: true });
  const pdf = join(dir, "square.pdf");
  const appdata = join(dir, "appdata");
  mkdirSync(appdata, { recursive: true });
  writeFileSync(pdf, makePdf(), "latin1");
  writeFileSync(
    join(appdata, SETTINGS_FILE),
    "UiLanguage = en\nRestoreSession = false\nShowStartPage = false\nCheckForUpdates = false\n",
  );

  const { proc, client, frame } = await launchControlled([
    "-appdata",
    appdata,
    "-view",
    "single page",
    "-zoom",
    "fit page",
    pdf,
  ]);
  try {
    await client.waitForRenderIdle();
    await client.setNotificationsEnabled(false);
    const canvas = findCanvas(frame);

    sendCommandSync(frame, cmdId("CmdToggleEditPDF"));

    const selected = await selectSquare(client, canvas);
    let state = selected.state;
    const original = selected.square;
    const mid = { x: original.x + Math.floor(original.dx / 2), y: original.y + Math.floor(original.dy / 2) };

    // the context menu offers Cut for the annotation under the cursor, with
    // the shortcuts that reach these commands
    const menu = await contextMenuAt(client, canvas, mid.x, mid.y);
    requireEnabled(menu, "Cut Annotation");
    requireAccel(menu, "Cut Annotation", shortcutLabel("Ctrl + X"));
    requireAccel(menu, "Copy Annotation", shortcutLabel("Ctrl + C"));
    requireAccel(menu, "Paste Annotation", shortcutLabel("Ctrl + V"));
    if (!USE_NG) {
      const margin = await contextMenuAt(client, canvas, mid.x, original.y + original.dy + 20);
      for (const action of ["Cut Annotation", "Copy Annotation", "Delete Annotation"]) {
        requireUnavailable(margin, action, "blank space");
      }
    }
    for (const name of ["Apply Redactions", "Save changes", "Save to new file", "Discard changes"]) {
      if (!findMenuItem(menu, name)) {
        throw new Error(`annot-cut-paste: "${name}" is not in the Annotations submenu`);
      }
    }
    // nothing has been edited yet and there are no redaction marks
    for (const name of ["Apply Redactions", "Save changes", "Save to new file", "Discard changes"]) {
      if (!findMenuItem(menu, name)!.disabled) {
        throw new Error(`annot-cut-paste: "${name}" must be disabled with nothing to act on`);
      }
    }

    // cut: the annotation must still be there, it goes away on paste
    sendMessage(frame, WM_COMMAND, cmdId("CmdCutAnnotation"), packCoords(mid.x, mid.y));
    state = await markupState(client);
    if (state.annotations !== 1) {
      throw new Error(`annot-cut-paste: cut must not delete the annotation yet\n${state.raw}`);
    }

    // ... and Paste once something has been cut
    requireEnabled(await contextMenuAt(client, canvas, mid.x, mid.y), "Paste Annotation");

    const cr = getClientRect(canvas);
    const paste = {
      x: Math.min(cr.right - 40, original.x + original.dx + 40),
      y: Math.min(cr.bottom - 40, original.y + original.dy + 30),
    };
    sendMessage(frame, WM_COMMAND, cmdId("CmdPasteAnnotation"), packCoords(paste.x, paste.y));
    await client.waitForRenderIdle();

    state = await waitForAnnotCount(client, 1, "paste of a cut must move the annotation, not copy it");
    const moved = state.squares[0]!;
    if (Math.abs(moved.x - paste.x) > 16 || Math.abs(moved.y - paste.y) > 16) {
      throw new Error(
        `annot-cut-paste: moved square top-left (${moved.x},${moved.y}) is not at the mouse ` +
          `(${paste.x},${paste.y})\n${state.raw}`,
      );
    }
    if (Math.abs(moved.dx - original.dx) > 8 || Math.abs(moved.dy - original.dy) > 8) {
      throw new Error(
        `annot-cut-paste: moved size ${moved.dx}x${moved.dy} != original ${original.dx}x${original.dy}\n${state.raw}`,
      );
    }
    if (!state.selected) {
      throw new Error(`annot-cut-paste: pasted annotation was not selected\n${state.raw}`);
    }

    // the cut is consumed: pasting again copies
    const paste2 = { x: Math.max(8, original.x - 20), y: Math.max(8, original.y - 20) };
    sendMessage(frame, WM_COMMAND, cmdId("CmdPasteAnnotation"), packCoords(paste2.x, paste2.y));
    await client.waitForRenderIdle();
    state = await waitForAnnotCount(client, 2, "second paste of a cut must be a copy");

    // the copy is a new annotation, so it carries today's date and not the
    // 2020 one the square in the file was written with
    const copy = state.squares.reduce((best, sq) =>
      Math.hypot(sq.x - paste2.x, sq.y - paste2.y) < Math.hypot(best.x - paste2.x, best.y - paste2.y) ? sq : best,
    );
    const copyYear = await hoverDate(
      client,
      frame,
      canvas,
      copy.x + Math.floor(copy.dx / 2),
      copy.y + Math.floor(copy.dy / 2),
    );
    const thisYear = String(new Date().getFullYear());
    if (copyYear !== thisYear) {
      throw new Error(`annot-cut-paste: pasted copy is dated ${copyYear}, want ${thisYear}`);
    }
    state = await markupState(client);

    // A pending cut must not outlive the annotation it points at. Cut one and
    // delete it by hand: the paste that follows can only be a copy (an asan
    // build turns a stale pointer here into a use-after-free).
    const doomed = state.squares[0]!;
    const doomedMid = {
      x: doomed.x + Math.floor(doomed.dx / 2),
      y: doomed.y + Math.floor(doomed.dy / 2),
    };
    sendMessage(frame, WM_COMMAND, cmdId("CmdCutAnnotation"), packCoords(doomedMid.x, doomedMid.y));
    sendMessage(frame, WM_COMMAND, cmdId("CmdDeleteAnnotation"), packCoords(doomedMid.x, doomedMid.y));
    await client.waitForRenderIdle();
    await waitForAnnotCount(client, 1, "Delete must remove the cut annotation");
    sendMessage(frame, WM_COMMAND, cmdId("CmdPasteAnnotation"), packCoords(paste.x, paste.y + 60));
    await client.waitForRenderIdle();
    state = await waitForAnnotCount(client, 2, "paste after the cut annotation was deleted must copy");

    // same for a document reload, which frees every annotation of the tab
    const last = state.squares[0]!;
    sendMessage(
      frame,
      WM_COMMAND,
      cmdId("CmdCutAnnotation"),
      packCoords(last.x + Math.floor(last.dx / 2), last.y + Math.floor(last.dy / 2)),
    );
    sendCommandSync(frame, cmdId("CmdDiscardChanges"));
    await client.waitForRenderIdle();
    await waitForAnnotCount(client, 1, "discarding changes must restore the file's single annotation");
    sendMessage(frame, WM_COMMAND, cmdId("CmdPasteAnnotation"), packCoords(paste.x, paste.y));
    await client.waitForRenderIdle();
    state = await waitForAnnotCount(client, 2, "paste after a reload must copy");

    if (!USE_NG) {
      const [clicked, keep] = state.squares;
      const x = clicked!.x + Math.floor(clicked!.dx / 2);
      const y = clicked!.y + Math.floor(clicked!.dy / 2);
      await clickAt(canvas, keep!.x + Math.floor(keep!.dx / 2), keep!.y + Math.floor(keep!.dy / 2), 0);
      if (!(await markupState(client)).selected) throw new Error("annot-cut-paste: second square was not selected");
      const cmd = cmdId("CmdDeleteAnnotation");
      const popup = await editMenuAt(client, canvas, x, y, cmd);
      sendMessage(frame, WM_COMMAND, cmd, packCoords(x, y));
      await waitForAnnotCount(client, 1, "could not delete the clicked annotation while the menu was open");
      if (!choosePopupCommand(popup, cmd)) throw new Error("annot-cut-paste: could not pick Delete Annotation");
      await client.waitForRenderIdle();
      const live = await waitForAnnotCount(client, 1, "the stale Delete Annotation command removed the selection");
      const remaining = live.squares[0]!;
      const livePopup = await editMenuAt(
        client,
        canvas,
        remaining.x + Math.floor(remaining.dx / 2),
        remaining.y + Math.floor(remaining.dy / 2),
        cmd,
      );
      if (!choosePopupCommand(livePopup, cmd))
        throw new Error("annot-cut-paste: could not delete the remaining square");
      await waitForAnnotCount(client, 0, "Delete Annotation did not remove the clicked annotation");
    }
  } finally {
    client.close();
    await killAndWait(proc);
  }

  if (!USE_NG) await checkHighlightTarget(dir, appdata);
  console.log("annot-cut-paste: OK");
}

if (import.meta.main) {
  await runStandalone(testit);
}
