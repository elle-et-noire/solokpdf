import assert from "node:assert/strict";
import {
  chmodSync,
  mkdirSync,
  readFileSync,
  readdirSync,
  statSync,
  unlinkSync,
  utimesSync,
  writeFileSync,
} from "node:fs";
import { join } from "node:path";
import {
  addChatPdf,
  chatPdfOption,
  chatPdfRange,
  chatPdfRows,
  chatSessions,
  removeChatPdf,
  selectChatSession,
  toggleChatPdfOption,
} from "./ai-chat-ui.ts";
import { type ControlClient, ControlCommand, withControlledSumatra } from "./control.ts";
import {
  APP_NAME,
  cmdId,
  EXE,
  makeTopBottomPdf,
  pollUntil,
  runStandalone,
  SLOW_BUILD_FACTOR,
  USE_NG,
  writeAppdata,
} from "./util.ts";
import {
  activateTestFrame,
  canActivateTestFrame,
  clickAt,
  FRAME_CLASS,
  moveTestCursor,
  sendCommandSync,
} from "./win-automation.ts";
import {
  enumChildWindows,
  enumWindows,
  ES_MULTILINE,
  captureWindowPixels,
  clientToScreen,
  getClassName,
  getControlText,
  getFocusedHwnd,
  getParentWindow,
  getWindowLong,
  getWindowPid,
  getWindowText,
  GWL_STYLE,
  isWindowVisible,
  postMessage,
  sendMessage,
  sendText,
  VK_RETURN,
  VK_TAB,
  waitForTopWindow,
  WM_CLOSE,
  WM_CHAR,
  WM_COMMAND,
  WM_KEYDOWN,
  WM_MOUSEMOVE,
} from "./winapi.ts";

const BM_CLICK = 0x00f5;
const CB_GETDROPPEDSTATE = 0x0157;
const CB_SHOWDROPDOWN = 0x014f;
const EM_SETSEL = 0x00b1;
const IDOK = 1;
const firstQuestion = "Without\r\na PDF";
const firstTitle = "Without a PDF";
const attachmentHistory = "[...document.querySelectorAll('.user .message-attachments')].map(x => x.textContent)";
const attachmentLinks = "[...document.querySelectorAll('.user .attachment-link')].map(x => x.textContent)";
const comparedPdfs = ["A.pdf · page 1 · text", "B.pdf · page 2 · page"];
// a fresh -appdata makes WebView2 create its profile, which took over 8 s on a hosted runner
const kWebViewStartMs = 30000;

function visibleChild(parent: number, match: (hwnd: number) => boolean): number {
  let result = 0;
  enumChildWindows(parent, (hwnd) => {
    if (!isWindowVisible(hwnd) || !match(hwnd)) return true;
    result = hwnd;
    return false;
  });
  return result;
}

async function openChat(client: ControlClient, frame: number): Promise<number> {
  sendCommandSync(frame, cmdId("CmdAIChatWithCustomAPI"));
  const input = await pollUntil(
    () => visibleChild(frame, (h) => getClassName(h) === "Edit" && !!(getWindowLong(h, GWL_STYLE) & ES_MULTILINE)),
    Boolean,
    { error: "Chat input did not open" },
  );
  await pollUntil(
    () => chatResult(client, "document.querySelector('#chat') !== null"),
    (v) => v === true,
    { timeoutMs: kWebViewStartMs * SLOW_BUILD_FACTOR, error: "Chat WebView did not initialize" },
  );
  return input;
}

async function chatResult(client: ControlClient, script: string): Promise<unknown> {
  const [status, res] = await client.request(ControlCommand.TestAIChat, ["eval", script]);
  if (status !== 0) return undefined;
  return JSON.parse(String(res));
}

async function checkDropdownHover(client: ControlClient, panel: number, input: number): Promise<void> {
  const combos: number[] = [];
  enumChildWindows(panel, (hwnd) => {
    if (isWindowVisible(hwnd) && getClassName(hwnd) === "ComboBox") combos.push(hwnd);
    return true;
  });
  assert.ok(combos.length > 1);
  const away = clientToScreen(input, 2, 2);
  for (const combo of combos) {
    const fill = () => {
      const pixels = captureWindowPixels(combo);
      assert.ok(pixels);
      const offset = (Math.floor(pixels.h / 6) * pixels.w + Math.floor(pixels.w / 2)) * 4;
      return pixels.data.slice(offset, offset + 3).join(",");
    };
    await moveTestCursor(away.x, away.y, client);
    const idle = fill();
    const over = clientToScreen(combo, 8, 8);
    await moveTestCursor(over.x, over.y, client);
    sendMessage(combo, WM_MOUSEMOVE, 0, (8 << 16) | 8);
    assert.notEqual(fill(), idle, `Missing hover fill for ${getControlText(combo)}`);
    // The hidden desktop uses the native show message because the click tracks the physical cursor.
    sendMessage(combo, CB_SHOWDROPDOWN, 1, 0);
    assert.ok(sendMessage(combo, CB_GETDROPPEDSTATE, 0, 0));
    await moveTestCursor(away.x, away.y, client);
    sendMessage(combo, CB_SHOWDROPDOWN, 0, 0);
    await pollUntil(fill, (color) => color === idle, {
      error: `Stuck hover fill for ${getControlText(combo)}`,
    });
  }
}

function send(input: number, message: string): void {
  sendText(input, message);
  sendMessage(input, WM_KEYDOWN, VK_RETURN, 0);
}

type Session = (client: ControlClient, proc: Bun.Subprocess) => Promise<void>;

function reportChat(body: Session): Session {
  return async (client, proc) => {
    try {
      await body(client, proc);
    } catch (e) {
      const err = e as Error;
      const line = /ai-chat-conversations\.ts:(\d+)/.exec(err.stack ?? "")?.[1] ?? "?";
      const shown = await chatResult(client, "document.body.innerText.slice(-300)").catch(() => "");
      throw new Error(`${err.message} (line ${line}; chat shows ${JSON.stringify(shown)})`);
    }
  };
}

type Page = { document: string; source: string; page?: number; text?: string };
type PdfContext = { documents: { id: string; pages?: number[]; path?: string }[]; pages: Page[] };
type Messages = { role: string; content: string }[];

function pdfContext(prompt: string): PdfContext | undefined {
  const json = prompt.split("\n").find((line) => line.startsWith('{"documents":'));
  return json ? JSON.parse(json) : undefined;
}

async function checkExcerpts(port: number, requests: Messages[]): Promise<void> {
  const appdata = writeAppdata(
    "ai-chat-excerpts",
    `AIChatSidebarDx = 460\nRestoreSession = false\nReloadModifiedDocuments = false\nSmoothScroll = false\nCustomAI [\n BaseURL = http://127.0.0.1:${port}/v1\n Model = fixture\n]\n`,
  );
  const source = join(appdata, "Source.pdf");
  const other = join(appdata, "Other.pdf");
  const pdf = makeTopBottomPdf(3);
  writeFileSync(source, pdf);
  writeFileSync(other, pdf);
  const requestCount = requests.length;
  await withControlledSumatra(
    EXE,
    reportChat(async (client, proc) => {
      const frame = await waitForTopWindow(proc.pid!, FRAME_CLASS);
      const input = await openChat(client, frame);
      const current = async () => (await client.request(ControlCommand.TestCurrentTab, []))[1];
      const rows = () =>
        chatResult(client, "[...document.querySelectorAll('#chat-excerpts details')].map(row => row.textContent)");
      await client.selectTab(0);
      const attach = async (page: number, count: number) => {
        await client.seedTextSelection(page, 0, 10);
        sendCommandSync(frame, cmdId("CmdAIChatAttachSelection"));
        return await pollUntil(rows, (result) => Array.isArray(result) && result.length === count);
      };
      assert.match(String(await attach(1, 1)), /Source\.pdf · page 1/);
      assert.match(String(await attach(2, 2)), /Source\.pdf · page 2/);
      await chatResult(client, "document.querySelector('#chat-excerpts button').click(); true");
      const preview = String(await pollUntil(rows, (result) => Array.isArray(result) && result.length === 1));
      assert.match(preview, /Source\.pdf · page 2/);
      assert.equal(requests.length, requestCount);
      assert.equal(getControlText(input), "");
      await client.selectTab(1);
      sendCommandSync(frame, cmdId("CmdZoomIn"));
      sendCommandSync(frame, cmdId("CmdScrollDown"));
      const origin = await current();
      const scroll = async () => (await client.request(ControlCommand.TestScrollState, []))[1];
      const originScroll = await scroll();
      assert.equal(origin, `path=${other} page=1`);
      send(input, "Explain the excerpt");
      await pollUntil(
        () => requests.length,
        (n) => n === requestCount + 1,
      );
      const context = pdfContext(requests.at(-1)!.at(-1)!.content)!;
      assert.deepEqual(context.documents, []);
      assert.equal(context.pages.length, 1);
      assert.equal(context.pages[0]?.page, 2);
      assert.ok(context.pages[0]?.text);
      assert.ok(preview.includes(context.pages[0]!.text!));
      await pollUntil(() => chatResult(client, "!!document.querySelector('.citation')"), Boolean);
      if (canActivateTestFrame()) {
        await activateTestFrame(client);
        await client.request(ControlCommand.TestFocusState, ["shift-down"]);
        try {
          sendMessage(frame, WM_CHAR, VK_TAB, 0);
        } finally {
          await client.request(ControlCommand.TestFocusState, ["shift-up"]);
        }
        await pollUntil(
          () => chatResult(client, "document.hasFocus() && document.activeElement.matches('button, a')"),
          Boolean,
          { error: "Shift+Tab from the document did not reach the chat transcript" },
        );
      }
      const openPreview = () => chatResult(client, "document.querySelector('.citation').click(); true");
      const openSource = () =>
        chatResult(client, "setTimeout(() => document.querySelector('.open-source').click(), 0); true");
      await openPreview();
      assert.equal(await current(), origin);
      assert.equal(await scroll(), originScroll);
      assert.equal(await chatResult(client, "document.querySelector('#citation-preview').open"), true);
      assert.equal(
        await chatResult(client, "document.querySelector('#citation-preview .turn-status').textContent"),
        "Selected area",
      );
      await openSource();
      await pollUntil(current, (tab) => tab === `path=${source} page=2`);
      sendCommandSync(frame, cmdId("CmdNavigateBack"));
      await pollUntil(current, (tab) => tab === origin);
      assert.equal(await scroll(), originScroll);

      await client.selectTab(0);
      sendCommandSync(frame, cmdId("CmdClose"));
      writeFileSync(source, pdf.toString("latin1").replace("page 2 top", "page 2 NEW"), "latin1");
      await openPreview();
      await openSource();
      const prompt = await waitForTopWindow(proc.pid!, "#32770");
      assert.equal(getWindowText(prompt), "PDF version differs");
      postMessage(prompt, WM_COMMAND, IDOK, 0);
      await pollUntil(current, (tab) => tab === `path=${source} page=2`);
    }),
    ["-appdata", appdata, source, other],
  );
}

async function checkHistorySave(port: number): Promise<void> {
  const appdata = writeAppdata(
    "ai-chat-history-save",
    `RestoreSession = false\nCustomAI [\n BaseURL = http://127.0.0.1:${port}/v1\n Model = fixture\n]\n`,
  );
  const store = join(appdata, "AIChatConversations");
  writeFileSync(store, "blocked");
  await withControlledSumatra(
    EXE,
    async (client, proc) => {
      const frame = await waitForTopWindow(proc.pid!, FRAME_CLASS);
      const input = await openChat(client, frame);
      const warning = () => chatResult(client, "document.querySelector('#chat-save-error') !== null");
      send(input, "First unsaved question");
      await pollUntil(warning, (shown) => shown === true, { error: "No warning for a blocked history directory" });
      assert.equal(readFileSync(store, "utf8"), "blocked");
      unlinkSync(store);
      mkdirSync(store);
      send(input, "Second question after repair");
      await pollUntil(warning, (shown) => shown === false, { error: "History retry did not clear the warning" });
      const files = readdirSync(store).filter((name) => name.endsWith(".json"));
      assert.equal(files.length, 1);
      const history = join(store, files[0]!);
      const previous = readFileSync(history, "utf8");
      assert.match(previous, /First unsaved question/);
      assert.match(previous, /Second question after repair/);

      chmodSync(history, 0o444);
      try {
        send(input, "Third question with read-only history");
        await pollUntil(warning, (shown) => shown === true, { error: "No warning for a read-only history file" });
        assert.equal(readFileSync(history, "utf8"), previous);
        postMessage(frame, WM_CLOSE, 0, 0);
        const dialog = await waitForTopWindow(proc.pid!, "#32770");
        assert.equal(getWindowText(dialog), "AI Chat history");
        postMessage(dialog, WM_COMMAND, 2, 0); // IDCANCEL
        await pollUntil(
          () => isWindowVisible(dialog),
          (visible) => !visible,
        );
        assert.equal(proc.exitCode, null);
      } finally {
        chmodSync(history, 0o666);
      }
      send(input, "Fourth question after repair");
      await pollUntil(warning, (shown) => shown === false, { error: "History retry did not clear the warning" });
      const persisted = readFileSync(history, "utf8");
      assert.match(persisted, /Third question with read-only history/);
      assert.match(persisted, /Fourth question after repair/);
    },
    ["-appdata", appdata],
  );
}

export async function testit(): Promise<void> {
  if (process.platform !== "win32" || USE_NG || APP_NAME !== "SolokPDF") return;
  const requests: Messages[] = [];
  const server = Bun.serve({
    hostname: "127.0.0.1",
    port: 0,
    async fetch(req) {
      const { messages } = (await req.json()) as { messages: (typeof requests)[number] };
      requests.push(messages);
      const pages = pdfContext(messages.at(-1)!.content)?.pages;
      const text = pages?.length
        ? pages.map(({ source }) => `:codex-file-citation{source="${source}"}`).join(" and ")
        : "A reply without attachments";
      return new Response(`data: ${JSON.stringify({ choices: [{ delta: { content: text } }] })}\n\ndata: [DONE]\n\n`, {
        headers: { "content-type": "text/event-stream" },
      });
    },
  });
  if (process.argv.includes("--history-save-only") || process.argv.includes("--excerpts-only")) {
    try {
      if (process.argv.includes("--excerpts-only")) await checkExcerpts(server.port, requests);
      else await checkHistorySave(server.port);
    } finally {
      server.stop(true);
    }
    return;
  }
  const appdata = writeAppdata(
    "ai-chat-conversations",
    `AIChatSidebarDx = 560\nRestoreSession = false\nReloadModifiedDocuments = false\nCustomAI [\n BaseURL = http://127.0.0.1:${server.port}/v1\n Model = fixture\n IncludeCurrentPage = true\n]\n`,
  );
  const a = join(appdata, "A.pdf");
  const b = join(appdata, "B.pdf");
  const writeTime = new Date("2025-01-01T12:00:00Z");
  writeFileSync(a, makeTopBottomPdf(3));
  writeFileSync(b, makeTopBottomPdf(3));
  utimesSync(a, writeTime, writeTime);
  utimesSync(b, writeTime, writeTime);
  try {
    await withControlledSumatra(
      EXE,
      async (client, proc) => {
        const frame = await waitForTopWindow(proc.pid!, FRAME_CLASS);
        const input = await openChat(client, frame);
        const panel = getParentWindow(input);
        const newChat = { items: ["New conversation"], selected: "New conversation" };
        // an unsent conversation shows while current, and New reuses it
        assert.deepEqual(chatSessions(panel), newChat);
        await checkDropdownHover(client, panel, input);
        sendText(input, "Unsent draft");
        sendCommandSync(frame, cmdId("CmdAIChatNewConversation"));
        assert.deepEqual(chatSessions(panel), newChat);
        assert.equal(getControlText(input), "Unsent draft");
        send(input, firstQuestion);
        await pollUntil(() => chatResult(client, "document.querySelector('.assistant')?.innerText"), Boolean);
        assert.equal(requests[0]?.at(-1)?.content.replaceAll("\r\n", "\n"), firstQuestion.replaceAll("\r\n", "\n"));
        assert.deepEqual(await chatResult(client, attachmentHistory), []);
        await pollUntil(() => chatResult(client, "document.querySelector('#chat-progress').hidden"), Boolean, {
          error: "First response did not finish",
        });
        assert.deepEqual(chatSessions(panel), { items: [firstTitle], selected: firstTitle });
        // leaving an unsent conversation drops it; the next new one gets its input
        sendCommandSync(frame, cmdId("CmdAIChatNewConversation"));
        assert.deepEqual(chatSessions(panel), {
          items: ["New conversation", firstTitle],
          selected: "New conversation",
        });
        sendText(input, "Left draft");
        selectChatSession(panel, firstTitle);
        assert.deepEqual(chatSessions(panel), { items: [firstTitle], selected: firstTitle });
        assert.equal(getControlText(input), "");
        sendCommandSync(frame, cmdId("CmdAIChatNewConversation"));
        assert.equal(getControlText(input), "Left draft");
        sendText(input, "");
        selectChatSession(panel, firstTitle);
      },
      ["-appdata", appdata],
    );
    await withControlledSumatra(
      EXE,
      reportChat(async (client, proc) => {
        const frame = await waitForTopWindow(proc.pid!, FRAME_CLASS);
        await client.waitForRenderIdle();
        const input = await openChat(client, frame);
        const panel = getParentWindow(input);
        assert.equal(chatSessions(panel).selected, "New conversation");
        assert.equal(await chatResult(client, "document.querySelectorAll('.user').length"), 0);
        selectChatSession(panel, firstTitle);
        await pollUntil(
          () =>
            chatResult(client, "document.querySelector('.user .message-body')?.markdown.replaceAll('\\r\\n', '\\n')"),
          (value) => value === firstQuestion.replaceAll("\r\n", "\n"),
          { error: "Previous conversation could not be selected after restart" },
        );
        await addChatPdf(client, frame, panel, a);
        // a change that leaves the content alone, as the shell makes to a file it lists as recent
        const loaded = statSync(a, { bigint: true });
        utimesSync(a, new Date(), writeTime);
        const touched = statSync(a, { bigint: true });
        assert.notEqual(touched.ctimeNs, loaded.ctimeNs);
        assert.equal(touched.mtimeNs, loaded.mtimeNs);
        await pollUntil(async () => (await chatPdfRows(client, panel)).length === 1, Boolean);
        await toggleChatPdfOption(client, panel, 0, "page-no");
        await addChatPdf(client, frame, panel, b);
        await pollUntil(async () => (await chatPdfRows(client, panel)).length === 2, Boolean, {
          error: "Two PDFs did not show two rows",
        });
        const range = await chatPdfRange(client, panel, 1);
        sendText(range, "2");
        // each row's toggles change only its own PDF
        await toggleChatPdfOption(client, panel, 1, "text");
        assert.equal(await chatPdfOption(client, panel, 0, "text"), true);
        assert.equal(await chatPdfOption(client, panel, 0, "page-no"), false);
        assert.equal(await chatPdfOption(client, panel, 1, "page-no"), true);
        sendText(input, "Compare the two PDFs");
        const { idx } = await client.selectTab();
        await client.selectTab(idx === 0 ? 1 : 0);
        assert.equal(getControlText(input), "Compare the two PDFs");
        sendMessage(input, WM_KEYDOWN, VK_RETURN, 0);
        await pollUntil(
          () => requests.length,
          (n) => n === 2,
        );
        const context = pdfContext(requests[1]!.at(-1)!.content)!;
        assert.equal(requests[1]![0]?.content.replaceAll("\r\n", "\n"), firstQuestion.replaceAll("\r\n", "\n"));
        assert.equal(context.documents.length, 2);
        assert.equal(context.documents[0]?.pages, undefined);
        assert.equal(context.documents[0]?.path, undefined);
        assert.ok(context.pages[0]?.text);
        assert.equal(context.pages[0]?.page, undefined);
        assert.deepEqual(context.documents[1]?.pages, [2, 2]);
        assert.equal(context.pages[1]?.page, 2);
        assert.equal(context.pages[1]?.text, undefined);
        await pollUntil(
          () => chatResult(client, "[...document.querySelectorAll('.citation')].map(x=>x.textContent)"),
          (result) => JSON.stringify(result) === JSON.stringify(["A.pdf · page 1", "B.pdf · page 2"]),
        );
        assert.deepEqual(await chatResult(client, attachmentLinks), comparedPdfs);
        await client.selectTab(0);
        await chatResult(client, "document.querySelectorAll('.attachment-link')[1].click(); true");
        await pollUntil(
          () => client.request(ControlCommand.TestCurrentTab, []),
          ([status, tab]) => status === 0 && tab === `path=${b} page=2`,
          { error: "Attachment link did not select page 2 of B.pdf" },
        );
        await addChatPdf(client, frame, panel, b);
        sendCommandSync(frame, cmdId("CmdClose"));
        send(input, "Keep this draft");
        await pollUntil(() => chatResult(client, "document.body.innerText.includes('changed or closed')"), Boolean);
        assert.equal(requests.length, 2);
        assert.equal(getControlText(input), "Keep this draft");
        await removeChatPdf(client, panel, 0);
        await pollUntil(
          () => visibleChild(panel, (h) => h === range),
          (h) => !h,
        );
        sendMessage(input, WM_KEYDOWN, VK_RETURN, 0);
        await pollUntil(
          () => requests.length,
          (n) => n === 3,
        );
        assert.equal(requests[2]?.at(-1)?.content, "Keep this draft");
        await chatResult(client, "setTimeout(() => document.querySelectorAll('.citation')[1].click(), 0); true");
        const reopen = await waitForTopWindow(proc.pid!, "#32770");
        assert.equal(getWindowText(reopen), "Open cited PDF?");
        postMessage(reopen, WM_COMMAND, IDOK, 0);
        await pollUntil(
          () => client.request(ControlCommand.TestCurrentTab, []),
          ([status, tab]) => status === 0 && tab === `path=${b} page=2`,
          { error: "Cited PDF did not reopen" },
        );

        await addChatPdf(client, frame, panel, b);
        const original = readFileSync(b, "latin1");
        const changed = original.replaceAll(/page (\d) top/g, "page $1 NEW");
        assert.notEqual(changed, original);
        const before = statSync(b, { bigint: true });
        writeFileSync(b, changed, "latin1");
        utimesSync(b, writeTime, writeTime);
        const after = statSync(b, { bigint: true });
        assert.equal(after.ino, before.ino);
        assert.equal(after.size, before.size);
        assert.equal(after.mtimeNs, before.mtimeNs);
        const draft = "Keep the draft for the changed PDF";
        send(input, draft);
        await pollUntil(async () => {
          assert.equal(requests.length, 3, "A PDF changed on disk was sent");
          return chatResult(client, "document.body.innerText.includes('changed or moved')");
        }, Boolean);
        assert.equal(requests.length, 3);
        assert.equal(getControlText(input), draft);

        sendCommandSync(frame, cmdId("CmdClose"));
        await chatResult(client, "setTimeout(() => document.querySelectorAll('.citation')[1].click(), 0); true");
        const unavailable = await waitForTopWindow(proc.pid!, "#32770");
        const citationTitle = getWindowText(unavailable);
        const dismiss = visibleChild(unavailable, (h) => getClassName(h) === "Button");
        assert.ok(dismiss, "Missing citation dialog button");
        postMessage(dismiss, BM_CLICK, 0, 0);
        assert.equal(citationTitle, "Cited PDF version is unavailable");
        await pollUntil(
          () => isWindowVisible(unavailable),
          (visible) => !visible,
          { error: "Citation dialog stayed open" },
        );

        sendText(input, "Shared draft");
        sendCommandSync(frame, cmdId("CmdNewWindow"));
        const other = await pollUntil(() => {
          let result = 0;
          enumWindows((hwnd) => {
            if (hwnd === frame || getWindowPid(hwnd) !== proc.pid || getClassName(hwnd) !== FRAME_CLASS) return true;
            result = hwnd;
            return false;
          });
          return result;
        }, Boolean);
        try {
          if (canActivateTestFrame()) {
            const focus = (action: string) => client.request(ControlCommand.TestFocusState, [action]);
            await focus("click-frame");
            await clickAt(input, 8, 8, 0, 0, client);
            assert.equal(getFocusedHwnd(frame), input);
            sendMessage(input, EM_SETSEL, 6, 6);
            for (const action of ["click-last", "away"]) {
              await focus(action);
              assert.notEqual(getFocusedHwnd(frame), input, `${action} did not leave the chat input`);
              await focus("click-frame");
              assert.equal(getFocusedHwnd(frame), input, `${action} lost chat focus on return`);
            }
            sendMessage(getFocusedHwnd(frame), WM_CHAR, "!".charCodeAt(0), 1);
            assert.equal(getControlText(input), "Shared! draft");
            sendText(input, "Shared draft");

            await focus("page-edit");
            assert.notEqual(getFocusedHwnd(frame), input);
            await focus("click-last");
            await focus("click-frame");
            assert.notEqual(getFocusedHwnd(frame), input, "Chat stole focus after leaving its input");
          }
          sendCommandSync(other, cmdId("CmdAIChatWithCustomAPI"));
          const secondInput = await pollUntil(
            () =>
              visibleChild(other, (h) => getClassName(h) === "Edit" && !!(getWindowLong(h, GWL_STYLE) & ES_MULTILINE)),
            Boolean,
          );
          const secondPanel = getParentWindow(secondInput);
          assert.equal(chatSessions(secondPanel).selected, "New conversation");
          assert.equal(getControlText(secondInput), "");
          sendText(secondInput, "Independent draft");
          assert.equal(getControlText(input), "Shared draft");
          selectChatSession(secondPanel, firstTitle);
          assert.equal(getControlText(secondInput), "Shared draft");
          sendText(secondInput, "Edited from the other window");
          assert.equal(getControlText(input), "Edited from the other window");
        } finally {
          postMessage(other, WM_CLOSE, 0, 0);
        }
      }),
      ["-appdata", appdata, a, b],
    );
    const store = join(appdata, "AIChatConversations");
    const saved = readdirSync(store).find((name) => name.endsWith(".json"));
    assert.ok(saved, "Missing saved conversation");
    const legacy = JSON.parse(readFileSync(join(store, saved), "utf8"));
    const attachmentEvent = legacy.events.find((event: { kind: string }) => event.kind === "userWithPdfs");
    assert.ok(attachmentEvent, "Missing saved attachments");
    attachmentEvent.kind = "user";
    attachmentEvent.details = comparedPdfs.join("\n");
    const legacyTitle = "Legacy attachments";
    legacy.title = legacyTitle;
    // listed first on disk, used last: the list shows it above firstTitle
    legacy.used += 1;
    writeFileSync(join(store, "00000000-0000-4000-8000-000000000001.json"), JSON.stringify(legacy));
    await withControlledSumatra(
      EXE,
      reportChat(async (client, proc) => {
        const frame = await waitForTopWindow(proc.pid!, FRAME_CLASS);
        const input = await openChat(client, frame);
        assert.deepEqual(chatSessions(getParentWindow(input)).items, ["New conversation", legacyTitle, firstTitle]);
        for (const title of [legacyTitle, firstTitle]) {
          selectChatSession(getParentWindow(input), title);
          const restored = await pollUntil(
            () => chatResult(client, attachmentLinks),
            (result) => Array.isArray(result) && result.length === comparedPdfs.length,
            { error: `Chat history did not restore the attached PDF links in ${title}` },
          );
          assert.deepEqual(restored, comparedPdfs);
        }
        await chatResult(client, "setTimeout(() => document.querySelector('.attachment-link').click(), 0); true");
        const reopen = await waitForTopWindow(proc.pid!, "#32770");
        assert.equal(getWindowText(reopen), "Open cited PDF?");
        postMessage(reopen, WM_COMMAND, IDOK, 0);
        await pollUntil(
          () => client.request(ControlCommand.TestCurrentTab, []),
          ([status, tab]) => status === 0 && tab === `path=${a} page=1`,
          { error: "PDF did not open from the restored attachment link" },
        );
      }),
      ["-appdata", appdata],
    );
    await checkExcerpts(server.port, requests);
  } finally {
    server.stop(true);
  }
}

if (import.meta.main) await runStandalone(testit);
