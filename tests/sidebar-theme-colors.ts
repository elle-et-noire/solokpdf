// The sidebar keeps the canvas color after a theme switch (T). darkmodelib
// recolored the tree with its own colors after we had set ours. ADR-028: the
// toolbar, both trees, the sidebar's splitter, the selected tab and the
// bookmarks tree's scrollbar track take the canvas color, and no line sets
// the toolbar or the signature bar off from the document. With the toolbar
// hidden the selected tab takes the signature bar's warning color.
// Bookmark page numbers take the muted text color, not the titles' (ADR-024).
//
// Run: bun tests/sidebar-theme-colors.ts [--no-build]

import { mkdirSync, rmSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { makeCert, writeEutlCache, writeSignedPdf } from "./pki-chain";
import { assemblePdf, cmdId, runStandalone, SETTINGS_FILE, tmpPath, USE_NG, pollUntil } from "./util";
import { findSidebarTree } from "./sidebar-tree";
import { killAndWait, launchControlled, overlayScrollbarWindows } from "./win-automation";
import {
  captureWindowPixels,
  enumChildWindows,
  findChildWindow,
  getClassName,
  getClientRect,
  getParentWindow,
  getWindowRect,
  isWindowVisible,
  readWindowDCRow,
  sendMessage,
  sleep,
  WM_COMMAND,
} from "./winapi";

const kThemeSwitches = 3;
// enough bookmarks for the tree to scroll; past the first they point at page 2,
// so the current-page highlight stays on the first row
const kSections = 40;

function makePdf(): string {
  const first = 6;
  const last = first + kSections;
  const sections = Array.from({ length: kSections }, (_, i) => {
    const id = first + 1 + i;
    const next = i + 1 < kSections ? ` /Next ${id + 1} 0 R` : "";
    return `<< /Title (Section ${i + 1}) /Parent 5 0 R /Prev ${id - 1} 0 R${next} /Dest [4 0 R /Fit] >>`;
  });
  return assemblePdf([
    "<< /Type /Catalog /Pages 2 0 R /Outlines 5 0 R >>",
    "<< /Type /Pages /Kids [3 0 R 4 0 R] /Count 2 >>",
    "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 300 400] >>",
    "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 300 400] >>",
    `<< /Type /Outlines /First ${first} 0 R /Last ${last} 0 R /Count ${kSections + 1} >>`,
    `<< /Title (Chapter one) /Parent 5 0 R /Next ${first + 1} 0 R /Dest [3 0 R /Fit] >>`,
    ...sections,
  ]);
}

// a COLORREF (0x00bbggrr) as #rrggbb
const hex = (c: number) =>
  "#" + [c & 0xff, (c >> 8) & 0xff, (c >> 16) & 0xff].map((v) => v.toString(16).padStart(2, "0")).join("");

// the empty tree below its rows and the canvas below the page
function sample(tree: number, canvas: number): [number, number] {
  const tr = getClientRect(tree);
  const cr = getClientRect(canvas);
  if (tr.right <= 10 || tr.bottom < 5 || cr.right <= 3 || cr.bottom < 5) {
    throw new Error("sidebar-theme-colors: sample outside client area");
  }
  const t = readWindowDCRow(tree, 10, tr.bottom - 5, 1)[0];
  const c = readWindowDCRow(canvas, 3, cr.bottom - 5, 1)[0];
  if (t === undefined || c === undefined || t === 0xffffffff || c === 0xffffffff) {
    throw new Error("sidebar-theme-colors: pixel read failed");
  }
  return [t, c];
}

// polls until both match; returns the last sample
async function waitSame(tree: number, other: number): Promise<[number, number]> {
  let s = sample(tree, other);
  for (let i = 0; i < 50 && s[0] !== s[1]; i++) {
    await sleep(40);
    s = sample(tree, other);
  }
  return s;
}

// the toolbar's empty right end, and its bottom row next to the document
function sampleToolbar(toolbar: number): { bg: number; edge: number } {
  const r = getClientRect(toolbar);
  const [bg] = readWindowDCRow(toolbar, r.right - 5, 2, 1);
  const [edge] = readWindowDCRow(toolbar, r.right - 5, r.bottom - 1, 1);
  if (bg === undefined || edge === undefined) throw new Error("sidebar-theme-colors: toolbar read failed");
  return { bg, edge };
}

// how many pixels of the tree's vertical overlay bar are the canvas color;
// null while the bar isn't shown
function barColors(pid: number, tree: number, canvas: number) {
  const bar = overlayScrollbarWindows(pid).find((h) => {
    if (!isWindowVisible(h) || getParentWindow(h) !== tree) return false;
    const r = getClientRect(h);
    return r.bottom > r.right;
  });
  const cap = bar ? captureWindowPixels(bar, "window") : null;
  if (!cap) return null;
  let onCanvas = 0;
  for (let i = 0; i < cap.data.length; i += 4) {
    const c = cap.data[i + 2]! | (cap.data[i + 1]! << 8) | (cap.data[i]! << 16);
    if (c === canvas) onCanvas++;
  }
  return { onCanvas, total: cap.w * cap.h };
}

// polls until the bar shows mostly the canvas
async function waitBarColors(pid: number, tree: number, canvas: number) {
  let res = barColors(pid, tree, canvas);
  for (let i = 0; i < 50 && (!res || res.onCanvas * 2 < res.total); i++) {
    await sleep(40);
    res = barColors(pid, tree, canvas);
  }
  return res;
}

// the frame's pixels between the tree and the canvas, across the sidebar's
// splitter, that differ from the canvas color
function splitterOffCanvas(frame: number, tree: number, canvasWnd: number, canvas: number): number[] {
  const fr = getWindowRect(frame);
  const tr = getWindowRect(tree);
  const cr = getWindowRect(canvasWnd);
  const n = cr.left - tr.right;
  if (n < 1) throw new Error(`sidebar-theme-colors: no gap between the tree and the canvas (${n})`);
  const y = ((cr.top + cr.bottom) >> 1) - fr.top;
  return readWindowDCRow(frame, tr.right - fr.left, y, n).filter((p) => p !== canvas);
}

// pixels of the tab strip's bottom row in color c: the selected tab reaches it
function tabPixels(tabs: number, c: number): number {
  const r = getClientRect(tabs);
  return readWindowDCRow(tabs, 0, r.bottom - 1, r.right).filter((p) => p === c).length;
}

// polls until ok holds for the sample; returns the last one
async function waitFor<T>(read: () => T, ok: (v: T) => boolean): Promise<T> {
  let v = read();
  for (let i = 0; i < 75 && !ok(v); i++) {
    await sleep(40);
    v = read();
  }
  return v;
}

async function waitSigBar(frame: number): Promise<number> {
  const find = () => {
    const bar = findChildWindow(frame, "SumatraSigBarHost");
    return bar && isWindowVisible(bar) ? bar : 0;
  };
  let bar = find();
  for (let i = 0; i < 500 && !bar; i++) {
    await sleep(40);
    bar = find();
  }
  if (!bar) throw new Error("sidebar-theme-colors: no signature bar");
  return bar;
}

const toggleToolbar = (frame: number) => sendMessage(frame, WM_COMMAND, cmdId("CmdToggleToolbar"), 0);

// the toolbar over the signature bar: no line below either
async function testSigBar(): Promise<void> {
  const pdf = tmpPath("sidebar-theme-colors-signed.pdf");
  writeSignedPdf(pdf, { signer: makeCert({ name: "Chrome edge" }), rect: [50, 50, 200, 100] });
  const appdata = tmpPath("sidebar-theme-colors-sig-appdata");
  rmSync(appdata, { recursive: true, force: true });
  mkdirSync(appdata, { recursive: true });
  writeFileSync(join(appdata, SETTINGS_FILE), "Theme = Dark\nRestoreSession = false\nCheckForUpdates = false\n");
  // an empty trust list: the signature has problems, so the bar is yellow
  writeEutlCache(appdata, []);

  const { proc, client, frame } = await launchControlled(["-appdata", appdata, pdf]);
  try {
    await client.waitForRenderIdle();
    const toolbar = findChildWindow(frame, "SUMATRA_VIRT_TOOLBAR");
    const tabs = findChildWindow(frame, "SumatraTabsCtrlClass");
    if (!toolbar || !tabs) throw new Error("sidebar-theme-colors: toolbar or tabs unavailable");
    const sigBar = await waitSigBar(frame);
    const barRows = () => {
      const r = getClientRect(sigBar);
      return {
        bg: readWindowDCRow(sigBar, r.right - 2, 1, 1)[0]!,
        edge: readWindowDCRow(sigBar, 2, r.bottom - 1, 1)[0]!,
      };
    };

    const tb = sampleToolbar(toolbar);
    const bar = await waitFor(barRows, (v) => v.bg !== tb.bg);
    const at = `toolbar ${hex(tb.bg)} / ${hex(tb.edge)}, signature bar ${hex(bar.bg)} / ${hex(bar.edge)}`;
    if (bar.bg === tb.bg) throw new Error(`sidebar-theme-colors: signature bar not in its warning color: ${at}`);
    if (tb.edge !== tb.bg) throw new Error(`sidebar-theme-colors: a line below the toolbar: ${at}`);
    if (bar.edge !== bar.bg) throw new Error(`sidebar-theme-colors: a line below the signature bar: ${at}`);

    // the toggle goes shown, overlay, hidden, shown
    for (const mode of ["overlay", "hidden"]) {
      toggleToolbar(frame);
      const onBar = await waitFor(
        () => tabPixels(tabs, bar.bg),
        (n) => n >= 20,
      );
      if (onBar < 20) {
        throw new Error(`sidebar-theme-colors: selected tab not in the signature bar's color, toolbar ${mode}: ${at}`);
      }
    }
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

export async function testit(): Promise<void> {
  if (USE_NG) {
    console.log("SKIP sidebar-theme-colors: ng draws its own tree");
    return;
  }
  await testSigBar();
  await testThemes();
  for (const theme of ["Light", "Dark"]) await testPageNumbers(theme);
}

const TEST_STATE = 0x8000 + 102;
const TEST_ROW_HEIGHT = 3;
const TEST_LABEL_COLOR = 23;

// the pixel in x0..x1 over rows y0..y1 farthest from bg (a gray level)
function farthestGray(c: { w: number; data: Uint8Array }, bg: number, x0: number, x1: number, y0: number, y1: number) {
  let best = bg;
  for (let y = y0; y < y1; y++) {
    for (let x = x0; x < x1; x++) {
      const i = (y * c.w + x) * 4;
      const v = (c.data[i]! + c.data[i + 1]! + c.data[i + 2]!) / 3;
      if (Math.abs(v - bg) > Math.abs(best - bg)) best = v;
    }
  }
  return best;
}

// The page numbers' ink is weaker than the titles' on unselected rows, as
// the tree says it paints them. Scrollbars are hidden to keep them off the
// labels' column.
async function testPageNumbers(theme: string): Promise<void> {
  const pdf = tmpPath("sidebar-theme-colors.pdf");
  writeFileSync(pdf, makePdf(), "latin1");
  const appdata = tmpPath(`sidebar-theme-colors-pages-${theme}`);
  rmSync(appdata, { recursive: true, force: true });
  mkdirSync(appdata, { recursive: true });
  writeFileSync(
    join(appdata, SETTINGS_FILE),
    `Theme = ${theme}
ShowToc = true
ShowTocPageNumbers = true
Scrollbars = hidden
RestoreSession = false
`,
  );
  const { proc, client, frame } = await launchControlled(["-appdata", appdata, pdf]);
  try {
    await client.waitForRenderIdle();
    let tree = 0;
    for (let i = 0; i < 100 && !tree; i++) {
      tree = findSidebarTree(frame, true)?.hwnd ?? 0;
      await sleep(40);
    }
    if (!tree) throw new Error("sidebar-theme-colors: tree unavailable");
    const canvas = findChildWindow(frame, "SUMATRA_PDF_CANVAS");
    const rowDy = Number(sendMessage(tree, TEST_STATE, TEST_ROW_HEIGHT, 0));
    const label = Number(sendMessage(tree, TEST_STATE, TEST_LABEL_COLOR, 3));
    await sleep(300);
    const [treeBg] = sample(tree, canvas);
    const cap = captureWindowPixels(tree, "client");
    if (!cap || rowDy <= 0 || label < 0) throw new Error(`sidebar-theme-colors: ${theme}: no rows to read`);
    const toGray = (c: number) => ((c & 0xff) + ((c >> 8) & 0xff) + ((c >> 16) & 0xff)) / 3;
    const bg = toGray(treeBg);
    // the first row is selected; the rest are Section N, page 2
    const [y0, y1] = [3 * rowDy, cap.h - rowDy];
    const title = farthestGray(cap, bg, rowDy, Math.floor(cap.w * 0.45), y0, y1);
    const page = farthestGray(cap, bg, Math.floor(cap.w * 0.6), cap.w - 2, y0, y1);
    const at = `${theme}: bg ${bg.toFixed(0)}, title ink ${title.toFixed(0)}, page ink ${page.toFixed(0)}, label ${hex(label)}`;
    console.log(`sidebar-theme-colors: ${at}`);
    if (Math.abs(page - bg) < 0.3 * Math.abs(title - bg))
      throw new Error(`sidebar-theme-colors: no page numbers: ${at}`);
    if (Math.abs(page - bg) > 0.85 * Math.abs(title - bg)) {
      throw new Error(`sidebar-theme-colors: page numbers as strong as the titles: ${at}`);
    }
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

async function testThemes(): Promise<void> {
  const pdf = tmpPath("sidebar-theme-colors.pdf");
  writeFileSync(pdf, makePdf(), "latin1");
  const appdata = tmpPath("sidebar-theme-colors-appdata");
  rmSync(appdata, { recursive: true, force: true });
  mkdirSync(appdata, { recursive: true });
  writeFileSync(
    join(appdata, SETTINGS_FILE),
    `Theme = Solarized Dark\nShowToc = true\nShowFavorites = true\nRestoreSession = false\nCheckForUpdates = false\nFileStates [\n [\n FilePath = ${pdf}\n Favorites [\n [\n PageNo = 1\n Name = Favorite\n ]\n ]\n ]\n]\n`,
  );

  const { proc, client, frame } = await launchControlled(["-appdata", appdata, pdf]);
  try {
    await client.waitForRenderIdle();
    let tree = 0;
    for (let i = 0; i < 100 && !tree; i++) {
      tree = findSidebarTree(frame)?.hwnd ?? 0;
      await sleep(40);
    }
    if (!tree) throw new Error("sidebar-theme-colors: tree unavailable");
    let favorites = 0;
    enumChildWindows(frame, (hwnd) => {
      const name = getClassName(hwnd);
      if (
        hwnd !== tree &&
        isWindowVisible(hwnd) &&
        (name === "SysTreeView32" || name === "SumatraVirtualFavoritesTree")
      ) {
        favorites = hwnd;
        return false;
      }
      return true;
    });
    // orig's one sidebar panel shows the bookmarks only; ng stacks favorites below
    if (!favorites && !USE_NG) favorites = tree;
    if (!favorites) throw new Error("sidebar-theme-colors: favorites tree unavailable");
    const canvas = await pollUntil(() => findChildWindow(frame, "SUMATRA_PDF_CANVAS"), Boolean, {
      error: "sidebar-theme-colors: canvas unavailable",
    });
    const toolbar = findChildWindow(frame, "SUMATRA_VIRT_TOOLBAR");
    const tabs = findChildWindow(frame, "SumatraTabsCtrlClass");
    if (!toolbar || !tabs) throw new Error("sidebar-theme-colors: toolbar or tabs unavailable");

    let previous = -1;
    for (let i = 0; i <= kThemeSwitches; i++) {
      if (i > 0) {
        sendMessage(frame, WM_COMMAND, cmdId("CmdNextTheme"), 0);
        const deadline = Date.now() + 3000;
        while (sample(tree, canvas)[1] === previous && Date.now() < deadline) await sleep(40);
        if (sample(tree, canvas)[1] === previous) throw new Error("sidebar-theme-colors: theme did not change");
      }
      const [t, f] = await waitSame(tree, favorites);
      const c = sample(tree, canvas)[1];
      const bar = sampleToolbar(toolbar);
      const at = `after ${i} switches sidebar ${hex(t)}, favorites ${hex(f)}, toolbar ${hex(bar.bg)}, canvas ${hex(c)}`;
      if (t !== c || f !== c || bar.bg !== c) throw new Error(`sidebar-theme-colors: not the canvas color: ${at}`);
      if (bar.edge !== c) throw new Error(`sidebar-theme-colors: a line below the toolbar (${hex(bar.edge)}): ${at}`);
      const splitter = splitterOffCanvas(frame, tree, canvas, c);
      if (splitter.length) {
        throw new Error(`sidebar-theme-colors: a line at the splitter (${splitter.map(hex).join(",")}): ${at}`);
      }
      if (tabPixels(tabs, c) < 20) throw new Error(`sidebar-theme-colors: selected tab not in the canvas color: ${at}`);
      const track = await waitBarColors(proc.pid!, tree, c);
      if (!track) throw new Error(`sidebar-theme-colors: no bookmarks scrollbar: ${at}`);
      if (track.onCanvas * 2 < track.total) {
        const got = `${track.onCanvas} canvas of ${track.total}`;
        throw new Error(`sidebar-theme-colors: scrollbar track not in the canvas color (${got}): ${at}`);
      }
      previous = c;
    }
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
