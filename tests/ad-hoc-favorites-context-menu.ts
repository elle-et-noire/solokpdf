import { strict as assert } from "node:assert";
import { writeFileSync } from "node:fs";
import { ControlCommand, type ControlClient } from "./control";
import { findSidebarTree, sidebarItemHeight, sidebarRowText, sidebarSelectRow, type SidebarTree } from "./sidebar-tree";
import { assemblePdf, cmdId, pollUntil, runStandalone, tmpPath, USE_NG, writeAppdata } from "./util";
import {
  choosePopupCommand,
  killAndWait,
  launchControlled,
  openContextMenu,
  sendCommandSync,
  waitForContextMenu,
} from "./win-automation";
import { clientToScreen, findChildWindow, getParentWindow, getPopupMenuHandle, readMenuTree, sendText } from "./winapi";

const kRemove = "Remove from favorites";
const kRemoveAll = "Remove all favorites for this document";
const kDelete = cmdId("CmdFavoriteDel");

async function favoriteList(client: ControlClient): Promise<string> {
  const [status, result] = await client.request(ControlCommand.TestFavoriteNav, ["list"]);
  assert.equal(status, 0, String(result));
  return String(result)
    .trim()
    .replace(/^OK manual=\d+\s*/, "");
}

async function showFavorites(frame: number): Promise<SidebarTree> {
  const findTree = () => findSidebarTree(frame, true, "favorites");
  const visible = findTree();
  if (visible?.virtual) return visible;
  sendCommandSync(frame, cmdId("CmdFavoriteToggle"));
  return (await pollUntil(findTree, (tree) => tree?.virtual === true, { error: "Favorites sidebar did not open" }))!;
}

async function openMenu(frame: number, tree: SidebarTree, keyboard = false): Promise<number> {
  const dy = sidebarItemHeight(tree);
  const point = clientToScreen(tree.hwnd, dy * 2, Math.floor(dy / 2));
  openContextMenu(tree.hwnd, keyboard ? -1 : point.x, keyboard ? -1 : point.y);
  const popup = await waitForContextMenu(3000, frame);
  assert.ok(popup, "Favorites context menu did not open");
  return popup;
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
    `UiLanguage = en\nShowToc = false\nShowFavorites = false\nFileStates [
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
    const filter = findChildWindow(getParentWindow(getParentWindow(tree.hwnd)), "Edit");
    assert.ok(filter, "Favorites filter unavailable");
    sendText(filter, "Alpha");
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
