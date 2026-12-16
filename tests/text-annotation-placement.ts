// Text annotations created from the PDF toolbar or Command Palette enter a
// placement mode. The SVG icon follows the cursor, canvas-margin clicks do
// nothing, a page click creates the annotation, and Esc or the tool's button
// (selected while placing) cancels.

import { mkdirSync, rmSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { ControlClient, ControlCommand } from "./control.ts";
import { cmdId, runStandalone, SLOW_BUILD_FACTOR, tmpPath, USE_NG, makeBlankPdf, SETTINGS_FILE } from "./util.ts";
import { clientToScreen, getClientRect, packCoords, sendMessage, sleep, WM_COMMAND, WM_MOUSEMOVE } from "./winapi.ts";
import {
  moveTestCursor,
  clickAt,
  findChildByClass,
  findCanvas,
  killAndWait,
  launchControlled,
  pressEscape,
  paletteRun,
  prepareAnnotEditing,
} from "./win-automation.ts";

type PlacementState = {
  active: boolean;
  notification: boolean;
  cursor: boolean;
  command: number;
  annotations: number;
  message: string;
  raw: string;
};

async function placementState(client: ControlClient): Promise<PlacementState> {
  const res = await client.request(ControlCommand.TestMarkupAnnots, []);
  const raw = String(res[1] ?? "");
  const count = /annotations=(\d+)/.exec(raw);
  const state = /textPlacement active=(\d+) notification=(\d+) cursor=(\d+) cmd=(\d+) message=(.*)/.exec(raw);
  if (res[0] !== 0 || !count || !state) {
    throw new Error(`text-annotation-placement: could not read state\n${raw}`);
  }
  return {
    active: state[1] === "1",
    notification: state[2] === "1",
    cursor: state[3] === "1",
    command: +state[4]!,
    annotations: +count[1]!,
    message: state[5]!,
    raw,
  };
}

async function waitForPlacement(client: ControlClient, active: boolean): Promise<PlacementState> {
  const deadline = Date.now() + 5_000;
  let state: PlacementState;
  for (;;) {
    state = await placementState(client);
    if (state.active === active) {
      return state;
    }
    if (Date.now() > deadline) {
      throw new Error(`text-annotation-placement: active did not become ${active}\n${state.raw}`);
    }
    await sleep(40);
  }
}

function textToolbarRect(dump: string): { x: number; y: number; dx: number; dy: number } {
  const id = cmdId("CmdCreateAnnotText");
  const re = new RegExp(`annotation-idx=\\d+ cmd=${id} hidden=0 enabled=1 rect=(-?\\d+),(-?\\d+),(-?\\d+),(-?\\d+)`);
  const m = re.exec(dump);
  if (!m) {
    throw new Error(`text-annotation-placement: Text toolbar button not found\n${dump}`);
  }
  const x = +m[1]!;
  const y = +m[2]!;
  return { x, y, dx: +m[3]! - x, dy: +m[4]! - y };
}

// Save appearing makes the main buttons yield width and moves the tool, so
// read where it is before each click.
async function textButtonCenter(client: ControlClient): Promise<{ x: number; y: number }> {
  // The annotation row is visible before gpui writes button bounds.
  const buttonDeadline = Date.now() + 5_000 * SLOW_BUILD_FACTOR;
  let textButton = { x: 0, y: 0, dx: 0, dy: 0 };
  let toolbarDump = "";
  for (;;) {
    toolbarDump = String((await client.request(ControlCommand.TestToolbarButtons, []))[1] ?? "");
    try {
      textButton = textToolbarRect(toolbarDump);
    } catch {
      textButton = { x: 0, y: 0, dx: 0, dy: 0 };
    }
    if (textButton.dx > 0 && textButton.dy > 0) {
      break;
    }
    if (Date.now() > buttonDeadline) {
      throw new Error(`text-annotation-placement: Text toolbar button not laid out\n${toolbarDump}`);
    }
    await sleep(40);
  }
  return { x: textButton.x + Math.floor(textButton.dx / 2), y: textButton.y + Math.floor(textButton.dy / 2) };
}

// ng's palette is a gpui field, not an Edit. Type through the control pipe.
export async function testit(): Promise<void> {
  const dir = tmpPath("text-annotation-placement");
  rmSync(dir, { recursive: true, force: true });
  mkdirSync(dir, { recursive: true });
  const pdf = join(dir, "blank.pdf");
  const appdata = join(dir, "appdata");
  mkdirSync(appdata, { recursive: true });
  writeFileSync(pdf, makeBlankPdf(), "latin1");
  writeFileSync(
    join(appdata, SETTINGS_FILE),
    [
      "UiLanguage = en",
      "RestoreSession = false",
      "ShowStartPage = false",
      "CheckForUpdates = false",
      // one main button leaves the row to the annotation tools in a narrow window
      "ToolbarCustomLayout = CmdOpenFile",
      "",
    ].join("\n"),
  );

  const { proc, client, frame } = await launchControlled([
    "-appdata",
    appdata,
    "-view",
    "single page",
    "-zoom",
    "fit page",
    pdf,
  ]);
  try {
    await client.waitForRenderIdle();
    const canvas = findCanvas(frame);
    const canvasRect = getClientRect(canvas);
    const pagePoint = { x: Math.floor(canvasRect.right / 2), y: Math.floor(canvasRect.bottom / 2) };

    await prepareAnnotEditing(client);
    const { x: bx, y: by } = await textButtonCenter(client);
    if (USE_NG) {
      // The rect is already window dips. clickAt would scale it again.
      const res = await client.request(ControlCommand.TestInput, ["click", bx, by, 0, 0]);
      const raw = String(res[1] ?? "");
      if (res[0] !== 0 || !raw.startsWith("OK")) {
        throw new Error(`text-annotation-placement: toolbar click failed: ${raw}`);
      }
    } else {
      const toolbar = findChildByClass(frame, "SUMATRA_VIRT_TOOLBAR");
      await clickAt(toolbar, bx, by, 0);
    }

    let state = await waitForPlacement(client, true);
    if (
      !state.notification ||
      state.annotations !== 0 ||
      state.message !== "Place text annotation. **Esc** to cancel."
    ) {
      throw new Error(`text-annotation-placement: toolbar did not start clean placement mode\n${state.raw}`);
    }
    if (!USE_NG) {
      // ADR-026: the tool being placed shows enabled and selected; the others wait
      const dump = String((await client.request(ControlCommand.TestToolbarButtons, []))[1] ?? "");
      textToolbarRect(dump);
      if (!dump.includes(`annotation-selected cmd=${cmdId("CmdCreateAnnotText")}\n`)) {
        throw new Error(`text-annotation-placement: the Text tool is not selected while placing\n${dump}`);
      }
      const freeText = new RegExp(`annotation-idx=\\d+ cmd=${cmdId("CmdCreateAnnotFreeText")} hidden=\\d enabled=1`);
      if (freeText.test(dump)) {
        throw new Error(`text-annotation-placement: another tool is enabled while placing\n${dump}`);
      }
    }

    const screenPoint = clientToScreen(canvas, pagePoint.x, pagePoint.y);
    // Toolbar and notification cursor queries can overwrite the canvas cursor.
    const cursorDeadline = Date.now() + 2_000 * SLOW_BUILD_FACTOR;
    for (;;) {
      await moveTestCursor(screenPoint.x, screenPoint.y);
      sendMessage(canvas, WM_MOUSEMOVE, 0, packCoords(pagePoint.x, pagePoint.y));
      state = await placementState(client);
      if (state.cursor || Date.now() > cursorDeadline) break;
      await sleep(40);
    }
    if (!state.cursor) {
      throw new Error(`text-annotation-placement: SVG placement cursor was not active\n${state.raw}`);
    }

    await clickAt(canvas, 2, Math.floor(canvasRect.bottom / 2), 0);
    state = await placementState(client);
    if (!state.active || state.annotations !== 0) {
      throw new Error(`text-annotation-placement: click outside the page ended placement\n${state.raw}`);
    }

    await clickAt(canvas, pagePoint.x, pagePoint.y, 0);
    state = await waitForPlacement(client, false);
    if (state.notification || state.annotations !== 1) {
      throw new Error(`text-annotation-placement: page click did not place exactly one annotation\n${state.raw}`);
    }

    sendMessage(frame, WM_COMMAND, cmdId("CmdCreateAnnotText"), packCoords(pagePoint.x, pagePoint.y));
    state = await placementState(client);
    if (state.active || state.notification || state.annotations !== 2) {
      throw new Error(`text-annotation-placement: a supplied context point did not place immediately\n${state.raw}`);
    }

    await paletteRun(client, frame, ">Create Text Annotation", "CmdCreateAnnotText");
    state = await waitForPlacement(client, true);
    if (!state.notification || state.annotations !== 2 || state.command !== cmdId("CmdCreateAnnotText")) {
      throw new Error(`text-annotation-placement: palette did not start placement mode\n${state.raw}`);
    }
    await pressEscape(frame);
    state = await waitForPlacement(client, false);
    if (state.notification || state.annotations !== 2) {
      throw new Error(`text-annotation-placement: Esc did not cancel without creating\n${state.raw}`);
    }

    if (!USE_NG) {
      const toolbar = findChildByClass(frame, "SUMATRA_VIRT_TOOLBAR");
      let b = await textButtonCenter(client);
      await clickAt(toolbar, b.x, b.y, 0);
      await waitForPlacement(client, true);
      b = await textButtonCenter(client);
      await clickAt(toolbar, b.x, b.y, 0);
      state = await waitForPlacement(client, false);
      if (state.notification || state.annotations !== 2) {
        throw new Error(`text-annotation-placement: clicking the tool again did not cancel\n${state.raw}`);
      }
    }
  } finally {
    client.close();
    await killAndWait(proc);
  }

  console.log("text-annotation-placement: OK");
}

if (import.meta.main) {
  await runStandalone(testit);
}
