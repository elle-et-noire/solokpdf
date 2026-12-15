// The Annotations sidebar view (ADR-038): cards in reading order with the
// marked text, a click selects and goes to the annotation, a comment is edited
// in place and Undo takes it back, the colors and the search filter the cards,
// deleting one updates the list, and quitting with two documents doesn't
// crash. Screenshots go to tests/tmp/annot-sidebar/.
//
// Run: bun tests/annot-sidebar.ts [--no-build]

import { strict as assert } from "node:assert";
import { mkdirSync, rmSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { ControlClient, ControlCommand } from "./control.ts";
import { APP_NAME, assemblePdf, cmdId, pollUntil, runStandalone, SLOW_BUILD_FACTOR, tmpPath } from "./util.ts";
import { captureWindowToPng, sendText, sleep, VK_DELETE } from "./winapi.ts";
import {
  clickAt,
  killAndWait,
  launchControlled,
  pressEnter,
  pressEscape,
  pressKey,
  sendCommandSync,
  takeStderr,
  waitForExit,
} from "./win-automation.ts";

const kExitTimeoutMs = 20_000;

// page 1: two lines of text, each marked; the lower one comes first in /Annots
// to check the cards follow the page, not the file. Page 2: a note.
function makePdf(): string {
  const text = "BT /F1 24 Tf 72 700 Td (Alpha beta gamma) Tj ET BT /F1 24 Tf 72 600 Td (Delta epsilon) Tj ET";
  return assemblePdf([
    "<< /Type /Catalog /Pages 2 0 R >>",
    "<< /Type /Pages /Count 2 /Kids [3 0 R 4 0 R] >>",
    "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] /Contents 5 0 R " +
      "/Resources << /Font << /F1 6 0 R >> >> /Annots [7 0 R 8 0 R] >>",
    "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] /Annots [9 0 R] >>",
    `<< /Length ${text.length} >>\nstream\n${text}\nendstream`,
    "<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>",
    "<< /Type /Annot /Subtype /Highlight /P 3 0 R /Rect [70 592 240 624] " +
      "/QuadPoints [70 624 240 624 70 592 240 592] /C [0 0.8 0] >>",
    "<< /Type /Annot /Subtype /Highlight /P 3 0 R /Rect [70 692 190 724] " +
      "/QuadPoints [70 724 190 724 70 692 190 692] /C [1 1 0] /Contents (first comment) >>",
    "<< /Type /Annot /Subtype /Text /P 4 0 R /Rect [72 700 92 720] /C [1 1 0] /Contents (second page note) >>",
  ]);
}

type Rect = { x: number; y: number; dx: number; dy: number };
type Card = {
  page: number;
  type: string;
  color: string;
  selected: boolean;
  rect: Rect;
  comment: Rect;
  quote: string;
  note: string;
};
type State = {
  raw: string;
  visible: boolean;
  nAll: number;
  nVisible: number;
  panel: number;
  searchFocused: boolean;
  commentEdit: number;
  cards: Card[];
  dots: { color: string; picked: boolean; rect: Rect }[];
};

function rect(m: RegExpExecArray, i: number): Rect {
  return { x: +m[i]!, y: +m[i + 1]!, dx: +m[i + 2]!, dy: +m[i + 3]! };
}

async function state(client: ControlClient, args: (string | number)[] = ["state"]): Promise<State> {
  const res = await client.request(ControlCommand.TestAnnotFilter, args);
  const raw = String(res[1] ?? "");
  const head =
    /sidebarVisible=(\d) nAll=(\d+) nVisible=(\d+) .*panel=(\d+) .*searchFocused=(\d) commentEdit=(\d+)/.exec(raw);
  if (!head) {
    throw new Error(`annot-sidebar: no state in\n${raw}`);
  }
  const cards = [
    ...raw.matchAll(
      /^annotCard i=\d+ page=(\d+) type=(\S+) color=(\S+) selected=(\d) rect=(-?\d+),(-?\d+),(\d+),(\d+) commentRect=(-?\d+),(-?\d+),(\d+),(\d+) quote=(.*) comment=(.*)$/gm,
    ),
  ].map((m) => ({
    page: +m[1]!,
    type: m[2]!,
    color: m[3]!,
    selected: m[4] === "1",
    rect: rect(m, 5),
    comment: rect(m, 9),
    quote: m[13]!,
    note: m[14]!,
  }));
  const dots = [...raw.matchAll(/^annotColor i=\d+ color=(\S+) picked=(\d) rect=(-?\d+),(-?\d+),(\d+),(\d+)$/gm)].map(
    (m) => ({ color: m[1]!, picked: m[2] === "1", rect: rect(m, 3) }),
  );
  return {
    raw,
    visible: head[1] === "1",
    nAll: +head[2]!,
    nVisible: +head[3]!,
    panel: +head[4]!,
    searchFocused: head[5] === "1",
    commentEdit: +head[6]!,
    cards,
    dots,
  };
}

async function waitFor(client: ControlClient, what: string, ok: (s: State) => boolean): Promise<State> {
  const deadline = Date.now() + 6000 * SLOW_BUILD_FACTOR;
  let s = await state(client);
  while (!ok(s)) {
    if (Date.now() > deadline) {
      throw new Error(`annot-sidebar: ${what}\n${s.raw}`);
    }
    await sleep(60);
    s = await state(client);
  }
  return s;
}

async function setSearch(client: ControlClient, text: string, want: number): Promise<State> {
  await state(client, ["set", text]);
  return waitFor(client, `search '${text}' did not show ${want} cards`, (s) => s.nVisible === want);
}

const center = (r: Rect) => ({ x: r.x + (r.dx >> 1), y: r.y + (r.dy >> 1) });

// two documents with the view shown: quitting frees the view once
async function checkQuit(pdf: string, dir: string): Promise<void> {
  const second = join(dir, "second.pdf");
  writeFileSync(second, makePdf(), "latin1");
  const { proc, client, frame } = await launchControlled([pdf, second]);
  try {
    await client.waitForRenderIdle();
    sendCommandSync(frame, cmdId("CmdFindAnnotation"));
    await waitFor(client, "the view did not open for the quit", (st) => st.visible && st.nAll === 3);
    await client.quit();
    if (!(await waitForExit(proc, kExitTimeoutMs))) {
      throw new Error("annot-sidebar: quit hung");
    }
    if ((await proc.exited) !== 0) {
      throw new Error(`annot-sidebar: quit crashed: ${await takeStderr(proc)}`);
    }
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

async function checkPausedScan(pdf: string, dir: string): Promise<void> {
  const other = join(dir, "other.pdf");
  writeFileSync(other, makePdf().replace("second page note", "second page test"), "latin1");
  const { proc, client, frame } = await launchControlled(["-view", "single page", "-zoom", "fit page", other, pdf], {
    env: { SOLOKPDF_ENGINE: "pdfium" },
  });
  try {
    await client.waitForRenderIdle();
    assert.equal((await client.request(ControlCommand.TestCurrentPdf, ["editor-text", 1]))[0], 0);
    assert.equal((await client.request(ControlCommand.TestCurrentPdf, ["cached-text", 1]))[0], 0);
    const holdMs = 4000 * SLOW_BUILD_FACTOR;
    assert.equal((await client.request(ControlCommand.TestCurrentPdf, ["hold-render-lock", holdMs]))[0], 0);
    const until = Date.now() + holdMs;
    sendCommandSync(frame, cmdId("CmdFindAnnotation"));
    await waitFor(
      client,
      "scan did not show the first page while the next page was busy",
      (s) =>
        s.nAll === 2 && s.cards[0]?.quote.includes("Alpha beta") && s.raw.includes("scanButton=Stop annotation scan"),
    );
    await setSearch(client, "epsilon", 1);
    await client.selectTab(0);
    sendCommandSync(frame, cmdId("CmdFindAnnotation"));
    await waitFor(client, "the second document did not show its own cards", (s) => s.visible && s.nAll === 3);
    await setSearch(client, "page test", 1);
    sendCommandSync(frame, cmdId("CmdGoToNextPage"));
    await pollUntil(
      () => client.chapterInfo(),
      (chapter) => chapter.page === 2,
    );

    await client.selectTab(1);
    await setSearch(client, "", 2);
    await state(client, ["scan"]);
    await waitFor(client, "the scan did not stop", (s) => s.raw.includes("scanButton=Resume annotation scan"));
    assert.ok(Date.now() < until, "tab, page and filter actions waited for the editor lock");
    await sleep(Math.max(0, until - Date.now()) + 200);
    const paused = await state(client);
    assert.equal(paused.nAll, 2, paused.raw);
    assert.match(paused.cards[0]?.quote ?? "", /Alpha beta/);

    await state(client, ["scan"]);
    await waitFor(client, "the scan did not finish after resuming", (s) => s.nAll === 3);
    const original = await setSearch(client, "page note", 1);
    assert.equal(original.cards[0]?.note, "second page note");
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

export async function testit(): Promise<void> {
  const dir = tmpPath("annot-sidebar");
  rmSync(dir, { recursive: true, force: true });
  mkdirSync(dir, { recursive: true });
  const pdf = join(dir, "annots.pdf");
  writeFileSync(pdf, makePdf(), "latin1");

  const { proc, client, frame } = await launchControlled(["-view", "single page", "-zoom", "fit page", pdf]);
  try {
    await client.waitForRenderIdle();
    await client.setNotificationsEnabled(false);

    // Find Annotation opens the view with its search focused
    sendCommandSync(frame, cmdId("CmdFindAnnotation"));
    let s = await waitFor(
      client,
      "the view did not open with its search focused",
      (st) => st.visible && st.nAll === 3 && st.searchFocused,
    );
    const order = s.cards.map((c) => `${c.page}:${c.type}:${c.color}`).join(" ");
    if (order !== "1:Highlight:#ffff00 1:Highlight:#00cc00 2:Text:#ffff00") {
      throw new Error(`annot-sidebar: cards not in reading order: ${order}`);
    }
    s = await waitFor(client, "the marked text did not show", (st) => /Alpha beta/.test(st.cards[0]?.quote ?? ""));
    if (/gamma|Delta/.test(s.cards[0]!.quote) || !/Delta epsilon/.test(s.cards[1]!.quote)) {
      throw new Error(`annot-sidebar: wrong marked text\n${s.raw}`);
    }

    // a click on the page-2 card selects the note and goes to its page
    let p = center(s.cards[2]!.rect);
    await clickAt(s.panel, p.x, p.y);
    s = await waitFor(client, "the click did not select the card", (st) => st.cards[2]!.selected);
    const deadline = Date.now() + 4000 * SLOW_BUILD_FACTOR;
    while ((await client.chapterInfo()).page !== 2) {
      if (Date.now() > deadline) throw new Error("annot-sidebar: the click did not go to page 2");
      await sleep(60);
    }
    const page = String((await client.request(ControlCommand.TestMarkupAnnots, ["", 0, 0]))[1] ?? "");
    if (!/state selected=1/.test(page)) {
      throw new Error(`annot-sidebar: the note is not selected on the page\n${page}`);
    }

    // the comment is edited in place: Enter commits, Esc reverts, Undo takes it back
    p = center(s.cards[0]!.comment);
    await clickAt(s.panel, p.x, p.y);
    s = await waitFor(client, "a click on the comment did not edit it", (st) => st.commentEdit !== 0);
    captureWindowToPng(frame, join(dir, "editing.png"));
    sendText(s.commentEdit, "edited comment");
    await pressEnter(s.commentEdit);
    s = await waitFor(
      client,
      "Enter did not commit the comment",
      (st) => st.commentEdit === 0 && st.cards[0]!.note === "edited comment",
    );
    p = center(s.cards[0]!.comment);
    await clickAt(s.panel, p.x, p.y);
    s = await waitFor(client, "the second edit did not start", (st) => st.commentEdit !== 0);
    sendText(s.commentEdit, "discard me");
    await pressEscape(s.commentEdit);
    s = await waitFor(
      client,
      "Esc did not revert",
      (st) => st.commentEdit === 0 && st.cards[0]!.note === "edited comment",
    );
    await client.request(ControlCommand.TestInvokeCommand, ["CmdUndo"]);
    s = await waitFor(client, "Undo did not restore the comment", (st) => st.cards[0]!.note === "first comment");

    // a color dot shows only that color's cards; again, all of them
    s = await waitFor(client, "no color dots", (st) => st.dots.length === 2);
    const green = s.dots.findIndex((d) => d.color === "#00cc00");
    p = center(s.dots[green]!.rect);
    await clickAt(s.panel, p.x, p.y);
    s = await waitFor(
      client,
      "the green dot did not filter",
      (st) => st.nVisible === 1 && st.cards[0]!.color === "#00cc00",
    );
    await clickAt(s.panel, p.x, p.y);
    await waitFor(client, "the green dot did not clear", (st) => st.nVisible === 3);

    // the search matches comments and the marked text
    await setSearch(client, "epsilon", 1);
    await setSearch(client, "second", 1);
    await setSearch(client, "", 3);

    // screenshots: a selected card, Light then Dark
    s = await state(client);
    p = center(s.cards[1]!.rect);
    await clickAt(s.panel, p.x, p.y);
    s = await waitFor(client, "the green card was not selected", (st) => st.cards[1]!.selected);
    captureWindowToPng(frame, join(dir, "light.png"));
    sendCommandSync(frame, cmdId("CmdToggleLightDarkTheme"));
    await sleep(400);
    captureWindowToPng(frame, join(dir, "dark.png"));

    // Delete in the list removes the selected card's annotation
    await pressKey(s.panel, VK_DELETE, 300);
    s = await waitFor(client, "Delete did not update the list", (st) => st.nAll === 2);
    if (s.cards.some((c) => c.color === "#00cc00")) {
      throw new Error(`annot-sidebar: the deleted card is still listed\n${s.raw}`);
    }
  } finally {
    client.close();
    await killAndWait(proc);
  }

  await checkQuit(pdf, dir);
  if (APP_NAME === "SolokPDF") await checkPausedScan(pdf, dir);
}

if (import.meta.main) {
  await runStandalone(testit);
}
