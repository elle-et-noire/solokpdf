// The app icon at the left of the caption (tabs in the title bar) moves the
// window when dragged, like in 3.2 - 3.6.1: a steady, big enough target for
// touch. A click without a drag still opens the system menu.
//
// SolokPDF has no icon in the title bar (ADR-024): the tabs start at the
// caption's edge, and a right-click on the title bar or Alt+Space opens the
// system menu.
//
// Run: bun tests/issue-6261.ts [--no-build]

import { writeFileSync } from "node:fs";
import { IS_MAC } from "./host.ts";
import { APP_NAME, makeOnePagePdf, runStandalone, tmpPath } from "./util.ts";
import {
  clientToScreen,
  getMenuItemCount,
  getMenuItemId,
  getPopupMenuHandle,
  MK_LBUTTON,
  packCoords,
  postMessage,
  sleep,
  VK_ESCAPE,
  WM_KEYDOWN,
  WM_LBUTTONDOWN,
  WM_LBUTTONUP,
  WM_MOUSEMOVE,
} from "./winapi.ts";
import { moveTestCursor, killAndWait, launchControlled, waitForContextMenu } from "./win-automation.ts";
import type { ControlClient } from "./control.ts";

const WM_NCRBUTTONUP = 0x00a5;
const WM_SYSCHAR = 0x0106;
const HTCAPTION = 2;
const SC_CLOSE = 0xf060;

async function waitFor(what: string, f: () => boolean | Promise<boolean>, timeoutMs = 3000) {
  const deadline = Date.now() + timeoutMs;
  while (!(await f())) {
    if (Date.now() > deadline) {
      throw new Error(`issue-6261: ${what}`);
    }
    await sleep(30);
  }
}

// posts a mouse message at client pt, with the real cursor there too: the
// move loop and SetCapture look at it
async function mouse(frame: number, msg: number, mk: number, pt: { x: number; y: number }) {
  const screen = clientToScreen(frame, pt.x, pt.y);
  await moveTestCursor(screen.x, screen.y);
  postMessage(frame, msg, mk, packCoords(pt.x, pt.y));
}

// waits for the system menu (it has Close), then closes it
async function expectSystemMenu(how: string): Promise<void> {
  const menu = await waitForContextMenu(3000);
  if (!menu) {
    throw new Error(`issue-6261: ${how} didn't open the system menu`);
  }
  const hmenu = getPopupMenuHandle(menu);
  const ids = Array.from({ length: getMenuItemCount(hmenu) }, (_, i) => getMenuItemId(hmenu, i));
  postMessage(menu, WM_KEYDOWN, VK_ESCAPE, 0);
  await waitFor("the system menu didn't close", async () => (await waitForContextMenu(50)) === 0);
  if (!ids.includes(SC_CLOSE)) {
    throw new Error(`issue-6261: ${how} opened another menu: ${ids.join(",")}`);
  }
}

async function testNoIcon(client: ControlClient, frame: number): Promise<void> {
  const info = await client.layout("get");
  const row = info.nodes.find((n) => n.path === "caption/0");
  const icon = info.nodes.find((n) => n.path === "caption/0/0");
  if (!row || !icon) {
    throw new Error(`issue-6261: no caption row: ${info.raw}`);
  }
  if (icon.visible && icon.rect.dx > 0) {
    throw new Error(`issue-6261: the title bar shows the app icon: ${JSON.stringify(icon)}`);
  }
  // the first shown part of the row starts at its edge: no gap where the icon was
  const shown = info.nodes.filter((n) => /^caption\/0\/\d+$/.test(n.path) && n.visible && n.rect.dx > 0);
  const first = Math.min(...shown.map((n) => n.rect.x));
  if (first !== row.rect.x) {
    throw new Error(`issue-6261: the caption starts ${first - row.rect.x}px in: ${JSON.stringify(shown)}`);
  }

  // the gap before the window buttons is title bar (the drag spacer with the menu bar shown)
  const gap = ["caption/0/5", "caption/0/4"]
    .map((p) => info.nodes.find((n) => n.path === p))
    .find((n) => n && n.visible && n.rect.dx > 0);
  if (!gap || !gap.visible || gap.rect.dx <= 0) {
    throw new Error(`issue-6261: no title bar gap: ${JSON.stringify(gap)}`);
  }
  const at = clientToScreen(frame, gap.rect.x + Math.floor(gap.rect.dx / 2), gap.rect.y + Math.floor(gap.rect.dy / 2));
  postMessage(frame, WM_NCRBUTTONUP, HTCAPTION, packCoords(at.x, at.y));
  await expectSystemMenu("a right-click on the title bar");

  postMessage(frame, WM_SYSCHAR, 0x20, 1 << 29);
  await expectSystemMenu("Alt+Space");
  console.log("issue-6261: OK (no title bar icon)");
}

export async function testit(): Promise<void> {
  if (IS_MAC) {
    console.log("SKIP issue-6261: macOS has no caption system menu");
    return;
  }
  const pdf = tmpPath("issue-6261.pdf");
  writeFileSync(pdf, makeOnePagePdf(), "latin1");
  const { proc, client, frame } = await launchControlled([pdf]);
  if (APP_NAME === "SolokPDF") {
    try {
      await client.waitForRenderIdle();
      await testNoIcon(client, frame);
    } finally {
      client.close();
      await killAndWait(proc);
    }
    return;
  }
  try {
    await client.waitForRenderIdle();
    // the icon is the caption's first button
    const info = await client.layout("get");
    const icon = info.nodes.find((n) => n.path === "caption/0/0");
    if (!icon || icon.kind !== "captionBtn" || !icon.visible) {
      throw new Error(`issue-6261: no app icon in the caption: ${JSON.stringify(icon)}`);
    }
    const at = { x: icon.rect.x + Math.floor(icon.rect.dx / 2), y: icon.rect.y + Math.floor(icon.rect.dy / 2) };

    // a click opens the system menu
    await mouse(frame, WM_LBUTTONDOWN, MK_LBUTTON, at);
    await mouse(frame, WM_LBUTTONUP, 0, at);
    const menu = await waitForContextMenu(3000);
    if (!menu) {
      throw new Error("issue-6261: a click on the icon didn't open the system menu");
    }
    postMessage(menu, WM_KEYDOWN, VK_ESCAPE, 0);
    await waitFor("the system menu didn't close", async () => (await waitForContextMenu(50)) === 0);

    // A drag moves the window instead: the release that follows is no click.
    // Windows ends the move loop at once without a real button down, so all
    // that can be seen here is that the menu stays shut. The drag stays on the
    // icon, where a click would open it.
    const to = { x: at.x + 8, y: at.y };
    await mouse(frame, WM_LBUTTONDOWN, MK_LBUTTON, at);
    await mouse(frame, WM_MOUSEMOVE, MK_LBUTTON, to);
    await mouse(frame, WM_LBUTTONUP, 0, to);
    const menuAfterDrag = await waitForContextMenu(1000);
    if (menuAfterDrag) {
      postMessage(menuAfterDrag, WM_KEYDOWN, VK_ESCAPE, 0);
      throw new Error("issue-6261: dragging the icon opened the system menu instead of moving the window");
    }
    console.log("issue-6261: OK");
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
