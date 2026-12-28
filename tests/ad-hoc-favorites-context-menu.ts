import { strict as assert } from "node:assert";
import { writeFileSync } from "node:fs";
import { ControlCommand, type ControlClient } from "./control";
import {
  findSidebarTree,
  sidebarItemHeight,
  sidebarRows,
  sidebarRowText,
  sidebarSelectRow,
  type SidebarTree,
} from "./sidebar-tree";
import { assemblePdf, cmdId, pollUntil, runStandalone, tmpPath, USE_NG, writeAppdata } from "./util";
import {
  choosePopupCommand,
  killAndWait,
  launchControlled,
  openContextMenu,
  sendCommandSync,
  waitForContextMenu,
} from "./win-automation";
import {
  clientToScreen,
  enumWindows,
  getClassName,
  getFocusedHwnd,
  getControlText,
  getMenuItemChecked,
  getMenuItemCount,
  getMenuItemId,
  getMenuItemText,
  getPopupMenuHandle,
  getWindowPid,
  getWindowText,
  isWindowVisible,
  postMessage,
  readMenuTree,
  sendText,
  WM_CLOSE,
  WM_KEYDOWN,
  WM_KEYUP,
} from "./winapi";

const kRemove = "Remove from favorites";
const kRemoveAll = "Remove all favorites for this document";
const kDelete = cmdId("CmdFavoriteDel");
const kClear = "Clear Favorites Search";
const kMenuKey = 0x5d;
const kF10 = 0x79;

async function favoriteList(client: ControlClient): Promise<string> {
  const [status, result] = await client.request(ControlCommand.TestFavoriteNav, ["list"]);
  assert.equal(status, 0, String(result));
  return String(result)
    .trim()
    .replace(/^OK manual=\d+\s*/, "");
}

async function showFavorites(frame: number): Promise<SidebarTree> {
  const visible = findSidebarTree(frame, true, "favorites");
  if (visible?.virtual) return visible;
  sendCommandSync(frame, cmdId("CmdFavoriteToggle"));
  return waitForFavorites(frame, "Favorites sidebar did not open");
}

async function waitForFavorites(frame: number, error: string): Promise<SidebarTree> {
  return (await pollUntil(
    () => findSidebarTree(frame, true, "favorites"),
    (tree) => tree?.virtual === true,
    { error },
  ))!;
}

async function openMenu(frame: number, tree: SidebarTree, keyboard = false, row = 0): Promise<number> {
  const dy = sidebarItemHeight(tree);
  const point = clientToScreen(tree.hwnd, dy * 2, dy * row + Math.floor(dy / 2));
  openContextMenu(tree.hwnd, keyboard ? -1 : point.x, keyboard ? -1 : point.y);
  const popup = await waitForContextMenu(3000, frame);
  assert.ok(popup, "Favorites context menu did not open");
  return popup;
}

function choose(popup: number, command: string): void {
  assert.ok(choosePopupCommand(popup, cmdId(command)), command);
}

async function openSearch(frame: number, tree: SidebarTree): Promise<number> {
  const popup = await openMenu(frame, tree, false, 4);
  const menu = getPopupMenuHandle(popup);
  choosePopupCommand(popup, getMenuItemId(menu, menuPosition(menu, "Search Favorites")));
  return pollUntil(
    () => getFocusedHwnd(frame),
    (hwnd) => !isWindowVisible(popup) && getClassName(hwnd) === "Edit",
    {
      error: "Favorites filter unavailable",
    },
  );
}

function menuPosition(menu: bigint, title: string): number {
  for (let pos = 0; pos < getMenuItemCount(menu); pos++) {
    if (getMenuItemText(menu, pos) === title) return pos;
  }
  throw new Error(`Missing menu item '${title}'`);
}

export async function testit(): Promise<void> {
  if (USE_NG) return;
  const pdf = tmpPath("favorites-context-menu.pdf");
  writeFileSync(
    pdf,
    assemblePdf([
      "<< /Type /Catalog /Pages 2 0 R >>",
      "<< /Type /Pages /Count 3 /Kids [3 0 R 4 0 R 5 0 R] >>",
      ...Array(3).fill("<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] >>"),
    ]),
  );
  const appdata = writeAppdata(
    "favorites-context-menu",
    `UiLanguage = en\nUseTabs = true\nShowToc = false\nShowFavorites = false\nFileStates [
  [
    FilePath = ${pdf}
    Favorites [
      [
        Name = Alpha
        PageNo = 1
      ]
      [
        Name = Beta
        PageNo = 2
      ]
    ]
  ]
]\n`,
  );
  const { proc, client, frame } = await launchControlled(["-appdata", appdata, pdf]);
  try {
    await client.waitForRenderIdle();
    assert.equal(await favoriteList(client), "Alpha@1,Beta@2", "fixture favorites are missing");
    const tree = await showFavorites(frame);

    assert.equal(sidebarRows(tree), 1);
    choose(await openMenu(frame, tree), "CmdExpandAll");
    await pollUntil(
      () => sidebarRows(tree),
      (rows) => rows === 3,
    );
    choose(await openMenu(frame, tree), "CmdCollapseAll");
    await pollUntil(
      () => sidebarRows(tree),
      (rows) => rows === 1,
    );

    const filter = await openSearch(frame, tree);
    sendText(filter, "Beta");
    const blank = await openMenu(frame, tree, false, 4);
    const blankMenu = getPopupMenuHandle(blank);
    assert.deepEqual(
      readMenuTree(blankMenu).map((item) => item.text),
      ["Edit Favorites...", "Sort By Name", kClear],
    );
    const wasSorted = getMenuItemChecked(blankMenu, menuPosition(blankMenu, "Sort By Name"));
    assert.ok(choosePopupCommand(blank, getMenuItemId(blankMenu, menuPosition(blankMenu, kClear))));
    await pollUntil(
      () => getControlText(filter),
      (text) => text === "",
    );

    const sortPopup = await openMenu(frame, tree, false, 4);
    choose(sortPopup, "CmdToggleFavoritesSort");
    await pollUntil(
      () => isWindowVisible(sortPopup),
      (visible) => !visible,
    );
    const editPopup = await openMenu(frame, tree, false, 4);
    const editMenu = getPopupMenuHandle(editPopup);
    assert.equal(getMenuItemChecked(editMenu, menuPosition(editMenu, "Sort By Name")), !wasSorted);
    choose(editPopup, "CmdEditFavorites");
    const dialog = await pollUntil(
      () => {
        let found = 0;
        enumWindows((hwnd) => {
          if (getWindowPid(hwnd) !== proc.pid || !isWindowVisible(hwnd) || getWindowText(hwnd) !== "Edit Favorites") {
            return true;
          }
          found = hwnd;
          return false;
        });
        return found;
      },
      Boolean,
      { error: "Edit Favorites did not open from blank space" },
    );
    postMessage(dialog, WM_CLOSE, 0, 0);
    await pollUntil(
      () => isWindowVisible(dialog),
      (visible) => !visible,
    );

    sendText(filter, "Beta");
    sidebarSelectRow(tree, 0);
    postMessage(tree.hwnd, WM_KEYDOWN, kMenuKey, 1);
    postMessage(tree.hwnd, WM_KEYUP, kMenuKey, 0xc0000001);
    const row = await waitForContextMenu(3000, frame);
    assert.ok(row, "the Menu key did not open the selected favorite");
    const entries = readMenuTree(getPopupMenuHandle(row));
    assert.deepEqual(
      entries.slice(0, 2).map((item) => item.text),
      ["Go to Favorite", "Open in New Tab"],
    );
    choose(row, "CmdFavorite");
    await pollUntil(
      async () => (await client.chapterInfo()).page,
      (page) => page === 2,
    );

    const original = await client.selectTab();
    sendCommandSync(frame, cmdId("CmdGoToFirstPage"));
    sendCommandSync(frame, cmdId("CmdFavoriteShowInTab"));
    await pollUntil(async () => !!(await client.layout()).items.favoritesTab?.visible, Boolean);
    const tabTree = await waitForFavorites(frame, "Favorites tab did not display its tree");
    sendText(await openSearch(frame, tabTree), "Beta");
    assert.match(sidebarRowText(tabTree, 0), /Beta/);
    sidebarSelectRow(tabTree, 0);
    await client.request(ControlCommand.TestFocusState, ["shift-down"]);
    try {
      postMessage(tabTree.hwnd, WM_KEYDOWN, kF10, 1);
      postMessage(tabTree.hwnd, WM_KEYUP, kF10, 0xc0000001);
      const tabMenu = await waitForContextMenu(3000, frame);
      assert.ok(tabMenu, "Shift+F10 did not open the Favorites tab menu");
      choose(tabMenu, "CmdDuplicateInNewTab");
    } finally {
      await client.request(ControlCommand.TestFocusState, ["shift-up"]);
    }
    const opened = await pollUntil(
      () => client.selectTab(),
      (state) => state.count === original.count + 2,
    );
    assert.equal((await client.chapterInfo()).page, 2);
    assert.notEqual(opened.idx, original.idx);
    await client.selectTab(original.idx);
    assert.equal((await client.chapterInfo()).page, 1);
    await waitForFavorites(frame, "Favorites tree did not return to the sidebar");

    sendText(await openSearch(frame, tree), "Alpha");
    assert.match(sidebarRowText(tree, 0), /Alpha/, "expected a filtered top-level favorite");
    const popup = await openMenu(frame, tree);
    assert.ok(readMenuTree(getPopupMenuHandle(popup)).some((item) => item.text === kRemove));
    assert.ok(choosePopupCommand(popup, kDelete));
    assert.equal(await favoriteList(client), "Beta@2", "deleting filtered Alpha removed another favorite");
  } finally {
    client.close();
    await killAndWait(proc);
  }

  const group = await launchControlled(["-appdata", appdata, pdf]);
  try {
    await group.client.waitForRenderIdle();
    assert.equal(await favoriteList(group.client), "Alpha@1,Beta@2", "fixture favorites are missing");
    const tree = await showFavorites(group.frame);
    assert.doesNotMatch(sidebarRowText(tree, 0), /Alpha|Beta/, "expected an unfiltered document group");
    sidebarSelectRow(tree, 0);
    let popup = await openMenu(group.frame, tree, true);
    assert.ok(readMenuTree(getPopupMenuHandle(popup)).some((item) => item.text === kRemoveAll));
    const added = await group.client.request(ControlCommand.TestFavoriteNav, ["add", 3]);
    assert.equal(added[0], 0, String(added[1]));
    assert.ok(choosePopupCommand(popup, kDelete));
    assert.equal(
      await favoriteList(group.client),
      "Alpha@1,Beta@2,-@3",
      "a stale group menu deleted changed favorites",
    );

    sidebarSelectRow(tree, 0);
    popup = await openMenu(group.frame, tree, true);
    assert.ok(choosePopupCommand(popup, kDelete));
    assert.equal(await favoriteList(group.client), "", "document group deletion left favorites behind");
  } finally {
    group.client.close();
    await killAndWait(group.proc);
  }
}

if (import.meta.main) await runStandalone(testit);
