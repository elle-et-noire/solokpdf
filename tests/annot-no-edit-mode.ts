// Annotating has no Edit PDF mode (ADR-031). A click off every annotation stays
// reading and doesn't load the hidden MuPDF editor; hovering an annotation
// marks it with the hand cursor before the editor loads; a click on one selects it,
// one click on another selects that one, and Esc deselects it; a new annotation is selected; Save shows only once
// there is an edit to save, and the toolbar has no Edit PDF button.
//
// Run: bun tests/annot-no-edit-mode.ts [--no-build]

import { mkdirSync, rmSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { ControlClient, ControlCommand } from "./control.ts";
import { assemblePdf, cmdId, pollUntil, runStandalone, SETTINGS_FILE, tmpPath } from "./util.ts";
import { clickAt, findCanvas, killAndWait, launchControlled, moveTestCursor } from "./win-automation.ts";
import {
  clientToScreen,
  getClientRect,
  packCoords,
  postMessage,
  sendMessage,
  VK_ESCAPE,
  WM_COMMAND,
  WM_KEYDOWN,
  WM_MOUSEMOVE,
} from "./winapi.ts";

const WM_SETCURSOR = 0x0020;
const HTCLIENT = 1;

type Box = { x: number; y: number; dx: number; dy: number };
type State = { selected: boolean; propertyRow: boolean; selectedBox: string; square: Box; circle: Box };

function makePdf(): string {
  return assemblePdf([
    "<< /Type /Catalog /Pages 2 0 R >>",
    "<< /Type /Pages /Count 1 /Kids [3 0 R] >>",
    "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] /Annots [4 0 R 5 0 R] >>",
    "<< /Type /Annot /Subtype /Square /P 3 0 R /Rect [72 420 192 540] /C [1 0 0] /BS << /W 2 >> >>",
    "<< /Type /Annot /Subtype /Circle /P 3 0 R /Rect [300 420 420 540] /C [0 0 1] /BS << /W 2 >> >>",
  ]);
}

async function editor(client: ControlClient): Promise<string> {
  return String((await client.request(ControlCommand.TestCurrentPdf, ["editor"]))[1] ?? "");
}

// reads the annotations, which loads the editor: only once it may be
async function state(client: ControlClient): Promise<State> {
  const raw = String((await client.request(ControlCommand.TestMarkupAnnots, []))[1] ?? "");
  const st = /state selected=(\d)[^\n]* selectedScreen=(\S+)/.exec(raw);
  const row = /annotEditToolbar visible=(\d)/.exec(raw);
  const box = (type: string): Box | null => {
    const m = new RegExp(`type=${type}[^\\n]*screen=(-?\\d+),(-?\\d+),(\\d+),(\\d+)`).exec(raw);
    return m ? { x: +m[1]!, y: +m[2]!, dx: +m[3]!, dy: +m[4]! } : null;
  };
  const square = box("Square");
  const circle = box("Circle");
  if (!st || !row || !square || !circle) throw new Error(`annot-no-edit-mode: could not read the state\n${raw}`);
  return { selected: st[1] === "1", propertyRow: row[1] === "1", selectedBox: st[2]!, square, circle };
}

async function testQuery(client: ControlClient, args: (string | number)[]): Promise<string> {
  return String((await client.request(ControlCommand.TestCurrentPdf, args))[1] ?? "");
}

// the mouse arrives at canvas point (x, y): a move, then the cursor update
async function hoverAt(client: ControlClient, canvas: number, x: number, y: number): Promise<void> {
  const s = clientToScreen(canvas, x, y);
  await moveTestCursor(s.x, s.y, client);
  sendMessage(canvas, WM_MOUSEMOVE, 0, packCoords(x, y));
  sendMessage(canvas, WM_SETCURSOR, canvas, packCoords(HTCLIENT, WM_MOUSEMOVE));
}

async function toolbar(client: ControlClient): Promise<string> {
  return String((await client.request(ControlCommand.TestToolbarButtons, []))[1] ?? "");
}

function saveShown(dump: string): boolean {
  return new RegExp(`^annotation-idx=\\d+ cmd=${cmdId("CmdSaveAnnotations")} hidden=0 `, "m").test(dump);
}

export async function testit(): Promise<void> {
  const dir = tmpPath("annot-no-edit-mode");
  rmSync(dir, { recursive: true, force: true });
  const appdata = join(dir, "appdata");
  mkdirSync(appdata, { recursive: true });
  const pdf = join(dir, "square.pdf");
  writeFileSync(pdf, makePdf(), "latin1");
  writeFileSync(join(appdata, SETTINGS_FILE), "UiLanguage = en\nRestoreSession = false\nCheckForUpdates = false\n");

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
    await client.setNotificationsEnabled(false);
    const canvas = findCanvas(frame);

    // the page's lower right, far from the square: a reading click
    const cr = getClientRect(canvas);
    const pageDx = Math.floor((cr.bottom * 612) / 792);
    const x0 = Math.floor((cr.right - pageDx) / 2);
    await clickAt(canvas, x0 + Math.floor(pageDx * 0.8), Math.floor(cr.bottom * 0.85), 0, 0, client);
    if ((await editor(client)) !== "editor=none") {
      throw new Error("annot-no-edit-mode: a click off the annotations loaded the editor");
    }

    // hovering the square marks it and shows the hand, from PDFium's bounds
    const at = /pt=(-?\d+),(-?\d+)/.exec(await testQuery(client, ["widget-cursor", 1, 132, 792 - 480]));
    if (!at) throw new Error("annot-no-edit-mode: no canvas point for the square");
    await hoverAt(client, canvas, +at[1]!, +at[2]!);
    // a page a render holds answers busy, and hover looks again a moment later
    await pollUntil(
      async () => [await testQuery(client, ["annot-hover"]), await testQuery(client, ["cursor-shape"])],
      ([hover, cursor]) => {
        const bounds = /^annot=0 page=1 bounds=(\S+)/
          .exec(hover!)?.[1]
          ?.split(",")
          .map((v) => Math.round(+v));
        return bounds?.join(",") === "72,252,120,120" && cursor === "cursor=hand";
      },
      { error: (last) => `annot-no-edit-mode: no hover cue before the editor loads: ${last.join(" ")}` },
    );
    if ((await editor(client)) !== "editor=none") {
      throw new Error("annot-no-edit-mode: hovering an annotation loaded the editor");
    }

    const bar = await toolbar(client);
    if (new RegExp(`^idx=\\d+ cmd=${cmdId("CmdToggleEditPDF")} hidden=0 `, "m").test(bar)) {
      throw new Error(`annot-no-edit-mode: the toolbar has an Edit PDF button\n${bar}`);
    }
    if (saveShown(bar)) throw new Error(`annot-no-edit-mode: Save shows with nothing to save\n${bar}`);

    // a click on the square selects it, with its property row
    const sq = (await state(client)).square;
    await clickAt(canvas, sq.x + Math.floor(sq.dx / 2), sq.y + Math.floor(sq.dy / 2), 0, 0, client);
    await pollUntil(
      () => state(client),
      (s) => s.selected && s.propertyRow,
      { error: "annot-no-edit-mode: a click on the square did not select it" },
    );

    // with the square selected, the circle shows the hand and one click selects it
    const { circle } = await state(client);
    const cx = circle.x + Math.floor(circle.dx / 2);
    const cy = circle.y + Math.floor(circle.dy / 2);
    await hoverAt(client, canvas, cx, cy);
    await pollUntil(
      () => testQuery(client, ["cursor-shape"]),
      (cursor) => cursor === "cursor=hand",
      { error: "annot-no-edit-mode: no hand over another annotation while one is selected" },
    );
    await clickAt(canvas, cx, cy, 0, 0, client);
    const circleBox = `${circle.x},${circle.y},${circle.dx},${circle.dy}`;
    await pollUntil(
      () => state(client),
      (s) => s.selected && s.selectedBox === circleBox,
      { error: (s) => `annot-no-edit-mode: a click on the circle did not select it: ${JSON.stringify(s)}` },
    );

    postMessage(frame, WM_KEYDOWN, VK_ESCAPE, 0);
    await pollUntil(
      () => state(client),
      (s) => !s.selected && !s.propertyRow,
      { error: "annot-no-edit-mode: Esc did not deselect the circle" },
    );

    // a new annotation is selected, and Save shows for it
    sendMessage(frame, WM_COMMAND, cmdId("CmdCreateAnnotText"), packCoords(x0 + Math.floor(pageDx * 0.8), 40));
    await pollUntil(
      () => state(client),
      (s) => s.selected,
      { error: "annot-no-edit-mode: the new annotation is not selected" },
    );
    await pollUntil(
      () => toolbar(client),
      (dump) => saveShown(dump),
      { error: "annot-no-edit-mode: Save does not show for the unsaved edit" },
    );
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
