import { homedir } from "node:os";
import {
  copyFileSync,
  existsSync,
  mkdirSync,
  mkdtempSync,
  readFileSync,
  renameSync,
  unlinkSync,
  writeFileSync,
} from "node:fs";
import { ptr } from "bun:ffi";
import { basename, delimiter, dirname, join } from "node:path";
import { checkChatUsage, clickChatButton } from "./ai-chat-ui.ts";
import { type ControlClient, ControlCommand, withControlledSumatra } from "./control.ts";
import { clearTestClipboard, setTestClipboardData, setTestClipboardText } from "./test-clipboard.ts";
import {
  APP_NAME,
  assemblePdf,
  cmdId,
  EXE,
  loadPng,
  makeTopBottomPdf,
  pngPixel,
  pollUntil,
  ROOT,
  runStandalone,
  SETTINGS_FILE,
  tmpPath,
  USE_NG,
  vcvarsPath,
  writeAppdata,
} from "./util.ts";
import {
  clickAt,
  FRAME_CLASS,
  killAndWait,
  launchControlled,
  pressEnter,
  pressKey,
  sendCommand,
  sendCommandSync,
  waitToolWindow,
} from "./win-automation.ts";
import {
  CBN_SELCHANGE,
  clientToScreen,
  ES_MULTILINE,
  enumChildWindows,
  getClassName,
  getControlText,
  getParentWindow,
  getWindowLong,
  getWindowRect,
  GWL_STYLE,
  isWindowVisible,
  isWindowEnabled,
  sendCopyDataW,
  sendMessage,
  sendText,
  VK_DOWN,
  VK_END,
  VK_ESCAPE,
  VK_F20,
  VK_HOME,
  VK_RETURN,
  VK_UP,
  waitForTopWindow,
  waitForProcessExit,
  WM_COMMAND,
  WM_KEYDOWN,
} from "./winapi.ts";

const CB_GETLBTEXT = 0x0148;
const CB_GETCOUNT = 0x0146;
const CB_GETDROPPEDSTATE = 0x0157;
const CB_SETCURSEL = 0x014e;
const DDE_COPYDATA = 0x44646557;
const BM_GETCHECK = 0x00f0;
const BM_CLICK = 0x00f5;
const WM_PASTE = 0x0302;
const CF_BITMAP = 2;
const onePastedImage = "1 image · Remove";

type ChatWindow = { client: ControlClient; frame: number; panel: number; input: number; log: string };

async function clickChatStop(client: ControlClient, input: number): Promise<void> {
  await clickChatButton(client, getParentWindow(input), "Stop");
}

async function checkMessageCopy(chat: ControlClient): Promise<void> {
  await chat.request(ControlCommand.TestClipboardText, ["enable"]);
  await evalChat(chat, "document.querySelector('.user .message-copy').click()");
  await pollUntil(
    async () => String((await chat.request(ControlCommand.TestClipboardText, ["get"]))[1]),
    (text) => text === "check page citations",
    { error: "Copy did not preserve the question" },
  );
  await evalChat(chat, "document.querySelector('.assistant .message-copy').click()");
  await pollUntil(
    async () => String((await chat.request(ControlCommand.TestClipboardText, ["get"]))[1]),
    (text) => text.includes("a.pdf · page 2"),
    { error: "Copy did not include the visible PDF citation" },
  );
  const [, format] = await chat.request(ControlCommand.TestClipboardFormat, ["register", "HTML Format"]);
  const [, hex] = await chat.request(ControlCommand.TestClipboardFormat, ["get", Number(format)]);
  const html = Buffer.from(String(hex), "hex").toString("utf8");
  if (
    !html.includes("<!--StartFragment-->") ||
    !html.includes("<h2>Page source</h2>") ||
    !html.includes("a.pdf · page 2")
  ) {
    throw new Error("Copy did not produce a formatted answer");
  }
}

function findPageOption(panel: number, prefix: string): number {
  let page = 0;
  enumChildWindows(panel, (hwnd) => {
    if (!getControlText(hwnd).startsWith(prefix)) return true;
    page = hwnd;
    return false;
  });
  return page;
}

async function waitPageScope(client: ControlClient, panel: number, label: string): Promise<void> {
  await pollUntil(
    async () => (await client.virtTree()).some((row) => row.hwnd === panel && row.text === label),
    Boolean,
    { error: "Missing page attachment summary: " + label },
  );
}

async function pasteChatImage(client: ControlClient, input: number): Promise<void> {
  // A top-down 1×1 red bitmap in the app-local clipboard.
  const bitmap = Buffer.alloc(44);
  bitmap.writeUInt32LE(40, 0);
  bitmap.writeInt32LE(1, 4);
  bitmap.writeInt32LE(-1, 8);
  bitmap.writeUInt16LE(1, 12);
  bitmap.writeUInt16LE(32, 14);
  bitmap[42] = 255;
  await client.request(ControlCommand.TestClipboardText, ["enable"]);
  await clearTestClipboard(client);
  await setTestClipboardData(client, CF_BITMAP, bitmap);
  sendMessage(input, WM_PASTE, 0, 0);
  await waitPageScope(client, getParentWindow(input), onePastedImage);
}

function checkPastedImage(path: string): void {
  const png = loadPng(path);
  if (png.w !== 1 || png.h !== 1 || pngPixel(png, 0, 0).join(",") !== "255,0,0") {
    throw new Error("The provider did not receive the pasted red image");
  }
}

function checkPdfReference(prompt: string, doc: string, page: number, readablePath?: string): void {
  const match = /^Open PDF \(1-based page\): (.+)$/m.exec(prompt);
  const ref = match ? JSON.parse(match[1]) : undefined;
  if (ref?.document !== basename(doc) || ref?.page !== page || ref?.path !== readablePath) {
    throw new Error(`Wrong PDF reference for ${basename(doc)} page ${page}: ${match?.[1]}`);
  }
}

function findPageRange(panel: number): number {
  let range = 0;
  enumChildWindows(panel, (hwnd) => {
    if (!isWindowVisible(hwnd) || getClassName(hwnd) !== "Edit" || getWindowLong(hwnd, GWL_STYLE) & ES_MULTILINE)
      return true;
    range = hwnd;
    return false;
  });
  if (!range) throw new Error("The page range field did not appear");
  return range;
}

function enablePageImages(panel: number): void {
  const images = findPageOption(panel, "Page images");
  if (!images || !isWindowVisible(images) || !isWindowEnabled(images))
    throw new Error("Missing image attachment option");
  if (sendMessage(images, BM_GETCHECK, 0, 0) !== 0n) throw new Error("Page images must be opt-in");
  sendMessage(images, BM_CLICK, 0, 0);
  if (sendMessage(images, BM_GETCHECK, 0, 0) !== 1n) throw new Error("Could not enable page images");
}

async function checkPagePrompt(run: ChatWindow, expected: string): Promise<string> {
  sendText(run.input, "check page context");
  sendMessage(run.input, WM_KEYDOWN, VK_RETURN, 0);
  return pollUntil(
    () => readFileSync(run.log, "utf8"),
    (log) => isWindowEnabled(chatCombo(run.panel)) && log.includes(`<<< text: ${expected}`),
    { error: `Codex did not receive ${expected}` },
  );
}

async function checkCodexPage(run: ChatWindow): Promise<void> {
  const page = findPageOption(run.panel, "Page text");
  if (!page || sendMessage(page, BM_GETCHECK, 0, 0) !== 1n) {
    throw new Error("Current-page attachment must be selected by default");
  }
  sendCommandSync(run.frame, cmdId("CmdGoToNextPage"));
  await waitPageScope(run.client, run.panel, "page 2 text");
  await checkPagePrompt(run, "page 2 only");
  const range = findPageRange(run.panel);
  sendText(run.input, "check page context");
  const sentCount = () => readFileSync(run.log, "utf8").split(">>> user: check page context").length;
  const before = sentCount();
  for (const invalid of ["9", "4294967297"]) {
    sendText(range, invalid);
    sendMessage(run.input, WM_KEYDOWN, VK_RETURN, 0);
    if (getControlText(run.input) !== "check page context" || sentCount() !== before) {
      throw new Error(`Sending invalid page range ${invalid} must keep the draft`);
    }
  }
  sendMessage(page, BM_CLICK, 0, 0);
  if (sendMessage(page, BM_GETCHECK, 0, 0) !== 0n) throw new Error("Could not remove the page attachment");
  await checkPagePrompt(run, "PDF reference only");
}

async function evalChat<T>(client: ControlClient, expression: string): Promise<T> {
  const script = `(() => { try { return {value: (${expression})}; } catch (error) { return {error: String(error)}; } })()`;
  const [status, result] = await client.request(ControlCommand.TestAIChat, ["eval", script]);
  if (status !== 0) throw new Error(String(result));
  const response = JSON.parse(String(result)) as { value: T; error?: string } | null;
  if (!response || response.error) throw new Error(response?.error ?? "Chat WebView2 returned no result");
  return response.value;
}

async function waitChat(client: ControlClient, provider = "codex"): Promise<ControlClient> {
  const expected = `https://sumatrapdf.${USE_NG ? provider : "chat"}/index.html`;
  const script = "[location.href, document.readyState, typeof appendText]";
  await pollUntil(
    () => client.request(ControlCommand.TestAIChat, ["eval", script]),
    ([status, result]) => status === 0 && String(result) === JSON.stringify([expected, "complete", "function"]),
    { timeoutMs: 15000, error: ([, result]) => `${provider} chat WebView2 did not load: ${result}` },
  );
  return client;
}

async function checkChatRendering(chat: ControlClient): Promise<void> {
  const setTheme = async (name: string) => {
    const [status, result] = await chat.request(ControlCommand.TestInvokeCommand, [`CmdSetTheme ${name}`]);
    if (status !== 0) throw new Error(`Could not set theme ${name}: ${result}`);
  };
  await setTheme("Light");
  const text = [
    "これは**「重要」**です。式は$x^2$と" + String.raw`\(y^2\)` + "。",
    "",
    "$$",
    String.raw`\frac{1}{2}`,
    "$$",
    "",
    String.raw`\[\sqrt{2}\]`,
    "",
    '`$x$` <img src="https://example.invalid/image.png">',
  ].join("\n");
  const before = await evalChat<{ correct: boolean; color: string; scroll: number }>(
    chat,
    `(() => {
      addUser(${JSON.stringify(text)});
      appendText(${JSON.stringify(text)});
      const bodies = Array.from(document.querySelectorAll('.message-body'));
      const correct = bodies.length === 2 && bodies.every(body =>
        body.querySelector('strong')?.textContent === '「重要」' &&
        body.querySelectorAll('.katex').length === 4 && body.querySelectorAll('.katex-display').length === 2 &&
        getComputedStyle(body.querySelector('.katex')).fontFamily.includes('KaTeX_Main') &&
        body.querySelector('code')?.textContent === '$x$' &&
        body.textContent.includes('<img') && !body.querySelector('img'));
      flushBlock();
      addTool('Tool output', 'a line\\n'.repeat(120));
      window.chatThemeTest = document.querySelector('.user');
      const tool = document.querySelector('details');
      tool.open = true;
      document.scrollingElement.scrollTop = 40;
      return {correct, color: getComputedStyle(document.body).backgroundColor, scroll: document.scrollingElement.scrollTop};
    })()`,
  );
  if (!before.correct || before.scroll === 0) throw new Error(`Incorrect chat rendering: ${JSON.stringify(before)}`);
  await setTheme("Dark");
  await pollUntil(
    () =>
      evalChat<boolean>(
        chat,
        `getComputedStyle(document.body).backgroundColor !== ${JSON.stringify(before.color)} &&
         document.querySelector('.user') === window.chatThemeTest && document.querySelector('details')?.open &&
         document.scrollingElement.scrollTop === ${before.scroll}`,
      ),
    Boolean,
    { error: "Theme change did not recolor the existing chat and preserve its scroll position" },
  );
  await setTheme("Light");
  await evalChat(chat, "(clearChat(chatViewId, chatDocumentKey, chatDocumentPath), true)");
}

async function checkChatScrollbars(frame: number, pid: number, chat: ControlClient): Promise<void> {
  const setTheme = async (name: string) => {
    const [status, result] = await chat.request(ControlCommand.TestInvokeCommand, [`CmdSetTheme ${name}`]);
    if (status !== 0) throw new Error(`Could not set theme ${name}: ${result}`);
  };
  await setTheme("Light");
  const state = `(() => {
    const style = getComputedStyle(document.documentElement);
    const math = document.querySelector('#scrollbar-test');
    const mathStyle = math && getComputedStyle(math);
    const sameStyle = mathStyle && mathStyle.scrollbarWidth === style.scrollbarWidth &&
      mathStyle.scrollbarColor === style.scrollbarColor && mathStyle.colorScheme === style.colorScheme;
    return [style.scrollbarWidth, style.scrollbarColor !== 'auto', sameStyle && math.scrollWidth > math.clientWidth];
  })()`;
  await evalChat(
    chat,
    `(() => {
    const math = mathNode({content: ${JSON.stringify("x+".repeat(140) + "y")}, displayMode: true});
    math.id = 'scrollbar-test';
    document.body.appendChild(math);
    return !!math.querySelector('.katex-display');
  })()`,
  );
  for (const [key, width, tinted] of [
    [VK_HOME, "auto", false],
    [VK_DOWN, "thin", true],
    [VK_DOWN, "auto", true],
    [VK_DOWN, "none", false],
  ] as const) {
    sendCommand(frame, cmdId("CmdChangeScrollbar"));
    const dialog = await waitToolWindow(chat, pid, "changescrollbar", { title: "Change Scrollbar" });
    if (!dialog) throw new Error("Scrollbar settings dialog missing");
    await pressKey(dialog, key, 50);
    await pressEnter(dialog);
    await pollUntil(
      () => evalChat<[string, boolean, boolean]>(chat, state),
      ([actualWidth, actualTint, sameStyle]) => actualWidth === width && actualTint === tinted && sameStyle,
      { error: (actual) => `Chat scrollbar expected ${width} (tinted=${tinted}), got ${actual}` },
    );
    if (width === "thin") {
      const color = "getComputedStyle(document.querySelector('#scrollbar-test')).scrollbarColor";
      const light = await evalChat<string>(chat, color);
      await setTheme("Dark");
      await pollUntil(
        () => evalChat<string>(chat, color),
        (dark) => dark !== "auto" && dark !== light,
        {
          error: "The math scrollbar did not adopt the Dark theme colors",
        },
      );
      await setTheme("Light");
    }
  }
  await evalChat(chat, "(document.querySelector('#scrollbar-test').remove(), true)");
}

async function checkCitationView(run: ChatWindow, chat: ControlClient, citation: string): Promise<void> {
  const snapshot = await pollUntil(
    () =>
      evalChat<{ buttons: string[]; code: string[]; links: string[]; text: string }>(
        chat,
        `(() => {
          const reply = Array.from(document.querySelectorAll('.assistant')).at(-1);
          if (!reply) return null;
          const text = selector => Array.from(reply.querySelectorAll(selector), el => el.textContent.trim());
          return {buttons: text('button.citation'), code: text('code'), links: text('a[href]'), text: reply.textContent};
        })()`,
      ),
    (value) => Boolean(value?.text.includes("Local file")),
    { error: "The citation reply was not displayed" },
  );
  if (
    snapshot.buttons.join(" | ") !== "a.pdf · page 2 | a.pdf · page 2 | a.pdf · page 1" ||
    snapshot.code.length !== 2 ||
    snapshot.code.some((text) => text !== citation) ||
    snapshot.links.length !== 0 ||
    !snapshot.text.includes("Wrong page: a.pdf · page 3") ||
    !snapshot.text.includes("Other file: a.pdf · page 2") ||
    !snapshot.text.includes("No page: output.pdf")
  ) {
    throw new Error(`Incorrect citation rendering: ${JSON.stringify(snapshot)}`);
  }
  const currentTab = () => run.client.request(ControlCommand.TestCurrentTab, []);
  sendCommandSync(run.frame, cmdId("CmdGoToFirstPage"));
  await pollUntil(currentTab, ([status, state]) => status === 0 && /\bpage=1$/.test(String(state)), {
    error: ([, state]) => `Could not start the citation test on page 1: ${state}`,
  });
  await evalChat(chat, "document.querySelector('button.citation').click()");
  await pollUntil(currentTab, ([status, state]) => status === 0 && /\bpage=2$/.test(String(state)), {
    error: ([, state]) => `Clicking the citation did not go to page 2: ${state}`,
  });
}

function comboItems(combo: number): string[] {
  return Array.from({ length: Number(sendMessage(combo, CB_GETCOUNT, 0, 0)) }, (_, i) => {
    const value = Buffer.alloc(512);
    const count = Number(sendMessage(combo, CB_GETLBTEXT, i, ptr(value)));
    return value.toString("utf16le", 0, count * 2);
  });
}

function chatCombo(panel: number, prefix = ""): number {
  let combo = 0;
  enumChildWindows(panel, (hwnd) => {
    if (getClassName(hwnd) !== "ComboBox" || !getControlText(hwnd).startsWith(prefix)) return true;
    combo = hwnd;
    return false;
  });
  if (!combo) throw new Error(`Could not find Codex dropdown ${prefix}`);
  return combo;
}

function selectCombo(panel: number, combo: number, value: string): void {
  const idx = comboItems(combo).indexOf(value);
  if (idx < 0) throw new Error(`Missing dropdown option ${value}`);
  sendMessage(combo, CB_SETCURSEL, idx, 0);
  sendMessage(panel, WM_COMMAND, CBN_SELCHANGE << 16, combo);
}

async function openChatDropdown(client: ControlClient, combo: number): Promise<void> {
  const rect = getWindowRect(combo);
  const halfHeight = (rect.bottom - rect.top) >> 1;
  await clickAt(combo, rect.right - rect.left - halfHeight, halfHeight, 0, 0, client);
  if (!sendMessage(combo, CB_GETDROPPEDSTATE, 0, 0)) throw new Error("One click did not open the chat dropdown");
}

function selectedSession(combo: number): string {
  return getControlText(combo);
}

function chatEdit(panel: number, visible: boolean, skip = 0): number {
  let edit = 0;
  enumChildWindows(panel, (hwnd) => {
    if (getClassName(hwnd) !== "Edit" || hwnd === skip || isWindowVisible(hwnd) !== visible) return true;
    edit = hwnd;
    return false;
  });
  if (!edit) throw new Error("Could not find Codex edit control");
  return edit;
}

async function checkChatScroll(chat: ControlClient): Promise<void> {
  const result = await evalChat<{ reading: number; updates: number[]; remaining: number }>(
    chat,
    `(() => {
    const view = document.scrollingElement;
    clearChat();
    addUser('Question');
    appendText('A line of the streaming response.\\n\\n'.repeat(160));
    const start = view.scrollTop;
    view.scrollTop = Math.floor(start / 2);
    const reading = view.scrollTop;
    appendText('Another part of the response.');
    const afterText = view.scrollTop;
    addTool('Tool finished', 'Details');
    const afterTool = view.scrollTop;
    addError('Tool output failed');
    const afterError = view.scrollTop;
    view.scrollTop = view.scrollHeight;
    appendText('New text.\\n\\n'.repeat(40));
    return {
      reading,
      updates: [afterText, afterTool, afterError],
      remaining: view.scrollHeight - view.clientHeight - view.scrollTop,
    };
  })()`,
  );
  if (result.reading <= 0 || result.updates.some((position) => position !== result.reading) || result.remaining > 1) {
    throw new Error(`Chat did not preserve reading position and follow the latest text: ${JSON.stringify(result)}`);
  }
}

const toolCommand = "echo '<img src=x>'\nsecond line";

async function checkToolDetails(chat: ControlClient, label: string, expected: string): Promise<void> {
  const result = await evalChat<{ label: string; closed: boolean; expanded: boolean; text: string; html: boolean }>(
    chat,
    `(() => {
    const tool = document.querySelector('details.tool');
    const summary = tool?.querySelector('summary');
    const closed = tool && !tool.open;
    summary?.click();
    return { label: summary?.textContent, closed, expanded: tool?.open,
      text: tool?.querySelector('pre')?.textContent, html: Boolean(tool?.querySelector('img')) };
  })()`,
  );
  if (result.label !== label || !result.closed || !result.expanded || result.text !== expected || result.html) {
    throw new Error(`Tool details were not collapsed or did not expand as plain text: ${JSON.stringify(result)}`);
  }
}

async function checkClaudePages(mockDir: string): Promise<void> {
  const root = mkdtempSync(join(mockDir, "claude-pages-"));
  const bin = join(root, ".local", "bin");
  mkdirSync(bin, { recursive: true });
  copyFileSync(join(mockDir, "codex.exe"), join(bin, "claude.exe"));
  copyFileSync(join(mockDir, "codex.exe"), join(bin, "codex.exe"));
  const wslPdf = process.env.SOLOKPDF_TEST_WSL_PDF;
  const doc = wslPdf || join(root, "a.pdf");
  const otherDoc = join(root, "b.pdf");
  if (!wslPdf) writeFileSync(doc, makeTopBottomPdf(3));
  if (!wslPdf) writeFileSync(otherDoc, makeTopBottomPdf(3));
  const settings = "AIChatSidebarDx = 500\nShortcuts [\n [\n  Cmd = CmdAIChatWithClaudeCode\n  Key = F20\n ]\n]\n";
  writeFileSync(join(root, SETTINGS_FILE), settings + "ClaudeCode [\n SkipPermissions = true\n]\n");
  if (!existsSync(doc)) throw new Error(`Missing PDF fixture at ${doc}`);
  const captured = join(root, "prompt.txt");
  const stopTrace = join(root, "claude-stop.jsonl");
  const question = "check page citations";
  const legacy = "Folder history: legacy Claude question";
  let sessionId = "";
  let transcript = "";
  const reply = '## Page source\n\nSource: :codex-file-citation{path="a.pdf" page_number="2" purpose="source"}';
  for (const phase of wslPdf ? ["live", "history"] : ["live", "history", "other", "title"]) {
    if (phase === "history") {
      writeFileSync(join(root, SETTINGS_FILE), settings + "ClaudeCode [\n PermissionMode = auto\n]\n");
    }
    if (phase === "title") {
      writeFileSync(transcript, JSON.stringify({ role: "assistant", content: [{ type: "text", text: reply }] }) + "\n");
    }
    const log = join(root, `${phase}.log`);
    const run = await launchControlled(
      ["-appdata", root, "-log-to-file", log, "-window-pos", "1200x740@80x80", phase === "other" ? otherDoc : doc],
      {
        env: {
          SOLOKPDF_TEST_AI_HOME: root,
          SOLOKPDF_TEST_CHAT_LOG: "1",
          SOLOKPDF_CITATION_PROMPT: captured,
          SOLOKPDF_CITATION_REPLY: JSON.stringify(reply),
          SOLOKPDF_CLAUDE_STOP_TRACE: stopTrace,
        },
      },
    );
    try {
      await run.client.waitForRenderIdle();
      await pressKey(run.frame, VK_F20, 50);
      const input = await pollUntil(() => {
        let result = 0;
        enumChildWindows(run.frame, (hwnd) => {
          if (!isWindowVisible(hwnd) || getClassName(hwnd) !== "Edit") return true;
          if (!(getWindowLong(hwnd, GWL_STYLE) & ES_MULTILINE)) return true;
          result = hwnd;
          return false;
        });
        return result;
      }, Boolean);
      const panel = getParentWindow(input);
      const combo = chatCombo(panel);
      const permissions = chatCombo(panel, phase === "live" ? "Bypass permissions" : "Auto");
      if (phase === "title") {
        if (selectedSession(combo) !== question) throw new Error("Claude lost the saved title on restart");
        continue;
      }
      if (phase === "other") {
        const items = comboItems(combo);
        if (selectedSession(combo) !== "+ New Session" || items.includes(question) || !items.includes(legacy)) {
          throw new Error(`Claude offered the wrong document's conversation: ${items.join(", ")}`);
        }
        selectCombo(panel, combo, legacy);
        if (selectedSession(combo) !== legacy) throw new Error("Claude folder history could not be selected");
        continue;
      }
      const chat = await waitChat(run.client, "claude");
      const readPrompt = async (path = "original") => {
        if (existsSync(captured)) unlinkSync(captured);
        sendText(input, question);
        sendMessage(input, WM_KEYDOWN, VK_RETURN, 0);
        if (path === "moved" && getControlText(input) === question) sendMessage(input, WM_KEYDOWN, VK_RETURN, 0);
        return pollUntil(
          () => (existsSync(captured) && isWindowEnabled(combo) ? readFileSync(captured, "utf8") : ""),
          Boolean,
        );
      };
      const command = () =>
        [...readFileSync(log, "utf8").matchAll(/claude-code >>> cmd: ([^\r\n]*)/g)].at(-1)?.[1] ?? "";
      if (phase === "live") {
        const range = getWindowRect(findPageRange(panel));
        for (const text of ["Page text", "Page images"]) {
          const option = getWindowRect(findPageOption(panel, text));
          if (option.bottom <= range.top || option.top >= range.bottom || option.right > range.left) {
            throw new Error(
              `${text} and the page range should share a row: ${JSON.stringify({ option, range, panel: getWindowRect(panel) })}`,
            );
          }
        }
        if (
          !isWindowVisible(permissions) ||
          !isWindowEnabled(permissions) ||
          comboItems(permissions).join("|") !== "Claude Code settings|Auto|Bypass permissions"
        ) {
          throw new Error("Claude's three permission options must be directly available");
        }
        await openChatDropdown(run.client, permissions);
        await pressKey(permissions, VK_UP, 0);
        await pressKey(permissions, VK_ESCAPE, 0);
        await pollUntil(() => sendMessage(permissions, CB_GETDROPPEDSTATE, 0, 0) === 0n, Boolean);
        if (getControlText(permissions) !== "Bypass permissions") {
          throw new Error("Canceling the Claude permission dropdown changed the selected mode");
        }
        await checkChatScrollbars(run.frame, run.proc.pid!, chat);
        await checkChatRendering(chat);
        const firstQuestion = "hold claude turn and keep the first question as the conversation title";
        sendText(input, firstQuestion);
        sendMessage(input, WM_KEYDOWN, VK_RETURN, 0);
        await pollUntil(() => evalChat(chat, "document.body.textContent.includes('Claude partial')"), Boolean);
        if (!wslPdf && !command().includes("--dangerously-skip-permissions")) {
          throw new Error("Claude did not retain the legacy SkipPermissions setting");
        }
        if (selectedSession(combo) !== firstQuestion.slice(0, 47) + "...") {
          throw new Error(`Claude did not show the title during the first reply: ${selectedSession(combo)}`);
        }
        const provider = chatCombo(panel, "Claude Code");
        const draft = "Claude follow-up draft";
        await setTestClipboardText(chat, draft);
        sendMessage(input, WM_PASTE, 0, 0);
        await pasteChatImage(chat, input);
        await openChatDropdown(chat, provider);
        await pressKey(provider, VK_HOME, 0);
        await pressKey(provider, VK_DOWN, 0);
        await pressKey(provider, VK_ESCAPE, 0);
        if (getControlText(provider) !== "Claude Code" || getControlText(input) !== draft) {
          throw new Error("Canceling the provider dropdown changed the active conversation");
        }
        await evalChat(chat, "window.providerSwitchTest = true");
        await openChatDropdown(chat, provider);
        await pressKey(provider, VK_END, 0);
        await pressEnter(provider);
        await pollUntil(() => getControlText(provider) === "Custom AI" && getControlText(input) === "", Boolean, {
          error: "The provider dropdown did not switch to Custom AI in the current panel",
        });
        if ((await chat.virtTree()).some((row) => row.text === onePastedImage)) {
          throw new Error("Switching providers retained another provider's pasted image");
        }
        if (!(await evalChat(chat, "window.providerSwitchTest === true && !document.querySelector('.assistant')"))) {
          throw new Error("Switching providers reloaded the page or retained the previous provider's transcript");
        }
        selectCombo(panel, provider, "OpenAI Codex");
        if (getControlText(provider) !== "OpenAI Codex" || !isWindowVisible(chatCombo(panel, "Effort: "))) {
          throw new Error("Switching to Codex did not show its controls");
        }
        await openChatDropdown(chat, provider);
        await pressKey(provider, VK_HOME, 0);
        await pressEnter(provider);
        await pollUntil(
          () =>
            getControlText(provider) === "Claude Code" &&
            getControlText(input) === draft &&
            evalChat<boolean>(
              chat,
              "document.body.textContent.includes('Claude partial') && window.providerSwitchTest",
            ),
          Boolean,
          { error: "Switching back did not restore the active Claude turn and draft" },
        );
        const removeImage = (await chat.virtTree()).find((row) => row.hwnd === panel && row.text === onePastedImage);
        if (!removeImage) throw new Error("Switching back did not restore the pasted image");
        const { x, y, dx, dy } = removeImage.rect;
        await clickAt(panel, x + (dx >> 1), y + (dy >> 1), 0, 0, chat);
        if ((await chat.virtTree()).some((row) => row.text === onePastedImage) || getControlText(input) !== draft) {
          throw new Error("Removing the image did not keep the question draft");
        }
        sendText(input, "");
        await clickChatStop(run.client, input);
        await pollUntil(() => isWindowEnabled(combo), Boolean);
        unlinkSync(stopTrace);
        selectCombo(panel, combo, "+ New Session");
        await openChatDropdown(run.client, permissions);
        await pressKey(permissions, VK_UP, 0);
        await pressEnter(permissions);
        if (getControlText(permissions) !== "Auto") throw new Error("Could not select Auto mode from the dropdown");

        const page = findPageOption(panel, "Page text");
        if (!page || sendMessage(page, BM_GETCHECK, 0, 0) !== 1n)
          throw new Error("Claude did not select the current page");
        sendText(findPageRange(panel), "1-2");
        enablePageImages(panel);
        await pasteChatImage(chat, input);
        const wire = JSON.parse(await readPrompt());
        if (!wslPdf && !command().includes("--permission-mode auto")) {
          throw new Error("Claude did not start a new conversation in Auto mode");
        }
        const blocks = wire.message.content;
        const prompt = blocks[0].text as string;
        if (!prompt.includes("page 1 top") || !prompt.includes("page 2 top") || prompt.includes("page 3 top")) {
          throw new Error("Claude did not receive the selected pages");
        }
        if (blocks.length !== 4 || !prompt.includes('"image":1') || !prompt.includes('"image":2')) {
          throw new Error("Claude did not receive an image for each selected page");
        }
        for (const [i, block] of blocks.slice(1).entries()) {
          if (block.type !== "image" || block.source.media_type !== "image/png")
            throw new Error("Expected a PNG block");
          const png = join(root, `claude-page-${i + 1}.png`);
          writeFileSync(png, Buffer.from(block.source.data, "base64"));
          loadPng(png);
          if (i === 2) checkPastedImage(png);
        }
        if (
          !command().includes("--session-id") ||
          !command().includes("--input-format stream-json") ||
          command().includes(doc) ||
          command().includes(question)
        ) {
          throw new Error(`Unexpected Claude launch arguments: ${command()}`);
        }
        sessionId = /--session-id ([\da-f-]+)/i.exec(command())?.[1] ?? "";
        if (!sessionId) throw new Error("Claude did not receive a session ID");
        const project = dirname(doc)
          .replace(/[:\\/_ ]/g, "-")
          .replace(/-$/, "");
        const history = join(root, ".claude", "projects", project);
        mkdirSync(history, { recursive: true });
        transcript = join(history, `${sessionId}.jsonl`);
        writeFileSync(
          transcript,
          [
            { role: "user", content: blocks },
            {
              role: "assistant",
              content: [
                { type: "tool_use", name: "Bash", input: { command: toolCommand } },
                { type: "text", text: reply },
              ],
            },
          ]
            .map((event) => JSON.stringify(event))
            .join("\n") + "\n",
        );
        writeFileSync(
          join(history, "10000000-0000-4000-8000-000000000000.jsonl"),
          JSON.stringify({ role: "user", content: "legacy Claude question" }) + "\n",
        );
      } else {
        const items = comboItems(combo);
        if (selectedSession(combo) !== question || !items.includes(legacy)) {
          throw new Error(`Claude did not automatically restore the document's session: ${items.join(", ")}`);
        }
        sendMessage(input, WM_KEYDOWN, VK_UP, 0);
        if (getControlText(input) !== question) throw new Error("Claude did not recall the restored prompt");
        sendMessage(input, WM_KEYDOWN, VK_DOWN, 0);
      }
      await pollUntil(
        () =>
          evalChat(chat, `Array.from(document.querySelectorAll('.user .message-body'), e => e.innerText).join('|')`),
        (text) => text === question,
        { error: (text) => `Unexpected user transcript: ${text}` },
      );
      await pollUntil(
        () => evalChat(chat, "document.querySelector('button.citation')?.textContent"),
        (text) => text === "a.pdf · page 2",
        { error: "The Claude reply did not display the page citation" },
      );
      await checkToolDetails(chat, "Tool: Bash", toolCommand);
      if (phase === "live") {
        await checkMessageCopy(chat);
        await checkChatUsage(run.client, panel, "Last input: 125 tokens");
      }
      await evalChat(chat, "document.querySelector('button.citation').click()");
      await pollUntil(
        () => run.client.request(ControlCommand.TestCurrentTab, []),
        ([status, state]) => status === 0 && /\bpage=2$/.test(String(state)),
      );
      if (phase === "live") {
        sendText(input, "reject page image");
        sendMessage(input, WM_KEYDOWN, VK_RETURN, 0);
        await pollUntil(
          () => evalChat(chat, "document.body.textContent.includes('The selected model cannot read images')"),
          Boolean,
        );
        await pollUntil(() => isWindowEnabled(combo), Boolean);
        const page = findPageOption(panel, "Page text");
        const images = findPageOption(panel, "Page images");
        sendMessage(page, BM_CLICK, 0, 0);
        const imageOnly = JSON.parse(await readPrompt()).message.content;
        if (
          imageOnly.length !== 3 ||
          imageOnly[0].text.includes("page 1 top") ||
          !imageOnly[0].text.includes('"image":1')
        ) {
          throw new Error("Claude did not send only the selected page images");
        }
        sendMessage(page, BM_CLICK, 0, 0);
        sendMessage(images, BM_CLICK, 0, 0);
      }
      const page = findPageOption(panel, "Page text");
      sendMessage(page, BM_CLICK, 0, 0);
      const resumed = JSON.parse(await readPrompt()).message.content;
      checkPdfReference(resumed[0].text, doc, 2, doc);
      if (
        resumed.length !== 1 ||
        !resumed[0].text.startsWith(`${question}\n\n`) ||
        resumed[0].text.includes('"source":') ||
        !command().includes(`--resume "${sessionId}"`)
      ) {
        throw new Error("Claude resume should send the question and PDF reference without page attachments");
      }
      if (!wslPdf && !command().includes("--permission-mode auto")) {
        throw new Error("Claude did not resume the conversation in Auto mode");
      }
      if (phase === "history") {
        sendText(input, "hold claude turn");
        sendMessage(input, WM_KEYDOWN, VK_RETURN, 0);
        await pollUntil(() => evalChat(chat, "document.body.textContent.includes('Claude partial')"), Boolean);
        if (!isWindowEnabled(input) || isWindowEnabled(combo)) throw new Error("Claude draft input is not editable");
        const followUp = "draft while Claude is responding";
        sendText(input, followUp);
        sendMessage(input, WM_KEYDOWN, VK_RETURN, 0);
        if (getControlText(input) !== followUp) throw new Error("Enter consumed the draft while Claude was responding");
        sendMessage(input, WM_KEYDOWN, VK_ESCAPE, 0);
        sendMessage(panel, WM_KEYDOWN, VK_ESCAPE, 0);
        await evalChat(chat, "document.dispatchEvent(new KeyboardEvent('keydown', {key: 'Escape', bubbles: true}))");
        if (getControlText(input) !== followUp || isWindowEnabled(combo) || existsSync(stopTrace)) {
          throw new Error("Escape interrupted the Claude turn or changed the draft");
        }
        await clickChatStop(run.client, input);
        await pollUntil(() => existsSync(stopTrace) && isWindowEnabled(combo), Boolean);
        if (getControlText(input) !== followUp) throw new Error("Stopping Claude lost the follow-up draft");
        if (JSON.parse(readFileSync(stopTrace, "utf8")).request.subtype !== "interrupt") {
          throw new Error("Claude did not receive an interrupt control request");
        }
        await checkChatScroll(chat);
        if (!wslPdf) {
          sendMessage(page, BM_CLICK, 0, 0);
          const moved = join(root, "moved.pdf");
          renameSync(doc, moved);
          try {
            const prompt = JSON.parse(await readPrompt("moved")).message.content[0].text;
            checkPdfReference(prompt, doc, 2);
            if (
              !prompt.includes("page 2 top") ||
              !command().includes('--tools ""') ||
              command().includes("--permission-mode")
            ) {
              throw new Error("Claude did not continue with the attached pages and limited tools");
            }
            await pollUntil(
              () => evalChat(chat, "document.body.textContent.includes('The PDF path is unavailable')"),
              Boolean,
            );
            sendMessage(page, BM_CLICK, 0, 0);
            const referenceOnly = JSON.parse(await readPrompt("moved")).message.content;
            checkPdfReference(referenceOnly[0].text, doc, 2);
            if (referenceOnly.length !== 1 || referenceOnly[0].text.includes('"source":')) {
              throw new Error("Claude attached pages when sending the unavailable PDF's reference");
            }
          } finally {
            renameSync(moved, doc);
          }
          selectCombo(panel, permissions, "Claude Code settings");
          await readPrompt("moved");
          if (/--permission-mode|--dangerously-skip-permissions|--disallowedTools/.test(command())) {
            throw new Error("Claude Code settings must defer permission selection to the CLI");
          }
        }
      }
    } finally {
      run.client.close();
      await killAndWait(run.proc);
    }
  }
  console.log(`Claude page attachment and history verified (${wslPdf ? "WSL UNC" : "Windows path"})`);
}

async function checkFolderChats(mockDir: string): Promise<void> {
  const home = mkdtempSync(join(mockDir, "folder-chats-"));
  const bin = join(home, ".local", "bin");
  mkdirSync(bin, { recursive: true });
  const folder = join(home, "PDFs");
  mkdirSync(folder);
  const docs = ["a.pdf", "b.pdf"].map((name) => join(folder, name));
  for (const doc of docs) writeFileSync(doc, makeTopBottomPdf(1));
  const session = "10000000-0000-4000-8000-000000000001";
  const question = "Question from a.pdf";
  const grok = join(home, ".grok", "sessions", encodeURIComponent(folder));
  mkdirSync(join(grok, session), { recursive: true });
  writeFileSync(join(grok, "prompt_history.jsonl"), JSON.stringify({ session_id: session, prompt: question }) + "\n");
  writeFileSync(
    join(grok, session, "chat_history.jsonl"),
    JSON.stringify({
      type: "user",
      content: "<user_query>" + question + "</user_query>",
    }) + "\n",
  );
  const agy = join(home, ".gemini", "antigravity", "projects", folder.replace(/[:\\/_ ]/g, "-"));
  mkdirSync(agy, { recursive: true });
  writeFileSync(join(agy, session + ".jsonl"), JSON.stringify({ role: "user", content: question }) + "\n");
  copyFileSync(join(mockDir, "codex.exe"), join(bin, "grok.exe"));
  copyFileSync(join(mockDir, "codex.exe"), join(bin, "agy.exe"));
  writeFileSync(join(home, SETTINGS_FILE), "GrokBuild [\n AlwaysApprove = true\n]\n");
  const trace = join(home, "permissions.txt");

  await withControlledSumatra(
    EXE,
    async (client, proc) => {
      const frame = await waitForTopWindow(proc.pid!, FRAME_CLASS);
      await client.waitForRenderIdle();
      for (const idx of [0, 1]) {
        await client.selectTab(idx);
        let grokDraft = "";
        for (const provider of ["CmdAIChatWithGrokBuild", "CmdAIChatWithAntiGravity", "CmdAIChatWithGrokBuild"]) {
          sendCommandSync(frame, cmdId(provider));
          const input = await pollUntil(() => {
            let result = 0;
            enumChildWindows(frame, (hwnd) => {
              if (
                isWindowVisible(hwnd) &&
                getClassName(hwnd) === "Edit" &&
                getWindowLong(hwnd, GWL_STYLE) & ES_MULTILINE
              ) {
                result = hwnd;
                return false;
              }
              return true;
            });
            return result;
          }, Boolean);
          const panel = getParentWindow(input);
          const combo = chatCombo(panel);
          const title = "Folder history: " + question;
          const host = provider === "CmdAIChatWithGrokBuild" ? "grok" : "antigravity";
          const chat = await waitChat(client, host);
          if (idx === 0 && (!grokDraft || host === "antigravity")) {
            const isGrok = host === "grok";
            const settings = isGrok ? "Grok settings" : "Antigravity settings";
            const bypass = isGrok ? "Always Approve" : "Bypass permissions";
            const flag = isGrok ? "--always-approve" : "--dangerously-skip-permissions";
            const approval = chatCombo(panel, isGrok ? bypass : settings);
            if (!isWindowVisible(approval) || comboItems(approval).join("|") !== `${settings}|${bypass}`) {
              throw new Error(`${provider} should offer its CLI settings and explicit approval bypass`);
            }
            for (const mode of [isGrok ? bypass : settings, isGrok ? settings : bypass]) {
              selectCombo(panel, approval, mode);
              if (existsSync(trace)) unlinkSync(trace);
              await client.request(ControlCommand.TestAIChat, [isGrok ? 1 : 3, docs[idx]!, "check approval flag"]);
              const command = existsSync(trace) ? readFileSync(trace, "utf8") : "";
              if (!command || command.includes(flag) !== (mode === bypass)) {
                throw new Error(`${provider} did not launch with the selected approval mode ${mode}`);
              }
            }
          }
          if (!comboItems(combo).includes(title)) throw new Error(provider + " did not offer the folder conversation");
          if (provider === "CmdAIChatWithGrokBuild" && grokDraft) {
            if (getControlText(input) !== grokDraft) throw new Error("Provider switch did not restore the Grok draft");
          } else {
            if (
              selectedSession(combo) !== "+ New Session" ||
              (await evalChat(chat, "document.body.textContent.includes('Question from a.pdf')"))
            ) {
              throw new Error(provider + " automatically opened a folder conversation");
            }
            selectCombo(panel, combo, title);
            await pollUntil(() => evalChat(chat, "document.body.textContent.includes('Question from a.pdf')"), Boolean);
            if (getControlText(input)) throw new Error(provider + " inherited another provider or document's draft");
            if (provider === "CmdAIChatWithGrokBuild") {
              grokDraft = "Grok draft for tab " + idx;
              sendText(input, grokDraft);
            }
          }
        }
      }
    },
    ["-appdata", home, ...docs],
    { env: { SOLOKPDF_TEST_AI_HOME: home, SOLOKPDF_TEST_CHAT_EVAL: "1", SOLOKPDF_APPROVAL_TRACE: trace } },
  );
}

async function checkCodexSessions(mockDir: string): Promise<void> {
  const root = mkdtempSync(join(mockDir, "session-test-"));
  const sessions = join(root, "sessions");
  const appdata = join(root, "appdata");
  mkdirSync(sessions);
  mkdirSync(appdata);
  writeFileSync(
    join(appdata, SETTINGS_FILE),
    "RestoreSession = false\nReuseInstance = false\nAIChatSidebarDx = 180\nCodexBuild [\n SkipSandbox = true\n]\n",
  );
  const docs = ["a.pdf", "b.pdf"].map((name) => join(root, name));
  for (const doc of docs) writeFileSync(doc, makeTopBottomPdf(3));
  const cache = join(root, "models_cache.json");
  const updateCatalog = (smallEfforts: string[]) =>
    writeFileSync(
      cache,
      JSON.stringify({
        models: [
          { slug: "mock", visibility: "list", supported_reasoning_levels: [{ effort: "low" }, { effort: "high" }] },
          { slug: "small", visibility: "list", supported_reasoning_levels: smallEfforts.map((effort) => ({ effort })) },
        ],
      }),
    );
  updateCatalog(["low"]);
  const ids = [1, 2, 3, 4].map((n) => `10000000-0000-4000-8000-00000000000${n}`);
  const writeRollout = (id: string, question?: string, reply?: string) => {
    const padding = id === ids[2] ? "x".repeat(8192) : undefined;
    const events: unknown[] = [{ type: "session_meta", payload: { id, cwd: root, base_instructions: padding } }];
    if (question) {
      events.push({
        type: "response_item",
        payload: { role: "user", padding, content: [{ type: "input_text", text: question }] },
      });
    }
    if (reply) {
      events.push({
        type: "response_item",
        payload: { type: "function_call", name: "shell_command", arguments: JSON.stringify({ command: toolCommand }) },
      });
      events.push({
        type: "response_item",
        payload: { role: "assistant", content: [{ type: "output_text", text: reply }] },
      });
    }
    const lines = events.map((event) => JSON.stringify(event));
    // The legacy title must survive long records and a final line without a newline.
    const rollout = padding ? "\r\n" + lines.join("\r\n") : lines.join("\n") + "\n";
    writeFileSync(join(sessions, `rollout-${id}.jsonl`), rollout);
  };
  writeRollout(ids[2], "Old folder question");
  writeRollout(ids[3]);
  const pathKey = Object.keys(process.env).find((key) => key.toLowerCase() === "path") ?? "Path";
  const env = { [pathKey]: mockDir + delimiter + process.env[pathKey], CODEX_HOME: root };
  let launch = 0;
  const open = async (doc: string, args: string[] = [], extraEnv: Record<string, string> = {}) => {
    const log = join(root, `gui-${++launch}.log`);
    const run = await launchControlled(["-appdata", appdata, "-log-to-file", log, ...args, doc], {
      saveSettings: true,
      env: { ...env, ...extraEnv, SOLOKPDF_TEST_CHAT_EVAL: "1", SOLOKPDF_TEST_CHAT_LOG: "1" },
    });
    try {
      await run.client.waitForRenderIdle();
      sendCommandSync(run.frame, cmdId("CmdAIChatWithOpenAICodex"));
      let input = 0;
      await pollUntil(
        () => {
          enumChildWindows(run.frame, (hwnd) => {
            if (!isWindowVisible(hwnd) || getClassName(hwnd) !== "Edit") return true;
            if (!(getWindowLong(hwnd, GWL_STYLE) & ES_MULTILINE)) return true;
            input = hwnd;
            return false;
          });
          return input;
        },
        Boolean,
        { error: "Codex input did not appear" },
      );
      const panel = getParentWindow(input);
      return { ...run, combo: chatCombo(panel), effort: chatCombo(panel, "Effort: "), panel, input, log };
    } catch (e) {
      run.client.close();
      await killAndWait(run.proc);
      throw e;
    }
  };
  const close = async ({ client, proc }: Awaited<ReturnType<typeof open>>) => {
    try {
      await client.quit();
    } finally {
      client.close();
      await killAndWait(proc);
    }
  };
  if (process.argv.includes("--wsl-pages-only")) {
    const doc = process.env.SOLOKPDF_TEST_WSL_PDF;
    if (!doc) throw new Error("Set SOLOKPDF_TEST_WSL_PDF to the WSL UNC path of the three-page fixture");
    const run = await open(doc);
    try {
      sendCommandSync(run.frame, cmdId("CmdGoToNextPage"));
      await waitPageScope(run.client, run.panel, "page 2 text");
      await checkPagePrompt(run, "page 2 only");
    } finally {
      await close(run);
    }
    console.log("Codex page attachment verified (WSL UNC)");
    return;
  }
  const checkNativeTurn = async () => {
    const folder = join(root, "native-doc");
    mkdirSync(folder);
    const doc = join(folder, "a.pdf");
    const moved = join(root, "moved-native-doc");
    const trace = join(root, "native.jsonl");
    writeFileSync(doc, makeTopBottomPdf(3));
    const run = await open(doc, [], {
      SOLOKPDF_NATIVE_CHAT_TRACE: trace,
    });
    const send = (text: string) => {
      sendText(run.input, text);
      sendMessage(run.input, WM_KEYDOWN, VK_RETURN, 0);
    };
    try {
      const chat = await waitChat(run.client);
      sendCommandSync(run.frame, cmdId("CmdGoToNextPage"));
      await waitPageScope(run.client, run.panel, "page 2 text");
      const panelOrigin = clientToScreen(run.panel, 0, 0);
      const panelRect = getWindowRect(run.panel);
      const inputRect = getWindowRect(run.input);
      const range = getWindowRect(findPageRange(run.panel));
      const summary = (await run.client.virtTree()).find((row) => row.hwnd === run.panel && row.text === "page 2 text");
      if (
        !summary ||
        range.bottom > inputRect.top ||
        range.right > panelOrigin.x + summary.rect.x ||
        range.bottom <= panelOrigin.y + summary.rect.y ||
        range.top >= panelOrigin.y + summary.rect.y + summary.rect.dy
      ) {
        throw new Error("The page range and attachment summary must share the row above the composer");
      }
      const model = chatCombo(run.panel, "Mock");
      const sandbox = chatCombo(run.panel, "Workspace write");
      await checkChatUsage(run.client, run.panel, "Approval policy: never");
      await openChatDropdown(run.client, sandbox);
      await pressKey(sandbox, VK_DOWN, 0);
      await pressKey(sandbox, VK_ESCAPE, 0);
      await pollUntil(() => sendMessage(sandbox, CB_GETDROPPEDSTATE, 0, 0) === 0n, Boolean);
      if (getControlText(sandbox) !== "Workspace write") throw new Error("Canceling elevated the Codex sandbox");
      for (const hwnd of [model, run.effort, sandbox]) {
        const rect = getWindowRect(hwnd);
        if (
          !isWindowVisible(hwnd) ||
          rect.top < inputRect.bottom ||
          rect.left < panelRect.left ||
          rect.right > panelRect.right ||
          rect.bottom > panelRect.bottom
        ) {
          throw new Error("Chat dropdown is not directly available below the composer: " + getControlText(hwnd));
        }
      }
      await openChatDropdown(run.client, model);
      await pressKey(model, VK_ESCAPE, 0);
      enablePageImages(run.panel);
      await pasteChatImage(chat, run.input);
      selectCombo(run.panel, run.effort, "Effort: High");
      renameSync(folder, moved);
      send("hold native turn");
      if (getControlText(run.input) === "hold native turn") sendMessage(run.input, WM_KEYDOWN, VK_RETURN, 0);
      await pollUntil(() => evalChat(chat, "document.body?.textContent.includes('native partial') ?? false"), Boolean);
      await pollUntil(
        () => evalChat(chat, "document.querySelector('#chat-progress').textContent.includes('Generating…')"),
        Boolean,
        { error: "The active turn did not show that it was generating" },
      );
      await waitPageScope(run.client, run.panel, "Read-only for this PDF");
      const readRequests = () =>
        readFileSync(trace, "utf8")
          .trim()
          .split("\n")
          .map((line) => JSON.parse(line));
      const turn = readRequests().find(({ method }) => method === "turn/start")?.params;
      if (turn?.effort !== "high" || turn?.input[1]?.type !== "localImage" || turn?.input[2]?.type !== "localImage") {
        throw new Error("The native Codex turn did not use the selected effort, page image and pasted image");
      }
      checkPdfReference(turn.input[0].text, doc, 2);
      const image = turn.input[1].path;
      loadPng(image);
      const pasted = turn.input[2].path;
      checkPastedImage(pasted);
      await clickChatStop(run.client, run.input);
      await pollUntil(
        () => isWindowEnabled(run.combo) && readFileSync(run.log, "utf8").includes("AI chat: Stopped"),
        Boolean,
      );
      await pollUntil(() => !existsSync(image) && !existsSync(pasted), Boolean);
      const finished = `(() => {
        const status = document.querySelector('#chat > .turn-status:last-child');
        return status?.textContent ?? '';
      })()`;
      await pollUntil(
        () => evalChat<string>(chat, finished),
        (text) => /^Cancelled after .+ · \d{2}:\d{2}:\d{2}$/.test(text),
        { error: (text) => `Missing cancellation time: ${text}` },
      );
      const requests = readRequests();
      const thread = requests.find(({ method }) => method === "thread/start")?.params;
      const stop = requests.find(({ method }) => method === "turn/interrupt")?.params;
      if (
        thread?.sandbox !== "read-only" ||
        thread?.approvalPolicy !== "never" ||
        !thread.cwd.includes("AIChatPages") ||
        !turn?.input[0]?.text.includes("page 2 top") ||
        stop?.threadId !== turn.threadId ||
        stop?.turnId !== "turn-1"
      ) {
        throw new Error(
          `Codex did not submit the PDF context or interrupt the active turn: ${JSON.stringify(requests)}`,
        );
      }
      if (!(await evalChat(chat, "document.body.textContent.includes('native partial')"))) {
        throw new Error("Stopping the Codex turn removed the partial answer");
      }
      renameSync(moved, folder);
      selectCombo(run.panel, sandbox, "Read-only");
      selectCombo(run.panel, sandbox, "Workspace write");
      send("native follow-up");
      if (getControlText(run.input) === "native follow-up") sendMessage(run.input, WM_KEYDOWN, VK_RETURN, 0);
      await pollUntil(
        () => isWindowEnabled(run.combo) && readFileSync(run.log, "utf8").includes("<<< text: native follow-up"),
        Boolean,
      );
      const resume = readRequests().find(({ method }) => method === "thread/resume")?.params;
      await pollUntil(
        () => evalChat<string>(chat, finished),
        (text) => /^Worked for .+ · \d{2}:\d{2}:\d{2}$/.test(text),
        { error: (text) => `Missing elapsed time and completion time: ${text}` },
      );
      const followUp = readRequests()
        .filter(({ method }) => method === "turn/start")
        .at(-1)?.params;
      checkPdfReference(followUp?.input[0]?.text ?? "", doc, 2, doc);
      await checkChatUsage(run.client, run.panel, "(24%)");
      if (resume?.threadId !== stop.threadId || resume?.sandbox !== "workspace-write") {
        throw new Error("The follow-up did not resume the interrupted conversation with the selected Sandbox");
      }
      writeFileSync(`${trace}.exec`, "");
      sendMessage(findPageOption(run.panel, "Page images"), BM_CLICK, 0, 0);
      selectCombo(run.panel, sandbox, "Read-only");
      const normalLog = await checkPagePrompt(run, "page 2 only");
      const normalExec = normalLog.split("gpt-5.5 >>> cmd: ").at(-1) ?? "";
      if (
        !normalExec.includes("exec --sandbox read-only -C") ||
        !normalExec.includes(" resume ") ||
        !normalExec.includes(`"${stop.threadId}"`)
      ) {
        throw new Error("The CLI fallback did not resume the conversation with the selected Sandbox");
      }
      renameSync(folder, moved);
      selectCombo(run.panel, sandbox, "Full access");
      send("check page context");
      if (getControlText(run.input) !== "check page context") throw new Error("Path change did not retain the draft");
      const restrictedLog = await checkPagePrompt(run, "page 2 only");
      const exec = restrictedLog.split("gpt-5.5 >>> cmd: ").at(-1) ?? "";
      if (
        !exec.includes("exec --sandbox read-only -C") ||
        exec.includes("--dangerously-bypass-approvals-and-sandbox") ||
        !exec.includes(`resume "${stop.threadId}"`)
      ) {
        throw new Error("The CLI fallback did not resume the conversation in its read-only working directory");
      }
      selectCombo(run.panel, run.effort, "Effort: Default");
    } finally {
      await close(run);
    }
  };
  await checkNativeTurn();
  if (process.argv.includes("--native-only")) return;
  const checkCompletions = async () => {
    const run = await open(docs[0]);
    try {
      for (const [question, answer] of [
        ["complete-before-exit", "reply before exit"],
        ["exit-with-stdout-child", "last reply without newline"],
      ] as const) {
        sendText(run.input, question);
        sendMessage(run.input, WM_KEYDOWN, VK_RETURN, 0);
        await pollUntil(
          () => isWindowEnabled(run.combo) && readFileSync(run.log, "utf8").includes(`<<< text: ${answer}`),
          Boolean,
          { timeoutMs: 8000, error: `Codex did not finish ${question}` },
        );
      }
    } finally {
      await close(run);
    }
  };
  await checkCompletions();
  if (process.argv.includes("--completion-only")) return;
  const checkStops = async (run: Awaited<ReturnType<typeof open>>) => {
    const log = () => readFileSync(run.log, "utf8");
    const send = (text: string) => {
      sendText(run.input, text);
      sendMessage(run.input, WM_KEYDOWN, VK_RETURN, 0);
    };
    const hold = async (label: "A" | "B") => {
      send(`hold-turn ${label}`);
      const match = await pollUntil(() => new RegExp(`<<< text: partial ${label} child=(\\d+)`).exec(log()), Boolean, {
        error: `Codex turn ${label} did not start`,
      });
      return Number(match?.[1]);
    };
    const waitForStop = async (pid: number, count: number) => {
      await pollUntil(
        () =>
          isWindowEnabled(run.combo) &&
          waitForProcessExit(pid, 0) &&
          log().split("AI chat: Stopped").length === count + 1,
        Boolean,
        { error: "Stopped chat did not release its child process and re-enable input" },
      );
    };
    const { idx: tabA } = await run.client.selectTab();
    const childA = await hold("A");
    if (!sendCopyDataW(run.frame, DDE_COPYDATA, `[Open("${docs[1]}", 0, 1, 0)]`)) {
      throw new Error("Could not open the second Codex document");
    }
    await run.client.waitForRenderIdle();
    const { idx: tabB } = await run.client.selectTab();
    if (tabA === tabB) throw new Error("The second Codex document did not open in a separate tab");
    sendCommandSync(run.frame, cmdId("CmdAIChatWithOpenAICodex"));
    await pollUntil(() => isWindowVisible(run.input) && isWindowEnabled(run.combo), Boolean);
    const childB = await hold("B");

    await run.client.selectTab(tabA);
    await clickChatStop(run.client, run.input);
    await waitForStop(childA, 1);
    if (waitForProcessExit(childB, 0)) throw new Error("Stop terminated a different tab's child");
    send("Follow up after Stop");
    await pollUntil(() => isWindowEnabled(run.combo) && log().includes("Follow up after Stop"), Boolean);

    await run.client.selectTab(tabB);
    await pollUntil(
      () => isWindowVisible(run.input) && isWindowEnabled(run.input) && !isWindowEnabled(run.combo),
      Boolean,
      {
        error: "The second tab's running chat did not reopen",
      },
    );
    await clickChatStop(run.client, run.input);
    await waitForStop(childB, 2);
    send("Follow up in second tab");
    await pollUntil(() => isWindowEnabled(run.combo) && log().includes("Follow up in second tab"), Boolean);
  };
  for (let i = 0; i < docs.length; i++) {
    const run = await open(docs[i]);
    try {
      const initial = comboItems(run.combo);
      if (
        initial.length !== 3 ||
        !initial.includes("Folder history: Old folder question") ||
        !initial.some((item) => /^Folder history: \d{4}-\d\d-\d\d \d\d:\d\d$/.test(item)) ||
        selectedSession(run.combo) !== "+ New Session"
      ) {
        throw new Error(`Opened a different document's session: ${initial.join(", ")}`);
      }
      if (i === 0) {
        if (getControlText(run.effort) !== "Effort: Default") throw new Error("Effort should start at Default");
        selectCombo(run.panel, run.effort, "Effort: High");
      } else {
        if (getControlText(run.effort) !== "Effort: High") throw new Error("Effort did not survive restart");
        selectCombo(run.panel, chatCombo(run.panel, "Mock"), "Small");
        if (getControlText(run.effort) !== "Effort: Default" || comboItems(run.effort).length !== 2) {
          throw new Error("Model change retained an unsupported effort");
        }
      }
      const input = run.input;
      const question = `First question about ${i === 0 ? "A" : "B"}`;
      sendText(input, question);
      sendMessage(input, WM_KEYDOWN, VK_RETURN, 0);
      await pollUntil(
        () =>
          selectedSession(run.combo) === question &&
          readFileSync(run.log, "utf8").includes(`<<< text: ${i === 0 ? "mock effort=high" : "small effort=default"}`),
        Boolean,
        { error: "New Codex turn did not use the displayed effort" },
      );
      writeRollout(ids[i]);
      if (i !== 0) {
        selectCombo(run.panel, run.effort, "Effort: Low");
        continue;
      }

      const rect = getWindowRect(run.combo);
      const origin = clientToScreen(run.panel, 0, 0);
      await clickAt(run.panel, rect.right + 8 - origin.x, ((rect.top + rect.bottom) >> 1) - origin.y, 0, 0, run.client);
      const rename = chatEdit(run.panel, true, input);
      if (getControlText(rename) !== question) throw new Error("Rename did not show the current title");
      sendText(rename, 'A renamed "会話"');
      sendMessage(rename, WM_KEYDOWN, VK_RETURN, 0);
      if (selectedSession(run.combo) !== 'A renamed "会話"') throw new Error("Rename did not update the session list");
    } finally {
      await close(run);
    }
  }
  writeFileSync(
    join(root, "session_index.jsonl"),
    ids
      .slice(0, 2)
      .map((id) => JSON.stringify({ id, thread_name: "Provider title" }))
      .join("\n") + "\n",
  );
  for (let i = 0; i < docs.length; i++) {
    if (i === 1) updateCatalog([]);
    const run = await open(docs[i]);
    try {
      const items = comboItems(run.combo);
      const expected = i === 0 ? 'A renamed "会話"' : "Provider title";
      if (items.length !== 4 || selectedSession(run.combo) !== expected) {
        throw new Error(`Wrong session after restart: ${selectedSession(run.combo)} (${items.join(", ")})`);
      }

      if (getControlText(run.effort) !== (i === 0 ? "Effort: Low" : "Effort: Default")) {
        throw new Error("Restart did not restore or reset effort to match the catalog");
      }
      if (i === 1 && comboItems(run.effort).length !== 1) throw new Error("Unknown effort should only offer Default");
      selectCombo(run.panel, run.combo, "Folder history: Old folder question");
      sendText(run.input, "Follow up in old folder history");
      sendMessage(run.input, WM_KEYDOWN, VK_RETURN, 0);
      await pollUntil(
        () => {
          const log = readFileSync(run.log, "utf8");
          return (
            isWindowEnabled(run.combo) &&
            log.includes(`${ids[2]} (resume)`) &&
            log.includes(`<<< text: small effort=${i === 0 ? "low" : "default"}`)
          );
        },
        Boolean,
        { error: "Codex did not resume the selected folder session" },
      );
      if (i === 0) {
        if (APP_NAME === "SolokPDF") await checkCodexPage(run);
        await checkStops(run);
      }
    } finally {
      await close(run);
    }
  }
  if (APP_NAME === "SolokPDF") {
    const longDoc = join(root, "long-range.pdf");
    const longPrompt = join(root, "long-range-prompt.txt");
    const longImages = join(root, "long-range-images");
    writeFileSync(longDoc, makeTopBottomPdf(23));
    mkdirSync(longImages);
    const long = await open(longDoc, [], {
      SOLOKPDF_CITATION_PROMPT: longPrompt,
      SOLOKPDF_CITATION_REPLY: JSON.stringify("Long range received"),
      SOLOKPDF_IMAGE_COPY_DIR: longImages,
    });
    try {
      sendText(findPageRange(long.panel), "1-23");
      enablePageImages(long.panel);
      const summary = (await long.client.virtTree()).filter((row) => row.hwnd === long.panel);
      for (const label of ["pages 1–23 text", "pages 1–20 images"]) {
        if (!summary.some((row) => row.text === label)) throw new Error("Missing attachment range: " + label);
      }
      sendText(long.input, "check page citations");
      sendMessage(long.input, WM_KEYDOWN, VK_RETURN, 0);
      const prompt = await pollUntil(
        () => (existsSync(longPrompt) && isWindowEnabled(long.combo) ? readFileSync(longPrompt, "utf8") : ""),
        Boolean,
        { error: "Codex did not accept an attachment range over 20 pages" },
      );
      const sent = JSON.parse(prompt.slice(prompt.lastIndexOf("\n[") + 1)) as {
        source: { page: number };
        text: string;
        image?: number;
      }[];
      if (sent.length !== 23 || sent.some((item, i) => item.source.page !== i + 1 || !item.text)) {
        throw new Error("Long PDF selection did not send text from all selected pages");
      }
      if (sent.some((item, i) => item.image !== (i < 20 ? i + 1 : undefined))) {
        throw new Error("Long PDF selection rendered images outside the first 20 pages");
      }
      if (!readFileSync(long.log, "utf8").includes("Images omitted for pages 21–23")) {
        throw new Error("The chat did not report the omitted image range");
      }
    } finally {
      await close(long);
    }

    const citation = ':codex-file-citation{path="a.pdf" page_number="2" purpose="source"}';
    const absolute = citation.replace('"a.pdf"', `"${docs[0].replaceAll("\\", "\\\\")}"`);
    const reply = [
      `Known: ${citation} and ${absolute}`,
      `Also attached: ${citation.replace('"2"', '"1"')}`,
      `Wrong page: ${citation.replace('"2"', '"3"')}`,
      `Other file: ${citation.replace('"a.pdf"', '"../a.pdf"')}`,
      ':codex-file-citation{path="unattached.pdf" page_number="2" purpose="output"}',
      'No page: :codex-file-citation{path="output.pdf" purpose="output"}',
      `Example: \`${citation}\``,
      ["```", citation, "```"].join("\n"),
      "[Local file](../output.pdf)",
    ].join("\n\n");
    const captured = join(root, "citation-prompt.txt");
    const images = join(root, "images");
    mkdirSync(images);
    const live = await open(docs[0], [], {
      SOLOKPDF_CITATION_PROMPT: captured,
      SOLOKPDF_CITATION_REPLY: JSON.stringify(reply),
      SOLOKPDF_IMAGE_COPY_DIR: images,
    });
    try {
      const chat = await waitChat(live.client);
      sendCommandSync(live.frame, cmdId("CmdGoToLastPage"));
      await waitPageScope(live.client, live.panel, "page 3 text");
      sendText(findPageRange(live.panel), "1-2");
      enablePageImages(live.panel);
      await pasteChatImage(chat, live.input);
      sendText(live.input, "check page citations");
      sendMessage(live.input, WM_KEYDOWN, VK_RETURN, 0);
      await checkCitationView(live, chat, citation);
      await checkToolDetails(chat, "Tool: Shell command", toolCommand);
      const prompt = readFileSync(captured, "utf8");
      if (!prompt.includes("page 1 top") || !prompt.includes("page 2 top") || prompt.includes("page 3 top")) {
        throw new Error("Codex did not receive exactly the selected range");
      }
      if (!prompt.includes("Ask the user to attach more pages")) {
        throw new Error("Codex was not directed to ask for additional pages");
      }
      loadPng(join(images, "page-1.png"));
      loadPng(join(images, "page-2.png"));
      checkPastedImage(join(images, "pasted-1.png"));
      if (existsSync(join(images, "page-3.png")) || !prompt.includes('"image":1') || !prompt.includes('"image":2')) {
        throw new Error("Codex received the wrong page images");
      }
      const log = readFileSync(live.log, "utf8");
      const args = [...log.matchAll(/--image=(?:"([^"]+\.png)"|([^\s]+\.png))/g)];
      if (!/\bexec --sandbox \S+ -C .* resume\b/.test(log) || args.length !== 3) {
        throw new Error("Codex resume did not receive both page images and the pasted image");
      }
      await pollUntil(() => args.every((arg) => !existsSync(arg[1] ?? arg[2]!)), Boolean);
      writeRollout(ids[0], prompt, reply);
    } finally {
      await close(live);
    }
    const replay = await open(docs[0]);
    try {
      const chat = await waitChat(replay.client);
      await checkCitationView(replay, chat, citation);
      await checkToolDetails(chat, "Tool: shell_command", JSON.stringify({ command: toolCommand }));
    } finally {
      await close(replay);
    }

    const doc = join(root, "redaction.pdf");
    const text = "1 0 0 rg 180 150 20 20 re f 0 g BT /F1 18 Tf 30 160 Td (TEXT_TO_REDACT) Tj ET";
    writeFileSync(
      doc,
      assemblePdf([
        "<< /Type /Catalog /Pages 2 0 R >>",
        "<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
        "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 250 200] /Resources << /Font << /F1 4 0 R >> >> " +
          "/Contents 5 0 R /Annots [6 0 R] >>",
        "<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>",
        `<< /Length ${text.length} >>\nstream\n${text}\nendstream`,
        "<< /Type /Annot /Subtype /Redact /P 3 0 R /Rect [20 140 230 190] >>",
      ]),
    );
    const run = await open(doc, [], { SOLOKPDF_IMAGE_COPY_DIR: images });
    try {
      await checkPagePrompt(run, "original page text");
      const readAnnotations = () => run.client.request(ControlCommand.TestMarkupAnnots, []);
      await pollUntil(readAnnotations, ([status, state]) => status === 0 && /\bannotations=1\b/.test(String(state)), {
        error: ([, state]) => `The PDF redaction mark is missing: ${state}`,
      });
      enablePageImages(run.panel);
      await checkPagePrompt(run, "original page text");
      const image = join(images, "page-1.png");
      const hasRed = (photo: ReturnType<typeof loadPng>) => {
        const [r, g, b] = pngPixel(photo, Math.floor(photo.w * 0.76), Math.floor(photo.h * 0.2));
        return r > 200 && g < 50 && b < 50;
      };
      if (!hasRed(loadPng(image))) throw new Error("The original page image must include the red marker");
      sendCommandSync(run.frame, cmdId("CmdApplyRedactions"));
      await pollUntil(readAnnotations, ([status, state]) => status === 0 && /\bannotations=0\b/.test(String(state)), {
        error: ([, state]) => `The PDF redaction was not applied: ${state}`,
      });
      const log = await checkPagePrompt(run, "redacted page image only");
      if (!log.includes("Page 1 text could not be read.") || hasRed(loadPng(image))) {
        throw new Error("The page image must reflect the applied redaction");
      }
    } finally {
      await close(run);
    }

    const restricted = join(root, "restricted.pdf");
    const clean = Bun.spawnSync([
      EXE,
      "clean",
      "-E",
      "aes-256",
      "-U",
      "user",
      "-O",
      "owner",
      "-P",
      "0",
      docs[0],
      restricted,
    ]);
    if (clean.exitCode !== 0) throw new Error(clean.stderr.toString());
    const blocked = await open(restricted, ["-pwd", "user"]);
    try {
      await waitPageScope(blocked.client, blocked.panel, "Copying restricted");
      const page = findPageOption(blocked.panel, "Page text");
      if (!page || isWindowEnabled(page) || sendMessage(page, BM_GETCHECK, 0, 0) !== 0n) {
        throw new Error("Copy-restricted PDF exposed the page attachment");
      }
      const imageOption = findPageOption(blocked.panel, "Page images");
      if (imageOption && isWindowVisible(imageOption)) throw new Error("Copy-restricted PDF exposed image attachment");
      await checkPagePrompt(blocked, "PDF reference only");
    } finally {
      await close(blocked);
    }
  }
}

async function checkChatReopen(frame: number): Promise<void> {
  const toggleChat = () => sendCommandSync(frame, cmdId("CmdAIChatWithOpenAICodex"));
  // Let WebView2 finish starting while the chat panel is closed.
  toggleChat();
  toggleChat();
  const browser = await pollUntil(
    async () => {
      let view = 0;
      enumChildWindows(frame, (hwnd) => {
        if (getClassName(hwnd) !== "Chrome_WidgetWin_0") return true;
        view = hwnd;
        return false;
      });
      return view;
    },
    (hwnd) => hwnd !== 0,
    { timeoutMs: 10000, error: "Codex chat browser did not start" },
  );
  toggleChat();
  await pollUntil(
    async () => isWindowVisible(browser),
    (visible) => visible,
    { error: "Codex chat browser stayed hidden after reopening the panel" },
  );
}

export async function testit(): Promise<void> {
  if (process.platform !== "win32") return;
  const dir = tmpPath("codex-provider");
  mkdirSync(dir, { recursive: true });
  const cl = `cl /nologo "${join(ROOT, "tests/codex-provider.c")}" /Fe"${join(dir, "codex.exe")}" /Fo"${join(dir, "codex.obj")}"`;
  // without a developer prompt (hosted runner) cl comes from vcvarsall.bat
  let script = cl;
  if (!Bun.which("cl")) {
    const vcvars = vcvarsPath();
    if (!vcvars) {
      console.log("Skipping Codex mock test: no cl on PATH and no Visual Studio C++ tools");
      return;
    }
    script = `call "${vcvars}" x64 >nul && ${cl}`;
  }
  const bat = join(dir, "compile.bat");
  writeFileSync(bat, `@echo off\r\n${script}\r\n`);
  const compile = Bun.spawnSync(["cmd.exe", "/d", "/c", bat]);
  if (compile.exitCode !== 0) throw new Error(compile.stderr.toString() + compile.stdout.toString());
  const completionOnly = process.argv.includes("--completion-only");
  if (!completionOnly && !USE_NG && APP_NAME === "SolokPDF") await checkClaudePages(dir);
  if (process.argv.includes("--claude-pages-only")) return;
  if (!completionOnly && !USE_NG && APP_NAME === "SolokPDF" && !process.argv.includes("--wsl-pages-only"))
    await checkFolderChats(dir);
  if ([".codex", ".local"].some((root) => existsSync(join(homedir(), root, "bin", "codex.exe")))) {
    console.log("Skipping Codex mock test: a user CLI takes precedence over PATH");
    return;
  }
  if (!USE_NG && process.argv.includes("--wsl-pages-only")) {
    await checkCodexSessions(dir);
    return;
  }
  const cache = join(dir, "models_cache.json");
  const catalog = (slug: string, efforts: string[] = []) =>
    JSON.stringify({
      models: [
        { slug: "hidden-model", visibility: "hide" },
        { visibility: "list", supported_reasoning_levels: efforts.map((effort) => ({ effort })), slug },
        { slug, visibility: "list" },
      ],
    });
  writeFileSync(cache, catalog("gpt-6.1-sol", ["high"]));
  const appdata = writeAppdata("codex-provider-settings", "CodexBuild [\n Model = gpt-6.1-sol\n Effort = high\n]\n");
  const failures: string[] = [];
  const withoutPath = Object.fromEntries(Object.entries(process.env).filter(([k]) => k.toLowerCase() !== "path"));
  await withControlledSumatra(
    EXE,
    async (client, proc) => {
      if (!USE_NG) {
        await client.waitForRenderIdle();
        await checkChatReopen(await waitForTopWindow(proc.pid!, FRAME_CLASS));
      }
      for (const [prompt, expected] of [
        ["model", `gpt-6.1-sol effort=${USE_NG ? "default" : "high"}`],
        ["effort-reject", "Requested reasoning effort is unavailable"],
        ["codex-error", "Selected model is unavailable"],
        ["codex-turn-failed", "Selected model requires a newer CLI"],
        ["codex-plain-error", "unexpected argument"],
      ]) {
        const result = await client.request(ControlCommand.TestAIChat, [2, join(dir, "document.pdf"), prompt]);
        const text = String(result[1]);
        // once: a failed turn repeats its error; retries ("Reconnecting...") aren't errors
        const shown = text.split("--- debug log ---")[0];
        const shownOnce = shown.split(expected).length === 2;
        if (
          !text.split("\n").slice(0, 2).join("\n").includes(expected) ||
          !shownOnce ||
          shown.includes("Reconnecting")
        ) {
          failures.push(`${prompt}: ${text}`);
        }
      }
      writeFileSync(cache, catalog("fresh-catalog-model"));
      const refreshed = await client.request(ControlCommand.TestAIChat, [2, join(dir, "document.pdf"), "model"]);
      if (!String(refreshed[1]).includes("fresh-catalog-model effort=default"))
        failures.push(`refresh: ${refreshed[1]}`);
      if (!USE_NG) {
        unlinkSync(cache);
        const discovered = await client.request(ControlCommand.TestAIChat, [2, join(dir, "document.pdf"), "model"]);
        if (!String(discovered[1]).includes("gpt-6.1-sol effort=high")) failures.push(`app-server: ${discovered[1]}`);
      }
    },
    ["-appdata", appdata, join(ROOT, "ext/a-zlib/zlib.3.pdf")],
    // Windows names it Path; a second PATH key would be ignored, keeping the mock off PATH.
    { env: { ...withoutPath, PATH: dir + delimiter + process.env.PATH, CODEX_HOME: dir } },
  );
  if (failures.length) throw new Error(failures.join("\n"));
  if (!USE_NG) await checkCodexSessions(dir);
}

if (import.meta.main) await runStandalone(testit);
