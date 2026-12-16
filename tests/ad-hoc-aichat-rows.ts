// AI Chat shows each attached PDF on one row and puts Send / Stop inside the
// input, whose text wraps before the button. The row controls have UI
// Automation names, rows beyond the visible cap scroll, and the CmdAIChat* commands
// send, stop and start a conversation as the buttons do. Screenshots (Light and
// Dark, idle and working) go to the tests tmp dir (aichat-rows/).
//
// Run: bun tests/ad-hoc-aichat-rows.ts [--no-build]

import assert from "node:assert/strict";
import { mkdirSync, writeFileSync } from "node:fs";
import { basename, join } from "node:path";
import { addChatPdf, chatButton, chatPdfRange, chatPdfRows, clickChatButton, removeChatPdf } from "./ai-chat-ui.ts";
import type { ControlClient } from "./control.ts";
import { APP_NAME, cmdId, makeTopBottomPdf, pollUntil, runStandalone, tmpPath, USE_NG, writeAppdata } from "./util.ts";
import { killAndWait, launchControlled, sendCommandSync, uiaElements, type UiaElement } from "./win-automation.ts";
import {
  captureWindowToPng,
  clientToScreen,
  enumChildWindows,
  ES_MULTILINE,
  getClassName,
  getParentWindow,
  getWindowLong,
  getWindowRect,
  GWL_STYLE,
  isClientPointVisible,
  isWindowVisible,
  packCoords,
  sendMessage,
  sendText,
  windowFromPoint,
} from "./winapi.ts";

const kTag = "aichat-rows";
const EM_POSFROMCHAR = 0x00d6;
const WM_MOUSEWHEEL = 0x020a;
const WHEEL_DELTA = 120;
const kMaxVisibleRows = 4;

function hasUia(elems: UiaElement[], type: string, name: string, state = ""): void {
  const found = elems.some((e) => e.type === type && e.name === name && e.state === state);
  const list = elems.map((e) => `${e.type}|${e.name}|${e.state}`).join("\n");
  assert.ok(found, `${kTag}: no UI Automation ${type} "${name}" (${state}) in:\n${list}`);
}

// screen readers get the PDF's name, its toggles with their state, ×, + and Send
async function checkUiaNames(client: ControlClient, panel: number): Promise<void> {
  const elems = uiaElements(panel);
  hasUia(elems, "Text", "Alpha report.pdf");
  hasUia(elems, "CheckBox", "Text", "On");
  hasUia(elems, "CheckBox", "Page no.", "On");
  hasUia(elems, "Button", "Remove Alpha report.pdf");
  hasUia(elems, "Button", "Add PDF");
  hasUia(elems, "Button", "Send");
  // the page range is a native edit, named through the panel's UIA root
  await chatPdfRange(client, panel, 0);
  const list = elems.map((e) => `${e.type}|${e.name}|${e.state}`).join("\n");
  assert.ok(
    elems.some((e) => e.name === "Pages"),
    `${kTag}: no UI Automation element named Pages in:\n${list}`,
  );
}

function chatInput(frame: number): number {
  let input = 0;
  enumChildWindows(frame, (hwnd) => {
    if (isWindowVisible(hwnd) && getClassName(hwnd) === "Edit" && getWindowLong(hwnd, GWL_STYLE) & ES_MULTILINE)
      input = hwnd;
    return !input;
  });
  return input;
}

async function actionName(client: ControlClient, panel: number): Promise<string> {
  const names = ["Send", "Stop", "Stopping…"];
  return (await client.virtTree()).find((r) => r.hwnd === panel && names.includes(r.name))?.name ?? "";
}

// the button inside the input's frame, taking its own clicks, with no text under it
async function checkSendInInput(client: ControlClient, panel: number, input: number): Promise<void> {
  const b = await chatButton(client, panel, "Send");
  const origin = clientToScreen(panel, 0, 0);
  const r = getWindowRect(input);
  const box = { x: r.left - origin.x, y: r.top - origin.y, right: r.right - origin.x, bottom: r.bottom - origin.y };
  const inside = b.x >= box.x && b.y >= box.y && b.x + b.dx <= box.right && b.y + b.dy <= box.bottom;
  assert.ok(inside, `${kTag}: Send ${JSON.stringify(b)} is not inside the input ${JSON.stringify(box)}`);
  // the panel draws Send and takes its clicks; the input's text and frame go around it
  const cx = b.x + (b.dx >> 1);
  const cy = b.y + (b.dy >> 1);
  const center = clientToScreen(panel, cx, cy);
  assert.equal(windowFromPoint(center.x, center.y), panel, `${kTag}: the input takes Send's clicks`);
  const inputOrigin = clientToScreen(input, 0, 0);
  assert.ok(isClientPointVisible(panel, cx, cy), `${kTag}: the panel can't draw Send`);
  const textX = Math.floor((box.x + b.x) / 2);
  assert.ok(!isClientPointVisible(panel, textX, cy), `${kTag}: the panel draws over the input`);

  const text = "wrap ".repeat(80);
  sendText(input, text);
  const buttonLeft = origin.x + b.x - inputOrigin.x;
  let lastY = 0;
  for (let i = 0; i < text.length; i++) {
    const pos = Number(sendMessage(input, EM_POSFROMCHAR, i, 0));
    const x = (pos << 16) >> 16;
    lastY = pos >> 16;
    assert.ok(x < buttonLeft, `${kTag}: character ${i} at x=${x} runs under Send (x=${buttonLeft})`);
  }
  assert.ok(lastY > 0, `${kTag}: the long line did not wrap`);
  sendText(input, "");
}

async function checkTheme(theme: string, endpoint: string, held: string[], shots: string): Promise<void> {
  const appdata = writeAppdata(
    `${kTag}-${theme}`,
    `Theme = ${theme}\nAIChatSidebarDx = 420\nRestoreSession = false\n` +
      `CustomAI [\n BaseURL = ${endpoint}\n Model = fixture\n IncludeCurrentPage = true\n]\n`,
  );
  const a = join(appdata, "Alpha report.pdf");
  const b = join(appdata, "Beta notes.pdf");
  writeFileSync(a, makeTopBottomPdf(3));
  writeFileSync(b, makeTopBottomPdf(3));
  const { proc, client, frame } = await launchControlled(["-appdata", appdata, "-window-pos", "1100x720@0x0", a, b]);
  try {
    await client.waitForRenderIdle();
    await client.setNotificationsEnabled(false);
    sendCommandSync(frame, cmdId("CmdAIChatWithCustomAPI"));
    const input = await pollUntil(() => chatInput(frame), Boolean, { error: `${kTag}: no chat input` });
    const panel = getParentWindow(input);
    await addChatPdf(client, frame, panel, a);
    await addChatPdf(client, frame, panel, b);
    const rows = await pollUntil(
      () => chatPdfRows(client, panel),
      (r) => r.length === 2,
      { error: `${kTag}: two PDFs did not show two rows` },
    );
    for (const row of rows) {
      const y = row.name.rect.y;
      const sameLine = [...Object.values(row.options), row.remove!].every((c) => c.rect.y < y + row.name.rect.dy);
      assert.ok(sameLine, `${kTag}: ${row.name.text}'s buttons left its row`);
    }

    await checkSendInInput(client, panel, input);
    if (theme === "Light") await checkUiaNames(client, panel);
    assert.ok(captureWindowToPng(frame, join(shots, `${theme}-idle.png`)));

    sendText(input, `hold ${theme}`);
    await clickChatButton(client, panel, "Send");
    await pollUntil(() => held.some((p) => p.includes(`hold ${theme}`)), Boolean, {
      error: `${kTag}: Send did not send`,
    });
    await pollUntil(
      () => actionName(client, panel),
      (name) => name === "Stop",
      { error: `${kTag}: Send did not turn into Stop` },
    );
    await chatButton(client, panel, "Stop");
    assert.ok(captureWindowToPng(frame, join(shots, `${theme}-working.png`)));
    await clickChatButton(client, panel, "Stop");
    await pollUntil(
      () => actionName(client, panel),
      (name) => name === "Send",
      { error: `${kTag}: Stop did not end the reply` },
    );

    // the commands a key can run do what the buttons do
    sendText(input, `cmd ${theme}`);
    sendCommandSync(frame, cmdId("CmdAIChatSend"));
    await pollUntil(() => held.some((p) => p.includes(`cmd ${theme}`)), Boolean, {
      error: `${kTag}: CmdAIChatSend did not send`,
    });
    await pollUntil(
      () => actionName(client, panel),
      (name) => name === "Stop",
      { error: `${kTag}: CmdAIChatSend did not start a reply` },
    );
    sendCommandSync(frame, cmdId("CmdAIChatStop"));
    await pollUntil(
      () => actionName(client, panel),
      (name) => name === "Send",
      { error: `${kTag}: CmdAIChatStop did not end the reply` },
    );
    sendCommandSync(frame, cmdId("CmdAIChatNewConversation"));
    await pollUntil(async () => (await chatPdfRows(client, panel)).length === 0, Boolean, {
      error: `${kTag}: a new conversation kept the PDFs`,
    });

    // × removes its own PDF
    const listed = (await chatPdfRows(client, panel)).map((r) => r.name.text);
    if (!listed.includes("Alpha report.pdf")) await addChatPdf(client, frame, panel, a);
    if (!listed.includes("Beta notes.pdf")) await addChatPdf(client, frame, panel, b);
    await removeChatPdf(client, panel, 0);
    const left = (await chatPdfRows(client, panel)).map((r) => r.name.text);
    assert.deepEqual(left, ["Beta notes.pdf"], `${kTag}: × removed the wrong PDF`);
  } finally {
    await client.quit().catch(() => {});
    client.close();
    await killAndWait(proc);
  }
}

// Six PDFs overflow the list. A short panel can show fewer than four rows.
async function checkRowsCap(endpoint: string): Promise<void> {
  const appdata = writeAppdata(
    `${kTag}-cap`,
    `AIChatSidebarDx = 420\nRestoreSession = false\nCustomAI [\n BaseURL = ${endpoint}\n Model = fixture\n]\n`,
  );
  const pdfs = ["One", "Two", "Three", "Four", "Five", "Six"].map((n) => join(appdata, `${n}.pdf`));
  const labels = pdfs.map((pdf) => basename(pdf));
  for (const pdf of pdfs) writeFileSync(pdf, makeTopBottomPdf(2));
  const { proc, client, frame } = await launchControlled(["-appdata", appdata, "-window-pos", "1100x720@0x0", ...pdfs]);
  try {
    await client.waitForRenderIdle();
    await client.setNotificationsEnabled(false);
    sendCommandSync(frame, cmdId("CmdAIChatWithCustomAPI"));
    const input = await pollUntil(() => chatInput(frame), Boolean, { error: `${kTag}: no chat input` });
    const panel = getParentWindow(input);
    for (const pdf of pdfs) await addChatPdf(client, frame, panel, pdf);
    await pollUntil(
      () => chatPdfRows(client, panel),
      (r) => r.length === pdfs.length,
      { error: `${kTag}: six PDFs did not show six rows` },
    );

    const view = async () => {
      const box = (await client.virtTree()).find((r) => r.hwnd === panel && r.kind === "scrollBox");
      assert.ok(box, `${kTag}: the rows are not in a scroll box`);
      return box.rect;
    };
    const shown = async () => {
      const v = await view();
      const rows = await chatPdfRows(client, panel);
      return rows
        .filter((r) => r.name.rect.y >= v.y && r.name.rect.y + r.name.rect.dy <= v.y + v.dy)
        .map((r) => r.name.text);
    };
    const first = await shown();
    assert.ok(first.length > 0 && first.length <= kMaxVisibleRows, `${kTag}: ${first.length} rows show at the top`);
    assert.deepEqual(first, labels.slice(0, first.length), `${kTag}: the rows don't start at the first PDF`);

    // the wheel over the rows reaches the last one
    const v = await view();
    const at = clientToScreen(panel, v.x + (v.dx >> 1), v.y + (v.dy >> 1));
    for (let i = 0; i < 4; i++) {
      sendMessage(panel, WM_MOUSEWHEEL, BigInt((-WHEEL_DELTA & 0xffff) << 16), packCoords(at.x, at.y));
    }
    const last = await pollUntil(shown, (rows) => rows.at(-1) === labels.at(-1), {
      error: (rows) => `${kTag}: the wheel did not show the last row: ${rows.join(", ")}`,
    });
    assert.ok(last.length <= kMaxVisibleRows, `${kTag}: ${last.length} rows show at the bottom`);
    assert.deepEqual(last, labels.slice(-last.length), `${kTag}: the rows don't end at the last PDF`);
  } finally {
    await client.quit().catch(() => {});
    client.close();
    await killAndWait(proc);
  }
}

export async function testit(): Promise<void> {
  if (process.platform !== "win32" || USE_NG || APP_NAME !== "SolokPDF") {
    console.log(`SKIP ${kTag}: SolokPDF Win32 only`);
    return;
  }
  // every question stays open until the app stops it
  const held: string[] = [];
  const server = Bun.serve({
    hostname: "127.0.0.1",
    port: 0,
    idleTimeout: 0,
    async fetch(req) {
      const { messages } = (await req.json()) as { messages: { content: string }[] };
      held.push(messages.at(-1)?.content ?? "");
      return new Response(
        new ReadableStream<Uint8Array>({
          start(controller) {
            controller.enqueue(new TextEncoder().encode(": waiting\n\n"));
          },
        }),
        { headers: { "content-type": "text/event-stream", connection: "close" } },
      );
    },
  });
  const shots = tmpPath(kTag);
  mkdirSync(shots, { recursive: true });
  try {
    for (const theme of ["Light", "Dark"]) await checkTheme(theme, `http://127.0.0.1:${server.port}/v1`, held, shots);
    await checkRowsCap(`http://127.0.0.1:${server.port}/v1`);
  } finally {
    server.stop(true);
  }
  console.log(`${kTag}: OK, screenshots in ${shots}`);
}

if (import.meta.main) {
  await runStandalone(testit);
}
