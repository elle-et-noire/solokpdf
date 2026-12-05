// TocHighlightAllMatches: on page 1, Chapter three shares the page with the
// selected Chapter one. With the setting on it gets the current-position bar at
// its leading edge, never the selection fill (ADR-026). A theme without
// SelectionBackgroundColor fills the selection in its AccentColor's hue.
//
// Run: bun tests/toc-highlight-all.ts [--no-build]

import { findSidebarTree, sidebarItemHeight, sidebarSelection, type SidebarTree } from "./sidebar-tree";
import { mkdirSync, rmSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { assemblePdf, runStandalone, SETTINGS_FILE, tmpPath, USE_NG } from "./util";
import { killAndWait, launchControlled } from "./win-automation";
import { getClientRect, readWindowDCRow, sleep } from "./winapi";

const kSelectionBg = 0x996633; // #336699 as COLORREF
const kChapterTwoRow = 1;
const kChapterThreeRow = 2;
// inside the 3-DIP bar at the row's left edge
const kMarkX = 1;

const kExplicitTheme =
  " TextColor = #ffffff\n BackgroundColor = #193247\n ControlBackgroundColor = #193247\n" +
  " LinkColor = #ffffff\n SelectionBackgroundColor = #336699\n SelectionTextColor = #00ff00\n";
// neutral gray, so a fill derived without the accent would be gray too
const kAccentTheme =
  " TextColor = #ffffff\n BackgroundColor = #303030\n ControlBackgroundColor = #303030\n" +
  " LinkColor = #ffffff\n AccentColor = #3080ff\n";

// Chapter one and three on page 1, Chapter two on page 2
function makePdf(): string {
  return assemblePdf([
    "<< /Type /Catalog /Pages 2 0 R /Outlines 5 0 R >>",
    "<< /Type /Pages /Kids [3 0 R 4 0 R] /Count 2 >>",
    "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 300 400] >>",
    "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 300 400] >>",
    "<< /Type /Outlines /First 6 0 R /Last 8 0 R /Count 3 >>",
    "<< /Title (Chapter one) /Parent 5 0 R /Next 7 0 R /Dest [3 0 R /Fit] >>",
    "<< /Title (Chapter two) /Parent 5 0 R /Prev 6 0 R /Next 8 0 R /Dest [4 0 R /Fit] >>",
    "<< /Title (Chapter three) /Parent 5 0 R /Prev 7 0 R /Dest [3 0 R /Fit] >>",
  ]);
}

const hex = (c: number) =>
  "#" + [c & 0xff, (c >> 8) & 0xff, (c >> 16) & 0xff].map((v) => v.toString(16).padStart(2, "0")).join("");
const red = (c: number) => c & 0xff;
const blue = (c: number) => (c >> 16) & 0xff;

function pixel(tree: SidebarTree, x: number, row: number): number {
  const dy = sidebarItemHeight(tree);
  return readWindowDCRow(tree.hwnd, x, row * dy + Math.floor(dy / 2), 1)[0]! & 0xffffff;
}

// fill right of the title, where only the row background is drawn
function rowFill(tree: SidebarTree, row: number): number {
  return pixel(tree, getClientRect(tree.hwnd).right - 3, row);
}

type Rows = { background: number; selected: number; threeFill: number; threeMark: number };

async function readRows(pdf: string, name: string, theme: string, highlightAll: boolean): Promise<Rows> {
  const appdata = tmpPath(`toc-highlight-all-${name}-${highlightAll}`);
  rmSync(appdata, { recursive: true, force: true });
  mkdirSync(appdata, { recursive: true });
  writeFileSync(
    join(appdata, SETTINGS_FILE),
    `TocHighlightAllMatches = ${highlightAll}\n` +
      "Theme = Toc Test\nShowToc = true\nShowFavorites = false\nShowTocPageNumbers = false\n" +
      "RestoreSession = false\nCheckForUpdates = false\nThemes [\n [\n Name = Toc Test\n" +
      theme +
      " ]\n]\n",
  );

  const { proc, client, frame } = await launchControlled(["-appdata", appdata, pdf]);
  try {
    await client.waitForRenderIdle();
    let tree: SidebarTree | null = null;
    for (let i = 0; i < 100 && (!tree || sidebarSelection(tree) === 0n); i++) {
      tree = findSidebarTree(frame);
      await sleep(40);
    }
    if (!tree || sidebarSelection(tree) !== 1n) {
      throw new Error("toc-highlight-all: Chapter one isn't the selected bookmark");
    }

    // the selected row is painted when its fill differs from an unmarked row's
    for (let i = 0; i < 50 && rowFill(tree, 0) === rowFill(tree, kChapterTwoRow); i++) await sleep(40);
    const rows = {
      background: rowFill(tree, kChapterTwoRow),
      selected: rowFill(tree, 0),
      threeFill: rowFill(tree, kChapterThreeRow),
      threeMark: pixel(tree, kMarkX, kChapterThreeRow),
    };
    if (rows.selected === rows.background) throw new Error("toc-highlight-all: selected row isn't painted");
    return rows;
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

function describe(r: Rows): string {
  return `background ${hex(r.background)}, selected ${hex(r.selected)}, Chapter three fill ${hex(r.threeFill)} mark ${hex(r.threeMark)}`;
}

// Chapter three carries the bar and no fill; the bar isn't the selection fill
function checkMarked(r: Rows): void {
  if (r.threeFill !== r.background) {
    throw new Error(`toc-highlight-all: same-page bookmark filled, want only the bar: ${describe(r)}`);
  }
  if (r.threeMark === r.background) {
    throw new Error(
      `toc-highlight-all: same-page bookmark lacks the bar with TocHighlightAllMatches = true: ${describe(r)}`,
    );
  }
  if (r.threeMark === r.selected) {
    throw new Error(`toc-highlight-all: current-position bar is the selection fill: ${describe(r)}`);
  }
}

export async function testit(): Promise<void> {
  if (USE_NG) {
    console.log("SKIP toc-highlight-all: ng draws its own tree");
    return;
  }
  const pdf = tmpPath("toc-highlight-all.pdf");
  writeFileSync(pdf, makePdf(), "latin1");

  const on = await readRows(pdf, "explicit", kExplicitTheme, true);
  if (on.selected !== kSelectionBg) throw new Error(`toc-highlight-all: selected row not #336699: ${describe(on)}`);
  checkMarked(on);

  const off = await readRows(pdf, "explicit", kExplicitTheme, false);
  if (off.threeFill !== off.background || off.threeMark !== off.background) {
    throw new Error(
      `toc-highlight-all: same-page bookmark marked with TocHighlightAllMatches = false: ${describe(off)}`,
    );
  }

  // the selection takes the accent's hue on a gray surface, not a gray shade
  const accent = await readRows(pdf, "accent", kAccentTheme, true);
  if (blue(accent.selected) < red(accent.selected) + 16) {
    throw new Error(`toc-highlight-all: selection not in the AccentColor's hue: ${describe(accent)}`);
  }
  checkMarked(accent);
  if (blue(accent.threeMark) <= red(accent.threeMark)) {
    throw new Error(`toc-highlight-all: current-position bar not in the AccentColor's hue: ${describe(accent)}`);
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
