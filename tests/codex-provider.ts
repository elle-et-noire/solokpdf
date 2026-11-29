import { homedir } from "node:os";
import { copyFileSync, existsSync, mkdirSync, mkdtempSync, readFileSync, unlinkSync, writeFileSync } from "node:fs";
import { ptr } from "bun:ffi";
import { delimiter, join } from "node:path";
import { ControlCommand, withControlledSumatra } from "./control.ts";
import {
  cmdId,
  EXE,
  pollUntil,
  ROOT,
  runStandalone,
  SETTINGS_FILE,
  tmpPath,
  USE_NG,
  vcvarsPath,
  writeAppdata,
} from "./util.ts";
import { clickAt, FRAME_CLASS, killAndWait, launchControlled, sendCommandSync } from "./win-automation.ts";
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
  postMessage,
  sendCopyDataW,
  sendMessage,
  sendText,
  VK_ESCAPE,
  VK_RETURN,
  waitForTopWindow,
  waitForProcessExit,
  WM_COMMAND,
  WM_KEYDOWN,
} from "./winapi.ts";

const CB_GETLBTEXT = 0x0148;
const CB_GETCOUNT = 0x0146;
const CB_SETCURSEL = 0x014e;
const DDE_COPYDATA = 0x44646557;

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

async function checkCodexSessions(mockDir: string): Promise<void> {
  const root = mkdtempSync(join(mockDir, "session-test-"));
  const sessions = join(root, "sessions");
  const appdata = join(root, "appdata");
  mkdirSync(sessions);
  mkdirSync(appdata);
  writeFileSync(join(appdata, SETTINGS_FILE), "RestoreSession = false\nReuseInstance = false\n");
  const docs = ["a.pdf", "b.pdf"].map((name) => join(root, name));
  for (const doc of docs) copyFileSync(join(ROOT, "ext/a-zlib/zlib.3.pdf"), doc);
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
  const writeRollout = (id: string, question?: string) => {
    const events: unknown[] = [{ type: "session_meta", payload: { id, cwd: root } }];
    if (question) {
      events.push({
        type: "response_item",
        payload: { role: "user", content: [{ type: "input_text", text: question }] },
      });
    }
    writeFileSync(
      join(sessions, `rollout-${id}.jsonl`),
      events.map((event) => JSON.stringify(event)).join("\n") + "\n",
    );
  };
  writeRollout(ids[2], "Old folder question");
  writeRollout(ids[3]);
  const pathKey = Object.keys(process.env).find((key) => key.toLowerCase() === "path") ?? "Path";
  const env = { [pathKey]: mockDir + delimiter + process.env[pathKey], CODEX_HOME: root };
  let launch = 0;
  const open = async (doc: string) => {
    const log = join(root, `gui-${++launch}.log`);
    const run = await launchControlled(["-appdata", appdata, "-log-to-file", log, doc], {
      saveSettings: true,
      env,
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
          isWindowEnabled(run.input) &&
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
    await pollUntil(() => isWindowVisible(run.input) && isWindowEnabled(run.input), Boolean);
    const childB = await hold("B");

    await run.client.selectTab(tabA);
    const rect = getWindowRect(run.input);
    const origin = clientToScreen(run.panel, 0, 0);
    await clickAt(run.panel, rect.right + 8 - origin.x, ((rect.top + rect.bottom) >> 1) - origin.y, 0, 0, run.client);
    await waitForStop(childA, 1);
    if (waitForProcessExit(childB, 0)) throw new Error("Stop terminated a different tab's child");
    send("Follow up after Stop");
    await pollUntil(() => isWindowEnabled(run.input) && log().includes("Follow up after Stop"), Boolean);

    await run.client.selectTab(tabB);
    await pollUntil(() => isWindowVisible(run.input) && !isWindowEnabled(run.input), Boolean, {
      error: "The second tab's running chat did not reopen",
    });
    if (!postMessage(run.panel, WM_KEYDOWN, VK_ESCAPE, 0)) throw new Error("Could not send Escape to the chat");
    await waitForStop(childB, 2);
    send("Follow up after Escape");
    await pollUntil(() => isWindowEnabled(run.input) && log().includes("Follow up after Escape"), Boolean);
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
            isWindowEnabled(run.input) &&
            log.includes(`${ids[2]} (resume)`) &&
            log.includes(`<<< text: small effort=${i === 0 ? "low" : "default"}`)
          );
        },
        Boolean,
        { error: "Codex did not resume the selected folder session" },
      );
      if (i === 0) await checkStops(run);
    } finally {
      await close(run);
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
  if ([".codex", ".local"].some((root) => existsSync(join(homedir(), root, "bin", "codex.exe")))) {
    console.log("Skipping Codex mock test: a user CLI takes precedence over PATH");
    return;
  }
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
