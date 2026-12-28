// High-level GUI automation actions for driving SumatraPDF in ad-hoc tests,
// built on the raw winapi.ts wrappers. winapi.ts is the FFI / raw-message layer;
// this file is the "do a thing" layer (launch the app, find its windows, click a
// spot, type into the form-field editor, open a context menu, screenshot).
//
// Why message-posting instead of real input: on the test machine injected
// SendInput mouse/keyboard events are dropped, but posting window messages
// cross-process works (see the project memory env-gui-automation). Capturing via
// PrintWindow (captureWindowToPng) also works for occluded/background windows,
// which a screen grab does not.

import { mkdirSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { IS_MAC, IS_WIN } from "./host.ts";
import { captureStartupFailure } from "./startup-diagnostics.ts";
import { macClick } from "./mac-control.ts";
import {
  cmdId,
  drainProcStderr,
  EXE,
  pollUntil,
  SETTINGS_FILE,
  SLOW_BUILD_FACTOR,
  setFailureContext,
  USE_NG,
} from "./util.ts";
import {
  testWindowPos,
  injectTouch,
  POINTER_FLAG_DOWN,
  POINTER_FLAG_UP,
  POINTER_FLAG_UPDATE,
  waitForWindowIdle,
  enumChildWindows,
  enumWindows,
  getClassName,
  findChildWindow,
  findVisibleChildWindow,
  waitForTopWindow,
  packCoords,
  ngInputTarget,
  sleep,
  sendMessage,
  postMessage,
  sendText,
  captureWindowToPng,
  getSystemMetrics,
  getWindowOwner,
  getWindowPid,
  WM_CLOSE,
  getWindowRect,
  isWindowVisible,
  readWindowDCColumn,
  withWindowDC,
  SM_CXVSCROLL,
  WM_LBUTTONDOWN,
  WM_LBUTTONUP,
  WM_KEYDOWN,
  WM_KEYUP,
  getRootWindow,
  WM_CONTEXTMENU,
  WM_COMMAND,
  MK_LBUTTON,
  VK_RETURN,
  VK_DOWN,
  VK_RIGHT,
  VK_TAB,
  VK_ESCAPE,
  ensureModifierKeysUp,
  getClientRect,
  clientToScreen,
  getCursorPos,
  setCursorPos, // desktop-input: cursor-import
  sendCopyData,
  sendCopyDataW,
  getPopupMenuHandle,
  getMenuItemCount,
  getMenuItemId,
  getMenuItemText,
  getSubMenu,
  readMenuTree,
  getWindowText,
  getFocusedHwnd,
  killAndWait as killAndWaitProcess,
  killProcessesNamed,
  getParentWindow,
  type MenuItem,
} from "./winapi.ts";

export { ensureModifierKeysUp };
import { ControlClient, ControlCommand, uniquePipeName } from "./control.ts";

export { captureWindowToPng, killProcessesNamed };

type SharedControlledSession = {
  proc: Bun.Subprocess;
  pipe: string;
  frame: number;
};

let sharedSessionRequested = false;
let sharedSession: SharedControlledSession | null = null;
let cursorClient: ControlClient | null = null;

export function canActivateTestFrame(): boolean {
  return Boolean(
    process.env.SOLOKPDF_HIDDEN_DESKTOP ||
      process.env.CI ||
      process.env.GITHUB_ACTIONS ||
      process.env.SOLOKPDF_REAL_DESKTOP === "1",
  );
}

export async function activateTestFrame(client: ControlClient): Promise<void> {
  if (!canActivateTestFrame())
    throw new Error("test frame activation requires hidden desktop, CI, or SOLOKPDF_REAL_DESKTOP=1");
  await client.request(ControlCommand.TestFocusState, ["activate"]);
  let state = "";
  for (let i = 0; i < 40; i++) {
    state = String((await client.request(ControlCommand.TestFocusState, []))[1]);
    if (/focus=(frame|canvas) active=frame/.test(state)) return;
    await sleep(50);
  }
  throw new Error(`test frame did not become active and focused: ${state}`);
}

export async function moveTestCursor(x: number, y: number, client = cursorClient): Promise<void> {
  if (IS_MAC || USE_NG) {
    if (!setCursorPos(x, y)) throw new Error("could not move cursor"); // desktop-input: cursor-fallback
    return;
  }
  if (!client) throw new Error("moveTestCursor needs a controlled app");
  const res = await client.request(ControlCommand.TestCursorPosition, [x, y]);
  if (res[0] !== x || res[1] !== y) throw new Error(`test cursor: ${res}`);
}

export async function clearTestCursor(): Promise<void> {
  if (!cursorClient || IS_MAC || USE_NG) return;
  await cursorClient.request(ControlCommand.TestCursorPosition);
}

// keep drain promises alive: `void new Response().text()` can be GC'd, the
// pipe fills, ASan's next stderr write kills the process, tests see EPIPE
const gStderrDrains = new Set<Promise<string>>();
const gStderrByProc = new WeakMap<Bun.Subprocess, Promise<string>>();

function drainStderr(proc: Bun.Subprocess): Promise<string> {
  const p = drainProcStderr(proc.stderr);
  gStderrDrains.add(p);
  gStderrByProc.set(proc, p);
  void p.finally(() => gStderrDrains.delete(p));
  return p;
}

export async function takeStderr(proc: Bun.Subprocess): Promise<string> {
  const p = gStderrByProc.get(proc);
  return p ? (await p).trim() : "";
}

// the process the current test launched last; its stderr is attached to a
// test failure. stderr only closes when the process exits, so a still-running
// app yields nothing rather than hanging the report.
let gLastProc: Bun.Subprocess | null = null;
const STDERR_GRACE_MS = 1500;
const STDERR_TAIL_CHARS = 4000;

async function lastProcStderrTail(): Promise<string> {
  if (!gLastProc) {
    return "";
  }
  const timeout = new Promise<string>((resolve) => setTimeout(() => resolve(""), STDERR_GRACE_MS));
  const s = await Promise.race([takeStderr(gLastProc), timeout]);
  return s.length > STDERR_TAIL_CHARS ? "..." + s.slice(-STDERR_TAIL_CHARS) : s;
}

setFailureContext(lastProcStderrTail);

export function beginSharedControlledSession(): void {
  // macOS has no WM_COPYDATA open, so each test launches its own process.
  if (IS_MAC) {
    return;
  }
  if (sharedSession || sharedSessionRequested) {
    throw new Error("a shared controlled session is already active");
  }
  sharedSessionRequested = true;
}

export async function endSharedControlledSession(): Promise<void> {
  sharedSessionRequested = false;
  if (sharedSession) {
    const session = sharedSession;
    sharedSession = null;
    await killAndWaitProcess(session.proc);
  }
}

export async function killAndWait(proc: Bun.Subprocess): Promise<void> {
  if (sharedSession?.proc === proc) {
    return;
  }
  await killAndWaitProcess(proc);
}

// ng's frame is gpui's window. Tests import this binding, so the assignment
// is visible to them.
export let FRAME_CLASS = USE_NG
  ? "GpuiSystemMonitor"
  : SETTINGS_FILE === "SolokPDF-settings.txt"
    ? "SOLOK_PDF_FRAME"
    : "SUMATRA_PDF_FRAME";
export const CANVAS_CLASS = "SUMATRA_PDF_CANVAS";

export function windowPosArgs(): string[] {
  const p = testWindowPos();
  return ["-window-pos", `${p.dx}x${p.dy}@${p.x}x${p.y}`];
}

// Launch SumatraPDF.exe with -for-testing: a fresh instance that won't
// interfere with a running SumatraPDF, doesn't restore the previous session
// (only opens files passed on the cmd-line) and doesn't save settings. Use
// proc.pid with waitForFrame() to get the window.
//
// By default the window opens on the right half of the work area. Pass { defaultWindowPos: true } in a test that is
// about the window's own size or state - fullscreen, maximized, minimized,
// restoring a remembered position - so the app picks the position itself.
export function launchSumatra(
  args: string[],
  opts?: { defaultWindowPos?: boolean; env?: Record<string, string> },
): Bun.Subprocess {
  const posArgs = opts?.defaultWindowPos || args.includes("-window-pos") ? [] : windowPosArgs();
  const proc = Bun.spawn([EXE, "-for-testing", ...posArgs, ...args], {
    stdout: "ignore",
    // ASan writes its report to stderr. "ignore" closes that pipe and the
    // next write kills the process.
    stderr: IS_MAC ? "pipe" : "ignore",
    env: opts?.env ? { ...process.env, ...opts.env } : undefined,
  });
  if (IS_MAC) {
    drainStderr(proc);
  }
  return proc;
}

// Launch with -dbg-control so the test can wait for render-idle (and other
// control commands) instead of sleeping. saveSettings: skip -for-testing when
// the test has to read back the settings file. env: extra environment variables.
export async function launchControlled(
  args: string[],
  opts?: {
    defaultWindowPos?: boolean;
    saveSettings?: boolean;
    env?: Record<string, string>;
    startupDiagnosticsDir?: string;
    controlTimeoutMs?: number;
  },
): Promise<{ proc: Bun.Subprocess; client: ControlClient; frame: number }> {
  // many tests post keys and clicks directly; a held modifier would chord them
  await ensureModifierKeysUp();
  if (sharedSession) {
    if (opts?.env) {
      throw new Error("a shared controlled session can't take env; register the test after the shared group");
    }
    const path = args[args.length - 1];
    if (!path || path.startsWith("-")) {
      throw new Error("shared controlled session needs a document path as its last argument");
    }
    const client = await ControlClient.connect(sharedSession.pipe);
    await client.request(ControlCommand.TestCursorPosition);
    // Cancel a gesture left by the prior test, or the next click only resets it.
    sendMessage(sharedSession.frame, WM_KEYDOWN, VK_ESCAPE, 0);
    sendMessage(sharedSession.frame, WM_COMMAND, cmdId("CmdDiscardChanges"), 0);
    const command = `[Open("${path}", 0, 1, 0)]`;
    if (!sendCopyDataW(sharedSession.frame, 0x44646557, command)) {
      throw new Error("could not open the next document in the shared SumatraPDF process");
    }
    await client.waitForRenderIdle();
    cursorClient = client;
    return { proc: sharedSession.proc, client, frame: sharedSession.frame };
  }
  const pipe = uniquePipeName();
  const posArgs = opts?.defaultWindowPos || args.includes("-window-pos") ? [] : windowPosArgs();
  const testing = opts?.saveSettings ? [] : ["-for-testing"];
  const diagDir = IS_WIN ? opts?.startupDiagnosticsDir : undefined;
  if (diagDir) mkdirSync(diagDir, { recursive: true });
  const logArgs = diagDir ? ["-log-to-file", join(diagDir, `${pipe}.log`)] : [];
  // drain stderr: ASan writes reports there, and with stderr:"ignore" those
  // writes hit a closed pipe and kill the process (EPIPE in the test client)
  const proc = Bun.spawn([EXE, ...testing, ...posArgs, "-dbg-control", pipe, ...logArgs, ...args], {
    stdout: "ignore",
    stderr: "pipe",
    env: opts?.env ? { ...process.env, ...opts.env } : undefined,
  });
  drainStderr(proc);
  gLastProc = proc;
  try {
    const client = await ControlClient.connect(pipe, opts?.controlTimeoutMs);
    // macOS has no HWND. The control socket is the ready signal; 1 stands in
    // for the frame so callers that only check it is non-zero keep going.
    const frame = IS_MAC ? 1 : await waitForFrame(proc.pid!);
    if (!frame) {
      client.close();
      throw new Error("SumatraPDF main window did not appear");
    }
    if (sharedSessionRequested) {
      sharedSession = { proc, pipe, frame };
    }
    cursorClient = client;
    return { proc, client, frame };
  } catch (e) {
    const exitCode = proc.exitCode;
    if (diagDir && exitCode === null) {
      try {
        await captureStartupFailure(proc.pid, pipe, diagDir);
      } catch (error) {
        console.error(`startup diagnostics failed: ${error}`);
      }
    }
    await killAndWaitProcess(proc);
    if (diagDir) {
      try {
        writeFileSync(join(diagDir, "stderr.txt"), await takeStderr(proc));
      } catch (error) {
        console.error(`saving startup stderr failed: ${error}`);
      }
    }
    if (exitCode !== null) throw new Error(`SumatraPDF exited with code ${exitCode}: ${e}`);
    throw e;
  }
}

export function sendCommandSync(hwnd: number, id: number): void {
  sendMessage(hwnd, WM_COMMAND, id, 0);
}

// Wait for a modal command to return while this process drives its dialog.
export async function sendCommandAsync(hwnd: number, id: number): Promise<void> {
  if (!IS_WIN) throw new Error("sendCommandAsync requires Windows");
  const api = JSON.stringify(new URL("./winapi.ts", import.meta.url).href);
  const code = `import { sendMessage, WM_COMMAND } from ${api};
    sendMessage(Number(process.argv[1]), WM_COMMAND, Number(process.argv[2]), 0);`;
  const sender = Bun.spawn([process.execPath, "-e", code, String(hwnd), String(id)], {
    stdout: "ignore",
    stderr: "pipe",
  });
  const stderr = await new Response(sender.stderr).text();
  if ((await sender.exited) !== 0) throw new Error(`Command ${id} failed: ${stderr}`);
}

export async function waitForTitle(frame: number, pred: (title: string) => boolean, timeoutMs = 8000): Promise<string> {
  const deadline = Date.now() + timeoutMs;
  let last = "";
  while (Date.now() < deadline) {
    last = getWindowText(frame);
    if (pred(last)) {
      return last;
    }
    await sleep(40);
  }
  throw new Error(`window title did not match in time (last: '${last}')`);
}

export async function waitForFocusClass(frame: number, className: string, timeoutMs = 5000): Promise<number> {
  const deadline = Date.now() + timeoutMs;
  while (Date.now() < deadline) {
    const hwnd = getFocusedHwnd(frame);
    if (hwnd && getClassName(hwnd) === className) {
      return hwnd;
    }
    await sleep(30);
  }
  throw new Error(`focus did not move to ${className}`);
}

// Wait for the app to exit by itself, which is also when it has finished
// writing its settings file. Exact, unlike sleeping "long enough" after
// CmdExit / WM_CLOSE. Returns false on timeout so the caller can report it
export async function waitForExit(proc: Bun.Subprocess, timeoutMs = 10000): Promise<boolean> {
  let exited = false;
  void proc.exited.then(() => {
    exited = true;
  });
  const deadline = Date.now() + timeoutMs;
  while (!exited && Date.now() < deadline) {
    await sleep(25);
  }
  return exited;
}

// Wait for the document to be on screen: the frame exists, the canvas has
// painted and the picture has stopped changing
export async function waitForDocument(pid: number, timeoutMs = 12000): Promise<number> {
  const frame = await waitForFrame(pid, timeoutMs);
  if (!frame) {
    return 0;
  }
  const canvas = findCanvas(frame);
  await waitForWindowIdle(canvas || frame);
  return frame;
}

// the main SUMATRA_PDF_FRAME window of a process (0 on timeout)
export function waitForFrame(pid: number, timeoutMs = 12000): Promise<number> {
  return waitForTopWindow(pid, FRAME_CLASS, timeoutMs);
}

export function openDocumentAsync(hwnd: number, path: string): bigint {
  const copyDataOpen = 0x4f70656e;
  const newWindow = Buffer.alloc(4);
  return sendCopyData(hwnd, copyDataOpen, Buffer.concat([newWindow, Buffer.from(path + "\0", "utf8")]));
}

// the document canvas (child of the frame)
export function findCanvas(frame: number): number {
  if (IS_MAC) {
    return frame;
  }
  // ng draws the page in the frame
  if (USE_NG) {
    return frame;
  }
  return findChildWindow(frame, CANVAS_CLASS);
}

export const OVERLAY_SCROLLBAR_CLASS = "SUMATRA_OVERLAY_SCROLLBAR";

// Children of the window they scroll (E97); older builds made top-level popups.
export function overlayScrollbarWindows(pid: number): number[] {
  const res: number[] = [];
  const visit = (hwnd: number): boolean => {
    if (getClassName(hwnd) === OVERLAY_SCROLLBAR_CLASS) res.push(hwnd);
    return true;
  };
  enumWindows((top) => {
    if (getWindowPid(top) !== pid) return true;
    visit(top);
    enumChildWindows(top, visit);
    return true;
  });
  return res;
}

// Sidebar trees have overlay scrollbars of the same class: keep those over the canvas.
export function canvasOverlayScrollbars(pid: number, canvas: number): number[] {
  const c = getWindowRect(canvas);
  return overlayScrollbarWindows(pid).filter((hwnd) => {
    const r = getWindowRect(hwnd);
    const x = (r.left + r.right) / 2;
    const y = (r.top + r.bottom) / 2;
    return r.right - r.left > 1 && x >= c.left && x < c.right && y >= c.top && y < c.bottom;
  });
}

export function findChildByClass(parent: number, className: string): number {
  const child = findChildWindow(parent, className);
  // ng draws the toolbar in the frame; there is no SUMATRA_VIRT_TOOLBAR child
  if (!child && USE_NG && className === "SUMATRA_VIRT_TOOLBAR") {
    return parent;
  }
  return child;
}

// the floating in-place form-field editor: a visible "Edit" child of the canvas
// that appears while editing a text/choice field. 0 if none is active.
// Must skip hidden children: the home-page search box is an Edit under the
// canvas even after a document is open.
export function findFormEditor(canvas: number): number {
  return findVisibleChildWindow(canvas, "Edit");
}

// poll until the form editor overlay appears (after clicking a text field)
export async function waitForFormEditor(canvas: number, timeoutMs = 1500): Promise<number> {
  const deadline = Date.now() + timeoutMs;
  while (Date.now() < deadline) {
    const h = findFormEditor(canvas);
    if (h) {
      return h;
    }
    await sleep(120);
  }
  return 0;
}

// Left-click at client (x,y) of hwnd. Sent synchronously, so the click is fully
// handled before returning, then we wait settleMs for any re-render.
//
// Give app cursor reads the click point before sending the button messages.
export async function clickAt(
  hwnd: number,
  x: number,
  y: number,
  settleMs = 350,
  extraMk = 0,
  client = cursorClient,
): Promise<void> {
  if (IS_MAC) {
    macClick(x, y, extraMk);
    await sleep(settleMs);
    return;
  }
  // the app also reads the live key state: a Ctrl stuck down mid-run (RDP)
  // turns a plain click into Ctrl+click
  await ensureModifierKeysUp();
  const screen = clientToScreen(hwnd, x, y);
  await moveTestCursor(screen.x, screen.y, client);
  // ng: one click, as on macOS, so no real move lands between down and up
  const target = ngInputTarget(hwnd);
  if (target) {
    macClick(x, y, extraMk, target);
  } else {
    const lp = packCoords(x, y);
    sendMessage(hwnd, WM_LBUTTONDOWN, MK_LBUTTON | extraMk, lp);
    sendMessage(hwnd, WM_LBUTTONUP, extraMk, lp);
  }

  await sleep(settleMs);
}

// The sidebar header's last button, the search toggle (ADR-032), in the
// panel's client coordinates; null while hidden.
export async function sidebarSearchButton(
  client: ControlClient,
): Promise<{ x: number; y: number; dx: number; dy: number } | null> {
  const raw = (await client.layout()).raw;
  const items = [
    ...raw.matchAll(/^layout path=sidebar\/0\/(\d+) kind=(\S+) visibility=(\d) rect=(-?\d+),(-?\d+),(\d+),(\d+)$/gm),
  ];
  const last = items.reduce<RegExpExecArray | null>((a, m) => (!a || +m[1]! > +a[1]! ? m : a), null);
  if (!last || last[2] !== "virtCtrlIconButton" || last[3] !== "0" || +last[6]! <= 0) return null;
  return { x: +last[4]!, y: +last[5]!, dx: +last[6]!, dy: +last[7]! };
}

// Clicks the Outline search toggle of frame's sidebar.
export async function toggleOutlineSearch(client: ControlClient, frame: number): Promise<void> {
  const tree = findVisibleChildWindow(frame, "SumatraVirtualBookmarksTree");
  const btn = await sidebarSearchButton(client);
  if (!tree || !btn) throw new Error("Outline search button not shown");
  const panel = getParentWindow(getParentWindow(tree));
  await clickAt(panel, btn.x + (btn.dx >> 1), btn.y + (btn.dy >> 1), 0, 0, client);
}

export async function openFavoritesSearch(client: ControlClient, tree: number): Promise<number> {
  const panel = getParentWindow(getParentWindow(tree));
  const visibleEdit = () => findVisibleChildWindow(panel, "Edit");
  const open = visibleEdit();
  if (open) return open;
  const btn = await pollUntil(() => sidebarSearchButton(client), Boolean, {
    error: "Favorites search button not shown",
  });
  if (!btn) throw new Error("Favorites search button not shown");
  await clickAt(panel, btn.x + (btn.dx >> 1), btn.y + (btn.dy >> 1), 0, 0, client);
  return await pollUntil(visibleEdit, Boolean, { error: "Favorites filter not shown" });
}

export async function clickCanvasAway(canvas: number): Promise<void> {
  const margin = 40;
  const rc = getClientRect(canvas);
  await clickAt(canvas, Math.max(1, rc.right - margin), Math.max(1, rc.bottom - margin), 0);
}

type ScreenRect = { left: number; top: number; right: number; bottom: number };

function rectHasPoint(r: ScreenRect, x: number, y: number): boolean {
  return x >= r.left && x < r.right && y >= r.top && y < r.bottom;
}

// Keep the app's cursor reads outside test windows, so hover cannot open a menu.
export async function parkCursorAway(avoid?: ScreenRect[]): Promise<boolean> {
  if (!avoid) {
    const p = testWindowPos();
    avoid = [{ left: p.x, top: p.y, right: p.x + p.dx, bottom: p.y + p.dy }];
  }
  const fr = avoid[0]!;
  const candidates = [
    { x: fr.left - 40, y: fr.top + 100 },
    { x: fr.right + 40, y: fr.top + 100 },
    { x: fr.left + 100, y: fr.bottom + 40 },
    { x: fr.left + 100, y: fr.top - 40 },
  ];
  for (const p of candidates) {
    await moveTestCursor(p.x, p.y);
    const at = IS_MAC || USE_NG ? getCursorPos() : p;
    if (!avoid.some((r) => rectHasPoint(r, at.x, at.y))) return true;
  }
  return false;
}

// Press a key (WM_KEYDOWN). Posted (not sent) so it flows through the app's
// PreTranslateMessage like real key input would (needed for canvas shortcuts /
// arrow keys; also fine for the form editor's Enter/Tab/Esc handling).
// a held Ctrl/Shift/Alt on the machine would turn this into a chord
export async function pressKey(hwnd: number, vk: number, settleMs = 250): Promise<void> {
  await ensureModifierKeysUp();
  postMessage(hwnd, WM_KEYDOWN, vk, 0);
  await sleep(settleMs);
}

export const pressEnter = (hwnd: number) => pressKey(hwnd, VK_RETURN, 400);
export const pressTab = (hwnd: number) => pressKey(hwnd, VK_TAB, 300);
export const pressEscape = (hwnd: number) => pressKey(hwnd, VK_ESCAPE, 250);

// Loads annotations as picking a tool does (no edit mode, ADR-031).
export async function prepareAnnotEditing(client: ControlClient): Promise<void> {
  await client.request(ControlCommand.TestMarkupAnnots, ["", 0, 0]);
}

// Type text into an input control (e.g. the form-field editor) via WM_SETTEXT,
// optionally committing with Enter. `control` is the edit hwnd itself.
export async function typeIntoInput(control: number, text: string, commit = true): Promise<void> {
  sendText(control, text);
  await sleep(150);
  if (commit) {
    await pressEnter(control);
  }
}

// Click a form text field at canvas-client (x,y) and type into the editor that
// pops up. Returns true if the editor appeared. Convenience for the common case.
export async function fillFormFieldAt(canvas: number, x: number, y: number, text: string): Promise<boolean> {
  await clickAt(canvas, x, y);
  const ed = await waitForFormEditor(canvas);
  if (!ed) {
    return false;
  }
  await typeIntoInput(ed, text);
  return true;
}

// Open hwnd's context menu by posting WM_CONTEXTMENU at screen (x,y). Posted
// (async) so we don't block on the modal menu; poll waitForContextMenu() after.
export function openContextMenu(hwnd: number, screenX: number, screenY: number): void {
  postMessage(hwnd, WM_CONTEXTMENU, hwnd, packCoords(screenX, screenY));
}

const MN_SELECTITEM = 0x01e5;

export function choosePopupCommand(popup: number, id: number): boolean {
  const menu = getPopupMenuHandle(popup);
  for (let i = 0; i < getMenuItemCount(menu); i++) {
    if (getMenuItemId(menu, i) === id) {
      postMessage(popup, MN_SELECTITEM, i, 0);
      postMessage(popup, WM_KEYDOWN, VK_RETURN, 0);
      return true;
    }
  }
  return false;
}

export async function openPopupSubmenu(popup: number, pos: number): Promise<number> {
  const submenu = getSubMenu(getPopupMenuHandle(popup), pos);
  if (!submenu) return 0;
  postMessage(popup, MN_SELECTITEM, pos, 0);
  postMessage(popup, WM_KEYDOWN, VK_RIGHT, 0);
  const deadline = Date.now() + 1500;
  while (Date.now() < deadline) {
    let result = 0;
    enumWindows((h) => {
      if (getClassName(h) === "#32768" && isWindowVisible(h) && getPopupMenuHandle(h) === submenu) {
        result = h;
        return false;
      }
      return true;
    });
    if (result) return result;
    await sleep(40);
  }
  return 0;
}

export async function popupForItem(popup: number, label: string): Promise<number> {
  const menu = getPopupMenuHandle(popup);
  for (let i = 0; i < getMenuItemCount(menu); i++) {
    const sub = getSubMenu(menu, i);
    if (!sub) continue;
    for (let j = 0; j < getMenuItemCount(sub); j++) {
      if (getMenuItemText(sub, j) === label) return openPopupSubmenu(popup, i);
    }
  }
  return popup;
}

export async function openSolokToolsMenu(frame: number, ...submenus: string[]): Promise<number> {
  const toolsButton = 50004;
  sendCommand(frame, toolsButton);
  let popup = await waitForContextMenu(550, frame);
  if (!popup) {
    // A second click just after dismissal toggles the menubar popup closed.
    sendCommand(frame, toolsButton);
    popup = await waitForContextMenu(3000, frame);
  }
  if (!popup) throw new Error("Tools menu did not open");
  for (const label of submenus) {
    const menu = getPopupMenuHandle(popup);
    const pos = Array.from({ length: getMenuItemCount(menu) }, (_, i) => i).find(
      (i) => getMenuItemText(menu, i) === label,
    );
    const child = pos === undefined ? 0 : await openPopupSubmenu(popup, pos);
    if (!child) {
      postMessage(popup, WM_KEYDOWN, VK_ESCAPE, 0);
      throw new Error(`Tools submenu did not open: ${label}`);
    }
    popup = child;
  }
  return popup;
}

export async function chooseSolokAnnotation(frame: number, command: string, ...submenus: string[]): Promise<void> {
  const popup = await openSolokToolsMenu(frame, "Annotations", ...submenus);
  if (!choosePopupCommand(popup, cmdId(command))) {
    postMessage(popup, WM_KEYDOWN, VK_ESCAPE, 0);
    throw new Error(`Tools > Annotations is missing ${command}`);
  }
}

// Wait for a popup menu window (#32768) to appear; returns its hwnd or 0.
export async function waitForContextMenu(timeoutMs = 1500, frame = 0): Promise<number> {
  const deadline = Date.now() + timeoutMs;
  const pid = frame ? getWindowPid(frame) : 0;
  while (Date.now() < deadline) {
    let menu = 0;
    enumWindows((h) => {
      if (getClassName(h) === "#32768" && isWindowVisible(h) && (!pid || getWindowPid(h) === pid)) {
        menu = h;
        return false;
      }
      return true;
    });
    if (menu) {
      return menu;
    }
    await sleep(80);
  }
  return 0;
}

// Send a WM_COMMAND (menu/command id) to a window (usually the frame).
export function sendCommand(hwnd: number, cmdId: number): void {
  postMessage(hwnd, WM_COMMAND, cmdId, 0);
}

// A one-finger vertical swipe from (x, y0) to (x, y1), in screen pixels: a
// touch pan, which Windows delivers as WM_GESTURE GID_PAN.
export async function touchSwipe(x: number, y0: number, y1: number, steps = 20, results?: boolean[]): Promise<boolean> {
  if (!injectTouch(x, y0, POINTER_FLAG_DOWN)) {
    results?.push(false);
    return false;
  }
  results?.push(true);
  for (let i = 1; i <= steps; i++) {
    await sleep(16);
    const ok = injectTouch(x, Math.round(y0 + ((y1 - y0) * i) / steps), POINTER_FLAG_UPDATE);
    results?.push(ok);
  }
  const ok = injectTouch(x, y1, POINTER_FLAG_UP);
  results?.push(ok);
  return ok;
}

// A dense pixel sample of the top `dy` rows of a window, straight from its
// window DC (so it covers the non-client caption row as well as the tab bar and
// toolbar children). Use it to assert that chrome repainted: capture once in a
// known-good state, again after the action, and compare — see tests/issue-5866.ts.
// winapi.ts enables DPI awareness when loaded.
export function topChromePixels(hwnd: number, dy: number): number[] {
  const r = getWindowRect(hwnd);
  const w = r.right - r.left;
  const px: number[] = [];
  withWindowDC(hwnd, () => {
    for (let x = 2; x < w - 2; x += 6) {
      px.push(...readWindowDCColumn(hwnd, x, 0, dy));
    }
  });
  return px;
}

// Count positions where both samples have a real COLORREF and they differ.
// GetPixel's CLR_INVALID (0xffffffff) is skipped: concurrent paint often makes
// a few samples fail even when the chrome is fine (issue #5866 false positive).
export function countDifferingPixels(a: number[], b: number[]): number {
  const CLR_INVALID = 0xffffffff;
  let n = 0;
  const len = Math.min(a.length, b.length);
  for (let i = 0; i < len; i++) {
    if (a[i] === CLR_INVALID || b[i] === CLR_INVALID) {
      continue;
    }
    if (a[i] !== b[i]) {
      n++;
    }
  }
  return n + Math.abs(a.length - b.length);
}

// How many distinct colors are painted down the middle of the canvas's native
// vertical scrollbar. The scrollbar lives in the canvas's non-client area, so
// this reads the window DC (what is on screen) rather than PrintWindow output.
//
// A drawn scrollbar has at least a track color and a thumb color, so >= 2. An
// unpainted one is a flat strip of a single color (issue #5850), which is how a
// missing WM_NCPAINT shows up. winapi.ts enables DPI awareness when loaded.
export function vScrollbarColorCount(canvas: number): number {
  const r = getWindowRect(canvas);
  const w = r.right - r.left;
  const h = r.bottom - r.top;
  const sbW = getSystemMetrics(SM_CXVSCROLL);
  const colors = readWindowDCColumn(canvas, w - Math.floor(sbW / 2), 0, h);
  return new Set(colors).size;
}

// Open hwnd's context menu at the center of its client area and read the whole
// menu tree (submenus included), then dismiss it. Returns [] if none appeared.
export async function readContextMenuTree(hwnd: number): Promise<MenuItem[]> {
  const cr = getClientRect(hwnd);
  const s = clientToScreen(hwnd, Math.floor(cr.right / 2), Math.floor(cr.bottom / 2));
  openContextMenu(hwnd, s.x, s.y);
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

// Depth-first search for a submenu by its label (exact, & already stripped).
export function findSubMenu(items: MenuItem[], label: string): MenuItem | null {
  for (const it of items) {
    if (it.items) {
      if (it.text === label) {
        return it;
      }
      const found = findSubMenu(it.items, label);
      if (found) {
        return found;
      }
    }
  }
  return null;
}

// The Command Palette window and where its keys go. orig: the focused Edit.
// ng: its gpui window takes the keys itself; set the query with paletteSetText.
export function findPalette(frame: number): { palette: number; edit: number } {
  if (USE_NG && !IS_MAC) {
    const palette = findNgPalette(frame);
    return { palette, edit: palette };
  }
  const edit = getFocusedHwnd(frame);
  if (!edit || getClassName(edit) !== "Edit") {
    return { palette: 0, edit: 0 };
  }
  if (USE_NG) {
    return { palette: findNgPalette(frame), edit };
  }
  const palette = getRootWindow(edit);
  return { palette: palette === frame ? 0 : palette, edit };
}

// The palette once it takes input, polled for up to timeoutMs. ng asks the
// control channel, which answers once its window is made.
export async function waitForPalette(
  client: ControlClient,
  frame: number,
  timeoutMs = 8000,
): Promise<{ palette: number; edit: number }> {
  const deadline = Date.now() + timeoutMs;
  for (;;) {
    const state = await client.request(ControlCommand.TestCommandPalette, []);
    let handles = findPalette(frame);
    if (!USE_NG && state[0] === 0) {
      const match = /hwnd=(?:0x)?([\da-f]+) edit=(?:0x)?([\da-f]+)/i.exec(String(state[1]));
      handles = { palette: parseInt(match?.[1] ?? "0", 16), edit: parseInt(match?.[2] ?? "0", 16) };
    }
    const ready = state[0] === 0 && handles.palette !== 0 && handles.edit !== 0;
    if (ready) {
      return handles;
    }
    if (Date.now() > deadline) {
      return { palette: 0, edit: 0 };
    }
    await sleep(50);
  }
}

// Replaces the palette's query. orig: WM_SETTEXT on its Edit; ng (and mac)
// through the control channel.
export async function paletteSetText(
  client: ControlClient,
  handles: { palette: number; edit: number },
  text: string,
): Promise<void> {
  if (!USE_NG) {
    sendText(handles.edit, text);
    return;
  }
  const res = await client.request(ControlCommand.TestInput, ["text", text]);
  if (res[0] !== 0) {
    throw new Error(`paletteSetText: ${String(res[1] ?? "")}`);
  }
}

export type PaletteState = {
  open: boolean;
  sel: number;
  items: number;
  querySel: [number, number];
  queryLen: number;
  cmd: number;
  rtl: number;
  thumb: number;
  page: number;
  rendered: number;
  annots: number;
  annotPage: number;
  annotsDone: number;
  settingHelp: number;
  selValue: string;
  selText: string;
  raw: string;
};

const closedPalette: PaletteState = {
  open: false,
  sel: -1,
  items: 0,
  querySel: [0, 0],
  queryLen: 0,
  cmd: 0,
  rtl: 0,
  thumb: 0,
  page: 0,
  rendered: 0,
  annots: 0,
  annotPage: 0,
  annotsDone: 0,
  settingHelp: 0,
  selValue: "",
  selText: "",
  raw: "",
};

// Parsed TestCommandPalette state; open is false (other fields zero) when closed.
export async function paletteState(client: ControlClient): Promise<PaletteState> {
  const res = await client.request(ControlCommand.TestCommandPalette, []);
  const out = String(res[1] ?? "").trim();
  if (res[0] === 2) {
    return { ...closedPalette, raw: out };
  }
  const qs = /querySel=(-?\d+),(-?\d+)/.exec(out);
  if (res[0] !== 0 || !qs) {
    throw new Error(`paletteState: TestCommandPalette failed: ${out}`);
  }
  const num = (name: string): number => Number(new RegExp(`\\b${name}=(-?\\d+)`).exec(out)?.[1] ?? 0);
  return {
    open: true,
    sel: num("sel"),
    items: num("items"),
    querySel: [+qs[1]!, +qs[2]!],
    queryLen: num("queryLen"),
    cmd: num("cmd"),
    rtl: num("rtl"),
    thumb: num("thumb"),
    page: num("page"),
    rendered: num("rendered"),
    annots: num("annots"),
    annotPage: num("annotPage"),
    annotsDone: num("annotsDone"),
    settingHelp: num("settingHelp"),
    selValue: /selValue=(.*?) selText=/.exec(out)?.[1] ?? "",
    selText: /selText=(.*)$/.exec(out)?.[1] ?? "",
    raw: out,
  };
}

// Opens the palette, types query and runs the item whose command is cmdName.
export async function paletteRun(client: ControlClient, frame: number, query: string, cmdName: string): Promise<void> {
  const tag = `paletteRun(${cmdName})`;
  sendCommand(frame, cmdId("CmdCommandPalette"));
  const handles = await waitForPalette(client, frame, 8_000 * SLOW_BUILD_FACTOR);
  if (!handles.palette || !handles.edit) throw new Error(`${tag}: palette did not open`);
  const focusDeadline = Date.now() + 8_000 * SLOW_BUILD_FACTOR;
  while (USE_NG && Date.now() < focusDeadline) {
    const raw = (await paletteState(client)).raw;
    if (!raw.includes("editFocus=") || raw.includes("editFocus=1")) {
      break;
    }
    await sleep(40);
  }
  // not paletteSetText: ng's "text" input goes to a lingering free-text editor first
  if (USE_NG) {
    await ngType(client, query);
  } else {
    await paletteSetText(client, handles, query);
  }

  const deadline = Date.now() + 3_000 * SLOW_BUILD_FACTOR;
  let st: PaletteState;
  for (;;) {
    st = await paletteState(client);
    if (st.open && st.queryLen === query.length) {
      break;
    }
    if (Date.now() > deadline) {
      throw new Error(`${tag}: palette did not filter\n${st.raw}`);
    }
    await sleep(40);
  }

  const want = cmdId(cmdName);
  for (let i = 0; i < st.items; i++) {
    st = await paletteState(client);
    if (st.open && st.cmd === want) {
      await paletteKey(client, handles, VK_RETURN);
      return;
    }
    await paletteKey(client, handles, VK_DOWN);
  }
  throw new Error(`${tag}: command was not in the filtered palette`);
}

async function paletteKey(client: ControlClient, handles: { edit: number }, vk: number): Promise<void> {
  if (USE_NG) {
    await ngKey(client, vk);
    return;
  }
  postMessage(handles.edit, WM_KEYDOWN, vk, 0);
  await sleep(80);
}

// ng's find box is a gpui input with no Edit. Drives it through TestFindUiState:
// action is "set", "caret", "enter" or "state". Returns the state text.
export async function ngFind(client: ControlClient, action: string, arg = ""): Promise<string> {
  const res = await client.request(ControlCommand.TestFindUiState, arg ? [action, arg] : [action]);
  if (res[0] !== 0) {
    throw new Error(`ngFind: ${action} failed: ${String(res[1] ?? "")}`);
  }
  return String(res[1] ?? "");
}

// ng: CmdFindFirst is posted, so poll until the find box shows
export async function waitFindOpen(client: ControlClient, timeoutMs = 4000): Promise<void> {
  const deadline = Date.now() + timeoutMs;
  let last = "";
  for (;;) {
    last = String((await client.request(ControlCommand.TestFindUiState, ["state"]))[1] ?? "");
    if (/compact=1/.test(last) || /floating=1/.test(last)) {
      return;
    }
    if (Date.now() > deadline) {
      throw new Error(`waitFindOpen: find bar did not open (${last})`);
    }
    await sleep(40);
  }
}

export type ToolWinInfo = { hwnd: number; owner: number; title: string; visible: boolean; mainEnabled: boolean };

// ng: one tool window from the TestToolWindow list, or null when it is not up
export async function ngToolWindow(client: ControlClient, name: string): Promise<ToolWinInfo | null> {
  const raw = String((await client.request(ControlCommand.TestToolWindow, ["list"]))[1] ?? "");
  for (const line of raw.split("\n")) {
    if (!line.startsWith(`${name} made=1 `)) {
      continue;
    }
    const num = (key: string) => Number(new RegExp(`${key}=(-?\\d+)`).exec(line)?.[1] ?? 0);
    return {
      hwnd: num("hwnd"),
      owner: num("owner"),
      title: /title='(.*)'/.exec(line)?.[1] ?? "",
      visible: num("visible") === 1,
      mainEnabled: num("mainEnabled") === 1,
    };
  }
  return null;
}

export type ToolWinOpts = { title?: string; before?: Set<number>; exclude?: number; timeoutMs?: number };

// Waits for a dialog / tool window. ng: the named tool window of the control
// channel. Orig: a new visible default-class window, optionally with a title.
// Returns its hwnd, or 0 on timeout.
export async function waitToolWindow(
  client: ControlClient,
  pid: number,
  name: string,
  opts: ToolWinOpts = {},
): Promise<number> {
  const deadline = Date.now() + (opts.timeoutMs ?? 5000) * SLOW_BUILD_FACTOR;
  for (;;) {
    let found = 0;
    if (USE_NG) {
      const tw = await ngToolWindow(client, name);
      found = tw && tw.visible && (!opts.title || tw.title === opts.title) ? tw.hwnd : 0;
    } else {
      enumWindows((hwnd) => {
        if (
          hwnd === opts.exclude ||
          opts.before?.has(hwnd) ||
          getWindowPid(hwnd) !== pid ||
          getClassName(hwnd) !== "SumatraWgDefaultWinClass" ||
          !isWindowVisible(hwnd) ||
          (opts.title && getWindowText(hwnd) !== opts.title)
        ) {
          return true;
        }
        found = hwnd;
        return false;
      });
    }
    if (found) {
      return found;
    }
    if (Date.now() > deadline) {
      return 0;
    }
    await sleep(40);
  }
}

// ng: the tool window is closed over the control channel. Orig: WM_CLOSE.
export async function closeToolWindow(client: ControlClient, name: string, hwnd: number): Promise<void> {
  if (USE_NG) {
    await client.request(ControlCommand.TestToolWindow, ["close", name]);
    return;
  }
  postMessage(hwnd, WM_CLOSE, 0, 0);
}

// ng's palette is the visible GPUI window the frame owns. Posted keys and
// pixel captures work on it.
function findNgPalette(frame: number): number {
  let found = 0;
  enumWindows((hwnd) => {
    if (getWindowOwner(hwnd) !== frame || !isWindowVisible(hwnd) || getClassName(hwnd) !== FRAME_CLASS) {
      return true;
    }
    const r = getWindowRect(hwnd);
    if (r.right - r.left < 100) {
      return true;
    }
    found = hwnd;
    return false;
  });
  return found;
}

// A posted, unmodified key press that doesn't wait for the app.
export function pressVKey(hwnd: number, vk: number): void {
  postMessage(hwnd, WM_KEYDOWN, vk, 0);
  postMessage(hwnd, WM_KEYUP, vk, 0);
}

export async function ngInput(client: ControlClient, args: (string | number)[]): Promise<void> {
  const res = await client.request(ControlCommand.TestInput, args);
  const raw = String(res[1] ?? "");
  if (res[0] !== 0 || !raw.startsWith("OK")) {
    throw new Error(`TestInput ${args.join(" ")} failed: ${raw}`);
  }
}

// ng has no window to post keys to: they go through TestInput.
export function ngKey(client: ControlClient, vk: number): Promise<void> {
  return ngInput(client, ["key", vk, 0]);
}

export async function ngType(client: ControlClient, text: string): Promise<void> {
  for (const ch of text) {
    await ngInput(client, ["char", ch.codePointAt(0)!]);
  }
}

type Pt = { x: number; y: number };

// Pixels in the placement-preview blue within 8px of the start-end box.
export function countPreviewBlue(shot: { w: number; h: number; data: Uint8Array } | null, start: Pt, end: Pt): number {
  if (!shot) {
    return 0;
  }
  const left = Math.max(0, Math.min(start.x, end.x) - 8);
  const right = Math.min(shot.w - 1, Math.max(start.x, end.x) + 8);
  const top = Math.max(0, Math.min(start.y, end.y) - 8);
  const bottom = Math.min(shot.h - 1, Math.max(start.y, end.y) + 8);
  let count = 0;
  for (let y = top; y <= bottom; y++) {
    for (let x = left; x <= right; x++) {
      const off = (y * shot.w + x) * 4;
      const b = shot.data[off]!;
      const g = shot.data[off + 1]!;
      const r = shot.data[off + 2]!;
      if (b > 150 && b > g + 50 && g > r + 30 && r < 80) {
        count++;
      }
    }
  }
  return count;
}

// A pixel of the filter-match underlay: the accent (yellow) tinted over the
// row, so it is lighter than the accent but still clearly short of blue.
export function isFilterMatchTint(r: number, g: number, b: number): boolean {
  return r > 225 && g > 200 && b < 215 && r - b > 35;
}

export type UiaElement = { type: string; name: string; state: string };

// The UI Automation elements under a window, as a screen reader sees them:
// control type, name, and the toggle state or value when there is one
export function uiaElements(hwnd: number): UiaElement[] {
  const script = `
    $ErrorActionPreference = 'Stop'
    Add-Type -AssemblyName UIAutomationClient,UIAutomationTypes
    $root = [System.Windows.Automation.AutomationElement]::FromHandle([IntPtr]${hwnd})
    $scope = [System.Windows.Automation.TreeScope]::Descendants
    $all = [System.Windows.Automation.Condition]::TrueCondition
    $tab = [char]9
    foreach ($e in $root.FindAll($scope, $all)) {
      $c = $e.Current
      $state = ''
      $p = $null
      if ($e.TryGetCurrentPattern([System.Windows.Automation.TogglePattern]::Pattern, [ref]$p)) {
        $state = [string]$p.Current.ToggleState
      } elseif ($e.TryGetCurrentPattern([System.Windows.Automation.ValuePattern]::Pattern, [ref]$p)) {
        $state = $p.Current.Value
      }
      $type = $c.ControlType.ProgrammaticName -replace '^ControlType\.', ''
      $type + $tab + $c.Name + $tab + $state
    }
  `;
  const result = Bun.spawnSync(["powershell.exe", "-NoProfile", "-NonInteractive", "-Command", script], {
    timeout: 30_000,
  });
  if (result.exitCode !== 0) throw new Error("UI Automation failed: " + result.stderr.toString());
  return result.stdout
    .toString()
    .split(/\r?\n/)
    .filter((line) => line.includes("\t"))
    .map((line) => {
      const [type = "", name = "", state = ""] = line.split("\t");
      return { type, name, state };
    });
}

// A native control's MSAA name (what UI Automation's proxy for it reports),
// e.g. an edit's name set with Dynamic Annotation
export function msaaName(hwnd: number): string {
  const script = `
    $ErrorActionPreference = 'Stop'
    Add-Type -ReferencedAssemblies Accessibility -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
public static class Msaa {
  [DllImport("oleacc.dll")]
  static extern int AccessibleObjectFromWindow(IntPtr hwnd, uint id, ref Guid iid,
    [MarshalAs(UnmanagedType.Interface)] out object acc);
  public static string Name(IntPtr hwnd) {
    Guid iid = new Guid("618736E0-3C3D-11CF-810C-00AA00389B71");
    object acc;
    if (AccessibleObjectFromWindow(hwnd, 0xFFFFFFFC, ref iid, out acc) != 0) return "";
    return ((Accessibility.IAccessible)acc).get_accName(0) ?? "";
  }
}
"@
    [Msaa]::Name([IntPtr]${hwnd})
  `;
  const result = Bun.spawnSync(["powershell.exe", "-NoProfile", "-NonInteractive", "-Command", script], {
    timeout: 30_000,
  });
  if (result.exitCode !== 0) throw new Error("MSAA failed: " + result.stderr.toString());
  return result.stdout.toString().trim();
}
