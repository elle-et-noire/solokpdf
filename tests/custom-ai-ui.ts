import assert from "node:assert/strict";
import { dirname, join } from "node:path";
import { existsSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { ControlClient, ControlCommand, withControlledSumatra } from "./control.ts";
import { APP_NAME, EXE, ROOT, USE_NG, cmdId, pollUntil, runStandalone, SETTINGS_FILE, writeAppdata } from "./util.ts";
import {
  FRAME_CLASS,
  activateTestFrame,
  canActivateTestFrame,
  choosePopupCommand,
  moveTestCursor,
  sendCommandSync,
  waitForContextMenu,
} from "./win-automation.ts";
import {
  BM_SETCHECK,
  BST_CHECKED,
  CB_SETCURSEL,
  CBN_SELCHANGE,
  ES_MULTILINE,
  GWL_STYLE,
  MK_LBUTTON,
  VK_DOWN,
  VK_RETURN,
  VK_UP,
  WM_COMMAND,
  WM_KEYDOWN,
  WM_LBUTTONDOWN,
  WM_LBUTTONUP,
  WM_MOUSEMOVE,
  enumChildWindows,
  clientToScreen,
  findTopWindow,
  getClassName,
  getControlText,
  getPopupMenuHandle,
  getMenuItemId,
  getWindowRect,
  postMessage,
  readMenuTree,
  getParentWindow,
  getWindowLong,
  getWindowText,
  isWindowEnabled,
  isWindowVisible,
  sendMessage,
  sendText,
  waitForTopWindow,
} from "./winapi.ts";

const BM_CLICK = 0x00f5;

type ChatBody = { model: string; messages: { role: string; content: string }[] };

function chatInput(frame: number): number {
  let input = 0;
  enumChildWindows(frame, (hwnd) => {
    if (isWindowVisible(hwnd) && /edit/i.test(getClassName(hwnd)) && getWindowLong(hwnd, GWL_STYLE) & ES_MULTILINE) {
      input = hwnd;
      return false;
    }
    return true;
  });
  return input;
}

function pageOption(panel: number): number {
  let result = 0;
  enumChildWindows(panel, (hwnd) => {
    if (getClassName(hwnd) === "Button" && getWindowText(hwnd) === "Include current page text") result = hwnd;
    return true;
  });
  assert.ok(result, "Missing page text checkbox");
  return result;
}

function chooseCombo(panel: number, combo: number, idx: number): void {
  sendMessage(combo, CB_SETCURSEL, idx, 0);
  sendMessage(panel, WM_COMMAND, CBN_SELCHANGE << 16, combo);
}

async function clickChatButton(client: ControlClient, input: number, row: "input" | "details"): Promise<void> {
  const panel = getParentWindow(input);
  const inputRect = getWindowRect(input);
  const panelRect = getWindowRect(panel);
  const inputTop = inputRect.top - panelRect.top;
  const layout = String((await client.request(ControlCommand.TestLayout, ["get"]))[1]);
  const buttons = Array.from(
    layout.matchAll(/layout path=aiChat\S* kind=virtCtrlButton visibility=0 rect=(-?\d+),(-?\d+),(\d+),(\d+)/g),
  );
  const button =
    row === "input"
      ? buttons.find(([, , top, , height]) => inputTop + 4 >= +top! && inputTop + 4 < +top! + +height!)
      : buttons.filter(([, , top]) => +top! < inputTop).at(-1);
  assert.ok(button, "Chat button was not shown");
  const x = +button[1]! + Math.floor(+button[3]! / 2);
  const y = +button[2]! + Math.floor(+button[4]! / 2);
  const screen = clientToScreen(panel, x, y);
  await moveTestCursor(screen.x, screen.y, client);
  const point = (y << 16) | (x & 0xffff);
  sendMessage(panel, WM_MOUSEMOVE, 0, point);
  sendMessage(panel, WM_LBUTTONDOWN, MK_LBUTTON, point);
  postMessage(panel, WM_LBUTTONUP, 0, point);
}

async function dialogButton(pid: number, title: string, name: string): Promise<number> {
  return pollUntil(
    () => {
      const dialog = findTopWindow(pid, "#32770");
      if (!dialog || getWindowText(dialog) !== title) return 0;
      let button = 0;
      enumChildWindows(dialog, (hwnd) => {
        if (getClassName(hwnd) === "Button" && getWindowText(hwnd) === name) button = hwnd;
        return true;
      });
      return button;
    },
    Boolean,
    { error: "Missing dialog button: " + title + " / " + name },
  );
}

export async function testit(): Promise<void> {
  if (process.platform !== "win32" || USE_NG || APP_NAME !== "SolokPDF") return;
  const requests: ChatBody[] = [];
  const pending = new Map<string, ReadableStreamDefaultController<Uint8Array>>();
  const server = Bun.serve({
    hostname: "127.0.0.1",
    port: 0,
    idleTimeout: 0,
    async fetch(request) {
      const body = (await request.json()) as ChatBody;
      requests.push(body);
      const prompt = body.messages.at(-1)?.content ?? "";
      if (prompt === "fail this question")
        return Response.json({ error: { message: "mock failure" } }, { status: 400 });
      if (prompt.startsWith("stop me")) {
        return new Response(
          new ReadableStream<Uint8Array>({
            start(controller) {
              pending.set(prompt, controller);
              controller.enqueue(new TextEncoder().encode(": waiting\n\n"));
            },
            cancel() {
              pending.delete(prompt);
            },
          }),
          { headers: { "content-type": "text/event-stream", connection: "close" } },
        );
      }
      return new Response(
        'data: {"choices":[{"index":0,"delta":{"content":"mock answer"}}]}\n\n' +
          'data: {"choices":[],"usage":{"prompt_tokens":120}}\n\ndata: [DONE]\n\n',
        { headers: { "content-type": "text/event-stream" } },
      );
    },
  });
  const endpoint = "http://127.0.0.1:" + server.port + "/v1";
  const settings = (url: string, key = "fixture-secret") =>
    [
      "CustomAI [",
      " BaseURL = " + url,
      " Model = Fixture-Model",
      " Models = Fixture-Model, other-model",
      " ApiKey = " + key,
      "]\n",
    ].join("\n");
  const appdata = writeAppdata("custom-ai-ui", settings(endpoint));
  const configPath = join(appdata, SETTINGS_FILE);
  const detailsLog = join(appdata, "ai-chat-details.txt");
  writeFileSync(detailsLog, "expired detail");
  const detailsPath = detailsLog.replaceAll("'", "''");
  const backdate = Bun.spawnSync([
    "powershell",
    "-NoProfile",
    "-Command",
    "(Get-Item -LiteralPath '" + detailsPath + "').CreationTimeUtc = [DateTime]::UtcNow.AddDays(-8)",
  ]);
  assert.equal(backdate.exitCode, 0, backdate.stderr.toString());
  const log = join(appdata, "custom-ai-stop.log");
  const doc = join(ROOT, "ext/a-zlib/zlib.3.pdf");
  const secondDoc = join(appdata, "other document.pdf");
  writeFileSync(secondDoc, readFileSync(doc));
  try {
    await withControlledSumatra(
      EXE,
      async (client, proc) => {
        const frame = await waitForTopWindow(proc.pid!, FRAME_CLASS);
        await client.waitForRenderIdle();
        sendCommandSync(frame, cmdId("CmdAIChatWithCustomAPI"));
        const input = await pollUntil(() => chatInput(frame), Boolean, { error: "Custom AI input did not appear" });
        assert.ok(!existsSync(detailsLog), "Expired diagnostic file was retained on startup");
        const panel = getParentWindow(input);
        let session = 0;
        enumChildWindows(panel, (hwnd) => {
          if (!session && getClassName(hwnd) === "ComboBox") session = hwnd;
          return true;
        });
        if (!session) throw new Error("Missing Custom AI session controls");
        const tabs = await client.selectTab();
        const otherTab = tabs.idx === 0 ? 1 : 0;
        const later = async (count: number) =>
          pollUntil(
            () => requests.length,
            (n) => n === count,
          );
        const send = async (message: string, count: number) => {
          sendText(input, message);
          sendMessage(input, WM_KEYDOWN, VK_RETURN, 0);
          await later(count);
        };
        const idle = () => pollUntil(() => isWindowEnabled(session), Boolean);
        await send("first message", 1);
        await idle();
        assert.ok(
          (await client.virtTree()).some((row) => row.hwnd === panel && row.text === "Last input: 120 tokens"),
          "Custom AI did not show request usage returned by the endpoint",
        );
        await pollUntil(
          () => client.request(ControlCommand.TestAIChat, ["eval", "document.querySelector('.assistant')?.innerText"]),
          ([status, result]) => status === 0 && result === '"mock answer"',
          { error: "Custom AI did not display the answer in its WebView" },
        );
        await send("second message", 2);
        await idle();
        for (const [key, prompt] of [
          [VK_UP, "second message"],
          [VK_UP, "first message"],
          [VK_DOWN, "second message"],
          [VK_DOWN, ""],
        ] as const) {
          sendMessage(input, WM_KEYDOWN, key, 0);
          assert.equal(getControlText(input), prompt);
        }
        sendText(input, "editing my own question");
        sendMessage(input, WM_KEYDOWN, VK_UP, 0);
        assert.equal(getControlText(input), "editing my own question");
        if (
          requests[0]!.messages.length !== 1 ||
          requests[1]!.messages.length !== 3 ||
          requests[1]!.messages[1]!.content !== "mock answer"
        ) {
          throw new Error("Custom AI did not preserve multi-turn history");
        }
        sendText(input, "draft for first conversation");
        chooseCombo(panel, session, 0);
        assert.equal(getControlText(input), "");
        sendMessage(input, WM_KEYDOWN, VK_UP, 0);
        assert.equal(getControlText(input), "");
        sendText(input, "draft for a new conversation");
        chooseCombo(panel, session, 1);
        assert.equal(getControlText(input), "draft for first conversation");
        sendText(input, "");
        sendMessage(input, WM_KEYDOWN, VK_UP, 0);
        assert.equal(getControlText(input), "second message");
        chooseCombo(panel, session, 0);
        assert.equal(getControlText(input), "draft for a new conversation");
        await send("new session", 3);
        await idle();
        if (requests[2]!.messages.length !== 1) throw new Error("New Session retained the previous conversation");
        await send("stop me", 4);
        assert.ok(isWindowEnabled(input), "Custom AI input must allow drafting during a turn");
        sendText(input, "after stop");
        await clickChatButton(client, input, "input");
        await idle();
        assert.equal(getControlText(input), "after stop");
        if (!readFileSync(log, "utf8").includes("AI chat: Stopped")) {
          throw new Error("Custom AI did not acknowledge the stopped request");
        }
        await pollUntil(
          async () => !pending.has("stop me"),
          (disconnected) => disconnected,
          {
            error: "Stop did not disconnect the HTTP stream",
          },
        );
        await send("after stop", 5);
        await idle();
        if (requests[4]!.messages.length !== 3 || requests[4]!.messages.some((m) => m.content === "stop me")) {
          throw new Error("Stopped request was committed to conversation history");
        }
        const includePage = pageOption(panel);
        sendMessage(includePage, BM_SETCHECK, BST_CHECKED, 0);
        await send("read this page", 6);
        await idle();
        assert.match(requests[5]!.messages.at(-1)!.content, /zlib/i);
        sendMessage(includePage, BM_SETCHECK, 0, 0);
        await send("follow up without a new attachment", 7);
        await idle();
        assert.equal(requests[6]!.messages.at(-1)!.content, "follow up without a new attachment");
        assert.match(requests[6]!.messages.at(-3)!.content, /Current page text/);
        chooseCombo(panel, session, 0);
        await send("fresh without history", 8);
        await idle();
        assert.deepEqual(requests[7]!.messages, [{ role: "user", content: "fresh without history" }]);

        await send("fail this question", 9);
        await idle();
        assert.equal(getControlText(input), "fail this question");
        sendText(input, "draft in the first tab");
        await client.selectTab(otherTab);
        sendCommandSync(frame, cmdId("CmdAIChatWithCustomAPI"));
        await pollUntil(() => chatInput(frame), Boolean);
        assert.equal(getControlText(input), "");
        sendText(input, "draft in the other tab");
        await client.selectTab(tabs.idx);
        assert.equal(getControlText(input), "draft in the first tab");
        await client.selectTab(otherTab);
        assert.equal(getControlText(input), "draft in the other tab");
        sendText(input, "check Send button");
        await clickChatButton(client, input, "input");
        await later(10);
        await idle();
        assert.deepEqual(requests[9]!.messages, [{ role: "user", content: "check Send button" }]);

        chooseCombo(panel, session, 0);
        await send("stop me in other tab", 11);
        await client.selectTab(tabs.idx);
        chooseCombo(panel, session, 0);
        await send("stop me in first tab", 12);
        sendCommandSync(frame, cmdId("CmdAIChatWithCustomAPI"));
        const background = await pollUntil(() => {
          let hwnd = 0;
          enumChildWindows(frame, (child) => {
            if (getWindowText(child).startsWith("AI Chat \u00B7 2 in background") && isWindowVisible(child))
              hwnd = child;
            return true;
          });
          return hwnd;
        }, Boolean);
        if (canActivateTestFrame()) await activateTestFrame(client);
        const screen = clientToScreen(background, 25, 12);
        await moveTestCursor(screen.x, screen.y, client);
        const point = (12 << 16) | 25;
        sendMessage(background, WM_MOUSEMOVE, 0, point);
        sendMessage(background, WM_LBUTTONDOWN, MK_LBUTTON, point);
        postMessage(background, WM_LBUTTONUP, 0, point);
        const popup = await waitForContextMenu(3000, frame);
        assert.ok(popup, "Background responses did not open a stop menu");
        const menu = getPopupMenuHandle(popup);
        const items = readMenuTree(menu);
        assert.ok(
          items.some((item) => item.text.includes("other document.pdf")),
          "Stop menu did not name the document",
        );
        const stop = items.findIndex((item) => item.text.includes("stop me in other tab"));
        assert.ok(stop >= 0, "Stop menu did not identify the conversation");
        const stopId = getMenuItemId(menu, stop);
        await pollUntil(
          () => {
            if (!isWindowVisible(popup)) return true;
            choosePopupCommand(popup, stopId);
            return false;
          },
          Boolean,
          { error: "The background Stop menu did not accept the selection" },
        );
        await pollUntil(() => !pending.has("stop me in other tab"), Boolean, {
          error: "Stopping the other tab did not disconnect its HTTP stream",
        });
        assert.ok(pending.has("stop me in first tab"), "Stopping one background reply also stopped another");
        pending.get("stop me in first tab")?.enqueue(new TextEncoder().encode("data: [DONE]\n\n"));
        pending.get("stop me in first tab")?.close();
        await pollUntil(() => readFileSync(log, "utf8").split("[custom-ai] finish").length >= 11, Boolean);

        const normalLog = readFileSync(log, "utf8");
        assert.match(normalLog, /\[custom-ai\] finish/);
        for (const privateText of ["draft in the other tab", "check Send button", "mock answer", "read this page"]) {
          assert.ok(!normalLog.includes(privateText), "Normal diagnostics contained chat content");
        }
        assert.ok(!existsSync(detailsLog), "Detailed diagnostics were enabled by default");

        sendCommandSync(frame, cmdId("CmdAIChatWithCustomAPI"));
        await pollUntil(() => chatInput(frame), Boolean);
        const model = await pollUntil(() => {
          let result = 0;
          enumChildWindows(panel, (hwnd) => {
            if (getClassName(hwnd) === "ComboBox" && getControlText(hwnd) === "Fixture-Model") result = hwnd;
            return true;
          });
          return result;
        }, Boolean);
        sendText(input, "draft tied to Fixture-Model");
        chooseCombo(panel, model, 1);
        assert.equal(getControlText(input), "");
        assert.equal(getControlText(session), "+ New Session");
        await send("new model question", 13);
        await idle();
        assert.equal(requests[12]!.model, "other-model");
        assert.deepEqual(requests[12]!.messages, [{ role: "user", content: "new model question" }]);

        writeFileSync(configPath, settings(endpoint, "replacement-fixture-secret"));
        await pollUntil(
          () => getControlText(session),
          (text) => text === "+ New Session",
        );
        await send("question after credential change", 14);
        await idle();
        assert.deepEqual(requests[13]!.messages, [{ role: "user", content: "question after credential change" }]);

        const diagnostics = async (button: string) => {
          await clickChatButton(client, input, "details");
          postMessage(await dialogButton(proc.pid!, "AI Chat send details", "Diagnostics\u2026"), BM_CLICK, 0, 0);
          postMessage(await dialogButton(proc.pid!, "AI Chat diagnostics", button), BM_CLICK, 0, 0);
          await pollUntil(() => findTopWindow(proc.pid!, "#32770") === 0, Boolean);
        };
        await diagnostics("Enable detailed logging");
        await send("detailed logging question", 15);
        await idle();
        const detailed = readFileSync(detailsLog, "utf8");
        assert.match(detailed, /custom-ai >>> user: \d+ bytes/);
        assert.doesNotMatch(detailed, /detailed logging question|mock answer|fixture-secret/);
        const legacyLog = join(appdata, "gpt-5.5-log.txt");
        writeFileSync(legacyLog, "legacy diagnostics");
        await diagnostics("Delete logs and disable");
        await pollUntil(() => !existsSync(detailsLog) && !existsSync(legacyLog), Boolean, {
          error: "Deleting diagnostics left a current or legacy log on disk",
        });

        writeFileSync(configPath, settings("invalid"));
        await pollUntil(
          () => getControlText(session),
          (text) => text === "+ New Session",
        );
        sendText(input, "draft after invalid settings");
        sendMessage(input, WM_KEYDOWN, VK_RETURN, 0);
        assert.equal(getControlText(input), "draft after invalid settings");
        assert.equal(requests.length, 15);
      },
      ["-appdata", appdata, "-log-to-file", log, doc, secondDoc],
    );
    const restrictedPDF = join(appdata, "copy prohibited.pdf");
    const encrypt = Bun.spawnSync([EXE, "clean", "-E", "aes-256", "-O", "owner", "-P", "0", doc, restrictedPDF]);
    assert.equal(encrypt.exitCode, 0, encrypt.stderr.toString());
    const checkCopy = async (pdf: string, engine: string) => {
      const config = [
        "CustomAI [",
        " IncludeCurrentPage = true",
        " BaseURL = http://127.0.0.1:" + server.port + "/v1",
        " Model = Fixture-Model",
        "]",
      ].join("\n");
      const data = writeAppdata("custom-ai-copy-" + engine, config);
      const before = requests.length;
      await withControlledSumatra(
        EXE,
        async (client, proc) => {
          const frame = await waitForTopWindow(proc.pid!, FRAME_CLASS);
          await client.waitForRenderIdle();
          sendCommandSync(frame, cmdId("CmdAIChatWithCustomAPI"));
          const input = await pollUntil(() => chatInput(frame), Boolean);
          const page = pageOption(getParentWindow(input));
          assert.ok(!isWindowEnabled(page), "Page attachment must be disabled when copying is restricted");
          sendMessage(page, BM_SETCHECK, BST_CHECKED, 0);
          sendText(input, "question without PDF text");
          sendMessage(input, WM_KEYDOWN, VK_RETURN, 0);
          await pollUntil(
            () => requests.length,
            (n) => n === before + 1,
          );
          assert.deepEqual(requests.at(-1)!.messages, [{ role: "user", content: "question without PDF text" }]);
        },
        ["-appdata", data, pdf],
        { env: { ...process.env, SOLOKPDF_ENGINE: engine } },
      );
    };
    for (const engine of ["pdfium", "mupdf"]) await checkCopy(restrictedPDF, engine);

    const policy = join(dirname(EXE), "sumatrapdfrestrict.ini");
    writeFileSync(policy, "[Policies]\nDiskAccess = 1\nInternetAccess = 1\nAIChat = 1\nCopySelection = 0\n", {
      flag: "wx",
    });
    try {
      await checkCopy(doc, "pdfium");
    } finally {
      rmSync(policy);
    }
  } finally {
    for (const controller of pending.values()) {
      try {
        controller.close();
      } catch {
        /* stream already ended */
      }
    }
    server.stop(true);
  }
}

if (import.meta.main) await runStandalone(testit);
