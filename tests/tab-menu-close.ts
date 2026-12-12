// The window closed while a tab's context menu was open: TrackPopupMenu's nested
// loop ran the close and the deferred TabsCtrl delete, then the menu handler and
// BubbleMouse kept using the freed tab bar. Only an ASan build catches the
// freed read (CI: SUMATRA_TEST_EXE=out/dbg64_asan/SumatraPDF-static.exe).
//
// Run: bun tests/tab-menu-close.ts [--no-build]

import { mkdirSync, rmSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { ControlCommand } from "./control.ts";
import { APP_NAME, cmdId, makePdf, pollUntil, runStandalone, tmpPath } from "./util.ts";
import {
  clientToScreen,
  getClientRect,
  getMenuItemId,
  getPopupMenuHandle,
  getWindowText,
  postMessage,
  sendMessage,
  sleep,
  WM_COMMAND,
} from "./winapi.ts";
import {
  choosePopupCommand,
  findChildByClass,
  killAndWait,
  launchControlled,
  moveTestCursor,
  openContextMenu,
  waitForContextMenu,
} from "./win-automation.ts";

const WM_CLOSE = 0x0010;
const kExitWaitMs = 10000;

export async function testit(): Promise<void> {
  const dir = tmpPath("tab-menu-close");
  rmSync(dir, { recursive: true, force: true });
  mkdirSync(dir, { recursive: true });
  const first = "a.pdf";
  const second = APP_NAME === "SolokPDF" ? "b.txt" : "b.pdf";
  const files = [join(dir, first), join(dir, second)];
  writeFileSync(files[0]!, makePdf(2, 601, 0, 0), "latin1");
  writeFileSync(files[1]!, second.endsWith(".txt") ? "A plain text document\n" : makePdf(2, 601, 0, 0), "latin1");

  const { proc, client, frame } = await launchControlled(files);
  try {
    await client.waitForRenderIdle();
    const tabs = findChildByClass(frame, "SumatraTabsCtrlClass");
    if (!tabs) {
      throw new Error("tab-menu-close: no tab bar");
    }
    // a document tab: the home tab has no menu, so probe along the bar
    const cr = getClientRect(tabs);
    if (APP_NAME === "SolokPDF") {
      const tabRows = async () => String((await client.request(ControlCommand.TestTabWidths, []))[1] ?? "");
      const readTabs = async () => [...(await tabRows()).matchAll(/^dx=(\d+) text=(.*)$/gm)];
      const openAt = async (x: number) => {
        const point = clientToScreen(tabs, x, Math.floor(cr.bottom / 2));
        await moveTestCursor(point.x, point.y, client);
        openContextMenu(tabs, point.x, point.y);
        const popup = await waitForContextMenu(1500, frame);
        if (!popup) throw new Error("tab-menu-close: context menu did not open");
        return popup;
      };
      const openTabMenu = async (title: string, last = false) => {
        const rows = await readTabs();
        const hasTitle = (row: RegExpMatchArray) => row[2]!.includes(title);
        const idx = last ? rows.findLastIndex(hasTitle) : rows.findIndex(hasTitle);
        if (idx < 0) throw new Error(`missing tab ${title}`);
        const left = rows.slice(0, idx).reduce((sum, row) => sum + Number(row[1]), 0);
        return openAt(left + Math.floor(Number(rows[idx]![1]) / 2));
      };
      if (!getWindowText(frame).includes(second)) {
        throw new Error(`tab-menu-close: expected inactive ${first} and active ${second}`);
      }
      const move = await openTabMenu("a.pdf");
      if (!choosePopupCommand(move, cmdId("CmdMoveTabRight"))) throw new Error("inactive tab has no Move Right action");
      await pollUntil(tabRows, (raw) => raw.indexOf(second) < raw.indexOf(first), {
        error: "Move Right did not move the clicked tab",
      });
      if (!getWindowText(frame).includes(second)) throw new Error("moving an inactive tab activated it");

      const reload = await openTabMenu("a.pdf");
      if (!choosePopupCommand(reload, cmdId("CmdReloadDocument"))) throw new Error("inactive tab has no Reload action");
      await pollUntil(
        () => getWindowText(frame),
        (text) => text.includes("a.pdf"),
        {
          error: "Reload did not activate the clicked document",
        },
      );
      await client.waitForRenderIdle();
      sendMessage(frame, WM_COMMAND, cmdId("CmdPrevTab"), 0);
      await pollUntil(
        () => getWindowText(frame),
        (text) => text.includes(second),
      );

      const inactiveMenu = await openTabMenu("a.pdf");
      const close = cmdId("CmdClose");
      if (
        !inactiveMenu ||
        getMenuItemId(getPopupMenuHandle(inactiveMenu), 0) !== close ||
        !choosePopupCommand(inactiveMenu, close)
      ) {
        throw new Error("tab-menu-close: no first Close item on inactive tab");
      }
      await pollUntil(tabRows, (raw) => !raw.includes(first) && raw.includes(second), {
        timeoutMs: 2000,
        error: "tab-menu-close: Close did not act on the inactive tab",
      });
      const blank = await openAt(cr.right - 10);
      if (!choosePopupCommand(blank, cmdId("CmdReopenLastClosedFile"))) {
        throw new Error("tab bar did not offer to reopen the closed file");
      }
      await pollUntil(tabRows, (raw) => raw.includes("a.pdf"), { error: "tab bar did not reopen a.pdf" });

      const oldTabCount = (await readTabs()).length;
      const newTab = await openAt(cr.right - 10);
      if (!choosePopupCommand(newTab, cmdId("CmdNewTab"))) throw new Error("tab bar did not offer New Tab");
      await pollUntil(readTabs, (rows) => rows.length === oldTabCount + 1, { error: "New Tab did not open a tab" });
      const newHome = await openTabMenu("Home", true);
      if (!choosePopupCommand(newHome, close)) throw new Error("the extra Home tab did not offer Close");
      await pollUntil(readTabs, (rows) => rows.length === oldTabCount, {
        error: "Close did not close the extra Home tab",
      });
    }
    let menu = 0;
    for (let x = 40; x < cr.right && !menu; x += 80) {
      const pt = clientToScreen(tabs, x, Math.floor(cr.bottom / 2));
      openContextMenu(tabs, pt.x, pt.y);
      menu = await waitForContextMenu(500);
    }
    if (!menu) {
      throw new Error("tab-menu-close: tab menu did not open");
    }

    // the menu loop dispatches the close
    postMessage(frame, WM_CLOSE, 0, 0);
    const deadline = Date.now() + kExitWaitMs;
    while (proc.exitCode === null && Date.now() < deadline) {
      await sleep(50);
    }
    if (proc.exitCode === null) {
      throw new Error("tab-menu-close: app did not exit");
    }
    if (proc.exitCode !== 0) {
      throw new Error(`tab-menu-close: app exited with ${proc.exitCode}`);
    }
    console.log("tab-menu-close: OK");
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
