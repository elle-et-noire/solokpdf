import { strict as assert } from "node:assert";
import { existsSync, writeFileSync } from "node:fs";
import { cmdId, makeTextPdf, pollUntil, runStandalone, tmpPath, USE_NG, writeAppdata } from "./util";
import {
  choosePopupCommand,
  findCanvas,
  killAndWait,
  launchControlled,
  moveTestCursor,
  openContextMenu,
  waitForContextMenu,
} from "./win-automation";
import {
  clientToScreen,
  getClientRect,
  getMenuItemCount,
  getMenuItemId,
  getPopupMenuHandle,
  getWindowRect,
  packCoords,
  postMessage,
  sendMessage,
  VK_DOWN,
  VK_ESCAPE,
  VK_UP,
  WM_KEYDOWN,
  WM_RBUTTONDOWN,
  WM_RBUTTONUP,
} from "./winapi";

const kForget = cmdId("CmdForgetSelectedDocument");
const kDelete = cmdId("CmdDeleteFile");

function menuIds(popup: number): number[] {
  const menu = getPopupMenuHandle(popup);
  return Array.from({ length: getMenuItemCount(menu) }, (_, i) => getMenuItemId(menu, i));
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
