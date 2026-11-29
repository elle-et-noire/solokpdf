import { homedir } from "node:os";
import { existsSync, mkdirSync, writeFileSync } from "node:fs";
import { delimiter, join } from "node:path";
import { ControlCommand, withControlledSumatra } from "./control.ts";
import { cmdId, EXE, pollUntil, ROOT, runStandalone, tmpPath, USE_NG, vcvarsPath, writeAppdata } from "./util.ts";
import { FRAME_CLASS, sendCommandSync } from "./win-automation.ts";
import { enumChildWindows, getClassName, isWindowVisible, waitForTopWindow } from "./winapi.ts";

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
  const catalog = (slug: string) =>
    JSON.stringify({
      models: [
        { slug: "hidden-model", visibility: "hide" },
        { visibility: "list", slug },
        { slug, visibility: "list" },
      ],
    });
  writeFileSync(cache, catalog("gpt-6.1-sol"));
  const appdata = writeAppdata("codex-provider-settings", "CodexBuild [\n Model = gpt-6.1-sol\n]\n");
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
        ["model", "gpt-6.1-sol"],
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
      if (!String(refreshed[1]).includes("fresh-catalog-model")) failures.push(`refresh: ${refreshed[1]}`);
    },
    ["-appdata", appdata, join(ROOT, "ext/a-zlib/zlib.3.pdf")],
    // Windows names it Path; a second PATH key would be ignored, keeping the mock off PATH.
    { env: { ...withoutPath, PATH: dir + delimiter + process.env.PATH, CODEX_HOME: dir } },
  );
  if (failures.length) throw new Error(failures.join("\n"));
}

if (import.meta.main) await runStandalone(testit);
