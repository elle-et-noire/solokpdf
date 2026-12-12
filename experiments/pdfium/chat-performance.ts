import { createHash } from "node:crypto";
import {
  copyFileSync,
  existsSync,
  mkdirSync,
  readFileSync,
  readdirSync,
  renameSync,
  statSync,
  writeFileSync,
} from "node:fs";
import { release } from "node:os";
import { join, relative, resolve } from "node:path";
import { serveChatFixture } from "../../tests/ai-chat-page-text";
import {
  chatPdfOption,
  chatPdfRange,
  chatPdfRows,
  removeChatPdf,
  selectChatSession,
  toggleChatPdfOption,
} from "../../tests/ai-chat-ui";
import { buildCodexMock, chatEdit, findChatPanel } from "../../tests/codex-provider";
import { ControlCommand, type ControlClient, withControlledSumatra } from "../../tests/control";
import { APP_NAME, EXE, SETTINGS_FILE, assemblePdf, cmdId, pollUntil } from "../../tests/util";
import { FRAME_CLASS, sendCommandSync } from "../../tests/win-automation";
import {
  isWindowVisible,
  processEntries,
  sendCopyDataW,
  sendText,
  setProcessDpiAware,
  waitForProcessExit,
  windowResponds,
} from "../../tests/winapi";
import {
  chatFrame,
  measureChatStartup,
  startupSummary,
  type HostCheck,
  type StartupTrial,
} from "./chat-startup-performance";
import {
  openQpcClock,
  qpcMilliseconds,
  readQpc,
  sampleInterval,
  settleDelays,
  settleTarget,
  type ProcessSample,
  type ProcessSampler,
  withProcessSampler,
} from "./process-performance-sampler";

const repetitions = 5;
const sampleMs = 10;
const pollMs = 20;
const timeoutMs = 12_000;
const coldTimeoutMs = 45_000;
const frameClass = "SOLOK_PDF_FRAME";
const ddeOpen = 0x44646557;
const pages = 4;
const imageSide = 512;
const textMarker = "Solok chat fixture page";
const apiAnswer = "loopback fixture answer";
const fixtureName = "generated.pdf";
const cases = {
  codex: { command: "CmdAIChatWithOpenAICodex", backend: 2 },
  api: { command: "CmdAIChatWithCustomAPI", backend: 4 },
} as const;
type Provider = keyof typeof cases;

function pdfFixture() {
  const raster = Buffer.alloc(imageSide * imageSide * 3);
  for (let i = 0; i < raster.length; i++) raster[i] = ((i >> 4) ^ (i * 29)) & 255;
  const objects = [
    "<< /Type /Catalog /Pages 2 0 R >>",
    "",
    "<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>",
    `<< /Type /XObject /Subtype /Image /Width ${imageSide} /Height ${imageSide} /ColorSpace /DeviceRGB /BitsPerComponent 8 /Length ${raster.length} >>\nstream\n${raster.toString("latin1")}\nendstream`,
  ];
  const kids: string[] = [];
  for (let page = 1; page <= pages; page++) {
    const obj = objects.length + 1;
    kids.push(`${obj} 0 R`);
    const lines = Array.from({ length: 28 }, (_, i) => `(${textMarker} ${page} line ${i + 1}) Tj T*`);
    const content = `q 190 0 0 190 60 25 cm /Im Do Q\nBT /F1 12 Tf 18 TL 60 720 Td ${lines.join(" ")} ET`;
    objects.push(
      `<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] /Resources << /Font << /F1 3 0 R >> /XObject << /Im 4 0 R >> >> /Contents ${obj + 1} 0 R >>`,
      `<< /Length ${content.length} >>\nstream\n${content}\nendstream`,
    );
  }
  objects[1] = `<< /Type /Pages /Kids [${kids.join(" ")}] /Count ${kids.length} >>`;
  return Buffer.from(assemblePdf(objects), "latin1");
}

const histories = [
  { id: "12120000-0000-4000-8000-000000000001", title: "Generated working", turns: 2 },
  { id: "12120000-0000-4000-8000-000000000002", title: "Generated replay", turns: 24 },
] as const;
const historyStore = "AIChatConversations";
const historyAnswer = (i: number) => `Generated history answer ${i}`;

function seedHistories(appdata: string, provider: Provider) {
  const dir = join(appdata, historyStore);
  mkdirSync(dir, { recursive: true });
  for (const { id, title, turns } of histories) {
    const cwd = join(dir, id);
    mkdirSync(cwd);
    const events = Array.from({ length: turns }, (_, i) => [
      { kind: "user", text: `Generated history question ${i + 1}`, details: "" },
      { kind: "text", text: historyAnswer(i + 1), details: "" },
      { kind: "flush", text: "", details: "" },
    ]).flat();
    writeFileSync(join(dir, `${id}.json`), JSON.stringify({ provider: cases[provider].backend, title, cwd, events }));
  }
}

function appEnvironment() {
  const osKeys = new Set(["systemroot", "windir", "comspec", "path", "userprofile", "localappdata", "appdata"]);
  return Object.fromEntries(Object.entries(process.env).filter(([key]) => osKeys.has(key.toLowerCase())));
}

async function until<T>(action: () => T | Promise<T>, done: (v: T) => boolean, label: string, limit = timeoutMs) {
  return pollUntil(action, done, { intervalMs: pollMs, timeoutMs: limit, error: label });
}

function readText(path: string): string {
  try {
    return readFileSync(path, "utf8");
  } catch (error) {
    if ((error as NodeJS.ErrnoException).code !== "ENOENT") throw error;
    return "";
  }
}

function sha(data: Buffer) {
  return createHash("sha256").update(data).digest("hex");
}

function fileState(root: string, docs: string, temp: string, appdata: string) {
  const dirs = (path: string) => readdirSync(path, { withFileTypes: true });
  const files: { path: string; bytes: number }[] = [];
  const temporaryDirs: string[] = [];
  function add(path: string) {
    try {
      files.push({ path: relative(root, path), bytes: statSync(path).size });
    } catch (error) {
      if ((error as NodeJS.ErrnoException).code !== "ENOENT") throw error;
    }
  }
  function addDirectory(path: string) {
    try {
      for (const entry of dirs(path)) {
        if (entry.isFile()) add(join(path, entry.name));
      }
      temporaryDirs.push(relative(root, path));
    } catch (error) {
      if ((error as NodeJS.ErrnoException).code !== "ENOENT") throw error;
    }
  }
  for (const entry of dirs(docs)) {
    if (entry.isFile() && entry.name.startsWith(".solok-chat-")) add(join(docs, entry.name));
  }
  for (const entry of dirs(temp)) {
    if (entry.isDirectory() && entry.name.startsWith("SolokPDF-chat-")) addDirectory(join(temp, entry.name));
  }
  const store = join(appdata, historyStore);
  let historyBytes = 0;
  for (const entry of dirs(store)) {
    const path = join(store, entry.name);
    if (entry.isFile() && entry.name.endsWith(".json")) historyBytes += statSync(path).size;
    if (!entry.isDirectory()) continue;
    for (const child of dirs(path)) {
      if (child.isDirectory() && child.name.startsWith("pdf-text-")) addDirectory(join(path, child.name));
    }
  }
  return {
    files,
    temporaryDirs,
    count: files.length,
    bytes: files.reduce((sum, file) => sum + file.bytes, 0),
    historyBytes,
  };
}

type Transcript = { idle: boolean; users: number; assistants: number; last: string };
async function transcript(client: ControlClient): Promise<Transcript | null> {
  const [status, state] = await client.request(ControlCommand.TestAIChat, ["perf-transcript"]);
  if (status === 0) return JSON.parse(String(state));
  if (status === 2) return null;
  throw new Error(`Transcript probe failed: ${state}`);
}

function profileSpans(log: string, since: bigint, ms: (delta: bigint) => number) {
  return Array.from(log.matchAll(/^chat-perf ([\w-]+) (\d+) (\d+)\r?$/gm), ([, name, from, to]) => {
    const start = readQpc(from!);
    const end = readQpc(to!);
    if (end < start) throw new Error(`Non-monotonic Chat profile for ${name}`);
    return { name: name!, from: from!, to: to!, ms: ms(end - start) };
  }).filter((span) => readQpc(span.from) >= since);
}

type ProcessEntry = NonNullable<ReturnType<typeof processEntries>>[number];
type BackgroundSpan = ReturnType<typeof profileSpans>[number];
type Operation = { name: string; start: string; uiRoundTripMs?: number; observedMs?: number };
type Trial = {
  number: number;
  operations: Operation[];
  checkpoints: Checkpoint[];
  samples?: ProcessSample[];
  settled?: { delayMs: number; actualMs: number; sample: ProcessSample }[];
  spans?: BackgroundSpan[];
  mock: {
    mode: "normal" | "cancel";
    pid?: number;
    replyAt: string;
    replyMs: number;
    exitObservedMs?: number;
    cleanupObservedMs?: number;
  }[];
  success?: boolean;
};
type Checkpoint = ReturnType<typeof fileState> & { name: string; at: string; processes: ProcessEntry[] };
type Series = {
  provider: Provider;
  trials: Trial[];
  pid?: number;
  window?: number;
  childExit?: { observed: ProcessEntry[]; remaining: ProcessEntry[]; waitedMs: number };
};

function measureSummary(status: string, stage: string, results: Series[]) {
  const lines = [
    "# SolokPDF AI Chat performance",
    "",
    `Status: ${status} · ${stage}`,
    `SHA: ${process.env.GITHUB_SHA ?? "unknown"} · Windows Release x64 · requested sample interval: ${sampleMs} ms`,
    "",
    "Command round trips include transport. Completion times use the first observed state. Cold panel rows are single observations.",
    "Memory and Win32 resource counts are for SolokPDF. Process and temp-file lists come from checkpoints.",
    "",
  ];
  const stats = (ns: number[]) => {
    if (!ns.length) return "—";
    ns.sort((a, b) => a - b);
    const middle = ns.length >> 1;
    const median = ns.length % 2 ? ns[middle]! : (ns[middle - 1]! + ns[middle]!) / 2;
    return `${median.toFixed(2)} [${ns[0]!.toFixed(2)}–${ns.at(-1)!.toFixed(2)}]`;
  };
  for (const { provider, trials, childExit } of results) {
    const done = trials.filter((t) => t.success && t.number > 0);
    lines.push(`## ${provider} · ${done.length}/${repetitions}`, "");
    const allOps = trials.flatMap((t) => t.operations);
    const cold = allOps.find((op) => op.name === "cold-panel");
    if (cold?.observedMs !== undefined)
      lines.push(`Cold panel: ${cold.observedMs.toFixed(2)} ms (one observation)`, "");
    if (childExit) {
      lines.push(
        `Observed children still present after app exit: ${childExit.remaining.length}/${childExit.observed.length} at ${Math.round(childExit.waitedMs)} ms`,
        "",
      );
    }
    lines.push("| Operation | UI round trip (ms) | Observed completion (ms) |", "|---|---:|---:|");
    const ops = done.flatMap((t) => t.operations);
    for (const name of new Set(ops.map((op) => op.name))) {
      const rows = ops.filter((op) => op.name === name);
      const vals = (key: "uiRoundTripMs" | "observedMs") => rows.flatMap((op) => op[key] ?? []);
      lines.push(`| ${name} | ${stats(vals("uiRoundTripMs"))} | ${stats(vals("observedMs"))} |`);
    }
    lines.push("", "| Background span | ms, per observed span |", "|---|---:|");
    const spans = done.flatMap((t) => t.spans ?? []);
    for (const name of new Set(spans.map((span) => span.name)))
      lines.push(`| ${name} | ${stats(spans.filter((span) => span.name === name).map((span) => span.ms))} |`);
    for (const mode of ["normal", "cancel"] as const) {
      const replies = done.flatMap((t) => t.mock.filter((reply) => reply.mode === mode));
      if (!replies.length) continue;
      lines.push(`| Start to mock reply (${mode}) | ${stats(replies.map((r) => r.replyMs))} |`);
    }
    lines.push(
      "",
      "| Iteration | Observed peak PB / WS MiB | Peak GDI / USER / handles | +5s PB / WS MiB | +5s GDI / USER / handles | Observed attachment files / bytes peak | +5s files / observed children |",
      "|---:|---|---|---|---|---|---|",
    );
    const mib = 1024 * 1024;
    for (const t of done) {
      const peak = (key: keyof Omit<ProcessSample, "from" | "to">) => Math.max(...t.samples!.map((s) => s[key]));
      const end = t.settled!.at(-1)!.sample;
      const files = Math.max(...t.checkpoints.map((p) => p.count));
      const bytes = Math.max(...t.checkpoints.map((p) => p.bytes));
      const final = t.checkpoints.at(-1)!;
      lines.push(
        `| ${t.number} | ${(peak("privateBytes") / mib).toFixed(2)} / ${(peak("workingSetBytes") / mib).toFixed(2)} | ${peak("gdi")} / ${peak("user")} / ${peak("handles")} | ${(end.privateBytes / mib).toFixed(2)} / ${(end.workingSetBytes / mib).toFixed(2)} | ${end.gdi} / ${end.user} / ${end.handles} | ${files} / ${bytes} | ${final.count} / ${final.processes.length} |`,
      );
    }
    lines.push("");
  }
  return lines.join("\n");
}

async function main() {
  if (
    process.platform !== "win32" ||
    process.env.GITHUB_ACTIONS !== "true" ||
    process.env.GITHUB_EVENT_NAME !== "workflow_dispatch" ||
    process.env.RUNNER_ENVIRONMENT !== "github-hosted"
  )
    throw new Error("Use the manually dispatched GitHub-hosted Windows workflow");

  const out = resolve(process.argv[2] ?? "out/solok-perf/chat");
  const mode = process.argv[3] ?? "attachments";
  if (mode !== "attachments" && mode !== "startup") throw new Error(`Unknown Chat measurement mode: ${mode}`);
  const startupHosts = process.argv[4] ?? "providers";
  if (startupHosts !== "providers" && startupHosts !== "ab") throw new Error(`Unknown startup series: ${startupHosts}`);
  const compareHosts = startupHosts === "ab";
  if (compareHosts && (mode !== "startup" || process.env.CHAT_PERF_OUTBOUND_GUARD !== "1"))
    throw new Error("Host comparison requires startup and the workflow outbound guard");
  mkdirSync(out, { recursive: true });
  const root = join(out, "fixture");
  const docs = join(root, "pdf");
  const pdf = join(docs, fixtureName);
  const fixture = pdfFixture();
  const report = {
    status: "incomplete",
    mode,
    startupHosts,
    stage: "preflight",
    error: "",
    sha: process.env.GITHUB_SHA,
    run: process.env.GITHUB_RUN_ID,
    attempt: process.env.GITHUB_RUN_ATTEMPT,
    runner: process.env.ImageOS,
    imageVersion: process.env.ImageVersion,
    os: release(),
    exe: resolve(EXE),
    build: "Release x64",
    fixture: { pages, imageSide, bytes: fixture.length, sha256: sha(fixture) },
    histories,
    repetitions,
    sampleMs,
    pollMs,
    qpcFrequency: 0,
    series: [] as Series[],
    startup: [] as StartupTrial[],
  };
  function save() {
    const json = join(out, "results.json");
    writeFileSync(json + ".tmp", JSON.stringify(report, null, 2) + "\n");
    renameSync(json + ".tmp", json);
    const summary =
      mode === "startup"
        ? `# SolokPDF AI Chat startup\n\nStatus: ${report.status} · ${report.stage}\nSHA: ${report.sha ?? "unknown"}\n\n` +
          startupSummary(report.startup, report.qpcFrequency, compareHosts)
        : measureSummary(report.status, report.stage, report.series);
    writeFileSync(join(out, "summary.md"), summary + "\n");
  }
  let server: ReturnType<typeof serveChatFixture> | undefined;
  try {
    const expected = resolve("out/solokpdf-portable/SolokPDF.exe");
    if (
      APP_NAME !== "SolokPDF" ||
      FRAME_CLASS !== frameClass ||
      report.exe.toLowerCase() !== expected.toLowerCase() ||
      !existsSync(expected)
    )
      throw new Error(`Expected Release SolokPDF, resolved ${APP_NAME} ${report.exe} (${FRAME_CLASS})`);
    setProcessDpiAware();
    const clock = openQpcClock();
    report.qpcFrequency = clock.frequency;
    const ms = (delta: bigint) => qpcMilliseconds(delta, clock.frequency);
    const elapsed = (from: bigint) => ms(clock.ticks() - from);
    save();
    mkdirSync(docs, { recursive: true });
    writeFileSync(pdf, fixture);
    const home = join(root, "home");
    const mockBin = join(home, ".codex", "bin");
    if (!compareHosts && !buildCodexMock(mockBin)) throw new Error("Could not build the existing Codex fixture");
    let apiReply: bigint | undefined;
    server = serveChatFixture(async (req) => {
      if (new URL(req.url).pathname !== "/v1/chat/completions" || req.headers.has("authorization"))
        throw new Error("Unexpected fixture API request");
      const body = await req.text();
      if (!body.includes(textMarker)) throw new Error("Fixture API did not receive extracted PDF text");
      apiReply = clock.ticks();
      if (compareHosts) {
        const { messages } = JSON.parse(body) as { messages: { content: string }[] };
        const context = messages
          .at(-1)
          ?.content.split("\n")
          .find((line) => line.startsWith('{"documents":'));
        const pages = context ? (JSON.parse(context).pages as { page: number; source: string; text?: string }[]) : [];
        const source = pages.find((p) => p.page === 2 && p.text?.includes(`${textMarker} 2`))?.source;
        if (!source || !/^[\w.-]+$/.test(source))
          throw new Error("Fixture API did not receive a page 2 citation source");
        return `## Host comparison\n\n**Markdown** $x^2$\n\n:codex-file-citation{source="${source}"}`;
      }
      return apiAnswer;
    });

    async function openFixture(client: ControlClient, frame: number) {
      if (!sendCopyDataW(frame, ddeOpen, `[Open("${pdf}",0,1,0)]`)) throw new Error("Could not open the generated PDF");
      await until(
        () => client.request(ControlCommand.TestCurrentTab),
        ([status, tab]) => status === 0 && String(tab).toLowerCase().startsWith(`path=${pdf.toLowerCase()} page=`),
        "Generated PDF did not become current",
      );
      await client.waitForRenderIdle();
    }

    function configure(provider: Provider, name: string) {
      const appdata = join(root, name, "appdata");
      const temp = join(root, name, "temp");
      const trace = join(out, `${name}-cli.jsonl`);
      const mockClock = join(out, `${name}-mock.log`);
      const log = join(out, `${name}-app.log`);
      const aiHome = mode === "startup" ? join(root, name, "home") : home;
      if (mode === "startup" && !compareHosts) {
        const bin = join(aiHome, ".codex", "bin");
        mkdirSync(bin, { recursive: true });
        copyFileSync(join(mockBin, "codex.exe"), join(bin, "codex.exe"));
      }
      const env = {
        ...appEnvironment(),
        TEMP: temp,
        TMP: temp,
        CODEX_HOME: aiHome,
        SOLOKPDF_TEST_AI_HOME: aiHome,
        SOLOKPDF_NATIVE_CHAT_TRACE: trace,
        SOLOKPDF_CHAT_PERF_MOCK: mockClock,
        SOLOKPDF_CHAT_PERF: mode === "attachments" ? "1" : undefined,
        SOLOKPDF_CHAT_STARTUP: mode === "startup" ? "1" : undefined,
      };
      mkdirSync(temp, { recursive: true });
      if (compareHosts) mkdirSync(aiHome, { recursive: true });
      seedHistories(appdata, provider);
      const settings = compareHosts ? "Theme = Light\nCheckForUpdates = false\n" : "";
      writeFileSync(
        join(appdata, SETTINGS_FILE),
        `${settings}RestoreSession = false\nShowStartPage = true\nAIChatSidebarDx = 510\nCustomAI [\n BaseURL = http://127.0.0.1:${server!.port}/v1\n Model = fixture\n IncludeCurrentPage = true\n]\n`,
      );
      return { appdata, temp, trace, mockClock, log, env };
    }

    async function verifyHost(client: ControlClient, frame: number, trial: StartupTrial) {
      const panel = await findChatPanel(frame);
      const [status, value] = await client.request(ControlCommand.TestAIChat, ["attach-pdf", pdf]);
      if (status !== 0) throw new Error(`Attach generated PDF: ${value}`);
      await until(
        () => chatPdfRows(client, panel),
        (rows) => rows.length === 1,
        "No attached PDF row",
      );
      if (!(await chatPdfOption(client, panel, 0, "page-no"))) await toggleChatPdfOption(client, panel, 0, "page-no");
      sendText(await chatPdfRange(client, panel, 0), "2");
      sendText(chatEdit(panel, true), "Render the comparison and cite page two.");
      sendCommandSync(frame, cmdId("CmdAIChatSend"));
      await until(
        async () => {
          const [status, value] = await client.request(ControlCommand.TestAIChat, ["startup-render-check"]);
          if (status !== 0) throw new Error(String(value));
          trial.hostCheck = JSON.parse(String(value));
          return trial.hostCheck;
        },
        (check: HostCheck | undefined) =>
          !!check?.ready &&
          check.markdown &&
          check.math &&
          check.font &&
          check.theme &&
          !check.external &&
          check.citation === `${fixtureName} · page 2`,
        "Host comparison Markdown, math, CSS, theme or citation check failed",
      );
      const isOn = async (page: number) => {
        const [status, tab] = await client.request(ControlCommand.TestCurrentTab);
        return status === 0 && String(tab).toLowerCase() === `path=${pdf.toLowerCase()} page=${page}`;
      };
      sendCommandSync(frame, cmdId("CmdGoToFirstPage"));
      await until(() => isOn(1), Boolean, "Could not establish page 1 before clicking the citation");
      const [clicked, result] = await client.request(ControlCommand.TestAIChat, ["startup-click-citation"]);
      if (clicked !== 0 || result !== "true") throw new Error(`Could not click the PDF citation: ${result}`);
      await until(() => isOn(2), Boolean, "Citation did not open generated PDF page 2");
      trial.hostCheck!.citationOpened = true;
    }

    if (mode === "startup") {
      await measureChatStartup({
        exe: expected,
        cwd: root,
        frameClass,
        repetitions,
        clock,
        commands: cases,
        configure,
        openFixture,
        verifyHost: compareHosts ? verifyHost : undefined,
        trials: report.startup,
        update: (stage) => {
          report.stage = stage;
          save();
        },
      });
      if (sha(readFileSync(pdf)) !== report.fixture.sha256) throw new Error("Generated PDF changed");
      if (report.startup.some((trial) => !trial.complete))
        throw new Error("Some planned startup trials failed. See results.json.");
      if (compareHosts) {
        const variants = new Set(
          report.startup.map((trial) =>
            JSON.stringify({
              runtime: trial.runtime,
              background: trial.hostCheck?.background,
              assets: [
                ...new Set(trial.resources?.filter((r) => r.status === 200).map((r) => `${r.name}:${r.bytes}`)),
              ].sort(),
            }),
          ),
        );
        if (variants.size !== 1) throw new Error("WebView2 version, computed theme or response sizes varied");
      }
      report.status = "complete";
      report.stage = "done";
      return;
    }

    for (const provider of Object.keys(cases) as Provider[]) {
      const series: Series = { provider, trials: [] };
      report.series.push(series);
      const { appdata, temp, trace, mockClock, log, env } = configure(provider, provider);
      const seen = new Map<number, ProcessEntry>();
      const checkpoint = (trial: Trial, name: string) => {
        const processes = processEntries();
        if (!processes) throw new Error("Could not snapshot child processes");
        const parents = new Set([series.pid!, ...seen.keys()]);
        for (;;) {
          const children = processes.filter((p) => parents.has(p.parentPid) && !parents.has(p.pid));
          if (!children.length) break;
          for (const child of children) {
            seen.set(child.pid, child);
            parents.add(child.pid);
          }
        }
        const state: Checkpoint = {
          name,
          at: clock.ticks().toString(),
          ...fileState(root, docs, temp, appdata),
          processes: processes.filter((p) => seen.has(p.pid)),
        };
        trial.checkpoints.push(state);
        return state;
      };
      report.stage = `${provider}: start and verify Release application`;
      save();
      await withControlledSumatra(
        expected,
        async (client, proc) => {
          series.pid = proc.pid;
          const frame = await chatFrame(proc.pid, frameClass);
          series.window = frame;
          await client.waitForHomePainted();
          await client.setNotificationsEnabled(false);

          async function runTrial(number: number, sampler: ProcessSampler) {
            const label = `${provider} ${number || "warm-up"}`;
            if (sampler.frequency !== clock.frequency) throw new Error("Sampler QPC frequency mismatch");
            const trial: Trial = { number, operations: [], checkpoints: [], mock: [] };
            series.trials.push(trial);
            async function operation(
              name: string,
              action: () => unknown | Promise<unknown>,
              complete?: () => unknown | Promise<unknown>,
            ) {
              report.stage = `${label}: ${name}`;
              const start = clock.ticks();
              const row: Operation = { name, start: start.toString() };
              trial.operations.push(row);
              const pending = action();
              if (pending instanceof Promise) await pending;
              row.uiRoundTripMs = elapsed(start);
              if (complete) await complete();
              row.observedMs = elapsed(start);
              return start;
            }

            const waitTranscript = (ok: (value: Transcript) => boolean, error: string, limit = timeoutMs) =>
              until(
                () => transcript(client),
                (state) => !!state && ok(state),
                error,
                limit,
              );
            const winCommand = (name: string) => {
              const command = cmdId(name);
              return () => sendCommandSync(frame, command);
            };
            const select = (panel: number, title: string) => () => selectChatSession(panel, title);
            const spans = (since: bigint) => profileSpans(readText(log), since, ms);
            await openFixture(client, frame);
            if (number === 0) {
              const [status, state] = await client.request(ControlCommand.TestCurrentPdf);
              if (status !== 0 || !/^engine=enginePdfium\b/.test(String(state)))
                throw new Error(`Expected PDFium: ${state}`);
            }
            checkpoint(trial, "before");
            let hiddenAt: bigint;
            await sampler.start();
            const sampleStart = clock.ticks();
            try {
              await operation(number ? "reopen-panel" : "cold-panel", winCommand(cases[provider].command), () =>
                waitTranscript(() => true, "Chat WebView not ready", coldTimeoutMs),
              );
              const panel = await findChatPanel(frame);
              const input = chatEdit(panel, true);
              await operation("switch-and-replay-history", select(panel, histories[1].title), () =>
                waitTranscript(
                  (s) => s.assistants === histories[1].turns && s.last.trim() === historyAnswer(histories[1].turns),
                  "Generated history did not replay",
                ),
              );
              selectChatSession(panel, histories[0].title);
              await waitTranscript(
                (s) =>
                  s.idle && s.assistants >= histories[0].turns && s.last.trim() !== historyAnswer(histories[1].turns),
                "Working history did not replay",
              );

              const attach = async () => {
                const [status, value] = await client.request(ControlCommand.TestAIChat, ["attach-pdf", pdf]);
                if (status !== 0) throw new Error(`Attach generated PDF: ${value}`);
              };
              const rowReady = () =>
                until(
                  () => chatPdfRows(client, panel),
                  (rows) => rows.length === 1,
                  "No attached PDF row",
                );
              const first = await operation("first-attach", attach, rowReady);
              report.stage = `${label}: initial version published`;
              const published = await until(
                () => spans(first).find((s) => s.name === "attach-published"),
                Boolean,
                "PDF version worker did not publish",
              );
              trial.operations.push({
                name: "attach-to-version-published",
                start: first.toString(),
                observedMs: ms(readQpc(published!.to) - first),
              });
              await removeChatPdf(client, panel, 0);
              const again = await operation("reattach", attach, rowReady);

              async function send(mode: "normal" | "cancel") {
                const cancel = mode === "cancel";
                const expectedAnswer = provider === "api" ? apiAnswer : cancel ? "native partial" : "native follow-up";
                const before = await transcript(client);
                if (!before?.idle) throw new Error("Chat must be idle before sending");
                const mark = readText(mockClock).length;
                const traceStart = readText(trace).length;
                apiReply = undefined;
                sendText(input, cancel ? "hold native turn" : "Summarize the generated PDF");
                const start = await operation(cancel ? "send-held-turn" : "send", winCommand("CmdAIChatSend"), () =>
                  waitTranscript(
                    (s) =>
                      s.assistants > before.assistants &&
                      s.last.trim() === expectedAnswer &&
                      (cancel ? !s.idle : s.idle),
                    "Expected mock reply was not displayed",
                  ),
                );
                const markMatch = /^(\d+) (\d+)\r?$/m.exec(readText(mockClock).slice(mark));
                const pid = markMatch ? Number(markMatch[1]) : undefined;
                const replyAt = provider === "api" ? apiReply : markMatch ? readQpc(markMatch[2]!) : undefined;
                if (replyAt === undefined || replyAt < start || (provider === "codex" && !pid))
                  throw new Error("No correlated mock reply marker");
                const reply: Trial["mock"][number] = {
                  mode,
                  pid,
                  replyAt: replyAt.toString(),
                  replyMs: ms(replyAt - start),
                };
                trial.mock.push(reply);
                let cleanupFrom = start;
                if (cancel) {
                  const atReply = checkpoint(trial, "held-reply");
                  if (!pid || waitForProcessExit(pid, 0))
                    throw new Error("Held mock process exited before cancellation");
                  const paths = atReply.files.map((f) => f.path);
                  const copied = paths.find((p) => /\.solok-chat-.*\.pdf$/i.test(p));
                  const text = paths.find((p) => /\.txt$/i.test(p));
                  if (
                    !copied ||
                    sha(readFileSync(join(root, copied))) !== report.fixture.sha256 ||
                    !text ||
                    !readText(join(root, text)).includes(textMarker) ||
                    !paths.some((p) => /\.png$/i.test(p))
                  )
                    throw new Error("Held turn lacks the verified copy, text or image");
                  await operation("ui-ping-held", () => {
                    if (!windowResponds(frame, 500)) throw new Error("UI thread did not answer during the held turn");
                  });
                  const stopStart = readText(log).length;
                  cleanupFrom = await operation("cancel", winCommand("CmdAIChatStop"), () =>
                    waitTranscript((s) => s.idle, "Chat remained busy after cancellation"),
                  );
                  if (
                    !/^AI chat: Stopped\r?$/m.test(readText(log).slice(stopStart)) ||
                    !readText(trace).slice(traceStart).includes('"method":"turn/interrupt"')
                  )
                    throw new Error("Mock interrupt or confirmed cancellation is missing");
                }
                report.stage = `${label}: ${mode} process and attachment cleanup`;
                if (pid) {
                  await until(() => waitForProcessExit(pid, 0), Boolean, "Mock CLI did not exit");
                  reply.exitObservedMs = elapsed(cleanupFrom);
                }
                await until(
                  () => fileState(root, docs, temp, appdata),
                  (s) => !s.count && !s.temporaryDirs.length,
                  "Chat temporary attachments were not cleaned up",
                );
                reply.cleanupObservedMs = elapsed(cleanupFrom);
                checkpoint(trial, cancel ? "after-cancel" : "after-send");
              }
              await send("normal");
              if (provider === "codex") {
                if ((await chatPdfRows(client, panel)).length) throw new Error("Sent attachment row remained");
                await attach();
                await rowReady();
                await toggleChatPdfOption(client, panel, 0, "text");
                await toggleChatPdfOption(client, panel, 0, "image");
                await send("cancel");
              }
              if (spans(again).some((s) => s.name === "attach-version"))
                throw new Error("Reattaching to the same open tab repeated its version check");

              await operation("hide-panel", winCommand(cases[provider].command), () =>
                until(
                  () => isWindowVisible(panel),
                  (visible) => !visible,
                  "Chat panel did not hide",
                ),
              );
              hiddenAt = clock.ticks();
            } finally {
              try {
                trial.samples = await sampler.stop();
                trial.spans = spans(sampleStart);
              } finally {
                save();
              }
            }

            const samples = trial.samples!;
            const required = ["attach-version", "attach-published", "send-version", "prepare-attachments", "page-text"];
            if (provider === "codex") required.push("verified-copy", "page-image");
            if (required.some((name) => !trial.spans?.some((span) => span.name === name)))
              throw new Error(`Missing Chat profile spans, expected ${required.join(", ")}`);
            let previous = 0n;
            for (const sample of samples) previous = sampleInterval(sample, previous).to;
            if (samples.length < 2 || readQpc(samples[0]!.to) > sampleStart || readQpc(samples.at(-1)!.from) < hiddenAt)
              throw new Error("Sampler did not bracket the Chat cycle");
            checkpoint(trial, "panel-hidden");
            report.stage = `${label}: post-hide sampling`;
            const settled = await sampler.settle(hiddenAt);
            if (settled.length !== settleDelays.length) throw new Error("Missing post-hide samples");
            trial.settled = settled.map(({ delayMs, sample }, i) => {
              const { from, to } = sampleInterval(sample, previous);
              if (delayMs !== settleDelays[i] || from < settleTarget(hiddenAt, clock.frequency, delayMs))
                throw new Error("Invalid post-hide sample time");
              previous = to;
              return { delayMs, actualMs: ms(from - hiddenAt), sample };
            });
            const last = checkpoint(trial, "at-or-after-5s");
            if (last.count || last.temporaryDirs.length)
              throw new Error("Temporary attachments remained after hiding the panel");
            sendCommandSync(frame, cmdId("CmdClose"));
            await client.waitForHomePainted();
            trial.success = true;
            save();
          }
          await withProcessSampler(
            proc.pid,
            async (sampler) => {
              for (let number = 0; number <= repetitions; number++) await runTrial(number, sampler);
            },
            sampleMs,
          );
        },
        ["-appdata", appdata, "-log-to-file", log, "-window-pos", "1100x800@0x0"],
        { env, cwd: root },
      );

      report.stage = `${provider}: check observed children after app exit`;
      const childCheck = clock.ticks();
      const observed = [...seen.values()];
      for (;;) {
        const remaining = observed.filter(({ pid }) => !waitForProcessExit(pid, 0));
        const waitedMs = elapsed(childCheck);
        series.childExit = { observed, remaining, waitedMs };
        if (!remaining.length || waitedMs >= settleDelays[1]) break;
        await Bun.sleep(100);
      }
      save();
    }
    if (sha(readFileSync(pdf)) !== report.fixture.sha256) throw new Error("Generated PDF changed");
    report.status = "complete";
    report.stage = "done";
  } catch (error) {
    report.status = "failed";
    report.error = String(error);
    throw error;
  } finally {
    server?.stop(true);
    save();
  }
}

await main();
