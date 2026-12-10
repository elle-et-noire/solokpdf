// In SumatraPDF the File menu's recent files are CmdFileHistory commands
// carrying the file path as an argument: each entry needs its own id, the id
// must survive a menu rebuild, and invoking it must open that file.
// SolokPDF opens history from Home and uses Ctrl+Shift+T for closed tabs.
import assert from "node:assert/strict";
import { copyFileSync, readFileSync, unlinkSync } from "node:fs";
import { join } from "node:path";
import { ControlCommand, waitForHome, type ControlClient } from "./control.ts";
import { APP_NAME, ROOT, USE_NG, cmdId, pollUntil, runStandalone, tmpPath } from "./util.ts";
import {
  findCanvas,
  findChildByClass,
  killAndWait,
  launchControlled,
  pressKey,
  waitForContextMenu,
  waitForTitle,
} from "./win-automation.ts";
import {
  getMenuItemCount,
  getMenuItemId,
  getMenuItemText,
  getControlText,
  getFocusedHwnd,
  getPopupMenuHandle,
  postMessage,
  sendMessage,
  VK_ESCAPE,
  VK_RETURN,
  WM_CHAR,
  WM_KEYDOWN,
} from "./winapi.ts";

const WM_COMMAND = 0x0111;
// the menu bar toolbar posts kMenuBarCmdFirst + <top level menu index> (Menu.cpp)
const kMenuBarCmdFirst = 50000;
// a re-open within 500ms of dismissing the popup is treated as toggle-close
const kMenuReopenMs = 510;

const docA = join(ROOT, "tests", "issue-1189.pdf");
const docB = join(ROOT, "tests", "issue-3219.pdf");

// the ids of the File menu entries whose label contains one of `names`
async function fileMenuIds(
  frame: number,
  names: string[],
  client: { request: (cmd: ControlCommand, args: (string | number)[]) => Promise<unknown[]> },
): Promise<number[]> {
  if (USE_NG) {
    const res = await client.request(ControlCommand.TestMainMenu, ["history"]);
    if (res[0] !== 0) {
      throw new Error(`recent files menu: ${String(res[1] ?? "")}`);
    }
    const ids = new Array(names.length).fill(0);
    for (const line of String(res[1] ?? "").split("\n")) {
      const m = /^id=(\d+) text=(.*)$/.exec(line.trim());
      if (!m) {
        continue;
      }
      const idx = names.findIndex((n) => m[2]!.includes(n));
      if (idx >= 0) {
        ids[idx] = Number(m[1]);
      }
    }
    return ids;
  }
  postMessage(frame, WM_COMMAND, kMenuBarCmdFirst, 0);
  const popup = await waitForContextMenu(1500, frame);
  const menu = getPopupMenuHandle(popup);
  const ids = new Array(names.length).fill(0);
  for (let i = 0; i < getMenuItemCount(menu); i++) {
    const text = getMenuItemText(menu, i);
    const idx = names.findIndex((n) => text.includes(n));
    if (idx >= 0) {
      ids[idx] = getMenuItemId(menu, i);
    }
  }
  await pressKey(frame, VK_ESCAPE, 0);
  return ids;
}

async function checkSolokHistory(frame: number, client: ControlClient, recent: string, log: string): Promise<void> {
  assert.deepEqual(await fileMenuIds(frame, ["issue-1189", "issue-3219"], client), [0, 0]);

  const press = async (mods: string[], wait: () => Promise<unknown>) => {
    await client.request(ControlCommand.TestFocusState, ["activate"]);
    for (const mod of mods) await client.request(ControlCommand.TestFocusState, [`${mod}-down`]);
    try {
      postMessage(getFocusedHwnd(frame) || frame, WM_KEYDOWN, 0x54 /* T */, 0);
      await wait();
    } finally {
      for (const mod of mods) await client.request(ControlCommand.TestFocusState, [`${mod}-up`]);
    }
  };
  sendMessage(frame, WM_COMMAND, cmdId("CmdCloseCurrentDocument"), 0);
  await waitForTitle(frame, (t) => t.includes("issue-1189"));
  await press(["ctrl", "shift"], () => waitForTitle(frame, (t) => t.includes("issue-3219")));
  sendMessage(frame, WM_COMMAND, cmdId("CmdCloseCurrentDocument"), 0);
  await press(["ctrl"], () => waitForHome(client, (s) => s.entries >= 2, "Home did not list the opened documents"));
  const canvas = findCanvas(frame);
  const edit = findChildByClass(canvas, "Edit");
  assert.ok(edit, "Home search is missing");
  await client.request(ControlCommand.TestFocusState, ["activate"]);
  postMessage(canvas, WM_KEYDOWN, "F".charCodeAt(0), 0);
  await pollUntil(
    () => getControlText(edit).toLowerCase(),
    (s) => s === "f",
    {
      error: "a printable shortcut did not reach Home search",
    },
  );
  await pressKey(edit, VK_ESCAPE, 0);
  await pollUntil(
    () => getFocusedHwnd(frame),
    (hwnd) => hwnd === canvas,
    {
      error: "Esc in search did not return to Home",
    },
  );
  sendMessage(canvas, WM_CHAR, "i".charCodeAt(0), 0);
  assert.equal(getFocusedHwnd(frame), edit, "typing on Home did not focus search");
  for (const ch of "ssue-3219.pdf") sendMessage(edit, WM_CHAR, ch.charCodeAt(0), 0);
  const found = await waitForHome(client, (s) => s.entries === 1, "Home did not filter the file history");
  assert.equal(found.path, recent);

  await press(["ctrl"], () =>
    waitForHome(client, (s) => s.entries >= 2 && getControlText(edit) === "", "new Home inherited the search"),
  );
  sendMessage(frame, WM_COMMAND, cmdId("CmdCloseCurrentDocument"), 0);
  await waitForHome(client, (s) => s.entries === 1, "returning to the original Home lost its search");
  assert.equal(getControlText(edit), "issue-3219.pdf");
  await client.request(ControlCommand.TestFocusState, ["activate"]);
  sendMessage(frame, WM_COMMAND, cmdId("CmdFindFirst"), 0);

  await pressKey(edit, VK_RETURN, 0);
  await pollUntil(
    () => getFocusedHwnd(frame),
    (hwnd) => hwnd === canvas,
    {
      error: "Enter in search did not focus the results",
    },
  );
  await pressKey(canvas, VK_RETURN, 0);
  await waitForTitle(frame, (t) => t.includes("issue-3219"));

  sendMessage(frame, WM_COMMAND, cmdId("CmdCloseCurrentDocument"), 0);
  await waitForTitle(frame, (t) => t.includes("issue-1189"));
  unlinkSync(recent);
  sendMessage(frame, WM_COMMAND, cmdId("CmdReopenLastClosedFile"), 0);
  await pollUntil(() => readFileSync(log, "utf8").includes(`MarkFileInexistent: '${recent}'`), Boolean, {
    error: "reopening a deleted PDF did not report the missing file",
  });
  const [, current] = await client.request(ControlCommand.TestCurrentTab);
  assert.ok(String(current).includes(docA), "a missing file replaced the current tab");
}

export async function testit(): Promise<void> {
  const solok = APP_NAME === "SolokPDF" && !USE_NG;
  const recent = solok ? tmpPath("issue-3219.pdf") : docB;
  const log = tmpPath("recent-files-menu.log");
  if (solok) copyFileSync(docB, recent);
  const { proc, client, frame } = await launchControlled(["-log-to-file", log, docA, recent]);
  try {
    await waitForTitle(frame, (t) => t.includes("issue-3219"));
    // the File menu only exists as a menu bar, which is off by default here
    sendMessage(frame, WM_COMMAND, cmdId("CmdToggleMenuBar"), 0);
    if (solok) {
      await checkSolokHistory(frame, client, recent, log);
      return;
    }

    const [idA, idB] = await fileMenuIds(frame, ["issue-1189", "issue-3219"], client);
    if (!idA || !idB) {
      throw new Error(`recent files missing from the File menu: ${idA}, ${idB}`);
    }
    if (idA === idB) {
      throw new Error(`recent files share command id ${idA}`);
    }

    if (!USE_NG) {
      await Bun.sleep(kMenuReopenMs);
    }
    const [idA2] = await fileMenuIds(frame, ["issue-1189"], client);
    if (idA2 !== idA) {
      throw new Error(`command id changed when the menu was rebuilt: ${idA} -> ${idA2}`);
    }

    // close the document, then open it again from the recent files
    sendMessage(frame, WM_COMMAND, cmdId("CmdPrevTab"), 0);
    await waitForTitle(frame, (t) => t.includes("issue-1189"));
    sendMessage(frame, WM_COMMAND, cmdId("CmdCloseCurrentDocument"), 0);
    await waitForTitle(frame, (t) => !t.includes("issue-1189"));
    sendMessage(frame, WM_COMMAND, idA, 0);
    await waitForTitle(frame, (t) => t.includes("issue-1189"));
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
