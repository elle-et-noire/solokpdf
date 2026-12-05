// A monitor scale change restyles a window's chrome buttons and fields: at
// 150% they are 1.5x their 100% size, padding included. Save Image, Translate
// and the manual have their own WM_DPICHANGED handlers; Zoom, Page Grid,
// Restricted Use, Measure and Merge use the one every dialog shares; Merge's
// cells and thumbnails grow too. The change is delivered with
// TestDpi "window", as Windows sends it. After each change every field's frame
// spans its whole width and an unfocused editable drop-down shows no selection.
//
// Run: bun tests/dialog-dpi-restyle.ts [--no-build]

import { mkdirSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { ControlClient, ControlCommand } from "./control.ts";
import { cmdId, makePng, makeTextPdf, pollUntil, runStandalone, tmpPath, USE_NG, writeAppdata } from "./util.ts";
import { killAndWait, launchControlled, sendCommand } from "./win-automation.ts";
import {
  captureWindowPixels,
  captureWindowToPng,
  enumChildWindows,
  enumWindows,
  ES_MULTILINE,
  getClassName,
  getFocusedHwnd,
  getParentWindow,
  getWorkArea,
  GWL_STYLE,
  getWindowLong,
  getWindowPid,
  getWindowRect,
  isWindowVisible,
  moveWindow,
  postMessage,
  type Rect,
  sendMessage,
  WM_CLOSE,
  WM_COMMAND,
} from "./winapi.ts";

const kLowDpi = 96;
const kHighDpi = 144;
// rounding of the font's line and the scaled padding
const kSlackPx = 2;
// a label's hinted advance grows a few percent short of the ratio at small sizes
const kTextWidthSlack = 0.04;
const EM_GETSEL = 0x00b0;
// a frame's edge and focus ring (DIP), and its rounded corners and scroll mark
const kEdgeDip = 1;
const kRingDip = 2;
const kCornerPx = 16;
const kColorSlack = 8;
const kPaintWaitMs = 3000;

type Sizes = {
  buttons: Map<string, { dx: number; dy: number }>;
  fields: number[];
  rects: Rect[];
  // the first drawn control of each kind asked for: its height
  kinds: Map<string, number>;
};

// the change, then the controls whose frame wasn't repainted for their new size
async function deliverDpi(client: ControlClient, hwnd: number, dpi: number): Promise<string[]> {
  const [code, raw] = await client.request(ControlCommand.TestDpi, ["window", hwnd, dpi]);
  if (code !== 0) throw new Error(`TestDpi window ${hwnd} ${dpi} failed: ${String(raw).trim()}`);
  return String(raw)
    .split("\n")
    .filter((l) => l.startsWith("stale "));
}

// the window's drawn buttons by label, its fields' and drop-downs' heights,
// and the heights of the drawn controls of `kinds`
async function measure(client: ControlClient, hwnd: number, kinds: string[]): Promise<Sizes> {
  const buttons = new Map<string, { dx: number; dy: number }>();
  const kindDy = new Map<string, number>();
  for (const c of await client.virtTree(getClassName(hwnd))) {
    if (c.hwnd !== hwnd) continue;
    if (kinds.includes(c.kind) && !kindDy.has(c.kind)) kindDy.set(c.kind, c.rect.dy);
    if (!c.kind.toLowerCase().includes("button") || !c.text) continue;
    buttons.set(c.text, { dx: c.rect.dx, dy: c.rect.dy });
  }
  const fields: number[] = [];
  const rects: Rect[] = [];
  enumChildWindows(hwnd, (h) => {
    const cls = getClassName(h);
    const inCombo = getClassName(getParentWindow(h)) === "ComboBox";
    if ((cls === "Edit" || cls === "ComboBox") && isWindowVisible(h) && !inCombo) {
      const r = getWindowRect(h);
      fields.push(r.bottom - r.top);
      rects.push(r);
    }
    return true;
  });
  return { buttons, fields, rects, kinds: kindDy };
}

// The first column where a field's top or bottom edge differs from its middle
// column, or -1: a frame left at an old size stops short of the field's width.
// Only on the screen: a window DC is clipped off it, until moved there
function frameGapAt(pix: { w: number; data: Uint8Array }, win: Rect, f: Rect, dpi: number): number {
  const left = f.left - win.left;
  const top = f.top - win.top;
  const rows: number[] = [];
  // a tight drop-down's descenders come close to its edge at 100%
  const edgeRows = kEdgeDip + Math.floor((kRingDip * dpi) / kLowDpi);
  for (let i = 0; i < edgeRows; i++) rows.push(top + i, f.bottom - win.top - 1 - i);
  const x0 = left + kCornerPx;
  const x1 = Math.min(f.right, getWorkArea().right) - win.left - kCornerPx;
  const mid = (x0 + x1) >> 1;
  for (let x = x0; x < x1; x++) {
    for (const y of rows) {
      const a = (y * pix.w + x) * 4;
      const b = (y * pix.w + mid) * 4;
      for (let c = 0; c < 3; c++) {
        if (Math.abs(pix.data[a + c]! - pix.data[b + c]!) > kColorSlack) return x - left;
      }
    }
  }
  return -1;
}

// every field's frame drawn along its full width, once the window has painted
async function checkFrames(hwnd: number, what: string, dpi: number, rects: Rect[], failures: string[]): Promise<void> {
  let gaps: string[] = [];
  const deadline = Date.now() + kPaintWaitMs;
  do {
    const pix = captureWindowPixels(hwnd, "window");
    if (!pix) throw new Error(`${what}: no capture`);
    const win = getWindowRect(hwnd);
    gaps = [];
    rects.forEach((f, i) => {
      const x = frameGapAt(pix, win, f, dpi);
      if (x >= 0) gaps.push(`${what} field ${i}: frame stops at x=${x} of ${f.right - f.left}`);
    });
    if (gaps.length === 0) return;
    await Bun.sleep(100);
  } while (Date.now() < deadline);
  failures.push(...gaps);
}

// An editable drop-down's edit without the focus has nothing selected: its
// selection shows even then (ES_NOHIDESEL)
function checkComboSelection(hwnd: number, what: string, failures: string[]): void {
  const focus = getFocusedHwnd(hwnd);
  enumChildWindows(hwnd, (h) => {
    if (getClassName(h) !== "Edit" || getClassName(getParentWindow(h)) !== "ComboBox" || h === focus) return true;
    const sel = Number(sendMessage(h, EM_GETSEL, 0, 0));
    const start = sel & 0xffff;
    const end = sel >>> 16;
    if (start !== end) failures.push(`${what}: unfocused drop-down shows selection ${start}-${end}`);
    return true;
  });
}

// What a DPI change must leave: frames painted for the fields' new sizes as
// soon as the window has painted (`stale`: the app checks before a later
// repaint can hide one), drawn along their full width, and no stray selection
async function checkAfterChange(
  hwnd: number,
  what: string,
  dpi: number,
  stale: string[],
  s: Sizes,
  failures: string[],
): Promise<void> {
  for (const line of stale) failures.push(`${what}: ${line}`);
  await checkFrames(hwnd, what, dpi, s.rects, failures);
  checkComboSelection(hwnd, what, failures);
}

// what didn't grow by the ratio, less `slack` of it, one line each
function grew(what: string, low: number, high: number, failures: string[], slack = 0): void {
  const scaled = (low * kHighDpi) / kLowDpi;
  const want = Math.round(scaled - scaled * slack) - kSlackPx;
  if (high < want) failures.push(`${what}: ${low} at 100% -> ${high} at 150%, want >= ${want}`);
}

// 100% then 150%: every button and field, and the first control of each of
// `kinds`, grows by the ratio
async function checkRestyle(
  client: ControlClient,
  hwnd: number,
  name: string,
  dir: string,
  failures: string[],
  kinds: string[] = [],
): Promise<void> {
  const before = failures.length;
  // at the screen's corner, so the screenshots show it whole
  const wa = getWorkArea();
  const r = getWindowRect(hwnd);
  moveWindow(hwnd, wa.left, wa.top, r.right - r.left, r.bottom - r.top);
  const staleLow = await deliverDpi(client, hwnd, kLowDpi);
  const low = await measure(client, hwnd, kinds);
  await checkAfterChange(hwnd, `${name} 100%`, kLowDpi, staleLow, low, failures);
  captureWindowToPng(hwnd, join(dir, `${name}-100.png`));
  const staleHigh = await deliverDpi(client, hwnd, kHighDpi);
  const high = await measure(client, hwnd, kinds);
  await checkAfterChange(hwnd, `${name} 150%`, kHighDpi, staleHigh, high, failures);
  captureWindowToPng(hwnd, join(dir, `${name}-150.png`));
  if (low.buttons.size === 0) failures.push(`${name}: no buttons found`);
  for (const [text, b] of low.buttons) {
    const h = high.buttons.get(text) ?? { dx: 0, dy: 0 };
    grew(`${name} button '${text}' width`, b.dx, h.dx, failures, kTextWidthSlack);
    grew(`${name} button '${text}' height`, b.dy, h.dy, failures);
  }
  if (low.fields.length !== high.fields.length) {
    failures.push(`${name}: fields ${low.fields} at 100%, ${high.fields} at 150%`);
  }
  low.fields.forEach((dy, i) => grew(`${name} field ${i} height`, dy, high.fields[i] ?? 0, failures));
  for (const k of kinds) grew(`${name} ${k} height`, low.kinds.get(k) ?? 0, high.kinds.get(k) ?? 0, failures);
  const ok = failures.length === before ? "OK" : "FAILED";
  console.log(`dialog-dpi-restyle: ${name} ${ok} (${low.buttons.size} buttons, ${low.fields.length} fields)`);
}

// PDF Script's argument fields, one per row
function scriptArgFields(hwnd: number): number[] {
  const heights: number[] = [];
  enumChildWindows(hwnd, (h) => {
    const multiLine = (getWindowLong(h, GWL_STYLE) & ES_MULTILINE) !== 0;
    if (getClassName(h) === "Edit" && isWindowVisible(h) && !multiLine) {
      const r = getWindowRect(h);
      heights.push(r.bottom - r.top);
    }
    return true;
  });
  return heights;
}

// PDF Script adds an argument row after each change: it is as tall as the
// rows the change rescaled, its font being the dialog's kept one
async function checkScriptRows(client: ControlClient, hwnd: number, dir: string, failures: string[]): Promise<void> {
  const addRow = async () => {
    const [code, raw] = await client.request(ControlCommand.TestPdfScript, ["add", -1]);
    if (code !== 0) throw new Error(`TestPdfScript add: ${String(raw)}`);
  };
  await addRow();
  for (const dpi of [kLowDpi, kHighDpi]) {
    const what = `pdf-script ${Math.round((dpi * 100) / kLowDpi)}%`;
    for (const line of await deliverDpi(client, hwnd, dpi)) failures.push(`${what}: ${line}`);
    await addRow();
    const heights = scriptArgFields(hwnd);
    if (heights.length < 2 || new Set(heights).size !== 1) {
      failures.push(`${what}: argument rows ${heights.join(", ")} px tall, want all alike`);
    }
  }
  captureWindowToPng(hwnd, join(dir, "pdf-script-150.png"));
  console.log(`dialog-dpi-restyle: pdf-script rows ${scriptArgFields(hwnd).join(", ")} px`);
  postMessage(hwnd, WM_CLOSE, 0, 0);
  await pollUntil(() => !isWindowVisible(hwnd), Boolean, { error: "pdf-script did not close" });
}

type MergeState = { hwnd: number; cell: { dx: number; dy: number }; thumb: { dx: number; dy: number } };

// Merge's window, its first cell and the first page's rendered thumbnail (0x0 until it is)
async function mergeState(client: ControlClient, action = ""): Promise<MergeState> {
  const [code, raw] = await client.request(ControlCommand.TestMergePdf, [action, "", 0]);
  const s = String(raw);
  const m = /hwnd=(\d+) .* rects=\d+:-?\d+,-?\d+,(\d+),(\d+):\S* thumb=(\d+)x(\d+)/.exec(s);
  if (code !== 0 || !m) throw new Error(`TestMergePdf ${action}: ${s}`);
  return { hwnd: +m[1]!, cell: { dx: +m[2]!, dy: +m[3]! }, thumb: { dx: +m[4]!, dy: +m[5]! } };
}

// Merge's cells grow by the ratio, and its thumbnails are rendered again for them
async function checkMergeGrid(client: ControlClient, hwnd: number, dir: string, failures: string[]): Promise<void> {
  const settle = async (dpi: number): Promise<MergeState> => {
    for (const line of await deliverDpi(client, hwnd, dpi)) failures.push(`merge ${dpi}: ${line}`);
    const cellDx = (await mergeState(client)).cell.dx;
    // a thumbnail as wide as the cell, or (a tall page) as tall
    return await pollUntil(
      () => mergeState(client),
      (st) => st.thumb.dx >= cellDx - kSlackPx || st.thumb.dy >= st.cell.dy - kSlackPx,
      { error: `merge ${dpi}: no thumbnail for the cell` },
    ).catch(() => mergeState(client));
  };
  const low = await settle(kLowDpi);
  const high = await settle(kHighDpi);
  captureWindowToPng(hwnd, join(dir, "merge-150.png"));
  grew("merge cell width", low.cell.dx, high.cell.dx, failures);
  grew("merge cell height", low.cell.dy, high.cell.dy, failures);
  grew("merge thumbnail width", low.thumb.dx, high.thumb.dx, failures);
  grew("merge thumbnail height", low.thumb.dy, high.thumb.dy, failures);
  const c = (st: MergeState) => `cell ${st.cell.dx}x${st.cell.dy} thumb ${st.thumb.dx}x${st.thumb.dy}`;
  console.log(`dialog-dpi-restyle: merge ${c(low)} at 100%, ${c(high)} at 150%`);
}

// the visible window the command opened: a tool window, or Save Image's own class
async function openTool(pid: number, frame: number, cmd: string): Promise<number> {
  const before = new Set<number>();
  enumWindows((h) => (before.add(h), true));
  sendCommand(frame, cmdId(cmd));
  const classes = ["SumatraWgDefaultWinClass", "SUMATRA_PDF_IMAGE_EDIT"];
  return await pollUntil(
    () => {
      let found = 0;
      enumWindows((h) => {
        const fresh = !before.has(h) && getWindowPid(h) === pid && isWindowVisible(h);
        if (fresh && classes.includes(getClassName(h))) found = h;
        return !found;
      });
      return found;
    },
    Boolean,
    { error: `${cmd} opened no window` },
  );
}

export async function testit(): Promise<void> {
  if (USE_NG) {
    console.log("SKIP dialog-dpi-restyle: ng has its own dialogs");
    return;
  }
  const appdata = writeAppdata("dialog-dpi-restyle", "RestoreSession = false\nCheckForUpdates = false\n");
  const dir = tmpPath("theme-unify5");
  mkdirSync(dir, { recursive: true });
  const pdf = join(appdata, "doc.pdf");
  writeFileSync(pdf, makeTextPdf("hello translation window"));
  const png = join(appdata, "image.png");
  writeFileSync(png, makePng(64, 48, [40, 120, 200]));

  const { proc, client, frame } = await launchControlled(["-appdata", appdata, pdf, png]);
  const pid = proc.pid!;
  const failures: string[] = [];
  try {
    await client.waitForRenderIdle();

    // Save Image: the image tab is the current one
    const save = await openTool(pid, frame, "CmdSaveImage");
    await checkRestyle(client, save, "save-image", dir, failures);
    postMessage(save, WM_CLOSE, 0, 0);

    // Translate: a selection on the PDF tab
    await client.selectTab(0);
    await client.waitForRenderIdle();
    sendMessage(frame, WM_COMMAND, BigInt(cmdId("CmdSelectTextViaKeyboard")), 0n);
    for (let i = 0; i < 3; i++) sendMessage(frame, WM_COMMAND, BigInt(cmdId("CmdExtendSelectionWordRight")), 0n);
    const translate = await openTool(pid, frame, "CmdTranslateSelection");
    await checkRestyle(client, translate, "translate", dir, failures);
    postMessage(translate, WM_CLOSE, 0, 0);

    // the dialogs sharing the layout's DPI handler. Restricted Use's and
    // Measure's buttons aren't NewDlgButton's; Restricted Use's list and note
    // keep fonts of their own
    for (const [cmd, name, kinds] of [
      ["CmdZoomCustom", "zoom", []],
      ["CmdConfigurePageGrid", "page-grid", []],
      ["CmdConfigureRestrictedUse", "restricted-use", ["virtCtrlListBox", "virtRichText"]],
      ["CmdMeasure", "measure", []],
    ] as const) {
      const dlg = await openTool(pid, frame, cmd);
      await checkRestyle(client, dlg, name, dir, failures, [...kinds]);
      postMessage(dlg, WM_CLOSE, 0, 0);
      await pollUntil(() => !isWindowVisible(dlg), Boolean, { error: `${name} did not close` });
    }

    await checkScriptRows(client, await openTool(pid, frame, "CmdRunPDFScript"), dir, failures);

    // Merge: its buttons, then its grid of the PDF tab's pages
    const merge = (await mergeState(client, "open")).hwnd;
    await checkRestyle(client, merge, "merge", dir, failures);
    await checkMergeGrid(client, merge, dir, failures);
    await mergeState(client, "close").catch(() => undefined);

    // the manual's window: the manual needs the website's docs, so on a blank page
    const [code, raw] = await client.request(ControlCommand.TestDpi, ["browser"]);
    const manual = Number(/hwnd=(-?\d+)/.exec(String(raw))?.[1] ?? 0);
    if (code !== 0 || !manual) {
      console.log("SKIP dialog-dpi-restyle: the manual's window needs WebView2");
    } else {
      await checkRestyle(client, manual, "manual", dir, failures);
    }
    if (failures.length > 0) throw new Error(`dialog-dpi-restyle:\n${failures.join("\n")}`);
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
