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
import { openQpcClock, qpcMilliseconds, readQpc } from "./process-performance-sampler";

type Provider = "codex" | "api";
type Stamp = "spawn" | "connected" | "home" | "pdf" | "command" | "returned" | "input" | "dom";
type Span = { name: string; from: string; to: string; ms: number };
type BrowserEntry = { name: string; start: number; end: number; duration: number; external: boolean };
type BrowserTiming = {
  url: string;
  navigation: Record<
    | "fetchStart"
    | "domainLookupStart"
    | "domainLookupEnd"
    | "connectStart"
    | "connectEnd"
    | "secureConnectionStart"
    | "requestStart"
    | "responseStart"
    | "responseEnd"
    | "interactive"
    | "domReady"
    | "load",
    number
  >;
  marks: BrowserEntry[];
  resources: BrowserEntry[];
  paint: BrowserEntry[];
  math: boolean;
};

const hosts = { A: "https://sumatrapdf.chat/", B: "https://solokpdf.localhost/" } as const;
type HostCase = keyof typeof hosts;
const assets = ["markdown-it.min.js", "chat-markdown.min.js", "chat-math.min.css"];
const requestStages = [
  "entered",
  "uriStart",
  "uriRead",
  "parsed",
  "createStart",
  "created",
  "putStart",
  "putEnd",
] as const;
type Resource = {
  name: string;
  status: number;
  bytes: number;
  hresult: number;
  ticks: Record<(typeof requestStages)[number], string>;
};
export type HostCheck = {
  ready: boolean;
  markdown: boolean;
  math: boolean;
  font: boolean;
  theme: boolean;
  background: string;
  external: boolean;
  citation: string;
  citationOpened?: boolean;
};

export type StartupTrial = {
  provider: Provider;
  hostCase?: HostCase;
  pair: number;
  order: number;
  ticks: Partial<Record<Stamp, string>>;
  pid?: number;
  focusedOnInput?: boolean;
  browser?: BrowserTiming;
  spans?: Span[];
  resources?: Resource[];
  runtime?: string;
  hostCheck?: HostCheck;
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

function readSpans(source: string, clock: ReturnType<typeof openQpcClock>): Span[] {
  return Array.from(source.matchAll(/^chat-startup ([\w-]+) (\d+) (\d+)\r?$/gm), ([, name, from, to]) => {
    const delta = readQpc(to!) - readQpc(from!);
    if (delta < 0n) throw new Error(`Non-monotonic Chat startup span: ${name}`);
    return { name: name!, from: from!, to: to!, ms: qpcMilliseconds(delta, clock.frequency) };
  });
}

function readResources(source: string): Resource[] {
  const pattern = /^chat-host-resource ([\w.-]+) (\d+) (\d+) (-?\d+) ((?:\d+ ){7}\d+)\r?$/gm;
  return Array.from(source.matchAll(pattern), ([, name, status, bytes, hresult, stamps]) => {
    const values = stamps!.split(" ");
    const ticks = Object.fromEntries(requestStages.map((stage, i) => [stage, values[i]!])) as Resource["ticks"];
    return { name: name!, status: Number(status), bytes: Number(bytes), hresult: Number(hresult), ticks };
  });
}

function startupSpan(trial: StartupTrial, name: string) {
  const command = trial.ticks.command;
  return trial.spans?.find((span) => span.name === name && command && readQpc(span.from) >= readQpc(command));
}

function verifyHostResources(trial: StartupTrial) {
  const expected = ["index.html", ...assets];
  const resources = trial.resources!;
  for (const r of resources) {
    const local = expected.includes(r.name) && r.status === 200 && r.bytes > 0;
    const favicon = r.name === "favicon.ico" && r.status === 404 && r.bytes === 0;
    if ((!local && !favicon) || r.hresult < 0)
      throw new Error(`Unexpected resource: ${r.name} HTTP ${r.status} HRESULT ${r.hresult}`);
    const qpc = requestStages.map((stage) => readQpc(r.ticks[stage]));
    if (qpc.some((tick, i) => tick <= 0n || (i > 0 && tick < qpc[i - 1]!)))
      throw new Error(`Missing or non-monotonic resource stamps: ${r.name}`);
  }
  for (const name of expected) {
    if (!resources.some((r) => r.name === name)) throw new Error(`Missing local resource response: ${name}`);
  }
  const index = resources.find((r) => r.name === "index.html")!;
  const timeline = [
    startupSpan(trial, "webview-navigate")?.from,
    startupSpan(trial, "webview-navigation-starting")?.from,
    index.ticks.entered,
    index.ticks.parsed,
    startupSpan(trial, "html-response-body")?.from,
    startupSpan(trial, "html-build")?.from,
    startupSpan(trial, "html-build")?.to,
    startupSpan(trial, "html-response-body")?.to,
    index.ticks.createStart,
    index.ticks.putEnd,
    startupSpan(trial, "webview-navigation-completed")?.from,
  ];
  if (timeline.some((tick, i) => !tick || (i > 0 && readQpc(tick) < readQpc(timeline[i - 1]!))))
    throw new Error("Missing or non-monotonic native navigation stamps");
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
  verifyHost?: (client: ControlClient, frame: number, trial: StartupTrial) => Promise<void>;
  trials: StartupTrial[];
  update: (stage: string) => void;
}) {
  const { exe, cwd, frameClass, repetitions, clock, commands, configure, openFixture, verifyHost, trials, update } =
    options;
  for (let pair = 1; pair <= repetitions; pair++) {
    const cases: { provider: Provider; hostCase?: HostCase }[] = verifyHost
      ? [
          { provider: "api", hostCase: "A" },
          { provider: "api", hostCase: "B" },
        ]
      : [{ provider: "codex" }, { provider: "api" }];
    if (pair % 2 === 0) cases.reverse();
    for (const { provider, hostCase } of cases) {
      const trial: StartupTrial = { provider, hostCase, pair, order: trials.length + 1, ticks: {} };
      trials.push(trial);
      const prefix = `${hostCase ?? provider}-startup-${pair}`;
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
            if (hostCase && verifyHost) {
              if (
                trial.browser?.url !== `${hosts[hostCase]}index.html` ||
                trial.browser.resources.some((r) => r.external)
              )
                throw new Error("Unexpected page URL or external browser resource");
              const [status, version] = await client.request(ControlCommand.TestAIChat, ["startup-version"]);
              if (status !== 0 || !version) throw new Error(`WebView2 version unavailable: ${version}`);
              trial.runtime = String(version);
              update(`${prefix}: verify rendering and citation`);
              await verifyHost(client, frame, trial);
            }
          },
          ["-appdata", appdata, "-log-to-file", log, "-window-pos", "1100x800@0x0"],
          { cwd, env: { ...env, SOLOKPDF_CHAT_HOST_CASE: hostCase }, beforeSpawn: () => mark("spawn") },
        );
        verifyStartupClocks(trial);
        trial.complete = true;
      } catch (error) {
        trial.error = String(error);
      } finally {
        const source = existsSync(log) ? readFileSync(log, "utf8") : "";
        try {
          if (hostCase) trial.resources = readResources(source);
          trial.spans = readSpans(source, clock);
        } catch (error) {
          trial.error ??= String(error);
          trial.complete = false;
        }
        const native = new Set(trial.spans?.map((s) => s.name));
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
        if (hostCase) {
          for (const stage of ["webview-navigate", "webview-navigate-return", "webview-dom-received"]) {
            if (!native.has(stage)) missingNative.push(stage);
          }
        }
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
        for (const asset of assets) {
          if (!trial.browser?.resources.some((r) => r.name === asset)) trial.missing.push(`resource:${asset}`);
        }
        if (hostCase && trial.complete) {
          try {
            verifyHostResources(trial);
            const required = trial.missing.filter((marker) => marker !== "browser:css-loaded");
            if (required.length) throw new Error(`Missing markers: ${required.join(", ")}`);
          } catch (error) {
            trial.error = String(error);
            trial.complete = false;
          }
        }
        update(`${prefix}: ${trial.complete ? "done" : "incomplete"}`);
      }
      // Let the preceding WebView2 process tree exit. OS caches remain shared.
      if (trial.order < repetitions * 2) await Bun.sleep(1000);
    }
  }
}

export function startupSummary(trials: StartupTrial[], frequency: number, compareHosts: boolean) {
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
  const fmt = (n: number | undefined) => n?.toFixed(2) ?? "—";
  const lines = [
    "## AI Chat cold startup",
    "",
    compareHosts
      ? `Loopback API · A: ${hosts.A} · B: ${hosts.B}. AB/BA alternates by pair. Order 1 is the first trial on this runner.`
      : "Time in ms. Each row starts a fresh app. Provider order alternates by pair.",
    "",
    "| Order | Pair | Series | " + pairs.map((p) => p[0]).join(" | ") + " | Input focused | Result | Missing markers |",
    "|---:|---:|---|---:" + "|---:".repeat(pairs.length - 1) + "|---|---|---|",
  ];
  for (const t of trials) {
    const parts = pairs.map(([, from, to]) => fmt(duration(t, from, to)));
    const focus = t.focusedOnInput === undefined ? "—" : t.focusedOnInput ? "yes" : "no";
    lines.push(
      `| ${t.order} | ${t.pair} | ${t.hostCase ?? t.provider} | ${parts.join(" | ")} | ${focus} | ${t.complete ? "OK" : "Incomplete"} | ${t.missing?.length ?? "—"} |`,
    );
  }

  const series = compareHosts ? ["A", "B"] : ["codex", "api"];
  const groups = series.map((key) => trials.filter((t) => (t.hostCase ?? t.provider) === key && t.complete));
  const stats = (group: StartupTrial[], observe: (t: StartupTrial) => number | undefined) => {
    const ns = group
      .map(observe)
      .filter((n): n is number => n !== undefined)
      .sort((a, b) => a - b);
    const size = ns.length;
    const middle = size >> 1;
    if (!size) return "—";
    const median = size % 2 ? ns[middle]! : (ns[middle - 1]! + ns[middle]!) / 2;
    return `${fmt(median)} [${fmt(ns[0])}–${fmt(ns.at(-1))}], n=${size}`;
  };
  const add = (name: string, observe: (t: StartupTrial) => number | undefined) =>
    lines.push(`| ${name} | ${groups.map((group) => stats(group, observe)).join(" | ")} |`);
  const markPair = (t: StartupTrial, from: string, to: string) => {
    const a = startupSpan(t, from),
      b = startupSpan(t, to);
    return a && b ? qpcMilliseconds(readQpc(b.from) - readQpc(a.from), frequency) : undefined;
  };
  const htmlWait = (t: StartupTrial) => {
    const start = startupSpan(t, "webview-navigation-starting")?.from;
    const end = t.resources?.find((r) => r.name === "index.html")?.ticks.entered;
    return start && end ? qpcMilliseconds(readQpc(end) - readQpc(start), frequency) : undefined;
  };
  const phaseHeader = `| Phase (ms, median and range) | ${series.join(" | ")} |`;
  if (compareHosts) {
    lines.push("", `WebView2 runtime: ${[...new Set(trials.flatMap((t) => t.runtime ?? []))].join(", ") || "—"}`);
    lines.push(
      "",
      "| Order | Series | NavigationStarting to HTML request (ms) | Rendering and PDF citation |",
      "|---:|---|---:|---|",
    );
    for (const t of trials) {
      lines.push(
        `| ${t.order} | ${t.hostCase} | ${fmt(htmlWait(t))} | ${t.hostCheck?.citationOpened ? "OK" : "Incomplete"} |`,
      );
    }
  }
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
    add(name, (t) => startupSpan(t, name)?.ms);
  }
  add(
    "Codex executable search before opening Chat",
    (t) =>
      t.spans?.find(
        (s) => s.name === "codex-executable-search" && t.ticks.command && readQpc(s.from) < readQpc(t.ticks.command),
      )?.ms,
  );
  add("WebView2 environment submit", (t) => markPair(t, "webview-env-request", "webview-env-submit-return"));
  add("WebView2 environment wait after submit", (t) => markPair(t, "webview-env-submit-return", "webview-env-ready"));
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
  if (compareHosts) {
    add("Complete HTML response body generation", (t) => startupSpan(t, "html-response-body")?.ms);
    add("Navigate to NavigationStarting", (t) => markPair(t, "webview-navigate", "webview-navigation-starting"));
    add("Navigate to NavigationCompleted", (t) => markPair(t, "webview-navigate", "webview-navigation-completed"));
    add("Navigate to native DOM notification", (t) => markPair(t, "webview-navigate", "webview-dom-received"));
    add("NavigationStarting to HTML request", htmlWait);
    add("NavigationStarting to HTML request · first per host", (t) => (t.pair === 1 ? htmlWait(t) : undefined));
    add("NavigationStarting to HTML request · subsequent", (t) => (t.pair > 1 ? htmlWait(t) : undefined));
    for (const position of [1, 2]) {
      add(`NavigationStarting to HTML request · pair position ${position}`, (t) =>
        ((t.order - 1) % 2) + 1 === position ? htmlWait(t) : undefined,
      );
    }
    for (const [from, to] of [
      ["uriStart", "uriRead"],
      ["uriRead", "parsed"],
      ["createStart", "created"],
      ["putStart", "putEnd"],
      ["entered", "putEnd"],
    ] as const) {
      add(`HTML request · ${from} to ${to}`, (t) => {
        const r = t.resources?.find((r) => r.name === "index.html");
        return r ? qpcMilliseconds(readQpc(r.ticks[to]) - readQpc(r.ticks[from]), frequency) : undefined;
      });
    }
  }
  lines.push("", "### Browser Navigation Timing", "", phaseHeader, "|---|---:|---:|");
  if (compareHosts) {
    for (const name of [
      "fetchStart",
      "domainLookupStart",
      "domainLookupEnd",
      "connectStart",
      "connectEnd",
      "requestStart",
      "responseStart",
    ] as const) {
      add(name, (t) => t.browser?.navigation[name]);
    }
    add("HTML responseStart to responseEnd", (t) => {
      const navigation = t.browser?.navigation;
      return navigation ? navigation.responseEnd - navigation.responseStart : undefined;
    });
  }
  for (const name of assets) {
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
