import { strict as assert } from "node:assert";
import { existsSync, writeFileSync } from "node:fs";
import { APP_NAME, cmdId, makeTextPdf, pollUntil, runStandalone, tmpPath, USE_NG, writeAppdata } from "./util";
import { ControlCommand } from "./control";
import { getTestClipboardText } from "./test-clipboard";
import {
  choosePopupCommand,
  findCanvas,
  FRAME_CLASS,
  killAndWait,
  launchControlled,
  moveTestCursor,
  openContextMenu,
  waitForContextMenu,
} from "./win-automation";
import {
  clientToScreen,
  enumWindows,
  getClassName,
  getClientRect,
  getMenuItemChecked,
  getMenuItemCount,
  getMenuItemId,
  getMenuItemText,
  getPopupMenuHandle,
  getWindowRect,
  getWindowPid,
  getWindowText,
  isWindowVisible,
  packCoords,
  postMessage,
  sendMessage,
  VK_DOWN,
  VK_ESCAPE,
  VK_UP,
  WM_KEYDOWN,
  WM_CLOSE,
  WM_COMMAND,
  WM_RBUTTONDOWN,
  WM_RBUTTONUP,
} from "./winapi";

const kForget = cmdId("CmdForgetSelectedDocument");
const kDelete = cmdId("CmdDeleteFile");

function menuIds(popup: number): number[] {
  const menu = getPopupMenuHandle(popup);
  return Array.from({ length: getMenuItemCount(menu) }, (_, i) => getMenuItemId(menu, i));
}

function menuItem(popup: number, text: string) {
  const menu = getPopupMenuHandle(popup);
  for (let i = 0; i < getMenuItemCount(menu); i++) {
    if (getMenuItemText(menu, i) === text) return { id: getMenuItemId(menu, i), checked: getMenuItemChecked(menu, i) };
  }
  throw new Error(`Home menu is missing ${text}`);
}

async function checkView(mode: "list" | "thumbnails"): Promise<void> {
  const pdfs = [tmpPath(`home-context-${mode}-alpha.pdf`), tmpPath(`home-context-${mode}-beta.pdf`)];
  const files = pdfs.map((path, i) => `  [\n    FilePath = ${path}\n    OpenCount = ${2 - i}\n  ]`).join("\n");
  for (const path of pdfs) writeFileSync(path, makeTextPdf(path));
  const appdata = writeAppdata(
    `home-context-${mode}`,
    `UiLanguage = en\nRememberOpenedFiles = true\nShowStartPage = true\nHomePageViewMode = ${mode}\nFileStates [\n${files}\n]\n`,
  );
  const { proc, client, frame } = await launchControlled(["-appdata", appdata]);
  try {
    const canvas = findCanvas(frame);
    const initial = await pollUntil(
      () => client.homeSelection(),
      (h) => h.ready && h.entries === 2,
    );
    const [alpha, beta] = pdfs;
    if (initial.path !== alpha) sendMessage(canvas, WM_KEYDOWN, initial.sel < 0 ? VK_DOWN : VK_UP, 0);
    const selected = await pollUntil(
      () => client.homeSelection(),
      (h) => h.path === alpha,
      { error: (h) => `${mode}: could not select Alpha (${h.raw})` },
    );

    const mouseMenu = async (x: number, y: number) => {
      const pt = clientToScreen(canvas, x, y);
      await moveTestCursor(pt.x, pt.y, client);
      const lp = packCoords(x, y);
      sendMessage(canvas, WM_RBUTTONDOWN, 0, lp);
      postMessage(canvas, WM_RBUTTONUP, 0, lp);
      return waitForContextMenu(500, frame);
    };
    const cr = getClientRect(canvas);
    const [x, y, w, h] = selected.open;
    for (const [where, atX, atY] of [
      ["margin", cr.right - 8, cr.bottom - 8],
      ["heading", x! + Math.floor(w! / 2), y! + Math.floor(h! / 2)],
    ] as const) {
      const popup = await mouseMenu(atX, atY);
      if (popup) {
        const ids = menuIds(popup);
        postMessage(popup, WM_KEYDOWN, VK_ESCAPE, 0);
        assert.ok(!ids.includes(kForget) && !ids.includes(kDelete), `${mode}: ${where} offered file removal`);
        await pollUntil(() => !isWindowVisible(popup), Boolean);
      }
    }

    openContextMenu(frame, -1, -1);
    const popup = await waitForContextMenu(3000, frame);
    assert.ok(popup, `${mode}: keyboard menu did not open`);
    assert.ok(menuIds(popup).includes(kForget), `${mode}: keyboard menu did not target Alpha`);
    const [rowX, rowY, , rowHeight] = selected.selRect;
    const anchor = clientToScreen(canvas, rowX!, rowY! + rowHeight!);
    assert.ok(
      Math.abs(getWindowRect(popup).top - anchor.y) <= rowHeight! / 2,
      `${mode}: keyboard menu did not open beside the selected entry`,
    );
    sendMessage(canvas, WM_KEYDOWN, VK_DOWN, 0);
    assert.equal((await client.homeSelection()).path, beta, `${mode}: selection did not change under the menu`);
    assert.ok(choosePopupCommand(popup, kForget));
    await pollUntil(
      () => client.homeSelection(),
      (current) => current.entries === 1,
    );
    sendMessage(canvas, WM_KEYDOWN, VK_DOWN, 0);
    assert.equal((await client.homeSelection()).path, beta, `${mode}: Alpha should be the file removed from history`);
    assert.ok(existsSync(alpha!), `${mode}: forgetting Alpha removed the file from disk`);

    if (APP_NAME === "SolokPDF") {
      const blankMenu = () => mouseMenu(cr.right - 8, cr.bottom - 8);
      const choose = async (popup: number, id: number) => {
        assert.ok(popup && choosePopupCommand(popup, id));
        await pollUntil(() => !isWindowVisible(popup), Boolean);
      };
      const view = await blankMenu();
      assert.equal(menuItem(view, "List View").checked, mode === "list");
      await choose(view, menuItem(view, mode === "list" ? "Thumbnail View" : "List View").id);
      await pollUntil(
        () => client.homeSelection(),
        (home) => home.listView !== (mode === "list"),
      );
      const sort = await blankMenu();
      const recent = menuItem(sort, "Sort by Most Recent");
      await choose(sort, recent.checked ? menuItem(sort, "Sort by Most Read").id : recent.id);
      const progress = await blankMenu();
      assert.notEqual(menuItem(progress, "Sort by Most Recent").checked, recent.checked);
      const progressItem = menuItem(progress, "Show Reading Progress");
      await choose(progress, progressItem.id);
      const after = await blankMenu();
      assert.notEqual(menuItem(after, "Show Reading Progress").checked, progressItem.checked);
      postMessage(after, WM_KEYDOWN, VK_ESCAPE, 0);
      await pollUntil(() => !isWindowVisible(after), Boolean);

      const selectedMenu = async () => {
        if (!(await client.homeSelection()).path) sendMessage(canvas, WM_KEYDOWN, VK_DOWN, 0);
        openContextMenu(frame, -1, -1);
        return waitForContextMenu(2000, frame);
      };
      await client.request(ControlCommand.TestClipboardText, ["enable"]);
      await choose(await selectedMenu(), cmdId("CmdCopyFilePath"));
      assert.equal(await getTestClipboardText(client), beta);
      const separate = await selectedMenu();
      await choose(separate, menuItem(separate, "Open in New Window").id);
      const another = await pollUntil(() => {
        let target = 0;
        enumWindows((hwnd) => {
          if (
            hwnd !== frame &&
            getWindowPid(hwnd) === proc.pid &&
            getClassName(hwnd) === FRAME_CLASS &&
            getWindowText(hwnd).includes("beta.pdf")
          ) {
            target = hwnd;
            return false;
          }
          return true;
        });
        return target;
      }, Boolean);
      assert.ok(another);
      postMessage(another, WM_CLOSE, 0, 0);
      await pollUntil(() => !isWindowVisible(another), Boolean);

      sendMessage(frame, WM_COMMAND, cmdId("CmdNewTab"), 0);
      const tabs = async () => String((await client.request(ControlCommand.TestTabWidths, []))[1]);
      const beforeTabs = (await tabs()).match(/^dx=/gm)?.length ?? 0;
      const newTab = await selectedMenu();
      await choose(newTab, menuItem(newTab, "Open in New Tab").id);
      await pollUntil(tabs, (raw) => raw.includes("beta.pdf") && raw.match(/^dx=/gm)?.length === beforeTabs + 1, {
        error: "Open in New Tab replaced the extra Home tab",
      });
    }
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

export async function testit(): Promise<void> {
  if (USE_NG) return;
  await checkView("list");
  await checkView("thumbnails");
}

if (import.meta.main) await runStandalone(testit);
