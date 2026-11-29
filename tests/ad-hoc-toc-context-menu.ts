import { strict as assert } from "node:assert";
import { existsSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { ControlCommand } from "./control";
import {
  findSidebarTree,
  sidebarItemHeight,
  sidebarRows,
  sidebarRowText,
  sidebarSelection,
  sidebarSelectRow,
} from "./sidebar-tree";
import { getTestClipboardText, setTestClipboardText } from "./test-clipboard";
import { APP_NAME, assemblePdf, makeTextPdf, pollUntil, runStandalone, tmpPath, USE_NG, writeAppdata } from "./util";
import {
  activateTestFrame,
  choosePopupCommand,
  killAndWait,
  launchControlled,
  moveTestCursor,
  waitForContextMenu,
} from "./win-automation";
import {
  clientToScreen,
  findChildWindow,
  getClientRect,
  getControlText,
  getFocusedHwnd,
  getMenuItemChecked,
  getMenuItemCount,
  getMenuItemId,
  getMenuItemText,
  getParentWindow,
  getPopupMenuHandle,
  isWindowVisible,
  packCoords,
  postMessage,
  sendMessage,
  sendText,
  VK_DOWN,
  VK_ESCAPE,
  WM_KEYDOWN,
  WM_KEYUP,
  WM_RBUTTONDOWN,
  WM_RBUTTONUP,
} from "./winapi";

const kMenuKey = 0x5d;
const kF10 = 0x79;
const kKeyRelease = 0xc0000001;
const kSysKeyDown = 0x0104;
const kSysKeyUp = 0x0105;
const kGo = "Go to Bookmark";
const kCopy = "Copy Bookmark Title";
const kSameLevel = "Collapse Same Level";
const kSearch = "Search Bookmarks";
const kClear = "Clear Bookmark Search";
const kHighlight = "Highlight Only the Current Item";
const kWrap = "Wrap Bookmark Titles";
const tocSettings = [kHighlight, "Show Page Numbers", kWrap];
const kUrl = "https://example.com/bookmark";
const kAttachment = "Bookmark attachment payload";

function makePdf(path: string) {
  const inner = makeTextPdf("Bookmark attachment PDF").toString("latin1");
  const embed = (data: string) => `<< /Type /EmbeddedFile /Length ${data.length} >>\nstream\n${data}\nendstream`;
  writeFileSync(
    path,
    assemblePdf([
      "<< /Type /Catalog /Pages 2 0 R /Outlines 6 0 R /Names << /EmbeddedFiles << /Names [(notes.txt) 14 0 R (sample.pdf) 16 0 R] >> >> >>",
      "<< /Type /Pages /Count 3 /Kids [3 0 R 4 0 R 5 0 R] >>",
      ...Array(3).fill("<< /Type /Page /Parent 2 0 R /MediaBox [0 0 300 500] >>"),
      "<< /Type /Outlines /First 7 0 R /Last 13 0 R /Count 3 >>",
      "<< /Title (Alpha) /Parent 6 0 R /Next 9 0 R /First 8 0 R /Last 8 0 R /Count -1 /Dest [3 0 R /Fit] >>",
      "<< /Title (Alpha child) /Parent 7 0 R /Dest [3 0 R /Fit] >>",
      "<< /Title (Beta) /Parent 6 0 R /Prev 7 0 R /Next 13 0 R /First 10 0 R /Last 10 0 R /Count -3 /Dest [4 0 R /Fit] >>",
      "<< /Title (Beta child) /Parent 9 0 R /First 11 0 R /Last 11 0 R /Count -2 /Dest [4 0 R /Fit] >>",
      "<< /Title (Beta section) /Parent 10 0 R /First 12 0 R /Last 12 0 R /Count -1 /Dest [4 0 R /Fit] >>",
      "<< /Title (Beta last) /Parent 11 0 R /Dest [5 0 R /Fit] >>",
      `<< /Title (Web link) /Parent 6 0 R /Prev 9 0 R /A << /S /URI /URI (${kUrl}) >> >>`,
      "<< /Type /Filespec /F (notes.txt) /UF (notes.txt) /EF << /F 15 0 R >> >>",
      embed(kAttachment),
      "<< /Type /Filespec /F (sample.pdf) /UF (sample.pdf) /EF << /F 17 0 R >> >>",
      embed(inner),
    ]),
    "latin1",
  );
}

export async function testit() {
  if (USE_NG) return;
  const pdf = tmpPath("toc-context-menu.pdf");
  const log = tmpPath("toc-context-menu.log");
  makePdf(pdf);
  rmSync(log, { force: true });
  const appdata = writeAppdata(
    "toc-context-menu",
    `UiLanguage = en
ShowToc = true
ShowFavorites = false
SmoothScroll = false
FileStates [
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
]
`,
  );
  const { proc, client, frame } = await launchControlled([
    "-appdata",
    appdata,
    "-view",
    "single page",
    "-log-to-file",
    log,
    pdf,
  ]);
  try {
    await client.waitForRenderIdle();
    await activateTestFrame(client);
    const tree = await pollUntil(() => findSidebarTree(frame, true), Boolean, { error: "Bookmarks tree missing" });
    assert.ok(tree?.virtual, "expected the virtual bookmarks tree");
    const hwnd = tree.hwnd;
    const edit = findChildWindow(getParentWindow(getParentWindow(hwnd)), "Edit");
    assert.ok(edit, "bookmark search box missing");
    const dy = sidebarItemHeight(tree);
    const rows = () => Array.from({ length: sidebarRows(tree) }, (_, i) => sidebarRowText(tree, i));
    const indexOf = (title: string) => {
      const index = rows().indexOf(title);
      assert.notEqual(index, -1, `missing row ${title} in ${rows()}`);
      return index;
    };
    const selected = () => sidebarRowText(tree, Number(sidebarSelection(tree)) - 1);
    const scroll = async () => String((await client.request(ControlCommand.TestScrollState))[1]);
    const expectPage = (page: number) =>
      pollUntil(scroll, (state) => new RegExp(`page=${page}\\b`).test(state), {
        error: (state) => `expected page ${page}, got ${state}`,
      });
    const waitMenu = async (source: string) => {
      const popup = await waitForContextMenu(3000, frame);
      assert.ok(popup, `bookmarks popup did not open for ${source}`);
      const menu = getPopupMenuHandle(popup);
      const ids = new Map<string, number>();
      for (let i = 0; i < getMenuItemCount(menu); i++) {
        const text = getMenuItemText(menu, i).split("\t")[0]!.replaceAll("&", "");
        if (text) ids.set(text, getMenuItemId(menu, i));
      }
      return { ids, popup, menu };
    };
    const mouseMenu = async (title?: string) => {
      const y = title === undefined ? getClientRect(hwnd).bottom - dy : indexOf(title) * dy + Math.floor(dy / 2);
      assert.ok(y < getClientRect(hwnd).bottom);
      if (title === undefined) assert.ok(y >= sidebarRows(tree) * dy, "fixture needs blank space");
      const x = dy * 4;
      const pt = clientToScreen(hwnd, x, y);
      await moveTestCursor(pt.x, pt.y, client);
      const lp = packCoords(x, y);
      sendMessage(hwnd, WM_RBUTTONDOWN, 0, lp);
      postMessage(hwnd, WM_RBUTTONUP, 0, lp);
      return waitMenu(title ?? "blank space");
    };
    const choose = async (menu: Awaited<ReturnType<typeof waitMenu>>, title: string) => {
      const id = menu.ids.get(title);
      assert.ok(id, `missing menu item ${title} in ${[...menu.ids.keys()]}`);
      assert.ok(choosePopupCommand(menu.popup, id));
      await pollUntil(
        () => isWindowVisible(menu.popup),
        (visible) => !visible,
      );
    };
    const blankMenu = async () => {
      const menu = await mouseMenu();
      assert.deepEqual(
        [...menu.ids.keys()],
        [
          "Expand All",
          "Collapse All",
          "Expand to Level 1",
          "Expand to Level 2",
          "Expand to Level 3",
          "Expand to Current Page",
          kSearch,
          ...(getControlText(edit) ? [kClear] : []),
          ...tocSettings,
        ],
      );
      const wrap = [...Array(getMenuItemCount(menu.menu)).keys()].find(
        (i) => getMenuItemId(menu.menu, i) === menu.ids.get(kWrap),
      );
      assert.notEqual(wrap, undefined);
      assert.equal(getMenuItemChecked(menu.menu, wrap!), APP_NAME === "SolokPDF");
      return menu;
    };

    sidebarSelectRow(tree, indexOf("Alpha"));
    const betaMenu = await mouseMenu("Beta");
    assert.equal(selected(), "Alpha");
    await expectPage(1);
    assert.deepEqual([...betaMenu.ids.keys()].slice(0, 6), [
      kGo,
      kCopy,
      "Remove page 2 from favorites",
      "Expand Chapter",
      "Collapse Chapter",
      kSameLevel,
    ]);
    await choose(betaMenu, kCopy);
    assert.equal(await getTestClipboardText(client), "Beta");
    assert.equal(selected(), "Alpha");
    await choose(await mouseMenu("Beta"), "Remove page 2 from favorites");
    const [, favorites] = await client.request(ControlCommand.TestFavoriteNav, ["list"]);
    assert.match(String(favorites), /Alpha@1/);
    assert.doesNotMatch(String(favorites), /Beta@2/);
    const navigate = await mouseMenu("Beta");
    assert.ok(navigate.ids.has("Add page 2 to favorites"));
    await choose(navigate, kGo);
    await expectPage(2);
    assert.equal(selected(), "Beta");

    await choose(await mouseMenu("Beta"), "Expand Chapter");
    assert.ok(rows().includes("Beta last") && !rows().includes("Alpha child"));
    await choose(await mouseMenu("Beta"), "Collapse Chapter");
    assert.ok(!rows().includes("Beta child"));
    await choose(await blankMenu(), "Expand All");
    sidebarSelectRow(tree, indexOf("Alpha child"));
    await choose(await mouseMenu("Beta"), kSameLevel);
    assert.ok(!rows().includes("Alpha child") && !rows().includes("Beta child"));
    await choose(await blankMenu(), "Expand to Level 2");
    assert.ok(rows().includes("Alpha child") && rows().includes("Beta child") && !rows().includes("Beta section"));
    await choose(await blankMenu(), "Expand to Level 3");
    assert.ok(rows().includes("Beta section") && !rows().includes("Beta last"));
    await choose(await blankMenu(), "Expand All");
    await choose(await mouseMenu("Beta last"), kGo);
    await expectPage(3);
    await choose(await blankMenu(), "Collapse All");
    assert.ok(!rows().includes("Beta child"));
    await choose(await blankMenu(), "Expand to Current Page");
    assert.equal(selected(), "Beta last");
    await expectPage(3);
    await choose(await blankMenu(), "Expand to Level 1");
    assert.ok(!rows().includes("Beta child"));

    await choose(await blankMenu(), kSearch);
    await pollUntil(
      () => getFocusedHwnd(frame),
      (focus) => focus === edit,
      { error: "search box did not receive focus" },
    );
    sendText(edit, "Beta");
    assert.ok(rows().length > 0 && rows().every((row) => row.startsWith("Beta")));
    const stale = await mouseMenu("Beta");
    await setTestClipboardText(client, "unchanged");
    sendText(edit, "Alpha");
    await choose(stale, kCopy);
    assert.equal(await getTestClipboardText(client), "unchanged", "popup used a row from a replaced model");
    await choose(await blankMenu(), kClear);
    assert.equal(getControlText(edit), "");
    assert.ok(rows().includes("Alpha") && rows().includes("Beta"));
    sendText(edit, "no matching bookmarks");
    assert.equal(sidebarRows(tree), 0);
    const noMatches = await mouseMenu();
    assert.deepEqual([...noMatches.ids.keys()], [kSearch, kClear, ...tocSettings]);
    await choose(noMatches, kClear);
    assert.ok(rows().includes("Alpha") && rows().includes("Beta"));

    postMessage(edit, WM_KEYDOWN, VK_DOWN, 1);
    await pollUntil(
      () => getFocusedHwnd(frame),
      (focus) => focus === hwnd,
      { error: "tree did not receive focus" },
    );
    for (const [key, down, up, title] of [
      [kMenuKey, WM_KEYDOWN, WM_KEYUP, "Alpha"],
      [kF10, WM_KEYDOWN, WM_KEYUP, "Beta"],
      [kF10, kSysKeyDown, kSysKeyUp, "Alpha"],
    ] as const) {
      sidebarSelectRow(tree, indexOf(title));
      if (key === kF10) await client.request(ControlCommand.TestFocusState, ["shift-down"]);
      try {
        postMessage(hwnd, down, key, 1);
        postMessage(hwnd, up, key, kKeyRelease);
        const menu = await waitMenu(key === kF10 ? "Shift+F10" : "the Menu key");
        assert.ok(menu.ids.has(kSameLevel));
        await choose(menu, kCopy);
        assert.equal(await getTestClipboardText(client), title);
      } finally {
        if (key === kF10) await client.request(ControlCommand.TestFocusState, ["shift-up"]);
      }
    }

    const link = await mouseMenu("Web link");
    assert.deepEqual([...link.ids.keys()].slice(0, 4), ["Open Link", kCopy, "Copy Link Address", kSameLevel]);
    assert.ok(!link.ids.has(kGo) && !link.ids.has("Expand Chapter"));
    await choose(link, "Copy Link Address");
    assert.equal(await getTestClipboardText(client), kUrl);
    await choose(await mouseMenu("Web link"), "Open Link");
    await pollUntil(
      () => existsSync(log) && readFileSync(log, "utf8").includes("Blocked shell launch during testing"),
      Boolean,
    );

    const saved = tmpPath("toc-context-menu-saved.txt");
    rmSync(saved, { force: true });
    await client.request(ControlCommand.TestSaveFileName, [saved]);
    const text = await mouseMenu("notes.txt");
    assert.ok(text.ids.has("Save Attachment...") && !text.ids.has("Open Attachment") && !text.ids.has(kGo));
    await choose(text, "Save Attachment...");
    await pollUntil(() => existsSync(saved), Boolean);
    assert.equal(readFileSync(saved, "utf8"), kAttachment);
    await choose(await mouseMenu("sample.pdf"), "Open Attachment");
    await pollUntil(
      () => client.request(ControlCommand.TestCurrentPdf, ["Bookmark attachment PDF"]),
      (r) => r[0] === 0,
    );
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

if (import.meta.main) await runStandalone(testit);
