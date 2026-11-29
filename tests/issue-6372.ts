// Ctrl+A in Merge PDF selects every page. The dialog is owned by the frame,
// so the frame's accelerators used to turn it into the document's Select All.
//
// Run: bun tests/issue-6372.ts [--no-build]

import { mkdirSync, rmSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { ControlClient, ControlCommand } from "./control.ts";
import { IS_MAC } from "./host.ts";
import { APP_NAME, cmdId, makePdf, runStandalone, tmpPath, USE_NG } from "./util.ts";
import {
  clientToScreen,
  getMenuItemCount,
  getMenuItemId,
  getMenuItemText,
  getPopupMenuHandle,
  sleep,
} from "./winapi.ts";
import {
  choosePopupCommand,
  killAndWait,
  launchControlled,
  openContextMenu,
  pressKey,
  sendCommand,
  waitForContextMenu,
} from "./win-automation.ts";

const VK_A = 0x41;

async function merge(client: ControlClient, action = ""): Promise<{ code: number; raw: string }> {
  const res = await client.request(ControlCommand.TestMergePdf, [action, "", 0]);
  return { code: Number(res[0]), raw: String(res[1] ?? "") };
}

function itemsOf(raw: string): string {
  return /items=(\S*)/.exec(raw)?.[1] ?? "";
}

async function waitFor(what: string, f: () => Promise<boolean>) {
  const deadline = Date.now() + 5000;
  while (!(await f())) {
    if (Date.now() > deadline) {
      throw new Error(`issue-6372: ${what}`);
    }
    await sleep(100);
  }
}

export async function testit(): Promise<void> {
  const dir = tmpPath("issue-6372");
  rmSync(dir, { recursive: true, force: true });
  mkdirSync(dir, { recursive: true });
  const pdf = join(dir, "doc.pdf");
  writeFileSync(pdf, makePdf(3, 601, 0, 0), "latin1");

  const { proc, client, frame } = await launchControlled([pdf]);
  try {
    await client.waitForRenderIdle();
    await client.setNotificationsEnabled(false);
    sendCommand(frame, cmdId("CmdMergePDF"));
    await waitFor("the dialog didn't open", async () => (await merge(client)).code === 0);

    if (USE_NG) {
      // the key needs the window's first frame: until it's drawn gpui has no
      // key listener to call
      await waitFor("the dialog's window didn't draw", async () => {
        const r = await client.request(ControlCommand.TestToolWindow, ["layout", "mergepdf", "", 0, 0, 0, 0]);
        return String(r[1] ?? "").includes("hit rect");
      });
      // gpui's key flags: 1 Ctrl, 16 Command
      const r = await client.request(ControlCommand.TestToolWindow, [
        "input",
        "mergepdf",
        "key",
        VK_A,
        IS_MAC ? 16 : 1,
        0,
        0,
      ]);
      const res = String(r[1] ?? "");
      if (res !== "OK eaten=1") {
        throw new Error(`issue-6372: Ctrl+A not handled: ${res}`);
      }
    } else {
      await merge(client, "ctrla");
    }
    const want = "0:1s,0:2s,0:3s";
    let raw = "";
    await waitFor(`Ctrl+A didn't select all pages, want items=${want}`, async () => {
      raw = (await merge(client)).raw;
      return itemsOf(raw) === want;
    }).catch((e) => {
      throw new Error(`${e.message}: ${raw}`);
    });
    if (APP_NAME === "SolokPDF" && !USE_NG) {
      const hwnd = Number(/hwnd=(\d+)/.exec(raw)?.[1]);
      const rect = /rects=0:(\d+),(\d+),(\d+),(\d+):/.exec(raw);
      if (!hwnd || !rect) throw new Error(`missing merge window geometry: ${raw}`);

      async function choose(label: string, absent: string) {
        const popup = await waitForContextMenu(2500, hwnd);
        const menu = getPopupMenuHandle(popup);
        const labels = Array.from({ length: getMenuItemCount(menu) }, (_, i) =>
          getMenuItemText(menu, i).split("\t")[0]!.replaceAll("&", ""),
        );
        const pos = labels.indexOf(label);
        if (pos < 0 || labels.includes(absent) || !choosePopupCommand(popup, getMenuItemId(menu, pos))) {
          throw new Error(`wrong merge menu actions: ${labels.join(", ")}`);
        }
      }
      const VK_APPS = 0x5d;
      await pressKey(hwnd, VK_APPS);
      await choose("Remove", "Add Files...");
      await waitFor(
        "menu didn't remove the keyboard selection",
        async () => itemsOf((await merge(client)).raw) === "0:1rs,0:2rs,0:3rs",
      );
      const pt = clientToScreen(hwnd, +rect[1]! + Math.floor(+rect[3]! / 2), +rect[2]! + Math.floor(+rect[4]! / 2));
      openContextMenu(hwnd, pt.x, pt.y);
      await choose("Restore", "Remove");
      await waitFor(
        "row menu didn't restore the selected pages",
        async () => itemsOf((await merge(client)).raw) === want,
      );
      const blank = clientToScreen(hwnd, +rect[1]! - 1, +rect[2]! + Math.floor(+rect[4]! / 2));
      openContextMenu(hwnd, blank.x, blank.y);
      const popup = await waitForContextMenu(2500, hwnd);
      const menu = getPopupMenuHandle(popup);
      const labels = Array.from({ length: getMenuItemCount(menu) }, (_, i) => getMenuItemText(menu, i));
      if (!labels.includes("Add Files...") || labels.some((label) => label.includes("Remove"))) {
        throw new Error(`blank merge grid has the wrong actions: ${labels.join(", ")}`);
      }
    }
    console.log("issue-6372: OK");
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
