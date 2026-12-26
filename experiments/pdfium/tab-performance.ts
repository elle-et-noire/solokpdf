import { createHash } from "node:crypto";
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { release } from "node:os";
import { basename, dirname, join, normalize, resolve } from "node:path";
import { pdfiumOpenLog, pdfiumPin } from "../../cmd/solok-fetch-pdfium";
import { ControlClient, ControlCommand, withControlledSumatra } from "../../tests/control";
import { APP_NAME, EXE, SETTINGS_FILE, assemblePdf, cmdId, pollUntil } from "../../tests/util";
import { FRAME_CLASS, sendCommandSync, waitForFrame } from "../../tests/win-automation";
import {
  getClassName,
  getWindowPid,
  getWindowRect,
  processGuiResources,
  processMemory,
  sendCopyDataW,
  setProcessDpiAware,
} from "../../tests/winapi";
import { makeReadingCorpus, makeShortSearchCorpus, type ReadingFixture } from "./make-corpus";
import {
  formatValue,
  missingValue,
  performanceFrameClass,
  requirePerformanceRunner,
  summarizeValues,
  verifyPerformanceExe,
  writePerformanceResults,
} from "./performance-common";
import {
  openQpcClock,
  qpcMilliseconds,
  sampleInterval,
  settleDelays,
  settleTarget,
  type ProcessSample,
  withProcessSampler,
} from "./process-performance-sampler";

const fixtureCount = 3;
const pagesPerFixture = 4;
const adjacentPages = [2, 3, 4];
const sampleMs = 100;
const operationTimeoutMs = 15_000;
const searchTimeoutMs = 45_000;
const ddeOpen = 0x44646557;
const windowPosition = "900x800@0x0";
const operationKinds = [
  "open",
  "switch",
  "next-page",
  "jump",
  "zoom-150",
  "zoom-100",
  "search",
  "find",
  "find-next",
  "find-replace",
  "theme-dark",
  "theme-light",
  "close",
] as const;
type OperationKind = (typeof operationKinds)[number];
type Fixture = Omit<ReadingFixture, "search" | "source"> & {
  search?: ReadingFixture["search"] & { intervalMs?: number };
  source?: string;
};

function sampleProcess(pid: number, atMs: number, stage?: string) {
  const { privateBytes, workingSetBytes } = processMemory(pid);
  const { gdi, user, handles } = processGuiResources(pid);
  return { atMs, stage, privateBytes, workingSetBytes, gdi, user, handles };
}

type Sample = ReturnType<typeof sampleProcess>;
type FindTiming = {
  cpuMs?: number;
  prefixStarts?: number;
  startMs?: number;
  paintMs?: number;
  nextAtMs?: number;
  nextCommandMs?: number;
  countWaitMs?: number;
  replacement?: string;
  nextPaintMs?: number;
  firstHit?: string;
  nextHit?: string;
  countRepliesMs: number[];
};
type Operation = {
  kind: OperationKind;
  document: string;
  startedAtMs: number;
  uiMs: number;
  renderIdleMs?: number;
  renderState?: string;
  completionMs?: number;
  find?: FindTiming;
  result?: string;
};
type Cycle = {
  number: number;
  before: Sample;
  operations: Operation[];
  samples: Sample[];
  periodic: ProcessSample[];
  afterClose: { delayMs: number; observedMs: number; sample: Sample }[];
  completed: boolean;
};

function makeFixture(index: number): string {
  const rectangles = Array.from({ length: 64 }, (_, i) => {
    const x = 36 + 64 * (i % 8);
    const y = 36 + 86 * Math.floor(i / 8);
    return `${x} ${y} 40 56 re`;
  });
  const contents = [`0.${index} 0.35 0.65 rg`, ...rectangles, "f", ""].join("\n");
  const firstPage = 4;
  const kids = Array.from({ length: pagesPerFixture }, (_, i) => `${firstPage + i} 0 R`).join(" ");
  return assemblePdf([
    "<< /Type /Catalog /Pages 2 0 R >>",
    `<< /Type /Pages /Count ${pagesPerFixture} /Kids [${kids}] /Resources << >> >>`,
    `<< /Length ${contents.length} >>\nstream\n${contents}endstream`,
    ...Array.from(
      { length: pagesPerFixture },
      () => "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] /Contents 3 0 R >>",
    ),
  ]);
}

async function readTabs(client: ControlClient) {
  const [code, info] = await client.request(ControlCommand.TestSelectTab, [-1]);
  const state = String(info);
  const header = /^idx=(-?\d+) count=(\d+)/.exec(state);
  const paths = [...state.matchAll(/^tab=\d+ path=([^\r\n]*)/gm)].map((match) => match[1]!);
  if (code !== 0 || !header || Number(header[2]) !== paths.length) throw new Error("Unexpected tab state " + state);
  return { selected: Number(header[1]), paths };
}

function pathKey(path: string): string {
  return normalize(path).toLowerCase();
}

async function waitForDocument(client: ControlClient, file: string, page?: number) {
  await pollUntil(
    () => client.request(ControlCommand.TestCurrentTab),
    ([code, state]) => {
      const match = /^path=(.+) page=([1-9]\d*)$/.exec(String(state));
      return (
        code === 0 &&
        !!match &&
        pathKey(match[1]!) === pathKey(file) &&
        (page === undefined || Number(match[2]) === page)
      );
    },
    {
      timeoutMs: operationTimeoutMs,
      intervalMs: 10,
      error: ([, state]) => "Cannot activate " + file + " (" + state + ")",
    },
  );
}

async function invoke(client: ControlClient, name: string) {
  const [code, state] = await client.request(ControlCommand.TestInvokeCommand, [name]);
  if (code !== 0) throw new Error(name + " failed (" + state + ")");
}

async function readPdfInfo(client: ControlClient, action?: string) {
  const [code, state] = await client.request(ControlCommand.TestCurrentPdf, action ? [action] : []);
  if (code !== 0) throw new Error(`Cannot read PDF ${action ?? "engine"}: ${state}`);
  return String(state);
}

type Measure = (
  kind: OperationKind,
  file: string,
  action: () => Promise<boolean>,
  finish?: (operation: Operation, began: bigint) => Promise<string>,
) => Promise<bigint>;

async function selectFixture(client: ControlClient, paths: string[], file: string) {
  const index = paths.findIndex((path) => pathKey(path) === pathKey(file));
  if (index < 0 || (await client.selectTab(index)).idx !== index) throw new Error(`Cannot select ${file}`);
  await waitForDocument(client, file);
  return true;
}

async function zoomFixture(client: ControlClient, file: string, measure: Measure) {
  for (const zoom of [150, 100] as const) {
    await measure(zoom === 150 ? "zoom-150" : "zoom-100", file, async () => {
      await invoke(client, "CmdZoom" + zoom);
      await pollUntil(
        () => readPdfInfo(client, "zoom"),
        (state) => state === `zoom=${zoom}`,
        {
          timeoutMs: operationTimeoutMs,
          intervalMs: 10,
          error: (state) => `Unexpected zoom for ${file}: ${state}`,
        },
      );
      return true;
    });
  }
}

async function findState(client: ControlClient, action: string, ...args: string[]) {
  const [code, state] = await client.request(ControlCommand.TestFindUiState, [action, ...args]);
  if (code !== 0) throw new Error(`Find ${action} failed: ${state}`);
  return String(state);
}

async function measureFind(
  client: ControlClient,
  frame: number,
  fixtures: Fixture[],
  measure: Measure,
  cycle: number,
  clock: ReturnType<typeof openQpcClock>,
  scenario: string,
) {
  const { paths } = await readTabs(client);
  const short = scenario === "short-search";
  const cpu = () => {
    const { kernelCpuMs, userCpuMs } = processGuiResources(getWindowPid(frame));
    return kernelCpuMs + userCpuMs;
  };
  const nextDelayMs = 200;
  const findNext = cmdId("CmdFindNext");
  const longest = Math.max(...fixtures.map((f) => f.pages ?? 0));
  const elapsed = (start: bigint, end = clock.ticks()) => qpcMilliseconds(end - start, clock.frequency);
  for (const { file, pages, search } of fixtures) {
    if (!search) throw new Error(`Missing search term for ${file}`);
    await measure("switch", file, () => selectFixture(client, paths, file));
    await findState(client, "show-all");
    await findState(client, "clear-first");
    await client.waitForRenderIdle(operationTimeoutMs);
    const kind =
      short || pages !== longest || cycle % 3 === 1 ? "find" : cycle % 3 === 2 ? "find-next" : "find-replace";
    // Include prefix searches in CPU cost, but time the highlight from the last edit.
    const cpuBefore = short ? cpu() : 0;
    let prefixStarts = 0;
    if (search.intervalMs) {
      for (let i = 1; i < search.term.length; i++) {
        await findState(client, "input", search.term.slice(0, i));
        await Bun.sleep(search.intervalMs);
        if (!/^start=0 /.test(await findState(client, "timing"))) prefixStarts++;
      }
    }
    await measure(
      kind,
      file,
      async () => {
        await findState(client, "input", search.term);
        return true;
      },
      async (op, began) => {
        const timing: FindTiming = { countRepliesMs: [] };
        op.find = timing;
        let next = 0n;
        let waitBefore = 0n;
        let lastEpoch: string | undefined;
        while (elapsed(began) < searchTimeoutMs) {
          const sent = clock.ticks();
          const state = await findState(client, "timing");
          const received = clock.ticks();
          const row = Object.fromEntries(state.split(" ").map((s) => s.split("=")));
          const start = BigInt(row.start);
          const paint = BigInt(row.paint);
          if (row.counting === "1" && row.epoch === lastEpoch) {
            timing.countRepliesMs.push(elapsed(sent, received));
          }
          lastEpoch = row.counting === "1" ? row.epoch : undefined;
          const hit = row.page + ":" + row.glyph;
          if (start >= began) timing.startMs ??= elapsed(began, start);
          if (paint >= began && !next) {
            timing.paintMs ??= elapsed(began, paint);
            timing.firstHit ??= hit;
            if (kind !== "find" && row.counting === "1" && elapsed(paint, received) >= nextDelayMs) {
              waitBefore = BigInt(row.wait);
              next = clock.ticks();
              timing.nextAtMs = elapsed(began, next);
              if (kind === "find-replace") {
                timing.replacement = "Transformer";
                await findState(client, "input", timing.replacement);
              } else {
                sendCommandSync(frame, findNext);
              }
              timing.nextCommandMs = elapsed(next);
              continue;
            }
          }
          if (next && paint >= next && hit !== timing.firstHit) {
            timing.countWaitMs = elapsed(waitBefore, BigInt(row.wait));
            timing.nextHit = hit;
            timing.nextPaintMs = elapsed(next, paint);
          }
          // An incremental search can stop early and leave only the all-page count.
          const countOnly = short && start >= began && row.page === "0";
          if (row.busy === "0" && (!search.expectMatch || paint >= began || countOnly) && (!next || timing.nextHit)) {
            if (short) {
              timing.cpuMs = cpu() - cpuBefore;
              timing.prefixStarts = prefixStarts;
            }
            if (Number(row.matches) > 0 !== search.expectMatch || (kind !== "find" && !next))
              throw new Error(`Unexpected find result for ${file}: ${state}`);
            return state;
          }
          await Bun.sleep(10);
        }
        throw new Error(`Find did not finish for ${file}: ${await findState(client, "timing")}`);
      },
    );
    await findState(client, "hide-first");
  }
}

async function measureReading(client: ControlClient, frame: number, fixtures: Fixture[], measure: Measure) {
  const { paths } = await readTabs(client);
  const dde = (command: string) => {
    if (!sendCopyDataW(frame, ddeOpen, command)) throw new Error(`DDE command failed: ${command}`);
  };
  const go = async (file: string, page: number) => {
    dde(`[GotoPage("${file}",${page})]`);
    await waitForDocument(client, file, page);
    return true;
  };
  const palette = async () => {
    const [code, state] = await client.request(ControlCommand.TestThemeWindows);
    const summary = String(state).split("\n")[0]!;
    if (code !== 0 || !summary.startsWith("palette text=")) throw new Error(`Cannot read theme palette: ${state}`);
    return summary;
  };
  const light = await palette();
  for (const { file, pages, search } of fixtures) {
    if (!pages || !search) throw new Error(`Missing reading fixture metadata for ${file}`);
    await measure("switch", file, () => selectFixture(client, paths, file));
    for (const page of adjacentPages) {
      await measure("next-page", file, async () => {
        await invoke(client, "CmdGoToNextPage");
        await waitForDocument(client, file, page);
        return true;
      });
    }
    await measure("jump", file, () => go(file, pages));
    await zoomFixture(client, file, measure);
    for (const [kind, expectLight] of [
      ["theme-dark", false],
      ["theme-light", true],
    ] as const) {
      await measure(kind, file, async () => {
        await invoke(client, "CmdToggleLightDarkTheme");
        if (((await palette()) === light) !== expectLight) throw new Error(`Unexpected palette after ${kind}`);
        return true;
      });
    }
    await go(file, 1);
    await client.waitForRenderIdle(operationTimeoutMs);
    await measure(
      "search",
      file,
      async () => {
        dde(`[Search("${file}","${search.term}")]`);
        return true;
      },
      async () => {
        const state = await pollUntil(
          async () => {
            const [code, state] = await client.request(ControlCommand.TestFindUiState, ["state"]);
            if (code !== 0) throw new Error(`Cannot read search state: ${state}`);
            return String(state);
          },
          (state) => /\bbusy=0\b/.test(state),
          { timeoutMs: searchTimeoutMs, intervalMs: 10, error: (state) => `Search did not finish: ${state}` },
        );
        const count = /\bmatches=(\d+)\b/.exec(state)?.[1];
        if (count === undefined || Number(count) > 0 !== search.expectMatch)
          throw new Error(`Unexpected search result for ${search.term}: ${state}`);
        return state.trim();
      },
    );
  }
}

function range(values: number[]): string {
  const stats = summarizeValues(values);
  return stats ? `${stats.median.toFixed(1)} (${stats.min.toFixed(1)}–${stats.max.toFixed(1)})` : missingValue;
}

const metrics = [
  ["privateBytes", "Private Bytes (MiB)", 1024 ** 2],
  ["workingSetBytes", "Working Set (MiB)", 1024 ** 2],
  ["gdi", "GDI objects", 1],
  ["user", "USER objects", 1],
  ["handles", "Process handles", 1],
] as const;

function markdown(
  status: string,
  sha: string,
  cycles: Cycle[],
  measuredCycles: number,
  frequency: number,
  fixtures?: Fixture[],
): string {
  const measured = cycles.filter((cycle) => cycle.number > 0 && cycle.completed);
  const operations = measured.flatMap((cycle) => cycle.operations);
  const baseline = cycles[0]?.afterClose.at(-1)?.sample;
  const last = measured.at(-1);
  const lines = [
    fixtures ? "## SolokPDF reading performance" : "## SolokPDF tab performance",
    "",
    `Commit \`${sha}\` · Release x64 · PDFium ${pdfiumPin.version}`,
    "",
    `Status: **${status}** · ${measured.length}/${measuredCycles} measured cycles complete.`,
    "The warm-up and unfinished cycles are excluded. See results.json and app.log for details.",
    "",
    "| PDF | Operation | Samples | UI median (range) ms | Visible render idle median (range) ms | Search complete median (range) ms |",
    "| --- | --- | ---: | ---: | ---: | ---: |",
  ];
  for (const name of fixtures?.map((f) => f.name) ?? ["All"]) {
    for (const kind of operationKinds) {
      const rows = operations.filter((o) => o.kind === kind && (name === "All" || o.document === name));
      if (!rows.length) continue;
      const render = rows.flatMap((o) => o.renderIdleMs ?? []);
      const completion = rows.flatMap((o) => o.completionMs ?? []);
      lines.push(
        `| ${name} | ${kind} | ${rows.length} | ${range(rows.map((o) => o.uiMs))} | ${range(render)} | ${range(completion)} |`,
      );
    }
  }
  const searches = operations.filter((o) => o.find);
  if (searches.length) {
    const short = searches.filter((o) => o.find?.cpuMs !== undefined);
    if (short.length) {
      lines.push(
        "",
        "Target process CPU covers all edits through the final count. Highlight latency starts at the final edit.",
        "",
        "| PDF | CPU ms | Prefix searches started |",
        "| --- | ---: | ---: |",
      );
      for (const { name } of fixtures ?? []) {
        const rows = short.filter((o) => o.document === name);
        lines.push(
          `| ${name} | ${range(rows.map((o) => o.find!.cpuMs!))} | ${range(rows.map((o) => o.find!.prefixStarts!))} |`,
        );
      }
    }
    lines.push(
      "",
      "Find bar timings in ms. Highlights include input debounce where applicable. Follow-up is Find Next or replacement input. Wait measures UI time joining the count worker. Counting replies are UI round trips while the same count is active.",
      "",
      "| PDF | Operation | Search start | First highlight | Follow-up return | Wait | Next highlight | Counting replies |",
      "| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |",
    );
    for (const { name } of fixtures ?? []) {
      for (const kind of ["find", "find-next", "find-replace"]) {
        const rows = searches.filter((o) => o.document === name && o.kind === kind).map((o) => o.find!);
        if (!rows.length) continue;
        const values = (
          ["startMs", "paintMs", "nextCommandMs", "countWaitMs", "nextPaintMs", "countRepliesMs"] as const
        ).map((key) => range(rows.flatMap((r) => r[key] ?? [])));
        lines.push(`| ${name} | ${kind} | ${values.join(" | ")} |`);
      }
    }
  }
  lines.push(
    "",
    "| Counter | After warm-up | Sampled max | Last close +2 s | Last close +5 s | +5 s Δ from warm-up |",
    "| --- | ---: | ---: | ---: | ---: | ---: |",
  );
  const samples = measured.flatMap((cycle) => [...cycle.samples, ...cycle.periodic]);
  for (const [key, label, scale] of metrics) {
    const format = (value: number | undefined) =>
      formatValue(value === undefined ? undefined : value / scale, scale === 1 ? 0 : 2);
    const after = last?.afterClose.find((point) => point.delayMs === 5000)?.sample[key];
    const delta = baseline && after !== undefined ? after - baseline[key] : undefined;
    const peak = samples.reduce<number | undefined>((max, sample) => Math.max(max ?? 0, sample[key]), undefined);
    lines.push(
      "| " +
        [
          label,
          format(baseline?.[key]),
          format(peak),
          format(last?.afterClose.find((point) => point.delayMs === 2000)?.sample[key]),
          format(after),
          format(delta),
        ].join(" | ") +
        " |",
    );
  }
  lines.push(
    "",
    "| Cycle | Post-close delay actual (ms) | Private Bytes (MiB) | Working Set (MiB) | GDI | USER | Handles |",
    "| ---: | ---: | ---: | ---: | ---: | ---: | ---: |",
  );
  for (const cycle of cycles) {
    for (const { observedMs, sample } of cycle.afterClose) {
      lines.push(
        `| ${cycle.number} | ${observedMs.toFixed(1)} | ${metrics.map(([key, , scale]) => (sample[key] / scale).toFixed(scale === 1 ? 0 : 2)).join(" | ")} |`,
      );
    }
  }
  const gaps = measured.flatMap(({ periodic }) =>
    periodic
      .slice(2, -1)
      .map(({ from }, i) => qpcMilliseconds(BigInt(from) - BigInt(periodic[i + 1]!.from), frequency)),
  );
  lines.push(
    "",
    "UI time includes the command and state observation. Search UI time ends at dispatch. Search completion includes the full-document count. Render idle observes visible target tiles, including possible cache hits.",
    `The external sampler requests ${sampleMs} ms intervals during operations. Observed interval median (range), excluding forced start/stop samples: ${range(gaps)} ms, n=${gaps.length}. Short peaks can be missed.`,
    "Post-close samples are timed from the last PDF tab disappearing. Background cleanup can outlast these checkpoints.",
    "",
  );
  return lines.join("\n");
}

async function main() {
  requirePerformanceRunner();
  const env = process.env;
  const [, , exeArg, outArg, scenario = "tabs"] = process.argv;
  if (!exeArg || !outArg || !env.GITHUB_SHA)
    throw new Error("Expected the portable executable, output directory and workflow SHA");
  if (!["tabs", "reading", "search", "short-search"].includes(scenario))
    throw new Error(`Unknown tab measurement scenario: ${scenario}`);
  const reading = scenario !== "tabs";
  const measuredCycles = scenario === "search" ? 9 : scenario === "short-search" ? 5 : reading ? 3 : 5;
  const sessionTimeoutMs = reading ? 6 * 60_000 : 150_000;
  const exe = resolve(exeArg);
  const out = resolve(outArg);
  const settings = join(out, "settings");
  const logfile = join(out, "app.log");
  mkdirSync(settings, { recursive: true });
  const sha256 = (data: Uint8Array | string) => createHash("sha256").update(data).digest("hex");
  const clock = openQpcClock();
  let fixtures: Fixture[] = [];
  const run = {
    status: "incomplete",
    scenario,
    stage: "preflight executable",
    error: null as string | null,
    sha: env.GITHUB_SHA,
    runId: env.GITHUB_RUN_ID,
    runAttempt: env.GITHUB_RUN_ATTEMPT,
    os: release(),
    runnerImage: env.ImageOS,
    runnerImageVersion: env.ImageVersion,
    build: "Release x64",
    pdfiumVersion: pdfiumPin.version,
    binaries: [] as { name: string; sha256: string }[],
    preflight: {
      executable: exe,
      helperExecutable: resolve(EXE),
      productName: APP_NAME,
      expectedFrameClass: performanceFrameClass,
      helperFrameClass: FRAME_CLASS,
      controlConnected: false,
      windowHandle: null as number | null,
      windowClass: null as string | null,
      homePaint: null as string | null,
    },
    windowPosition,
    windowBounds: null as ReturnType<typeof getWindowRect> | null,
    dpi: null as string | null,
    measuredCycles,
    settleDelays,
    sampleMs,
    qpcFrequency: clock.frequency,
    sessionTimeoutMs,
    cycles: [] as Cycle[],
  };
  const save = () => {
    const info = fixtures.map(({ file, ...fixture }) => fixture);
    writePerformanceResults(out, { ...run, fixtures: info }, () =>
      markdown(run.status, run.sha, run.cycles, measuredCycles, clock.frequency, reading ? fixtures : undefined),
    );
  };
  save();
  try {
    verifyPerformanceExe(exe);
    run.stage = "prepare fixtures";
    fixtures =
      scenario === "short-search"
        ? makeShortSearchCorpus(join(out, "fixtures"))
        : reading
          ? await makeReadingCorpus(join(out, "fixtures"), join(dirname(exe), "sumatrapdf-tool.exe"))
          : Array.from({ length: fixtureCount }, (_, i) => {
              const name = "tab-" + (i + 1) + ".pdf";
              const file = join(out, name);
              const data = makeFixture(i + 1);
              writeFileSync(file, data);
              return { name, file, sha256: sha256(data), bytes: Buffer.byteLength(data), pages: pagesPerFixture };
            });
    const fixturePaths = new Set(fixtures.map(({ file }) => pathKey(file)));
    const work = (paths: string[]) => paths.filter((file) => fixturePaths.has(pathKey(file)));
    writeFileSync(
      join(settings, SETTINGS_FILE),
      "RestoreSession = false\nRememberStatePerDocument = false\nShowStartPage = true\nShowToc = false\nDefaultDisplayMode = Single Page\nDefaultZoom = 100\n" +
        (reading ? "Theme = Light\nLastLightTheme = Light\nLastDarkTheme = Dark\nCheckForUpdates = false\n" : ""),
    );
    run.binaries = [exe, join(dirname(exe), "pdfium.dll"), join(dirname(exe), "libsumatrapdf.dll")].map((file) => ({
      name: basename(file),
      sha256: sha256(readFileSync(file)),
    }));
    setProcessDpiAware();
    run.stage = "preflight control connection";
    save();
    await withControlledSumatra(
      exe,
      async (client, proc) => {
        run.preflight.controlConnected = true;
        const pid = proc.pid;
        const start = clock.ticks();
        const age = (at: bigint) => qpcMilliseconds(at - start, clock.frequency);
        const snapshot = (stage?: string) => sampleProcess(pid, age(clock.ticks()), stage);
        let interrupted: unknown;
        const interrupt = (error: unknown) => {
          interrupted ??= error;
          client.close();
          proc.kill();
        };
        const deadline = setTimeout(() => interrupt(new Error("Measurement session timed out")), sessionTimeoutMs);
        try {
          run.stage = "preflight window handle";
          const frame = await waitForFrame(pid);
          if (!frame || getWindowPid(frame) !== pid) {
            throw new Error(`Could not find a valid ${performanceFrameClass} window for process ${pid}`);
          }
          run.preflight.windowHandle = frame;
          const windowClass = getClassName(frame);
          run.preflight.windowClass = windowClass;
          if (windowClass !== performanceFrameClass) {
            throw new Error(`Window ${frame} has class ${windowClass}. Expected ${performanceFrameClass}.`);
          }
          run.stage = "preflight Home paint";
          run.preflight.homePaint = await client.waitForHomePainted(operationTimeoutMs);
          run.stage = "preflight window rectangle";
          const bounds = getWindowRect(frame);
          run.windowBounds = bounds;
          if (bounds.right <= bounds.left || bounds.bottom <= bounds.top) {
            throw new Error(`Window ${frame} has an empty rectangle ${JSON.stringify(bounds)}`);
          }
          run.stage = "preflight control response";
          await client.setNotificationsEnabled(false);
          const [dpiCode, dpiState] = await client.request(ControlCommand.TestDpi, ["state"]);
          if (dpiCode !== 0) throw new Error("Cannot read window DPI (" + dpiState + ")");
          run.dpi = String(dpiState);
          console.log(
            `Preflight passed for ${APP_NAME} ${windowClass} hwnd=${frame} ${bounds.right - bounds.left}x${bounds.bottom - bounds.top}. Home ${run.preflight.homePaint}`,
          );
          await withProcessSampler(
            pid,
            async (sampler) => {
              if (sampler.frequency !== clock.frequency) throw new Error("QPC frequency mismatch");
              for (let number = 0; number <= measuredCycles; number++) {
                run.stage = "cycle " + number + " start";
                const before = snapshot("cycle start");
                const cycle: Cycle = {
                  number,
                  before,
                  operations: [],
                  samples: [before],
                  periodic: [],
                  afterClose: [],
                  completed: false,
                };
                run.cycles.push(cycle);
                save();
                const measure = async (
                  kind: OperationKind,
                  file: string,
                  action: () => Promise<boolean>,
                  finish?: (operation: Operation, began: bigint) => Promise<string>,
                ) => {
                  const document = basename(file);
                  const step = `${kind} ${document}`;
                  run.stage = `cycle ${number} ${step}`;
                  cycle.samples.push(snapshot(step + " before"));
                  const began = clock.ticks();
                  const render = await action();
                  const uiAt = clock.ticks();
                  const elapsed = (at: bigint) => qpcMilliseconds(at - began, clock.frequency);
                  const operation: Operation = { kind, document, startedAtMs: age(began), uiMs: elapsed(uiAt) };
                  cycle.operations.push(operation);
                  cycle.samples.push(snapshot(step + " UI complete"));
                  if (finish) {
                    operation.result = await finish(operation, began);
                    operation.completionMs = elapsed(clock.ticks());
                    cycle.samples.push(snapshot(step + " complete"));
                  }
                  if (render) {
                    operation.renderState = await client.waitForRenderIdle(operationTimeoutMs);
                    operation.renderIdleMs = elapsed(clock.ticks());
                    cycle.samples.push(snapshot(step + " render idle"));
                  }
                  return uiAt;
                };
                await sampler.start();
                let stopped = false;
                const stopSampling = async () => {
                  stopped = true;
                  cycle.periodic = await sampler.stop();
                  let previous = start;
                  for (const sample of cycle.periodic) previous = sampleInterval(sample, previous).to;
                };
                try {
                  if (work((await readTabs(client)).paths).length)
                    throw new Error("Fixture tabs remained from the previous cycle");
                  const offset = number % fixtures.length;
                  const order = reading ? [...fixtures.slice(offset), ...fixtures.slice(0, offset)] : fixtures;
                  for (const fixture of order) {
                    const { file } = fixture;
                    await measure("open", file, async () => {
                      if (!sendCopyDataW(frame, ddeOpen, '[Open("' + file + '",0,1,0)]'))
                        throw new Error("Open failed for " + file);
                      await waitForDocument(client, file, reading ? 1 : undefined);
                      return true;
                    });
                    if (reading) {
                      if (!/^engine=enginePdfium\b/.test(await readPdfInfo(client)))
                        throw new Error(`Unexpected engine for ${file}`);
                      const pages = Number((await readPdfInfo(client, "pages")).split("=")[1]);
                      if (
                        !Number.isInteger(pages) ||
                        pages <= adjacentPages.at(-1)! ||
                        (fixture.pages !== undefined && pages !== fixture.pages)
                      )
                        throw new Error(`Unexpected page count for ${file}: ${pages}`);
                      fixture.pages = pages;
                    }
                  }
                  if (scenario === "search" || scenario === "short-search")
                    await measureFind(client, frame, order, measure, number, clock, scenario);
                  else if (reading) await measureReading(client, frame, order, measure);
                  else {
                    const opened = await readTabs(client);
                    if (work(opened.paths).length !== fixtures.length)
                      throw new Error("Not all fixture PDFs opened as tabs");
                    for (const { file } of fixtures.slice(0, 2)) {
                      await measure("switch", file, () => selectFixture(client, opened.paths, file));
                    }
                    await zoomFixture(client, fixtures[1]!.file, measure);
                  }
                  let lastCloseAt = 0n;
                  for (let remaining = fixtures.length; remaining > 0; remaining--) {
                    const tabs = await readTabs(client);
                    const file = tabs.paths[tabs.selected];
                    if (!file || !fixturePaths.has(pathKey(file))) throw new Error("Expected an active fixture tab");
                    lastCloseAt = await measure("close", file, async () => {
                      await invoke(client, "CmdClose");
                      const closed = await pollUntil(
                        () => readTabs(client),
                        (state) => !state.paths.some((path) => pathKey(path) === pathKey(file)),
                        { timeoutMs: operationTimeoutMs, intervalMs: 10, error: "Cannot close " + file },
                      );
                      const pending = work(closed.paths);
                      if (pending.length !== remaining - 1) throw new Error("Unexpected PDF tab count after close");
                      if (pending.length) {
                        const next = closed.paths[closed.selected];
                        if (!next || !fixturePaths.has(pathKey(next))) throw new Error("No PDF selected after close");
                        await waitForDocument(client, next);
                      }
                      return pending.length > 0;
                    });
                  }
                  run.stage = "cycle " + number + " post-close";
                  const immediate = cycle.samples.at(-1)!;
                  cycle.afterClose.push({
                    delayMs: 0,
                    observedMs: immediate.atMs - age(lastCloseAt),
                    sample: immediate,
                  });
                  await stopSampling();
                  let previous = lastCloseAt;
                  for (const { delayMs, sample } of await sampler.settle(lastCloseAt)) {
                    const { from, to } = sampleInterval(sample, previous);
                    previous = to;
                    if (from < settleTarget(lastCloseAt, clock.frequency, delayMs))
                      throw new Error("Early post-close sample");
                    cycle.afterClose.push({
                      delayMs,
                      observedMs: qpcMilliseconds(from - lastCloseAt, clock.frequency),
                      sample: { ...sample, atMs: age(to), stage: `all tabs closed +${delayMs} ms` },
                    });
                  }
                  if (interrupted) throw interrupted;
                  cycle.completed = true;
                  save();
                  console.log("Finished cycle " + number + "/" + measuredCycles);
                } finally {
                  if (!stopped) await stopSampling().catch((error) => console.warn("Incomplete sampler data:", error));
                }
              }
            },
            sampleMs,
          );
          run.stage = "quit";
        } catch (error) {
          throw interrupted ?? error;
        } finally {
          clearTimeout(deadline);
        }
      },
      ["-appdata", settings, "-window-pos", windowPosition, "-log-to-file", logfile],
      { env: { ...env, SOLOKPDF_ENGINE: reading ? undefined : "pdfium" } },
    );
    run.stage = "verify PDFium";
    const log = readFileSync(logfile, "utf8").toLowerCase();
    if (log.includes("using mupdf fallback")) throw new Error("Unexpected MuPDF fallback");
    for (const { file } of fixtures) {
      const matched = log.split(`${pdfiumOpenLog} '${file}',`.toLowerCase()).length - 1;
      if (matched < measuredCycles + 1) {
        throw new Error(`Expected PDFium opens for each cycle of ${file}, found ${matched}`);
      }
    }
    run.status = "complete";
    run.stage = "done";
  } catch (error) {
    run.status = "failed";
    const message = error instanceof Error ? error.message : String(error);
    run.error = `${run.stage}: ${message}`;
    throw new Error(run.error, { cause: error });
  } finally {
    save();
  }
}

await main();
