import { existsSync, readFileSync } from "node:fs";
import { ControlCommand, type ControlClient, withControlledSumatra } from "../../tests/control";
import { cmdId, pollUntil } from "../../tests/util";
import { activateTestFrame, sendCommandSync, waitForFrame } from "../../tests/win-automation";
import {
  enumChildWindows,
  ES_MULTILINE,
  getClassName,
  getControlText,
  getFocusedHwnd,
  getWindowLong,
  getWindowPid,
  getWindowRect,
  GWL_STYLE,
  isWindowEnabled,
  isWindowVisible,
  sendMessage,
  WM_CHAR,
} from "../../tests/winapi";
import { formatValue, missingValue, summarizeValues } from "./performance-common";
import { openQpcClock, qpcMilliseconds, readQpc } from "./process-performance-sampler";

type Provider = "codex" | "api";
type Stamp = "spawn" | "connected" | "home" | "pdf" | "command" | "returned" | "input" | "dom";
type Span = { name: string; from: string; to: string; ms: number };
type BrowserEntry = { name: string; start: number; end: number; duration: number };
type BrowserTiming = {
  navigation: { responseStart: number; responseEnd: number; interactive: number; domReady: number; load: number };
  marks: BrowserEntry[];
  resources: BrowserEntry[];
  paint: BrowserEntry[];
  math: boolean;
};

export type StartupTrial = {
  provider: Provider;
  pair: number;
  order: number;
  ticks: Partial<Record<Stamp, string>>;
  pid?: number;
  focusedOnInput?: boolean;
  browser?: BrowserTiming;
  spans?: Span[];
  missing?: string[];
  error?: string;
  complete?: boolean;
};

type Launch = { appdata: string; log: string; env: Record<string, string | undefined> };

const inputProbe = 0x78; // x
const eraseProbe = 0x08; // backspace
const pollMs = 10;
const timeoutMs = 45_000;

export async function chatFrame(pid: number, frameClass: string) {
  const frame = await waitForFrame(pid);
  const rect = getWindowRect(frame);
  if (
    !frame ||
    getClassName(frame) !== frameClass ||
    getWindowPid(frame) !== pid ||
    rect.right <= rect.left ||
    rect.bottom <= rect.top
  )
    throw new Error("Invalid frame handle or rectangle");
  return frame;
}

async function readBrowser(client: ControlClient): Promise<BrowserTiming | null> {
  const [status, value] = await client.request(ControlCommand.TestAIChat, ["startup-web"]);
  if (status === 2) return null;
  if (status !== 0) throw new Error(String(value));
  return JSON.parse(String(value));
}

function visibleInput(frame: number): number {
  let input = 0;
  enumChildWindows(frame, (child) => {
    if (
      !isWindowVisible(child) ||
      !isWindowEnabled(child) ||
      getClassName(child) !== "Edit" ||
      !(getWindowLong(child, GWL_STYLE) & ES_MULTILINE)
    )
      return true;
    input = child;
    return false;
  });
  return input;
}

function readSpans(log: string, clock: ReturnType<typeof openQpcClock>): Span[] {
  const source = existsSync(log) ? readFileSync(log, "utf8") : "";
  return Array.from(source.matchAll(/^chat-startup ([\w-]+) (\d+) (\d+)\r?$/gm), ([, name, from, to]) => {
    const delta = readQpc(to!) - readQpc(from!);
    if (delta < 0n) throw new Error(`Non-monotonic Chat startup span: ${name}`);
    return { name: name!, from: from!, to: to!, ms: qpcMilliseconds(delta, clock.frequency) };
  });
}

function verifyStartupClocks(trial: StartupTrial) {
  const order: Stamp[] = ["spawn", "connected", "home", "pdf", "command", "returned"];
  const common = order.map((stage) => readQpc(trial.ticks[stage]!));
  for (const end of ["input", "dom"] as const) {
    const qpc = [...common, readQpc(trial.ticks[end]!)];
    if (qpc.some((tick, index) => index > 0 && tick < qpc[index - 1]!))
      throw new Error(`Non-monotonic harness clock through ${end}`);
  }
  const { responseStart, responseEnd, interactive, domReady, load } = trial.browser!.navigation;
  const navigation = [responseStart, responseEnd, interactive, domReady, load];
  if (navigation.some((tick, i) => !Number.isFinite(tick) || tick < (navigation[i - 1] ?? 0)))
    throw new Error("Non-monotonic browser navigation clock");
}

export async function measureChatStartup(options: {
  exe: string;
  cwd: string;
  frameClass: string;
  repetitions: number;
  clock: ReturnType<typeof openQpcClock>;
  commands: Record<Provider, { command: string }>;
  configure: (provider: Provider, name: string) => Launch;
  openFixture: (client: ControlClient, frame: number) => Promise<void>;
  trials: StartupTrial[];
  update: (stage: string) => void;
}) {
  const { exe, cwd, frameClass, repetitions, clock, commands, configure, openFixture, trials, update } = options;
  for (let pair = 1; pair <= repetitions; pair++) {
    const providers: Provider[] = pair % 2 ? ["codex", "api"] : ["api", "codex"];
    for (const provider of providers) {
      const trial: StartupTrial = { provider, pair, order: trials.length + 1, ticks: {} };
      trials.push(trial);
      const prefix = `${provider}-startup-${pair}`;
      const mark = (name: Stamp) => {
        trial.ticks[name] = clock.ticks().toString();
      };
      const { appdata, log, env } = configure(provider, prefix);
      update(`${prefix}: start`);
      try {
        await withControlledSumatra(
          exe,
          async (client, proc) => {
            mark("connected");
            trial.pid = proc.pid;
            const frame = await chatFrame(proc.pid, frameClass);
            await client.waitForHomePainted();
            mark("home");
            await client.setNotificationsEnabled(false);
            await openFixture(client, frame);
            mark("pdf");
            const [status, doc] = await client.request(ControlCommand.TestCurrentPdf);
            if (status !== 0 || !/^engine=enginePdfium\b/.test(String(doc))) throw new Error(`Expected PDFium: ${doc}`);
            await activateTestFrame(client);
            const command = cmdId(commands[provider].command);
            update(`${prefix}: open Chat`);
            mark("command");
            sendCommandSync(frame, command);
            mark("returned");

            const pending = await Promise.allSettled([
              (async () => {
                const input = await pollUntil(() => visibleInput(frame), Boolean, { intervalMs: pollMs, timeoutMs });
                trial.focusedOnInput = getFocusedHwnd(frame) === input;
                if (getControlText(input)) throw new Error("Expected empty draft before probing the edit control");
                sendMessage(input, WM_CHAR, inputProbe, 0);
                if (getControlText(input) !== String.fromCharCode(inputProbe))
                  throw new Error("Visible Chat edit did not accept the probe character");
                mark("input");
                sendMessage(input, WM_CHAR, eraseProbe, 0);
                if (getControlText(input)) throw new Error("Could not restore the empty Chat draft");
              })(),
              (async () => {
                const timing = await pollUntil(() => readBrowser(client), Boolean, { intervalMs: pollMs, timeoutMs });
                mark("dom");
                trial.browser = timing!;
              })(),
            ]);
            for (const result of pending) {
              if (result.status === "rejected") throw result.reason;
            }
          },
          ["-appdata", appdata, "-log-to-file", log, "-window-pos", "1100x800@0x0"],
          { cwd, env, beforeSpawn: () => mark("spawn") },
        );
        verifyStartupClocks(trial);
        trial.complete = true;
      } catch (error) {
        trial.error = String(error);
      } finally {
        trial.spans = readSpans(log, clock);
        const native = new Set(trial.spans.map((s) => s.name));
        const browser = new Set(trial.browser?.marks.map((s) => s.name));
        const missingNative = [
          "panel-command",
          "provider-detection",
          "history-read",
          "model-catalog",
          "model-settings",
          "permission-settings",
          "webview-host-setup",
          "webview-controller-request",
          "webview-controller-callback",
          "webview-controller-ready",
          "webview-navigation-start",
          "webview-navigation-complete",
          "html-build",
        ].filter((stage) => !native.has(stage));
        if (!native.has("webview-env-ready") && !native.has("webview-env-reused"))
          missingNative.push("webview-env-ready");
        if (provider === "codex" && !native.has("codex-model-received")) missingNative.push("codex-model-received");
        trial.missing = missingNative.concat(
          [
            "head",
            "markdown-loaded",
            "extensions-loaded",
            "css-loaded",
            "inline-start",
            "markdown-initialized",
            "math-configured",
            "inline-ready",
          ]
            .filter((stage) => !browser.has(stage))
            .map((stage) => `browser:${stage}`),
        );
        if (trial.browser && !trial.browser.math) trial.missing.push("browser:math capability");
        for (const asset of ["markdown-it.min.js", "chat-markdown.min.js", "chat-math.min.css"]) {
          if (!trial.browser?.resources.some((r) => r.name === asset)) trial.missing.push(`resource:${asset}`);
        }
        update(`${prefix}: ${trial.complete ? "done" : "incomplete"}`);
      }
      // Let the preceding WebView2 process tree exit. OS caches remain shared.
      if (trial.order < repetitions * 2) await Bun.sleep(1000);
    }
  }
}

export function startupSummary(trials: StartupTrial[], frequency: number) {
  const pairs = [
    ["起動要求 → Home", "spawn", "home"],
    ["起動要求 → PDF描画待ち完了", "spawn", "pdf"],
    ["起動要求 → 入力確認", "spawn", "input"],
    ["起動要求 → DOM確認", "spawn", "dom"],
    ["コマンド往復", "command", "returned"],
    ["コマンド → 入力確認", "command", "input"],
    ["コマンド → DOM確認", "command", "dom"],
  ] as const;
  const duration = (t: StartupTrial, from: Stamp, to: Stamp) => {
    const first = t.ticks[from],
      last = t.ticks[to];
    return first && last ? qpcMilliseconds(readQpc(last) - readQpc(first), frequency) : undefined;
  };
  const lines = [
    "## AI Chat cold startup",
    "",
    "Time in ms. Each row starts a fresh app. Provider order alternates by pair.",
    "",
    "| Order | Pair | Provider | " +
      pairs.map((p) => p[0]).join(" | ") +
      " | Input focused | Result | Missing markers |",
    "|---:|---:|---|---:" + "|---:".repeat(pairs.length - 1) + "|---|---|---|",
  ];
  for (const t of trials) {
    const parts = pairs.map(([, from, to]) => formatValue(duration(t, from, to)));
    const focus = t.focusedOnInput === undefined ? missingValue : t.focusedOnInput ? "yes" : "no";
    lines.push(
      `| ${t.order} | ${t.pair} | ${t.provider} | ${parts.join(" | ")} | ${focus} | ${t.complete ? "OK" : "Incomplete"} | ${t.missing?.length ?? missingValue} |`,
    );
  }

  const groups = (["codex", "api"] as const).map((provider) =>
    trials.filter((t) => t.provider === provider && t.complete),
  );
  const stats = (group: StartupTrial[], observe: (t: StartupTrial) => number | undefined) => {
    const values = group.map(observe).filter((n): n is number => n !== undefined);
    const summary = summarizeValues(values);
    return summary
      ? `${formatValue(summary.median)} [${formatValue(summary.min)}–${formatValue(summary.max)}], n=${summary.count}`
      : missingValue;
  };
  const add = (name: string, observe: (t: StartupTrial) => number | undefined) =>
    lines.push(`| ${name} | ${groups.map((group) => stats(group, observe)).join(" | ")} |`);
  const span = (t: StartupTrial, name: string) =>
    t.spans?.find((s) => s.name === name && t.ticks.command && readQpc(s.from) >= readQpc(t.ticks.command));
  const markPair = (t: StartupTrial, from: string, to: string) => {
    const a = span(t, from),
      b = span(t, to);
    return a && b ? qpcMilliseconds(readQpc(b.from) - readQpc(a.from), frequency) : undefined;
  };
  const phaseHeader = "| Phase (ms, median and range) | Codex mock | Loopback API |";
  lines.push("", "### Native QPC", "", phaseHeader, "|---|---:|---:|");
  for (const position of [1, 2]) {
    add(`Command to DOM · pair position ${position}`, (t) =>
      ((t.order - 1) % 2) + 1 === position ? duration(t, "command", "dom") : undefined,
    );
  }
  for (const name of [
    "panel-command",
    "chat-availability",
    "provider-detection",
    "history-read",
    "codex-executable-search",
    "model-catalog",
    "codex-process-create",
    "codex-model-protocol",
    "model-settings",
    "permission-settings",
    "webview-host-setup",
    "html-build",
  ]) {
    add(name, (t) => span(t, name)?.ms);
  }
  add(
    "Codex executable search before opening Chat",
    (t) =>
      t.spans?.find(
        (s) => s.name === "codex-executable-search" && t.ticks.command && readQpc(s.from) < readQpc(t.ticks.command),
      )?.ms,
  );
  add("WebView2 environment request to ready", (t) => markPair(t, "webview-env-request", "webview-env-ready"));
  add("WebView2 controller submit", (t) =>
    markPair(t, "webview-controller-request", "webview-controller-submit-return"),
  );
  add("WebView2 controller wait after submit", (t) =>
    markPair(t, "webview-controller-submit-return", "webview-controller-callback"),
  );
  add("WebView2 controller callback to host ready", (t) =>
    markPair(t, "webview-controller-callback", "webview-controller-ready"),
  );
  add("Navigation start to host completion", (t) =>
    markPair(t, "webview-navigation-start", "webview-navigation-complete"),
  );
  lines.push("", "### Browser Navigation Timing", "", phaseHeader, "|---|---:|---:|");
  for (const name of ["markdown-it.min.js", "chat-markdown.min.js", "chat-math.min.css"]) {
    add(`Browser resource · ${name}`, (t) => t.browser?.resources.find((entry) => entry.name === name)?.duration);
  }
  const browserMark = (t: StartupTrial, name: string) => t.browser?.marks.find((mark) => mark.name === name)?.start;
  const browserPhase = (t: StartupTrial, from: string, to: string) => {
    const first = browserMark(t, from),
      last = browserMark(t, to);
    return first !== undefined && last !== undefined ? last - first : undefined;
  };
  add("Browser navigation to HTML response end", (t) => t.browser?.navigation.responseEnd);
  add("Browser inline JavaScript initialization", (t) => browserPhase(t, "inline-start", "inline-ready"));
  add("Browser math configuration", (t) => browserPhase(t, "markdown-initialized", "math-configured"));
  add("Browser navigation to CSS load", (t) => browserMark(t, "css-loaded"));
  add("Browser navigation to DOMContentLoaded end", (t) => t.browser?.navigation.domReady);
  add("Browser navigation to load end", (t) => t.browser?.navigation.load);
  lines.push(
    "",
    "Native and browser timings have separate clock origins. Parent spans can include child spans.",
    "Input measures acceptance of a synthetic character in a visible, enabled edit. Focus is recorded separately.",
  );
  return lines.join("\n");
}
