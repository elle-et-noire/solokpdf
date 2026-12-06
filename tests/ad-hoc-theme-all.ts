// Contact sheet of the control states in every built-in theme (ADR-026), for
// a person to look at: one app run steps through the themes and, per theme,
// captures Change Theme (focused selected row, primary and secondary buttons,
// a closed drop-down), its drop-down open (current and hovered rows), Save Tab
// Group (focused field, then a focused checked box) and the command palette
// (raised surface). Writes tests/tmp/theme-all/<nn>-<theme>.png.
import { readFileSync, rmSync, mkdirSync, writeFileSync } from "node:fs";
import { join, resolve } from "node:path";
import { deflateSync } from "node:zlib";
import { cmdId, makeTextPdf, pngChunk, pollUntil, runStandalone, tmpPath, writeAppdata } from "./util.ts";
import {
  clearTestCursor,
  clickAt,
  killAndWait,
  launchControlled,
  moveTestCursor,
  pressEscape,
  sendCommand,
  sendCommandSync,
  waitForPalette,
} from "./win-automation.ts";
import {
  captureWindowPixels,
  clientToScreen,
  enumChildWindows,
  enumWindows,
  getClassName,
  getClientRect,
  getWindowPid,
  getWindowText,
  isWindowVisible,
  postMessage,
  sendMessage,
  setProcessDpiAware,
  sleep,
  WM_CLOSE,
} from "./winapi.ts";

const CB_SHOWDROPDOWN = 0x014f;
const LB_GETCURSEL = 0x0188;
const LB_SETCURSEL = 0x0186;
const LB_GETCOUNT = 0x018b;
const WM_KEYDOWN = 0x0100;
const VK_TAB = 0x09;
const VK_DOWN = 0x28;
const WM_MOUSEMOVE = 0x0200;
// the gap between shots and the label band above them
const kGap = 8;

type Shot = { w: number; h: number; data: Uint8Array };

// the built-in theme names, in menu order
function themeNames(): string[] {
  const src = readFileSync(resolve(import.meta.dir, "../src/shared/Theme.cpp"), "utf8");
  const txt = src.slice(src.indexOf("themesTxt"), src.indexOf(')");'));
  return [...txt.matchAll(/^\s+Name = (.+)$/gm)].map((m) => m[1]!.trim());
}

function findTopWindow(pid: number, pred: (hwnd: number) => boolean): number {
  let found = 0;
  enumWindows((h) => {
    if (getWindowPid(h) !== pid || !isWindowVisible(h) || !pred(h)) return true;
    found = h;
    return false;
  });
  return found;
}

function findChild(parent: number, cls: string): number {
  let found = 0;
  enumChildWindows(parent, (h) => {
    if (getClassName(h) !== cls) return true;
    found = h;
    return false;
  });
  return found;
}

function capture(hwnd: number, what: string): Shot {
  const shot = hwnd ? captureWindowPixels(hwnd, "window") : null;
  if (!shot) throw new Error(`theme-all: could not capture ${what}`);
  return shot;
}

// shots side by side on a gray band, BGRA in, RGB PNG out
function writeRow(path: string, shots: Shot[]): void {
  const w = shots.reduce((n, s) => n + s.w + kGap, kGap);
  const h = Math.max(...shots.map((s) => s.h)) + 2 * kGap;
  const stride = w * 3 + 1;
  const raw = Buffer.alloc(stride * h, 0x80);
  for (let y = 0; y < h; y++) raw[y * stride] = 0;
  let x0 = kGap;
  for (const s of shots) {
    for (let y = 0; y < s.h; y++) {
      for (let x = 0; x < s.w; x++) {
        const src = (y * s.w + x) * 4;
        const dst = (y + kGap) * stride + 1 + (x0 + x) * 3;
        raw[dst] = s.data[src + 2]!;
        raw[dst + 1] = s.data[src + 1]!;
        raw[dst + 2] = s.data[src]!;
      }
    }
    x0 += s.w + kGap;
  }
  const ihdr = Buffer.alloc(13);
  ihdr.writeUInt32BE(w, 0);
  ihdr.writeUInt32BE(h, 4);
  ihdr[8] = 8;
  ihdr[9] = 2;
  const png = Buffer.concat([
    Buffer.from("89504e470d0a1a0a", "hex"),
    pngChunk("IHDR", ihdr),
    pngChunk("IDAT", deflateSync(raw)),
    pngChunk("IEND", Buffer.alloc(0)),
  ]);
  writeFileSync(path, png);
}

async function waitDialog(pid: number, title: string): Promise<number> {
  return pollUntil(
    () => findTopWindow(pid, (h) => getWindowText(h) === title),
    (h) => h !== 0,
    { error: `theme-all: no "${title}" dialog` },
  );
}

async function closeDialog(pid: number, dlg: number): Promise<void> {
  postMessage(dlg, WM_CLOSE, 0, 0);
  await pollUntil(
    () => isWindowVisible(dlg) && getWindowPid(dlg) === pid,
    (open) => !open,
    { error: "theme-all: a dialog did not close" },
  );
}

// Change Theme as it opens, then with Tab on its buttons, then its drop-down open
async function changeTheme(pid: number, frame: number): Promise<Shot[]> {
  sendCommand(frame, cmdId("CmdChangeTheme"));
  const dlg = await waitDialog(pid, "Change Theme");
  await sleep(300);
  const shots = [capture(dlg, "Change Theme")];

  const combo = findChild(dlg, "ComboBox");
  sendMessage(combo, CB_SHOWDROPDOWN, 1, 0);
  const list = await pollUntil(
    () => findTopWindow(pid, (h) => getClassName(h) === "ComboLBox"),
    (h) => h !== 0,
    { error: "theme-all: the drop-down did not open" },
  );
  // the mouse over the row after the current one makes it the hot row
  const count = Number(sendMessage(list, LB_GETCOUNT, 0, 0));
  const cur = Number(sendMessage(list, LB_GETCURSEL, 0, 0));
  const rc = getClientRect(list);
  const rowDy = (rc.bottom - rc.top) / count;
  const y = Math.floor((((cur + 1) % count) + 0.5) * rowDy);
  const pt = clientToScreen(list, 10, y);
  await moveTestCursor(pt.x, pt.y);
  postMessage(list, WM_MOUSEMOVE, 0, (y << 16) | 10);
  await sleep(200);
  shots.push(capture(list, "drop-down list"));
  // back on the current row, so closing keeps the value
  sendMessage(list, LB_SETCURSEL, cur, 0);
  sendMessage(combo, CB_SHOWDROPDOWN, 0, 0);
  await clearTestCursor();
  await sleep(100);

  // Tab to the buttons: the focused one shows the ring, Cancel then Change
  for (const which of ["Cancel", "Change"]) {
    postMessage(dlg, WM_KEYDOWN, VK_TAB, 0);
    if (which === "Cancel") postMessage(dlg, WM_KEYDOWN, VK_TAB, 0);
    await sleep(250);
    shots.push(capture(dlg, `Change Theme ${which}`));
  }
  await closeDialog(pid, dlg);
  return shots;
}

// Save Tab Group: the name field has the focus; then its check box, clicked
async function saveTabGroup(pid: number, frame: number): Promise<Shot[]> {
  sendCommand(frame, cmdId("CmdTabGroupSave"));
  const dlg = await waitDialog(pid, "Save Tab Group");
  await sleep(300);
  const shots = [capture(dlg, "Save Tab Group")];
  const box = findChild(dlg, "Button");
  if (box) {
    const rc = getClientRect(box);
    await clickAt(box, 8, Math.floor((rc.bottom - rc.top) / 2), 250);
    shots.push(capture(dlg, "Save Tab Group check box"));
  }
  await closeDialog(pid, dlg);
  return shots;
}

export async function testit(): Promise<void> {
  setProcessDpiAware();
  const outDir = tmpPath("theme-all");
  rmSync(outDir, { recursive: true, force: true });
  mkdirSync(outDir, { recursive: true });
  const pdf = join(outDir, "page.pdf");
  writeFileSync(pdf, makeTextPdf("Theme contact sheet"), "latin1");
  const names = themeNames();
  if (names.length < 2) throw new Error("theme-all: no themes found in Theme.cpp");

  const dir = writeAppdata("theme-all-appdata", "UiLanguage = en\nCheckForUpdates = false\nTheme = Light\n");
  const { proc, client, frame } = await launchControlled(["-appdata", dir, pdf]);
  const pid = proc.pid!;
  try {
    await client.setNotificationsEnabled(false);
    await client.waitForRenderIdle(30000);
    for (let i = 0; i < names.length; i++) {
      if (i > 0) sendCommandSync(frame, cmdId("CmdNextTheme"));
      await sleep(300);
      const shots = await changeTheme(pid, frame);
      shots.push(...(await saveTabGroup(pid, frame)));

      sendCommand(frame, cmdId("CmdCommandPalette"));
      const palette = await waitForPalette(client, frame);
      // Down selects a row, the mouse hovers one further down
      postMessage(palette.edit, WM_KEYDOWN, VK_DOWN, 0);
      const hover = clientToScreen(palette.palette, 200, 300);
      await moveTestCursor(hover.x, hover.y);
      postMessage(palette.palette, WM_MOUSEMOVE, 0, (300 << 16) | 200);
      await sleep(250);
      shots.push(capture(palette.palette, "command palette"));
      await clearTestCursor();
      await pressEscape(palette.edit);

      const file = join(outDir, `${String(i).padStart(2, "0")}-${names[i]!.replace(/ /g, "-")}.png`);
      writeRow(file, shots);
      console.log(file);
    }
    await client.quit();
    await proc.exited;
  } catch (e) {
    await killAndWait(proc);
    throw e;
  }
}

if (import.meta.main) await runStandalone(testit);
