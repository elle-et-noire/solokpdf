// Annotations are directly interactive without a mode (ADR-031): hover
// outlines them, a click selects one and shows a compact property row, and
// an empty-page click deselects. A selected annotation keeps the mouse: a
// click on another one only deselects. Text markup (highlight and friends)
// still lets a drag on the marked text start a selection (issue #6166).

import { mkdirSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { ControlClient, ControlCommand } from "./control";
import { IS_MAC } from "./host";
import { assemblePdf, dpiRequest, runStandalone, SETTINGS_FILE, tmpPath } from "./util";
import {
  captureWindowToPng,
  clientToScreen,
  getClientRect,
  getCursorPos,
  getWindowRect,
  windowFromPoint,
  getClassName,
  MK_CONTROL,
  packCoords,
  sendMessage,
  sleep,
  WM_MOUSEMOVE,
} from "./winapi.ts";
import { moveTestCursor, clickAt, findCanvas, killAndWait, launchControlled } from "./win-automation";

type AnnotState = {
  screen: { x: number; y: number; dx: number; dy: number };
  screens: { x: number; y: number; dx: number; dy: number }[];
  selected: boolean;
  hover: boolean;
  notification: boolean;
  selectedHover: boolean;
  raw: string;
};

function makePdf(): string {
  const objs = [
    "<< /Type /Catalog /Pages 2 0 R >>",
    "<< /Type /Pages /Count 1 /Kids [3 0 R] >>",
    "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] /Annots [4 0 R 5 0 R 6 0 R] >>",
    "<< /Type /Annot /Subtype /Highlight /P 3 0 R /Rect [72 560 220 590] " +
      "/QuadPoints [72 590 220 590 72 560 220 560] /C [1 1 0] /CA 0.5 " +
      "/T (Ada) /M (D:20260824123400Z) " +
      "/Contents (A long annotation comment) >>",
    "<< /Type /Annot /Subtype /Highlight /P 3 0 R /Rect [72 50 220 80] " +
      "/QuadPoints [72 80 220 80 72 50 220 50] /C [1 1 0] >>",
    "<< /Type /Annot /Subtype /Stamp /P 3 0 R /Rect [350 380 470 500] /Name /Approved >>",
  ];
  return assemblePdf(objs);
}

async function annotState(client: ControlClient): Promise<AnnotState> {
  const deadline = Date.now() + 5_000;
  let raw = "";
  for (;;) {
    const res = await client.request(ControlCommand.TestMarkupAnnots, []);
    raw = String(res[1] ?? "");
    const screen = /screen=(-?\d+),(-?\d+),(-?\d+),(-?\d+)/.exec(raw);
    const state = /state selected=(\d+) hover=(\d+) notification=(\d+) selectedHover=(\d+)/.exec(raw);
    if (res[0] === 0 && screen && state) {
      const screens = Array.from(raw.matchAll(/screen=(-?\d+),(-?\d+),(-?\d+),(-?\d+)/g), (m) => ({
        x: +m[1]!,
        y: +m[2]!,
        dx: +m[3]!,
        dy: +m[4]!,
      }));
      return {
        screen: { x: +screen[1]!, y: +screen[2]!, dx: +screen[3]!, dy: +screen[4]! },
        screens,
        selected: state[1] === "1",
        hover: state[2] === "1",
        notification: state[3] === "1",
        selectedHover: state[4] === "1",
        raw,
      };
    }
    if (Date.now() > deadline) {
      throw new Error(`pdf-edit-toolbar-interaction: annotation never loaded\n${raw}`);
    }
    await sleep(50);
  }
}

async function moveMouse(canvas: number, x: number, y: number): Promise<void> {
  const screen = clientToScreen(canvas, x, y);
  await moveTestCursor(screen.x, screen.y);
  sendMessage(canvas, WM_MOUSEMOVE, 0, packCoords(x, y));
}

async function moveAndWaitForHover(
  client: ControlClient,
  canvas: number,
  x: number,
  y: number,
  expected: boolean,
): Promise<AnnotState> {
  const deadline = Date.now() + 2_000;
  let state: AnnotState;
  for (;;) {
    await moveMouse(canvas, x, y);
    await sleep(40);
    state = await annotState(client);
    if (state.hover === expected) {
      return state;
    }
    if (Date.now() > deadline) {
      const target = clientToScreen(canvas, x, y);
      const under = windowFromPoint(target.x, target.y);
      throw new Error(
        `pdf-edit-toolbar-interaction: hover did not become ${expected} (${JSON.stringify(state)}); target=${JSON.stringify(target)} canvas=${JSON.stringify(getWindowRect(canvas))} cursor=${JSON.stringify(getCursorPos())} under=${under}/${getClassName(under)}`,
      );
    }
  }
}

export async function testit(): Promise<void> {
  const dir = tmpPath("pdf-edit-toolbar-interaction");
  rmSync(dir, { recursive: true, force: true });
  mkdirSync(dir, { recursive: true });
  const pdf = join(dir, "highlight.pdf");
  const appdata = join(dir, "appdata");
  mkdirSync(appdata, { recursive: true });
  writeFileSync(pdf, makePdf(), "latin1");
  writeFileSync(
    join(appdata, SETTINGS_FILE),
    "RestoreSession = false\nShowStartPage = false\nShowAnnotationNotification = true\n",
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
    console.log(`pdf-edit-toolbar-interaction: DPI ${(await dpiRequest(client, "state")).trim()}`);
    const canvas = findCanvas(frame);
    let state = await annotState(client);
    const centerX = state.screen.x + Math.floor(state.screen.dx / 2);
    const centerY = state.screen.y + Math.floor(state.screen.dy / 2);
    state = await moveAndWaitForHover(client, canvas, centerX, centerY, true);
    if (!state.hover || state.notification) {
      throw new Error(`pdf-edit-toolbar-interaction: hover showed a Ctrl+click hint\n${state.raw}`);
    }

    // a click on the stamp selects it; an empty-page click deselects
    const stampDeadline = Date.now() + 5_000;
    let stamp: { x: number; y: number; dx: number; dy: number } | undefined;
    while (Date.now() < stampDeadline) {
      const m = /type=Stamp[^\n]*screen=(-?\d+),(-?\d+),(-?\d+),(-?\d+)/.exec(state.raw);
      if (m) {
        stamp = { x: +m[1]!, y: +m[2]!, dx: +m[3]!, dy: +m[4]! };
        break;
      }
      await sleep(50);
      state = await annotState(client);
    }
    if (!stamp || stamp.dx <= 0 || stamp.dy <= 0) {
      throw new Error(`pdf-edit-toolbar-interaction: stamp screen rect missing\n${state.raw}`);
    }
    await clickAt(canvas, stamp.x + Math.floor(stamp.dx / 2), stamp.y + Math.floor(stamp.dy / 2), 0);
    state = await annotState(client);
    if (!state.selected || state.notification) {
      throw new Error(`pdf-edit-toolbar-interaction: a click did not select the stamp\n${state.raw}`);
    }
    const cr = getClientRect(canvas);
    await clickAt(canvas, Math.max(5, cr.right - 10), Math.max(5, cr.bottom - 10), 0);
    state = await annotState(client);
    if (state.selected) {
      throw new Error(`pdf-edit-toolbar-interaction: an empty-page click did not deselect\n${state.raw}`);
    }

    // a hovered annotation gets an outline
    await client.setNotificationsEnabled(false);
    await moveAndWaitForHover(client, canvas, Math.max(5, cr.right - 10), Math.max(5, cr.bottom - 10), false);
    if (IS_MAC) {
      console.log("SKIP pdf-edit-toolbar-interaction: hover outline pixels are read from a window DC");
    } else {
      const plainPng = join(dir, "plain.png");
      if (!captureWindowToPng(canvas, plainPng)) {
        throw new Error("pdf-edit-toolbar-interaction: plain capture failed");
      }
      await moveAndWaitForHover(client, canvas, centerX, centerY, true);
      const hoverPng = join(dir, "hover.png");
      if (!captureWindowToPng(canvas, hoverPng)) {
        throw new Error("pdf-edit-toolbar-interaction: hover capture failed");
      }
      if (readFileSync(plainPng).equals(readFileSync(hoverPng))) {
        throw new Error("pdf-edit-toolbar-interaction: hover did not draw an annotation bounding box");
      }
    }

    await clickAt(canvas, centerX, centerY, 0, MK_CONTROL);
    state = await annotState(client);
    if (!state.selected || !state.selectedHover) {
      throw new Error("pdf-edit-toolbar-interaction: Ctrl+click did not select the highlight");
    }
    if (!/annotEditToolbar visible=1 n=\d+ items=.*color.*contents/.test(state.raw)) {
      throw new Error(`pdf-edit-toolbar-interaction: compact property row did not appear\n${state.raw}`);
    }

    // while an annotation is selected, other annotations get no hover and a
    // click on one only deselects the selected one
    const bottomAnnot = state.screens[1];
    if (!bottomAnnot) {
      throw new Error(`pdf-edit-toolbar-interaction: bottom annotation was not loaded\n${state.raw}`);
    }
    const bottomX = bottomAnnot.x + Math.floor(bottomAnnot.dx / 2);
    const bottomY = bottomAnnot.y + Math.floor(bottomAnnot.dy / 2);
    await moveAndWaitForHover(client, canvas, bottomX, bottomY, false);
    await clickAt(canvas, bottomX, bottomY, 0);
    state = await annotState(client);
    if (state.selected) {
      throw new Error("pdf-edit-toolbar-interaction: a click on another annotation did more than deselect");
    }

    state = await moveAndWaitForHover(client, canvas, bottomX, bottomY, true);
    await clickAt(canvas, bottomX, bottomY, 0);
    state = await annotState(client);
    if (!state.selected || !state.selectedHover) {
      throw new Error("pdf-edit-toolbar-interaction: a later click did not select the highlight");
    }
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
