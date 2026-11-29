// CmdViewAsHex opens a document in a new hex view tab, and turns the tab of a
// file that failed to load into a hex view in place.

import { writeFileSync } from "node:fs";
import { ControlCommand } from "./control.ts";
import { APP_NAME, pollUntil, runStandalone, tmpPath, USE_NG } from "./util.ts";
import { getTestClipboardText } from "./test-clipboard.ts";
import {
  clientToScreen,
  getClientRect,
  getMenuItemCount,
  getMenuItemId,
  getMenuItemText,
  getPopupMenuHandle,
  getWindowText,
  isWindowVisible,
  postMessage,
  VK_DOWN,
  WM_KEYDOWN,
} from "./winapi.ts";
import {
  choosePopupCommand,
  findCanvas,
  killAndWait,
  launchControlled,
  openContextMenu,
  waitForContextMenu,
  waitForTitle,
} from "./win-automation.ts";

async function viewAsHex(file: string, expectTitle: string, bytes?: Uint8Array): Promise<void> {
  const { proc, client, frame } = await launchControlled([file]);
  try {
    await client.setNotificationsEnabled(false);
    await client.request(ControlCommand.TestInvokeCommand, ["CmdViewAsHex"]);
    const title = await waitForTitle(frame, (t) => t.includes(expectTitle)).catch(() => getWindowText(frame));
    if (!title.includes(expectTitle)) {
      throw new Error(`hex-view: title '${title}', expected '${expectTitle}'`);
    }
    if (bytes && APP_NAME === "SolokPDF" && !USE_NG) {
      const canvas = findCanvas(frame);
      await client.request(ControlCommand.TestClipboardText, ["enable"]);
      async function copy(label: string, x: number, y: number) {
        openContextMenu(canvas, x, y);
        const popup = await waitForContextMenu(2000, frame);
        const menu = getPopupMenuHandle(popup);
        const pos = Array.from({ length: getMenuItemCount(menu) }, (_, i) => i).find(
          (i) => getMenuItemText(menu, i) === label,
        );
        if (pos === undefined || !choosePopupCommand(popup, getMenuItemId(menu, pos)))
          throw new Error(`Hex menu lacks ${label}`);
        await pollUntil(() => !isWindowVisible(popup), Boolean);
        return getTestClipboardText(client);
      }
      const visible = await copy("Copy Visible Bytes", -1, -1);
      const firstRow = visible.split(/\r?\n/)[0]!.split(" ").length;
      const copied = visible
        .trim()
        .split(/\s+/)
        .map((byte) => parseInt(byte, 16));
      if (copied.length < firstRow || !copied.every((byte, i) => byte === bytes[i]))
        throw new Error("Hex menu copied different bytes");
      const point = clientToScreen(canvas, 16, Math.floor(getClientRect(canvas).bottom / 2));
      const clicked = Number(await copy("Copy Offset", point.x, point.y));
      if (!(clicked > 0 && clicked < copied.length && clicked % firstRow === 0))
        throw new Error("Hex offset did not target the clicked row");
      postMessage(canvas, WM_KEYDOWN, VK_DOWN, 1);
      if (Number(await copy("Copy Offset", -1, -1)) !== firstRow)
        throw new Error("Hex keyboard menu did not use the first visible offset");
    }
  } finally {
    await client.quit().catch(() => {});
    await killAndWait(proc);
  }
}

export async function testit(): Promise<void> {
  await viewAsHex("tests/issue-1189.pdf", "issue-1189.pdf (hex)");

  // not a PDF: the load fails and the error tab becomes the hex view
  const bad = tmpPath("hex-view-bad.pdf");
  const bytes = new Uint8Array(4096);
  for (let i = 0; i < bytes.length; i++) {
    bytes[i] = (i * 31 + (i >> 8)) & 0xff;
  }
  writeFileSync(bad, bytes);
  await viewAsHex(bad, "hex-view-bad.pdf (hex)", bytes);
  console.log("hex-view: OK");
}

if (import.meta.main) {
  await runStandalone(testit);
}
