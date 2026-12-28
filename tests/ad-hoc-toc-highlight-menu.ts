import { strict as assert } from "node:assert";
import { readFileSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { ControlCommand, type ControlClient } from "./control";
import { findSidebarTree, sidebarItemHeight, sidebarRows, sidebarRowText, type SidebarTree } from "./sidebar-tree";
import { assemblePdf, cmdId, pollUntil, runStandalone, SETTINGS_FILE, tmpPath, USE_NG, writeAppdata } from "./util";
import {
  choosePopupCommand,
  findCanvas,
  FRAME_CLASS,
  killAndWait,
  launchControlled,
  moveTestCursor,
  openContextMenu,
  paletteSetText,
  paletteState,
  popupForItem,
  sendCommand,
  waitForContextMenu,
  waitForExit,
  waitForPalette,
  waitToolWindow,
} from "./win-automation";
import {
  clientToScreen,
  enumWindows,
  findChildWindow,
  getClassName,
  getClientRect,
  getControlText,
  getMenuItemChecked,
  getMenuItemCount,
  getMenuItemId,
  getMenuItemText,
  getParentWindow,
  getPopupMenuHandle,
  getScrollPos,
  getWindowPid,
  getWorkArea,
  isWindowVisible,
  moveWindow,
  packCoords,
  postMessage,
  readWindowDCRow,
  sendMessage,
  sendText,
  VK_DOWN,
  VK_ESCAPE,
  VK_RETURN,
  WM_KEYDOWN,
  WM_RBUTTONDOWN,
  WM_RBUTTONUP,
  WM_LBUTTONDOWN,
  WM_LBUTTONUP,
} from "./winapi";

const kSetting = "TocHighlightAllMatches";
const kMenuLabel = "Highlight Only the Current Item";
const kSelected = 0x996633; // #336699 as COLORREF
const kRows = ["Match ancestor", "Match current", "Match peer", "Match collapsed"];
const kSettings = `UiLanguage = en
CheckForUpdates = false
RestoreSession = false
ReuseInstance = false
ShowToc = true
ShowFavorites = false
Scrollbars = windows
ScrollbarInSinglePage = true
SmoothScroll = false
Theme = Selection Test
Themes [
 [
 Name = Selection Test
 TextColor = #ffffff
 BackgroundColor = #193247
 ControlBackgroundColor = #193247
 SelectionBackgroundColor = #336699
 SelectionTextColor = #00ff00
 ]
]
`;

function makePdf(path: string) {
  writeFileSync(
    path,
    assemblePdf([
      "<< /Type /Catalog /Pages 2 0 R /Outlines 5 0 R >>",
      "<< /Type /Pages /Kids [3 0 R 4 0 R] /Count 2 >>",
      ...Array(2).fill("<< /Type /Page /Parent 2 0 R /MediaBox [0 0 300 900] >>"),
      "<< /Type /Outlines /First 6 0 R /Last 10 0 R /Count 6 >>",
      "<< /Title (Match ancestor) /Parent 5 0 R /First 7 0 R /Last 8 0 R /Count 2 /Next 9 0 R /Dest [3 0 R /Fit] >>",
      "<< /Title (Match current) /Parent 6 0 R /Next 8 0 R /Dest [4 0 R /Fit] >>",
      "<< /Title (Match peer) /Parent 6 0 R /Prev 7 0 R /Dest [4 0 R /Fit] >>",
      "<< /Title (Match collapsed) /Parent 5 0 R /Prev 6 0 R /Next 10 0 R /First 11 0 R /Last 11 0 R /Count 1 /Dest [3 0 R /Fit] >>",
      "<< /Title (Excluded) /Parent 5 0 R /Prev 9 0 R /Dest [3 0 R /Fit] >>",
      "<< /Title (Match hidden child) /Parent 9 0 R /Dest [3 0 R /Fit] >>",
    ]),
  );
}

function panelHwnd(tree: SidebarTree): number {
  return getParentWindow(getParentWindow(tree.hwnd));
}

async function waitTree(frame: number) {
  const tree = await pollUntil(
    () => findSidebarTree(frame, true),
    (t) => !!t,
    { error: "Bookmarks not visible" },
  );
  assert.ok(tree?.virtual, "expected the virtual bookmarks tree");
  return tree;
}

function otherFrame(frame: number): number {
  let other = 0;
  enumWindows((hwnd) => {
    if (hwnd !== frame && getWindowPid(hwnd) === getWindowPid(frame) && getClassName(hwnd) === FRAME_CLASS) {
      other = hwnd;
      return false;
    }
    return true;
  });
  return other;
}

async function checkPaint(tree: SidebarTree, dy: number, checked: boolean) {
  const x = getClientRect(tree.hwnd).right - 3;
  const marked = (row: number) => {
    const y = row * dy + Math.floor(dy / 2);
    const fill = readWindowDCRow(tree.hwnd, x, y, 1)[0];
    // Only the current row is filled. Related rows have a bar on the left.
    return row === 1 ? fill === kSelected : readWindowDCRow(tree.hwnd, 1, y, 1)[0] !== fill;
  };
  const expected = [!checked, true, !checked];
  await pollUntil(
    () => [0, 1, 2].map(marked),
    (states) => states.every((state, i) => state === expected[i]),
    { error: (states) => `highlight states ${states}; expected ${expected}` },
  );
}

async function menuItem(frame: number, hwnd: number, x: number, y: number, checked: boolean, client?: ControlClient) {
  const pt = clientToScreen(hwnd, x, y);
  if (client) {
    await moveTestCursor(pt.x, pt.y, client);
    const lp = packCoords(x, y);
    sendMessage(hwnd, WM_RBUTTONDOWN, 0, lp);
    postMessage(hwnd, WM_RBUTTONUP, 0, lp);
  } else {
    openContextMenu(hwnd, pt.x, pt.y);
  }
  const root = await waitForContextMenu(3000, frame);
  assert.ok(root, `bookmarks popup did not open at ${x},${y}`);
  const popup = await popupForItem(root, kMenuLabel);
  const menu = getPopupMenuHandle(popup);
  for (let pos = 0; pos < getMenuItemCount(menu); pos++) {
    if (getMenuItemText(menu, pos) !== kMenuLabel) continue;
    assert.equal(getMenuItemChecked(menu, pos), checked, "menu checkmark differs from setting");
    return { popup, id: getMenuItemId(menu, pos) };
  }
  throw new Error(`bookmarks popup is missing ${kMenuLabel}`);
}

async function finishMenu(item: { popup: number; id: number }, action: "choose" | "escape") {
  if (action === "choose") assert.ok(choosePopupCommand(item.popup, item.id));
  else postMessage(item.popup, WM_KEYDOWN, VK_ESCAPE, 0);
  await pollUntil(
    () => isWindowVisible(item.popup),
    (visible) => !visible,
  );
}

async function checkLive(pdf: string) {
  const appdata = writeAppdata("toc-highlight-menu-live", kSettings);
  const { proc, client, frame } = await launchControlled([
    "-appdata",
    appdata,
    "-view",
    "single page",
    "-zoom",
    "150",
    pdf,
  ]);
  try {
    const work = getWorkArea();
    const width = Math.floor((work.right - work.left) / 2);
    const height = work.bottom - work.top - 20;
    moveWindow(frame, work.left, work.top, width, height);
    await client.waitForRenderIdle();
    sendCommand(frame, cmdId("CmdDuplicateInNewWindow"));
    const other = await pollUntil(() => otherFrame(frame), Boolean, { error: "second window did not open" });
    moveWindow(other, work.left + width, work.top, width, height);
    const frames = [frame, other];
    const trees = await Promise.all(frames.map(waitTree));
    const filters = trees.map((tree) => findChildWindow(panelHwnd(tree), "Edit"));
    const canvases = frames.map(findCanvas);
    const rows = (tree: SidebarTree) =>
      Array.from({ length: sidebarRows(tree) }, (_, row) => sidebarRowText(tree, row));
    for (let i = 0; i < frames.length; i++) {
      const tree = trees[i]!,
        filter = filters[i]!;
      assert.ok(filter);
      sendText(filter, "Match");
      await pollUntil(
        () => sidebarRows(tree),
        (count) => count === 5,
      );
      const y = sidebarItemHeight(tree) * 3 + Math.floor(sidebarItemHeight(tree) / 2);
      const x = Math.floor(sidebarItemHeight(tree) / 2);
      const pt = clientToScreen(tree.hwnd, x, y);
      await moveTestCursor(pt.x, pt.y, client);
      sendMessage(tree.hwnd, WM_LBUTTONDOWN, 1, packCoords(x, y));
      sendMessage(tree.hwnd, WM_LBUTTONUP, 0, packCoords(x, y));
      await pollUntil(
        () => sidebarRows(tree),
        (count) => count === 4,
        { error: "test branch did not collapse" },
      );
      sendCommand(frames[i]!, cmdId("CmdGoToNextPage"));
      sendCommand(frames[i]!, cmdId("CmdScrollDown"));
    }

    const first = trees[0]!;
    const dy = sidebarItemHeight(first);
    const header = panelHwnd(first);
    const headerX = Math.floor(getClientRect(header).right / 2);
    const scrollState = async () => String((await client.request(ControlCommand.TestScrollState))[1]);
    const checkWindows = (checked: boolean) =>
      Promise.all(trees.map((tree) => checkPaint(tree, sidebarItemHeight(tree), checked)));
    await checkWindows(false);
    const scroll = await scrollState();
    assert.match(scroll, /page=2\b/);
    const positions = canvases.map((canvas) => getScrollPos(canvas));
    assert.ok(
      positions.every((position) => position > 0),
      `expected both pages scrolled: ${positions}`,
    );

    const checkView = async (checked: boolean) => {
      await checkWindows(checked);
      assert.equal(await scrollState(), scroll);
      assert.deepEqual(
        canvases.map((canvas) => getScrollPos(canvas)),
        positions,
      );
      assert.deepEqual(
        filters.map((filter) => getControlText(filter)),
        ["Match", "Match"],
      );
      assert.deepEqual(trees.map(rows), [kRows, kRows]);
    };

    await finishMenu(await menuItem(frame, first.hwnd, dy * 4, Math.floor(dy * 2.5), false, client), "choose");
    await checkView(true);
    await finishMenu(await menuItem(frame, first.hwnd, dy * 4, dy * 6, true, client), "choose");
    await checkView(false);
    await finishMenu(await menuItem(frame, header, headerX, 8, false, client), "choose");
    await checkView(true);

    sendCommand(frame, cmdId("CmdCommandPalette"));
    const palette = await waitForPalette(client, frame);
    await paletteSetText(client, palette, `=${kSetting}`);
    await pollUntil(
      () => paletteState(client),
      (p) => p.items === 1 && p.selText === kSetting,
    );
    postMessage(palette.edit, WM_KEYDOWN, VK_RETURN, 0);
    await pollUntil(
      () => paletteState(client),
      (p) => p.queryLen === 1 && p.items > 1,
    );
    postMessage(palette.edit, WM_KEYDOWN, VK_ESCAPE, 0);
    await pollUntil(
      () => paletteState(client),
      (p) => !p.open,
    );
    await checkView(false);
    await finishMenu(await menuItem(frame, header, headerX, 8, false, client), "escape");

    sendCommand(frame, cmdId("CmdAdvancedSettings"));
    const dialog = await waitToolWindow(client, proc.pid!, "advanced-settings", { title: "Settings" });
    const filter = findChildWindow(dialog, "Edit");
    assert.ok(filter, "settings search field missing");
    sendText(filter, kSetting);
    postMessage(filter, WM_KEYDOWN, VK_DOWN, 0);
    postMessage(filter, WM_KEYDOWN, VK_RETURN, 0);
    // Highlight Only the Current Item is the inverse of TocHighlightAllMatches.
    await pollUntil(
      async () => String((await client.request(ControlCommand.TestAdvSettingsRows, [`value=${kSetting}`]))[1]),
      (result) => result.includes(`${kSetting}=false`),
      { error: "settings row was not changed" },
    );
    const closed = await client.request(ControlCommand.TestAdvSettingsRows, ["close"]);
    assert.equal(closed[0], 0, String(closed[1]));
    await checkView(true);
    await finishMenu(await menuItem(frame, header, headerX, 8, true, client), "escape");
    console.log("Live: row, blank space, header, palette and settings passed in both windows");
    return dy;
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

async function checkRestart(pdf: string, rowHeight: number) {
  const appdata = writeAppdata("toc-highlight-menu-saved", kSettings);
  for (const [checked, action] of [
    [false, "choose"],
    [true, "choose"],
    [false, "escape"],
  ] as const) {
    const { proc, client, frame } = await launchControlled(
      ["-appdata", appdata, "-view", "single page", "-page", "2", pdf],
      {
        saveSettings: true,
      },
    );
    try {
      const tree = await waitTree(frame);
      await client.waitForRenderIdle();
      const scroll = await client.request(ControlCommand.TestScrollState);
      assert.match(String(scroll[1]), /page=2\b/);
      sendCommand(frame, cmdId("CmdExpandToCurrentPage"));
      await checkPaint(tree, rowHeight, checked);
      const header = panelHwnd(tree);
      const item = await menuItem(frame, header, Math.floor(getClientRect(header).right / 2), 8, checked);
      await finishMenu(item, action);
      await client.quit();
      assert.ok(await waitForExit(proc), "settings process did not quit");
      if (action === "choose") {
        const settings = readFileSync(join(appdata, SETTINGS_FILE), "utf8");
        assert.match(settings, new RegExp(`^${kSetting} = ${checked}$`, "m"));
      }
    } finally {
      client.close();
      await killAndWait(proc);
    }
  }
  console.log("Persistence: saved and restarted after toggles in both directions");
}

export async function testit() {
  if (USE_NG) return;
  const pdf = tmpPath("toc-highlight-menu.pdf");
  makePdf(pdf);
  await checkRestart(pdf, await checkLive(pdf));
}

if (import.meta.main) await runStandalone(testit);
