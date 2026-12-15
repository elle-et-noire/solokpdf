import { homedir } from "node:os";
import assert from "node:assert/strict";
import {
  copyFileSync,
  existsSync,
  mkdirSync,
  mkdtempSync,
  readFileSync,
  renameSync,
  symlinkSync,
  unlinkSync,
  writeFileSync,
} from "node:fs";
import { ptr } from "bun:ffi";
import { basename, delimiter, dirname, join } from "node:path";
import {
  addChatPdf,
  chatPdfOption,
  chatPdfRange,
  chatPdfRows,
  checkChatUsage,
  clickChatButton,
  clickChatSourceButton,
  selectChatSession,
  toggleChatPdfOption,
} from "./ai-chat-ui.ts";
import { type ControlClient, ControlCommand, withControlledSumatra } from "./control.ts";
import { clearTestClipboard, setTestClipboardData, setTestClipboardText } from "./test-clipboard.ts";
import {
  APP_NAME,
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
  activateTestFrame,
  choosePopupCommand,
  clickAt,
  FRAME_CLASS,
  killAndWait,
  launchControlled,
  openPopupSubmenu,
  pressEnter,
  pressKey,
  sendCommand,
  sendCommandSync,
  waitForContextMenu,
  waitToolWindow,
} from "./win-automation.ts";
import {
  CBN_SELCHANGE,
  ES_MULTILINE,
  enumChildWindows,
  getClassName,
  getControlText,
  getMenuItemCount,
  getMenuItemId,
  getMenuItemText,
  getParentWindow,
  getPopupMenuHandle,
  getWindowLong,
  getWindowRect,
  GWL_STYLE,
  isWindowVisible,
  moveWindow,
  sendMessage,
  sendText,
  VK_DOWN,
  VK_ESCAPE,
  VK_HOME,
  VK_RETURN,
  waitForTopWindow,
  WM_COMMAND,
  WM_KEYDOWN,
} from "./winapi.ts";

const CB_GETLBTEXT = 0x0148;
const CB_GETCOUNT = 0x0146;
const CB_GETDROPPEDSTATE = 0x0157;
const CB_SETCURSEL = 0x014e;
const CB_SHOWDROPDOWN = 0x014f;
const WM_PASTE = 0x0302;
const CF_BITMAP = 2;
const onePastedImage = "1 image · Remove";

export async function clickChatStop(client: ControlClient, input: number): Promise<void> {
  await clickChatButton(client, getParentWindow(input), "Stop");
}

async function checkMessageCopy(chat: ControlClient): Promise<void> {
  assert.deepEqual(
    await evalChat(
      chat,
      `['.user', '.assistant'].map(selector => {
      const button = document.querySelector(selector + ' .message-copy');
      const style = getComputedStyle(button);
      return [style.borderWidth, style.backgroundColor === getComputedStyle(button.parentElement).backgroundColor];
    })`,
    ),
    [
      ["0px", true],
      ["0px", true],
    ],
  );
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
    (text) => text.replaceAll("\r\n", "\n").startsWith("## Page source\n\nClaude answered"),
    { error: "Copy did not copy the answer's Markdown source" },
  );
  const [, format] = await chat.request(ControlCommand.TestClipboardFormat, ["register", "HTML Format"]);
  const [, hex] = await chat.request(ControlCommand.TestClipboardFormat, ["get", Number(format)]);
  if (Buffer.from(String(hex), "hex").toString("utf8").includes("<h2>")) {
    throw new Error("Copy put the rendered answer on the clipboard");
  }
  await checkSelectionCopy(chat);
}

// Ctrl+C on a selection copies the Markdown source of what is selected
async function checkSelectionCopy(chat: ControlClient): Promise<void> {
  const question = "Why **this** $y$?";
  const reply = [
    "Intro with **bold** and $x^2$ inline.",
    "",
    "$$",
    "E = mc^2",
    "$$",
    "",
    "- first item",
    "- second [link](https://example.com/a)",
    "",
    'See :codex-file-citation{path="docs/a.pdf" page_number="3"}.',
  ].join("\n");
  await evalChat(
    chat,
    `(() => {
      flushBlock();
      addUser(${JSON.stringify(question)});
      appendText(${JSON.stringify(reply)});
      flushBlock();
      const bodies = document.querySelectorAll('.message-body');
      window.copyTest = { question: bodies[bodies.length - 2], reply: bodies[bodies.length - 1] };
      window.selectForCopy = (start, startOffset, end, endOffset) => {
        const range = document.createRange();
        range.setStart(start, startOffset);
        range.setEnd(end, endOffset);
        getSelection().removeAllRanges();
        getSelection().addRange(range);
        document.dispatchEvent(new ClipboardEvent('copy', { bubbles: true, cancelable: true, clipboardData: new DataTransfer() }));
      };
      return true;
    })()`,
  );
  const cases: [string, string, string][] = [
    ["whole reply", "selectForCopy(copyTest.reply, 0, copyTest.reply, copyTest.reply.childNodes.length)", reply],
    [
      "part of a paragraph with inline math",
      `(() => { const p = copyTest.reply.querySelector('p'); selectForCopy(p.firstChild, 6, p.lastChild, 7); })()`,
      "with **bold** and $x^2$ inline",
    ],
    [
      "two list items",
      `(() => { const li = copyTest.reply.querySelectorAll('li'); const link = li[1].querySelector('a').firstChild;
        selectForCopy(li[0].firstChild, 0, link, link.length); })()`,
      "- first item\n- second [link](https://example.com/a)",
    ],
    [
      "a question and the reply's first paragraph",
      `(() => { const p = copyTest.reply.querySelector('p'); selectForCopy(copyTest.question, 0, p.lastChild, p.lastChild.length); })()`,
      question + "\n\nIntro with **bold** and $x^2$ inline.",
    ],
  ];
  for (const [name, select, expected] of cases) {
    await clearTestClipboard(chat);
    await evalChat(chat, `(${select}, true)`);
    await pollUntil(
      async () => String((await chat.request(ControlCommand.TestClipboardText, ["get"]))[1]).replaceAll("\r\n", "\n"),
      (text) => text === expected,
      { error: (text) => `Copying ${name} gave ${JSON.stringify(text)}, not ${JSON.stringify(expected)}` },
    );
  }
  // the context menu's Copy, given the plain text WebView2 reports
  await clearTestClipboard(chat);
  const selected = await evalChat<string>(
    chat,
    `(() => { const p = copyTest.reply.querySelector('p'); const range = document.createRange();
      range.setStart(p.firstChild, 6); range.setEnd(p.lastChild, 7);
      getSelection().removeAllRanges(); getSelection().addRange(range); return getSelection().toString(); })()`,
  );
  await chat.request(ControlCommand.TestAIChat, ["context-copy", selected]);
  await pollUntil(
    async () => String((await chat.request(ControlCommand.TestClipboardText, ["get"]))[1]).replaceAll("\r\n", "\n"),
    (text) => text === "with **bold** and $x^2$ inline",
    { error: (text) => `The context menu's Copy gave ${JSON.stringify(text)}` },
  );
  await evalChat(
    chat,
    "(getSelection().removeAllRanges(), copyTest.question.parentElement.remove(), copyTest.reply.parentElement.remove(), true)",
  );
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

// a PDF added to a CLI chat sends its path alone
async function checkPathOnly(client: ControlClient, panel: number, n: number): Promise<void> {
  await pollUntil(async () => (await chatPdfRows(client, panel)).length > n, Boolean, {
    error: `Missing PDF row ${n}`,
  });
  for (const [option, on] of [
    ["path", true],
    ["page-no", false],
    ["text", false],
    ["image", false],
  ] as const) {
    if ((await chatPdfOption(client, panel, n, option)) !== on)
      throw new Error(`New PDF option ${option} is not ${on ? "on" : "off"}`);
  }
}

async function enablePageImages(client: ControlClient, panel: number, n: number): Promise<void> {
  if ((await chatPdfOption(client, panel, n, "image")) !== false) throw new Error("Page images must be opt-in");
  await toggleChatPdfOption(client, panel, n, "image");
}

export async function evalChat<T>(client: ControlClient, expression: string): Promise<T> {
  const script = `(() => { try { return {value: (${expression})}; } catch (error) { return {error: String(error)}; } })()`;
  const [status, result] = await client.request(ControlCommand.TestAIChat, ["eval", script]);
  if (status !== 0) throw new Error(String(result));
  const response = JSON.parse(String(result)) as { value: T; error?: string } | null;
  if (!response || response.error) throw new Error(response?.error ?? "Chat WebView2 returned no result");
  return response.value;
}

export async function waitChat(client: ControlClient, provider = "codex"): Promise<ControlClient> {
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
  const correct = await evalChat<boolean>(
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
      // Start loading the math fonts before taking the scroll baseline.
      void document.scrollingElement.scrollHeight;
      window.chatThemeFontsReady = false;
      document.fonts.ready.then(() => { window.chatThemeFontsReady = true; });
      return correct;
    })()`,
  );
  if (!correct) throw new Error("Incorrect chat Markdown or math rendering");
  await pollUntil(() => evalChat<boolean>(chat, "window.chatThemeFontsReady"), Boolean, {
    error: "Chat fonts did not finish loading",
  });
  const before = await evalChat<{ color: string; scroll: number }>(
    chat,
    `(() => {
      document.scrollingElement.scrollTop = 40;
      return {color: getComputedStyle(document.body).backgroundColor, scroll: document.scrollingElement.scrollTop};
    })()`,
  );
  if (before.scroll === 0) throw new Error("Could not scroll the chat transcript");
  await setTheme("Dark");
  await pollUntil(
    () =>
      evalChat<{ color: string; sameMessage: boolean; toolOpen: boolean; scroll: number }>(
        chat,
        `({ color: getComputedStyle(document.body).backgroundColor,
            sameMessage: document.querySelector('.user') === window.chatThemeTest,
            toolOpen: document.querySelector('details')?.open === true,
            scroll: document.scrollingElement.scrollTop })`,
      ),
    (state) => state.color !== before.color && state.sameMessage && state.toolOpen && state.scroll === before.scroll,
    { error: (state) => `Chat theme change: before ${JSON.stringify(before)}, after ${JSON.stringify(state)}` },
  );
  await setTheme("Light");
  await evalChat(chat, "(clearChat(chatViewId), true)");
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
  const mathSource = ["$$", "x+".repeat(140) + "y", "$$"].join("\n");
  const rendered = await evalChat<boolean>(
    chat,
    `(() => {
    const math = sanitizedMarkdown(${JSON.stringify(mathSource)}, false).querySelector('.math-display');
    if (!math?.querySelector('.katex-display')) return false;
    math.id = 'scrollbar-test';
    document.body.appendChild(math);
    return true;
  })()`,
  );
  if (!rendered) throw new Error("Chat did not render the wide math block");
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
  if (process.env.SOLOKPDF_HIDDEN_DESKTOP) {
    // The native combo box tracks the physical cursor on a mouse press.
    sendMessage(combo, CB_SHOWDROPDOWN, 1, 0);
  } else {
    const rect = getWindowRect(combo);
    const halfHeight = (rect.bottom - rect.top) >> 1;
    await clickAt(combo, rect.right - rect.left - halfHeight, halfHeight, 0, 0, client);
  }
  await pollUntil(() => sendMessage(combo, CB_GETDROPPEDSTATE, 0, 0), Boolean, {
    error: "The chat dropdown did not open",
  });
}

function selectedSession(combo: number): string {
  return getControlText(combo);
}

export function chatEdit(panel: number, visible: boolean, skip = 0): number {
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
  const doc = process.env.SOLOKPDF_TEST_WSL_PDF || join(root, "a.pdf");
  if (!process.env.SOLOKPDF_TEST_WSL_PDF) writeFileSync(doc, makeTopBottomPdf(3));
  const settings = "AIChatSidebarDx = 500\nClaudeCode [\n Effort = 3\n PermissionMode = auto\n]\n";
  writeFileSync(join(root, SETTINGS_FILE), settings);
  const captured = join(root, "prompt.txt");
  const stopTrace = join(root, "claude-stop.jsonl");
  const titleTrace = join(root, "title.txt");
  const log = join(root, "claude.log");
  // Claude's Read misreports PDFs when it finds pdftoppm on PATH
  const pdftoppm = join(root, "poppler");
  mkdirSync(pdftoppm);
  writeFileSync(join(pdftoppm, "pdftoppm.exe"), "");
  const pathTrace = join(root, "path.txt");
  const pathKey = Object.keys(process.env).find((key) => key.toLowerCase() === "path") ?? "PATH";
  const links = pdfLinks(root, doc);
  const run = await launchControlled(["-appdata", root, "-log-to-file", log, doc], {
    env: {
      [pathKey]: pdftoppm + delimiter + bin + delimiter + process.env[pathKey],
      SOLOKPDF_PATH_TRACE: pathTrace,
      SOLOKPDF_TEST_AI_HOME: root,
      SOLOKPDF_TEST_CHAT_LOG: "1",
      SOLOKPDF_CITATION_PROMPT: captured,
      SOLOKPDF_CITATION_REPLY: JSON.stringify("## Page source\n\nClaude answered"),
      SOLOKPDF_LINK_REPLY: JSON.stringify(links.reply),
      SOLOKPDF_CLAUDE_STOP_TRACE: stopTrace,
      SOLOKPDF_TITLE_TRACE: titleTrace,
    },
  });
  try {
    await run.client.waitForRenderIdle();
    await activateTestFrame(run.client);
    sendCommandSync(run.frame, cmdId("CmdAIChatWithClaudeCode"));
    const chat = await waitChat(run.client, "claude");
    const panel = await findChatPanel(run.frame);
    const input = chatEdit(panel, true);
    const efforts = chatCombo(panel, "Max");
    await addChatPdf(run.client, run.frame, panel, doc);
    await checkPathOnly(run.client, panel, 0);
    await toggleChatPdfOption(run.client, panel, 0, "path");
    await enablePageImages(run.client, panel, 0);
    sendText(await chatPdfRange(run.client, panel, 0), "2");
    sendText(input, "check page citations");
    sendMessage(input, WM_KEYDOWN, VK_RETURN, 0);
    const prompt = await pollUntil(() => existsSync(captured) && readFileSync(captured, "utf8"), Boolean);
    if (typeof prompt !== "string") throw new Error("Claude did not receive the streaming input");
    const inputMessage = JSON.parse(prompt).message.content;
    const [text, image] = inputMessage;
    const context = readPdfContext(text.text);
    if (
      context.documents.length !== 1 ||
      context.documents[0].path ||
      context.documents[0].pages ||
      context.pages.length !== 1 ||
      context.pages[0].page ||
      context.pages[0].text ||
      image?.type !== "image" ||
      image.source?.media_type !== "image/png"
    ) {
      throw new Error("Claude did not receive only the selected page image");
    }
    await waitForAnswer(chat, "Claude answered");
    await waitForChatIdle(chat);
    await pollUntil(
      () => selectedSession(chatCombo(panel)),
      (title) => title === "Page citations",
    );
    const titleCommand = readFileSync(titleTrace, "utf8");
    assert.ok(titleCommand.includes("check page citations") && !titleCommand.includes(doc));
    await checkToolDetails(chat, "Tool: Bash", toolCommand);
    await checkMessageCopy(chat);
    await checkChatUsage(run.client, panel, "Last input: 125 tokens");
    const output = readFileSync(log, "utf8");
    if (!output.includes("--permission-mode auto") || !output.includes("AIChatConversations")) {
      throw new Error("Claude did not keep the selected mode and conversation working folder");
    }
    if (!output.includes("--effort max")) throw new Error("Claude did not preserve Effort = 3 as Max");
    const childPath = readFileSync(pathTrace, "utf8").toLowerCase().split(delimiter);
    if (childPath.includes(pdftoppm.toLowerCase()) || !childPath.includes(bin.toLowerCase())) {
      throw new Error("Claude's PATH kept the pdftoppm folder or lost another one");
    }
    await selectCompactEffort(run.client, run.frame, panel, efforts, "XHigh");
    sendText(input, "hold claude turn");
    sendMessage(input, WM_KEYDOWN, VK_RETURN, 0);
    await waitForAnswer(chat, "Claude partial");
    if (!readFileSync(log, "utf8").includes("--effort xhigh")) throw new Error("Claude did not receive XHigh");
    await clickChatStop(run.client, input);
    await pollUntil(() => existsSync(stopTrace), Boolean);
    await waitForChatIdle(chat);
    if (process.env.SOLOKPDF_TEST_WSL_PDF) return;

    await addChatPdf(run.client, run.frame, panel, doc);
    await checkPathOnly(run.client, panel, 0);
    sendText(input, "check pdf links");
    sendMessage(input, WM_KEYDOWN, VK_RETURN, 0);
    await waitForAnswer(chat, "drive link");
    await waitForChatIdle(chat);
    await waitForAnswer(chat, `${basename(doc)} · path`);
    if (!readFileSync(captured, "utf8").includes("page_number"))
      throw new Error("Claude was not told how to cite a page read from the path");
    await checkPdfLinks(run.client, chat, doc, links.other);

    await run.client.selectTab(0);
    sendCommandSync(run.frame, cmdId("CmdGoToFirstPage"));
    await expectTab(run.client, doc, 1);
    const [selected, selection] = await run.client.request(ControlCommand.TestDrawRectSelection, ["top"]);
    assert.equal(selected, 0, String(selection));
    sendCommandSync(run.frame, cmdId("CmdAIChatAttachSelection"));
    const size = await pollUntil(
      () =>
        evalChat<number[]>(
          chat,
          "[...document.querySelectorAll('#chat-excerpts img')].flatMap(i => [i.naturalWidth, i.naturalHeight])",
        ),
      (value) => value.length === 2 && value.every((n) => n > 0),
      { error: "The selected area did not appear as an image preview" },
    );
    const excerptQuestion = "check page citations for the image excerpt";
    sendText(input, excerptQuestion);
    sendMessage(input, WM_KEYDOWN, VK_RETURN, 0);
    const excerptPrompt = await pollUntil(
      () => readFileSync(captured, "utf8"),
      (value) => value.includes(excerptQuestion),
    );
    const [excerptText, excerptImage] = JSON.parse(excerptPrompt).message.content;
    const excerptContext = readPdfContext(excerptText.text);
    assert.deepEqual(excerptContext.documents, []);
    assert.equal(excerptContext.pages.length, 1);
    assert.equal(excerptContext.pages[0].page, 1);
    assert.equal(excerptImage.source.media_type, "image/png");
    const png = Buffer.from(excerptImage.source.data, "base64");
    assert.deepEqual([png.readUInt32BE(16), png.readUInt32BE(20)], size);
    const fullPage = Buffer.from(image.source.data, "base64");
    assert.ok(size[0] < fullPage.readUInt32BE(16) && size[1] < fullPage.readUInt32BE(20));
    await waitForChatIdle(chat);
  } finally {
    run.client.close();
    await killAndWait(run.proc);
  }
}

async function selectCompactEffort(client: ControlClient, frame: number, panel: number, combo: number, name: string) {
  const { left, top, right, bottom } = getWindowRect(frame);
  try {
    moveWindow(frame, left, top, 560, 365);
    await pollUntil(
      () => isWindowVisible(combo),
      (visible) => !visible,
      {
        error: "The short chat still shows the effort dropdown",
      },
    );
    await clickChatSourceButton(client, panel, "chat-options");
    const popup = await waitForContextMenu(3000, frame);
    assert.ok(popup, "The compact chat options did not open");
    const menu = getPopupMenuHandle(popup);
    const effort = Array.from({ length: getMenuItemCount(menu) }, (_, i) => getMenuItemText(menu, i)).indexOf(
      "Reasoning effort",
    );
    assert.ok(effort >= 0, "The compact menu has no reasoning-effort option");
    const submenu = await openPopupSubmenu(popup, effort);
    assert.ok(submenu, "The reasoning-effort submenu did not open");
    const choices = getPopupMenuHandle(submenu);
    const item = Array.from({ length: getMenuItemCount(choices) }, (_, i) => getMenuItemText(choices, i)).indexOf(name);
    assert.ok(item >= 0 && choosePopupCommand(submenu, getMenuItemId(choices, item)));
    await pollUntil(
      () => getControlText(combo),
      (current) => current === name,
    );
  } finally {
    moveWindow(frame, left, top, right - left, bottom - top);
  }
}

// a reply citing a page of a Path-only PDF and linking to a PDF that isn't open
function pdfLinks(root: string, doc: string): { reply: string; other: string } {
  const other = join(root, "b.pdf");
  const notes = join(root, "notes.txt");
  writeFileSync(other, makeTopBottomPdf(3));
  writeFileSync(notes, "");
  const reply = [
    `Read :codex-file-citation{path="${doc}" page_number="3"}`,
    `[file link](file:///${other.replaceAll("\\", "/")}#page=2)`,
    `[drive link](${other}#page=3)`,
    `[notes](${notes})`,
  ].join("\n\n");
  return { reply, other };
}

async function expectTab(client: ControlClient, path: string, page: number): Promise<void> {
  const expected = `path=${path} page=${page}`.toLowerCase();
  await pollUntil(
    async () => String((await client.request(ControlCommand.TestCurrentTab))[1]).toLowerCase(),
    (tab) => tab === expected,
    { error: (tab) => `Expected ${expected}, got ${tab}` },
  );
}

async function checkPdfLinks(client: ControlClient, chat: ControlClient, doc: string, other: string): Promise<void> {
  const reply = "[...document.querySelectorAll('.assistant')].at(-1)";
  const shown = await evalChat<string[]>(
    chat,
    `[...${reply}.querySelectorAll('button:not(.message-copy)')].map((b) => b.className + ':' + b.textContent)`,
  );
  const expected = ["citation:a.pdf · page 3", "pdf-link:file link", "pdf-link:drive link"];
  if (JSON.stringify(shown) !== JSON.stringify(expected))
    throw new Error(`Reply links were not PDF buttons: ${JSON.stringify(shown)}`);
  const click = (n: number) => evalChat(chat, `(${reply}.querySelectorAll('button')[${n}].click(), true)`);
  await click(0);
  await expectTab(client, doc, 3);
  await click(1);
  await expectTab(client, other, 2);
  await client.selectTab(0);
  await click(2);
  await expectTab(client, other, 3);
  if ((await client.selectTab()).count !== 2) throw new Error("A link to an open PDF opened another tab");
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
      let grokDraft = "";
      let previousProvider = "";
      for (const idx of [0, 1]) {
        await client.selectTab(idx);
        for (const provider of ["CmdAIChatWithGrokBuild", "CmdAIChatWithAntiGravity", "CmdAIChatWithGrokBuild"]) {
          // Reissuing the current provider's command closes the panel.
          if (provider !== previousProvider) sendCommandSync(frame, cmdId(provider));
          previousProvider = provider;
          await client.waitForRenderIdle();
          const panel = await findChatPanel(frame, `${provider} input did not appear on tab ${idx + 1}`);
          const input = chatEdit(panel, true);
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
          if (comboItems(combo).includes(title)) throw new Error(provider + " offered history from the old format");
          if (provider === "CmdAIChatWithGrokBuild" && grokDraft) {
            if (getControlText(input) !== grokDraft) throw new Error("Provider switch did not restore the Grok draft");
          } else {
            if (
              selectedSession(combo) !== "New conversation" ||
              (await evalChat(chat, "document.body.textContent.includes('Question from a.pdf')"))
            ) {
              throw new Error(provider + " automatically opened a folder conversation");
            }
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

export async function findChatPanel(frame: number, error = "Chat input did not appear"): Promise<number> {
  return pollUntil(
    () => {
      let panel = 0;
      enumChildWindows(frame, (win) => {
        if (!isWindowVisible(win) || getClassName(win) !== "Edit" || !(getWindowLong(win, GWL_STYLE) & ES_MULTILINE))
          return true;
        panel = getParentWindow(win);
        return false;
      });
      return panel;
    },
    Boolean,
    { error },
  );
}

export async function waitForAnswer(chat: ControlClient, message: string): Promise<void> {
  await pollUntil(
    () => evalChat(chat, `document.querySelector('#chat').textContent.includes(${JSON.stringify(message)})`),
    Boolean,
  );
}

export async function waitForChatIdle(chat: ControlClient): Promise<void> {
  await pollUntil(() => evalChat(chat, "document.querySelector('#chat-progress').hidden"), Boolean);
}

async function checkCodexTitle(mockDir: string): Promise<void> {
  const root = mkdtempSync(join(mockDir, "codex-title-"));
  const bin = join(root, ".local", "bin");
  mkdirSync(bin, { recursive: true });
  copyFileSync(join(mockDir, "codex.exe"), join(bin, "codex.exe"));
  writeFileSync(join(root, SETTINGS_FILE), "RestoreSession = false\n");
  const native = join(root, "native.jsonl");
  const titleTrace = join(root, "title.txt");
  const env = {
    CODEX_HOME: root,
    SOLOKPDF_TEST_AI_HOME: root,
    SOLOKPDF_NATIVE_CHAT_TRACE: native,
    SOLOKPDF_TITLE_TRACE: titleTrace,
  };
  const open = async (client: ControlClient, proc: Bun.Subprocess) => {
    const frame = await waitForTopWindow(proc.pid!, FRAME_CLASS);
    await activateTestFrame(client);
    sendCommandSync(frame, cmdId("CmdAIChatWithOpenAICodex"));
    const chat = await waitChat(client);
    const panel = await findChatPanel(frame);
    return { chat, panel };
  };
  await withControlledSumatra(
    EXE,
    async (client, proc) => {
      const { chat, panel } = await open(client, proc);
      const input = chatEdit(panel, true);
      sendText(input, "Compare two ideas");
      sendMessage(input, WM_KEYDOWN, VK_RETURN, 0);
      await waitForAnswer(chat, "native follow-up");
      await pollUntil(
        () => selectedSession(chatCombo(panel)),
        (title) => title === "PDF comparison",
        {
          error: (title) => `Codex conversation title is ${JSON.stringify(title)}`,
        },
      );
    },
    ["-appdata", root],
    { env },
  );
  await withControlledSumatra(
    EXE,
    async (client, proc) => {
      const { panel } = await open(client, proc);
      selectChatSession(panel, "PDF comparison");
      assert.equal(selectedSession(chatCombo(panel)), "PDF comparison");
      const titleCommands = readFileSync(titleTrace, "utf8");
      assert.equal(titleCommands.match(/ --ephemeral /g)?.length, 1);
      assert.ok(titleCommands.includes("Compare two ideas"));
    },
    ["-appdata", root],
    { env },
  );
}

type PdfContext = {
  documents: { id: string; path?: string; name?: string; pages?: number[]; textFile?: string }[];
  pages: { document: string; source: string; page?: number; text?: string; image?: number }[];
};

function readPdfContext(input: string): PdfContext {
  const json = input.split("\n").find((line) => line.startsWith('{"documents":'));
  if (!json) throw new Error("Missing selected PDF context");
  return JSON.parse(json);
}

type CodexRpc = {
  method: string;
  params: {
    cwd?: string;
    sandbox?: string;
    input?: { type: string; text?: string; path?: string }[];
    threadId?: string;
  };
};

async function checkCodexSessions(mockDir: string): Promise<void> {
  const root = mkdtempSync(join(mockDir, "session-test-"));
  const bin = join(root, ".local", "bin");
  const appdata = join(root, "appdata");
  const copiedImages = join(root, "copied-images");
  for (const dir of [bin, appdata, copiedImages]) mkdirSync(dir, { recursive: true });
  copyFileSync(join(mockDir, "codex.exe"), join(bin, "codex.exe"));
  writeFileSync(join(appdata, SETTINGS_FILE), "RestoreSession = false\nAIChatSidebarDx = 500\n");
  const wsl = process.argv.includes("--wsl-pages-only");
  const a = wsl ? process.env.SOLOKPDF_TEST_WSL_PDF : join(root, "a.pdf");
  if (!a) throw new Error("Set SOLOKPDF_TEST_WSL_PDF to a three-page PDF");
  if (!wsl) {
    writeFileSync(a, makeTopBottomPdf(3));
    const denied = Bun.spawnSync(["icacls.exe", a, "/deny", "*S-1-5-7:(R)"]);
    assert.equal(denied.exitCode, 0, String(denied.stderr));
  }
  const b = join(root, "b.pdf");
  writeFileSync(b, makeTopBottomPdf(3));
  const native = join(root, "native.jsonl");
  const captured = join(root, "prompt.txt");
  const log = join(root, "codex.log");
  const env = {
    CODEX_HOME: root,
    SOLOKPDF_TEST_AI_HOME: root,
    SOLOKPDF_TEST_CHAT_LOG: "1",
    SOLOKPDF_NATIVE_CHAT_TRACE: native,
    SOLOKPDF_CITATION_PROMPT: captured,
    SOLOKPDF_CITATION_REPLY: JSON.stringify("Fallback answered"),
    SOLOKPDF_IMAGE_COPY_DIR: copiedImages,
  };
  const open = async (docs: string[]) => {
    const run = await launchControlled(["-appdata", appdata, "-log-to-file", log, ...docs], { env });
    try {
      if (docs.length) await run.client.waitForRenderIdle();
      sendCommandSync(run.frame, cmdId("CmdAIChatWithOpenAICodex"));
      const chat = await waitChat(run.client);
      const panel = await findChatPanel(run.frame);
      const input = chatEdit(panel, true);
      return { ...run, panel, input, chat };
    } catch (error) {
      run.client.close();
      await killAndWait(run.proc);
      throw error;
    }
  };
  const close = async (run: Awaited<ReturnType<typeof open>>) => {
    try {
      await run.client.quit();
    } finally {
      run.client.close();
      await killAndWait(run.proc);
    }
  };
  const trace = (): CodexRpc[] =>
    existsSync(native)
      ? readFileSync(native, "utf8")
          .split("\n")
          .slice(0, -1)
          .filter(Boolean)
          .map((line) => JSON.parse(line))
      : [];
  const send = (run: Awaited<ReturnType<typeof open>>, text: string) => {
    sendText(run.input, text);
    sendMessage(run.input, WM_KEYDOWN, VK_RETURN, 0);
  };
  const attachPdf = async (run: Awaited<ReturnType<typeof open>>, path: string) => {
    const [status, message] = await run.client.request(ControlCommand.TestAIChat, ["attach-pdf", path]);
    assert.equal(status, 0, `Could not attach ${path}: ${message}`);
  };

  const run = await open([a, b]);
  let cwd = "";
  try {
    await attachPdf(run, a);
    await checkPathOnly(run.client, run.panel, 0);
    if (wsl) {
      send(run, "Read the PDF path");
      await waitForAnswer(run.chat, `Could not create a protected copy of ${basename(a)}`);
      await waitForChatIdle(run.chat);
      assert.ok(!trace().some((line) => line.method === "turn/start"));
      await toggleChatPdfOption(run.client, run.panel, 0, "path");
      await enablePageImages(run.client, run.panel, 0);
      sendMessage(run.input, WM_KEYDOWN, VK_RETURN, 0);
      await waitForAnswer(run.chat, "native follow-up");
      const input = trace().find((line) => line.method === "turn/start")?.params.input;
      assert.ok(!readPdfContext(input?.[0]?.text ?? "").documents[0]?.path);
      assert.equal(input?.[1]?.type, "localImage");
      return;
    }
    await enablePageImages(run.client, run.panel, 0);
    await attachPdf(run, b);
    await checkPathOnly(run.client, run.panel, 1);
    await toggleChatPdfOption(run.client, run.panel, 1, "path");
    await toggleChatPdfOption(run.client, run.panel, 1, "page-no");
    await toggleChatPdfOption(run.client, run.panel, 1, "text");
    sendText(await chatPdfRange(run.client, run.panel, 1), "2");
    const hold = `${native}.hold-files`;
    writeFileSync(hold, "");
    send(run, "Compare these pages");
    await pollUntil(() => trace().some((line) => line.method === "turn/start"), Boolean);
    const started = trace().find((line) => line.method === "thread/start");
    const input = trace().find((line) => line.method === "turn/start")?.params.input;
    cwd = started?.params.cwd ?? "";
    if (dirname(cwd) !== join(appdata, "AIChatConversations") || !existsSync(cwd)) {
      throw new Error("Codex did not use the dedicated conversation working folder");
    }
    const context = readPdfContext(input?.[0]?.text ?? "");
    const copy = context.documents[0]?.path;
    if (
      !copy ||
      copy.toLowerCase() === a.toLowerCase() ||
      dirname(copy) !== dirname(a) ||
      context.documents[0]?.name !== basename(a) ||
      context.documents[0]?.pages ||
      context.pages[0]?.page ||
      context.pages[0]?.text ||
      context.pages[0]?.image !== 1 ||
      input?.[1]?.type !== "localImage" ||
      context.documents[1]?.path ||
      context.pages[1]?.page !== 2 ||
      context.pages[1]?.text ||
      !readFileSync(context.documents[1]?.textFile ?? "", "utf8").includes("page 2 top")
    ) {
      throw new Error("Codex received fields that differ from the two PDF selections");
    }
    const selected = readFileSync(a);
    assert.deepEqual(readFileSync(copy), selected);
    const acl = (path: string) => {
      const result = Bun.spawnSync(["icacls.exe", path]);
      assert.equal(result.exitCode, 0, String(result.stderr));
      return String(result.stdout)
        .replace(path, "")
        .split(/\r?\n/)
        .map((line) => line.trim())
        .join("\n")
        .trim();
    };
    assert.equal(acl(copy), acl(a), "PDF copy changed the source ACL");
    const replacement = `${a}.replacement`;
    writeFileSync(replacement, makeTopBottomPdf(4));
    renameSync(replacement, a);
    assert.notDeepEqual(readFileSync(a), selected);
    writeFileSync(`${native}.pdf-path`, copy);
    unlinkSync(hold);
    await waitForAnswer(run.chat, "native follow-up");
    await waitForChatIdle(run.chat);
    assert.deepEqual(readFileSync(`${native}.pdf-read`), selected, "CLI read a different PDF version");
    await pollUntil(
      () => existsSync(copy),
      (exists) => !exists,
      { error: "PDF copy leaked after CLI exit" },
    );
    await checkChatUsage(run.client, run.panel, "(24%)");
    await attachPdf(run, b);
    send(run, "hold native turn");
    await waitForAnswer(run.chat, "native partial");
    const stoppedInput = trace().findLast((row) => row.method === "turn/start")?.params.input;
    const stoppedCopy = readPdfContext(stoppedInput?.[0]?.text ?? "").documents[0]?.path;
    assert.ok(stoppedCopy && existsSync(stoppedCopy));
    await run.client.selectTab(0);
    await clickChatStop(run.client, run.input);
    await pollUntil(() => trace().some((e) => e.method === "turn/interrupt"), Boolean);
    await waitForChatIdle(run.chat);
    await pollUntil(
      () => existsSync(stoppedCopy),
      (exists) => !exists,
      { error: "Cancelled PDF copy leaked" },
    );
    const copyLink = `[attached page](file:///${stoppedCopy.replaceAll("\\", "/")}#page=2)`;
    const destination = await evalChat<string>(
      run.chat,
      `(() => {
        appendText(${JSON.stringify(copyLink)});
        flushBlock();
        const link = [...document.querySelectorAll('.pdf-link')].at(-1);
        link?.click();
        return link?.title ?? '';
      })()`,
    );
    assert.equal(destination, basename(b), "A copy link exposed the temporary filename");
    await expectTab(run.client, b, 2);

    const combo = chatCombo(run.panel);
    await openChatDropdown(run.client, combo);
    sendMessage(combo, WM_KEYDOWN, VK_ESCAPE, 0);
    await clickChatButton(run.client, run.panel, "Rename");
    const rename = chatEdit(run.panel, true, run.input);
    sendText(rename, 'Renamed "会話"');
    sendMessage(rename, WM_KEYDOWN, VK_RETURN, 0);
    if (selectedSession(combo) !== 'Renamed "会話"') throw new Error("Session title was not updated");
    await evalChat(run.chat, "(clearChat(), true)");
    await checkChatRendering(run.chat);
    await checkChatScrollbars(run.frame, run.proc.pid!, run.chat);
    await checkChatScroll(run.chat);
  } finally {
    await close(run);
  }

  const resumed = await open([]);
  try {
    selectChatSession(resumed.panel, 'Renamed "会話"');
    if (selectedSession(chatCombo(resumed.panel)) !== 'Renamed "会話"') {
      throw new Error("The conversation name was not restored without a PDF");
    }
    await waitForAnswer(resumed.chat, "native follow-up");
    send(resumed, "Continue without a PDF");
    await pollUntil(() => trace().filter((e) => e.method === "thread/resume").length >= 2, Boolean);
    await waitForChatIdle(resumed.chat);
    const resumedThread = trace().findLast((e) => e.method === "thread/resume");
    const resumedInput = trace().findLast((e) => e.method === "turn/start")?.params.input;
    if (resumedThread?.params.cwd !== cwd || resumedInput?.[0]?.text !== "Continue without a PDF") {
      throw new Error("Resuming without a PDF changed the working folder or sent document data");
    }
    writeFileSync(native + ".exec", "");
    await pasteChatImage(resumed.client, resumed.input);
    send(resumed, "check page citations");
    await waitForAnswer(resumed.chat, "Fallback answered");
    await waitForChatIdle(resumed.chat);
    checkPastedImage(join(copiedImages, "pasted-1.png"));
    send(resumed, "complete-before-exit");
    await waitForAnswer(resumed.chat, "reply before exit");
    await waitForChatIdle(resumed.chat);
    send(resumed, "exit-with-stdout-child");
    await waitForAnswer(resumed.chat, "last reply without newline");
    await waitForChatIdle(resumed.chat);
  } finally {
    await close(resumed);
  }

  {
    const sourceDir = join(root, "resolved");
    const redirect = join(root, "redirect");
    mkdirSync(sourceDir);
    symlinkSync(sourceDir, redirect, "junction");
    const blockedPdf = join(redirect, "blocked.pdf");
    writeFileSync(blockedPdf, makeTopBottomPdf(3));
    unlinkSync(native + ".exec");
    const blocked = await open([blockedPdf]);
    try {
      await attachPdf(blocked, blockedPdf);
      await checkPathOnly(blocked.client, blocked.panel, 0);
      const before = trace().filter((row) => row.method === "turn/start").length;
      send(blocked, "Keep this unsubmitted draft");
      await waitForAnswer(blocked.chat, "Could not create a protected copy of blocked.pdf");
      await waitForChatIdle(blocked.chat);
      assert.equal(trace().filter((row) => row.method === "turn/start").length, before);
      assert.equal(getControlText(blocked.input), "Keep this unsubmitted draft");
      await checkPathOnly(blocked.client, blocked.panel, 0);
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

// Builds the mock CLI as dir/codex.exe; false when no C compiler is available.
export function buildCodexMock(dir: string): boolean {
  mkdirSync(dir, { recursive: true });
  const cl = `cl /nologo "${join(ROOT, "tests/codex-provider.c")}" /Fe"${join(dir, "codex.exe")}" /Fo"${join(dir, "codex.obj")}"`;
  // without a developer prompt (hosted runner) cl comes from vcvarsall.bat
  let script = cl;
  if (!Bun.which("cl")) {
    const vcvars = vcvarsPath();
    if (!vcvars) {
      console.log("Skipping Codex mock test: no cl on PATH and no Visual Studio C++ tools");
      return false;
    }
    script = `call "${vcvars}" x64 >nul && ${cl}`;
  }
  const bat = join(dir, "compile.bat");
  writeFileSync(bat, `@echo off\r\n${script}\r\n`);
  const compile = Bun.spawnSync(["cmd.exe", "/d", "/c", bat]);
  if (compile.exitCode !== 0) throw new Error(compile.stderr.toString() + compile.stdout.toString());
  return true;
}

export async function testit(): Promise<void> {
  if (process.platform !== "win32") return;
  const dir = tmpPath("codex-provider");
  if (!buildCodexMock(dir)) return;
  if (!USE_NG && process.argv.includes("--pdf-copy-only")) {
    await checkCodexSessions(dir);
    return;
  }
  if (!USE_NG && process.argv.includes("--codex-title-only")) {
    await checkCodexTitle(dir);
    return;
  }
  const completionOnly = process.argv.includes("--completion-only");
  if (!completionOnly && !USE_NG && APP_NAME === "SolokPDF") await checkClaudePages(dir);
  if (process.argv.includes("--claude-pages-only")) return;
  if (!completionOnly && !USE_NG && APP_NAME === "SolokPDF" && !process.argv.includes("--wsl-pages-only"))
    await checkCodexTitle(dir);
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
  if (!USE_NG && !completionOnly && APP_NAME === "SolokPDF") await checkCodexSessions(dir);
}

if (import.meta.main) await runStandalone(testit);
