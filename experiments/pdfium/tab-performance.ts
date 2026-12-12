import { createHash } from "node:crypto";
import { existsSync, mkdirSync, readFileSync, renameSync, writeFileSync } from "node:fs";
import { release } from "node:os";
import { basename, dirname, join, normalize, resolve } from "node:path";
import { pdfiumOpenLog, pdfiumPin } from "../../cmd/solok-fetch-pdfium";
import { ControlClient, ControlCommand, withControlledSumatra } from "../../tests/control";
import { APP_NAME, EXE, SETTINGS_FILE, assemblePdf, pollUntil } from "../../tests/util";
import { FRAME_CLASS, waitForFrame } from "../../tests/win-automation";
import {
  getClassName,
  getWindowPid,
  getWindowRect,
  processGuiResources,
  processMemory,
  sendCopyDataW,
  setProcessDpiAware,
} from "../../tests/winapi";

const measuredCycles = 5;
const fixtureCount = 3;
const pagesPerFixture = 4;
const sampleMs = 100;
const settleDelays = [2000, 5000] as const;
const operationTimeoutMs = 15_000;
const sessionTimeoutMs = 150_000;
const ddeOpen = 0x44646557;
const windowPosition = "900x800@0x0";
const solokFrameClass = "SOLOK_PDF_FRAME";
const operationKinds = ["open", "switch", "zoom-150", "zoom-100", "close"] as const;
type OperationKind = (typeof operationKinds)[number];

function sampleProcess(pid: number, atMs: number, stage?: string) {
  const { privateBytes, workingSetBytes } = processMemory(pid);
  const { gdi, user, handles } = processGuiResources(pid);
  return { atMs, stage, privateBytes, workingSetBytes, gdi, user, handles };
}

type Sample = ReturnType<typeof sampleProcess>;
type Operation = {
  kind: OperationKind;
  document: string;
  startedAtMs: number;
  uiMs: number;
  renderIdleMs?: number;
  renderState?: string;
};
type Cycle = {
  number: number;
  before: Sample;
  operations: Operation[];
  samples: Sample[];
  afterClose: { delayMs: number; sample: Sample }[];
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

async function waitForDocument(client: ControlClient, file: string) {
  await pollUntil(
    () => client.request(ControlCommand.TestCurrentTab),
    ([code, state]) => {
      const match = /^path=(.+) page=([1-9]\d*)$/.exec(String(state));
      return code === 0 && !!match && pathKey(match[1]!) === pathKey(file);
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

function range(values: number[]): string {
  if (!values.length) return "—";
  const sorted = [...values].sort((a, b) => a - b);
  const median = (sorted[Math.floor((sorted.length - 1) / 2)]! + sorted[Math.floor(sorted.length / 2)]!) / 2;
  return `${median.toFixed(1)} (${sorted[0]!.toFixed(1)}–${sorted.at(-1)!.toFixed(1)})`;
}

const metrics = [
  ["privateBytes", "Private Bytes (MiB)", 1024 ** 2],
  ["workingSetBytes", "Working Set (MiB)", 1024 ** 2],
  ["gdi", "GDI objects", 1],
  ["user", "USER objects", 1],
  ["handles", "Process handles", 1],
] as const;

function markdown(status: string, sha: string, cycles: Cycle[]): string {
  const measured = cycles.filter((cycle) => cycle.number > 0 && cycle.completed);
  const operations = measured.flatMap((cycle) => cycle.operations);
  const baseline = cycles[0]?.afterClose.at(-1)?.sample;
  const last = measured.at(-1);
  const lines = [
    "## SolokPDF tab performance",
    "",
    `Commit \`${sha}\` · Release x64 · PDFium ${pdfiumPin.version}`,
    "",
    `Status: **${status}** · ${measured.length}/${measuredCycles} measured cycles complete.`,
    "The warm-up and unfinished cycles are excluded. See results.json and app.log for details.",
    "",
    "| Operation | UI / render samples | UI median (range) ms | Visible render idle median (range) ms |",
    "| --- | ---: | ---: | ---: |",
  ];
  for (const kind of operationKinds) {
    const rows = operations.filter((operation) => operation.kind === kind);
    const ui = rows.map((row) => row.uiMs);
    const render = rows.flatMap((row) => (row.renderIdleMs === undefined ? [] : [row.renderIdleMs]));
    lines.push(`| ${kind} | ${ui.length} / ${render.length} | ${range(ui)} | ${range(render)} |`);
  }
  lines.push(
    "",
    "| Counter | After warm-up | Sampled max | Last close +2 s | Last close +5 s | +5 s Δ from warm-up |",
    "| --- | ---: | ---: | ---: | ---: | ---: |",
  );
  const samples = measured.flatMap((cycle) => cycle.samples);
  for (const [key, label, scale] of metrics) {
    const format = (value: number | undefined) =>
      value === undefined ? "—" : (value / scale).toFixed(scale === 1 ? 0 : 2);
    const after = last?.afterClose[1]?.sample[key];
    const delta = baseline && after !== undefined ? after - baseline[key] : undefined;
    const peak = samples.reduce<number | undefined>((max, sample) => Math.max(max ?? 0, sample[key]), undefined);
    lines.push(
      "| " +
        [
          label,
          format(baseline?.[key]),
          format(peak),
          format(last?.afterClose[0]?.sample[key]),
          format(after),
          format(delta),
        ].join(" | ") +
        " |",
    );
  }
  lines.push(
    "",
    "UI time ends at observed tab or zoom state. Render idle includes visible target tiles. Final close has no PDF to render.",
    `Process counters use operation checkpoints and a ${sampleMs} ms sampler. Synchronous PDF opens can delay sampling.`,
    "Post-close samples are timed from the last PDF tab disappearing. Background cleanup can outlast these checkpoints.",
    "",
  );
  return lines.join("\n");
}

function saveText(path: string, data: string) {
  const next = path + ".tmp";
  writeFileSync(next, data);
  renameSync(next, path);
}

async function main() {
  const env = process.env;
  if (
    process.platform !== "win32" ||
    process.arch !== "x64" ||
    env.GITHUB_ACTIONS !== "true" ||
    env.GITHUB_EVENT_NAME !== "workflow_dispatch" ||
    env.RUNNER_ENVIRONMENT !== "github-hosted"
  ) {
    throw new Error("Run this measurement through the manual workflow on a GitHub-hosted Windows x64 runner");
  }
  const [, , exeArg, outArg] = process.argv;
  if (!exeArg || !outArg || !env.GITHUB_SHA)
    throw new Error("Expected the portable executable, output directory and workflow SHA");
  const exe = resolve(exeArg);
  const out = resolve(outArg);
  const settings = join(out, "settings");
  const logfile = join(out, "app.log");
  mkdirSync(settings, { recursive: true });
  const sha256 = (data: Uint8Array | string) => createHash("sha256").update(data).digest("hex");
  const fixtures = Array.from({ length: fixtureCount }, (_, i) => {
    const name = "tab-" + (i + 1) + ".pdf";
    const file = join(out, name);
    const data = makeFixture(i + 1);
    writeFileSync(file, data);
    return { name, file, sha256: sha256(data), bytes: Buffer.byteLength(data), pages: pagesPerFixture };
  });
  const run = {
    status: "incomplete",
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
      expectedFrameClass: solokFrameClass,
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
    sessionTimeoutMs,
    fixtures: fixtures.map(({ file, ...info }) => info),
    cycles: [] as Cycle[],
  };
  const save = () => {
    saveText(join(out, "results.json"), JSON.stringify(run, null, 2) + "\n");
    saveText(join(out, "summary.md"), markdown(run.status, run.sha, run.cycles));
  };
  const fixturePaths = new Set(fixtures.map(({ file }) => pathKey(file)));
  const work = (paths: string[]) => paths.filter((file) => fixturePaths.has(pathKey(file)));
  save();
  try {
    const configuredExe = env.SUMATRA_TEST_EXE;
    if (!configuredExe || pathKey(resolve(configuredExe)) !== pathKey(exe)) {
      throw new Error(`SUMATRA_TEST_EXE must be set before Bun starts to the measurement executable ${exe}`);
    }
    if (!existsSync(exe)) throw new Error(`Release executable does not exist: ${exe}`);
    if (pathKey(run.preflight.helperExecutable) !== pathKey(exe) || APP_NAME !== "SolokPDF") {
      throw new Error(`Helper resolved ${run.preflight.helperExecutable} as ${APP_NAME}. Expected SolokPDF at ${exe}.`);
    }
    if (FRAME_CLASS !== solokFrameClass) {
      throw new Error(`Helper expects window class ${FRAME_CLASS}. Expected ${solokFrameClass}.`);
    }
    writeFileSync(
      join(settings, SETTINGS_FILE),
      "RestoreSession = false\nRememberStatePerDocument = false\nShowStartPage = true\nShowToc = false\nDefaultDisplayMode = Single Page\nDefaultZoom = 100\n",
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
        const start = performance.now();
        const snapshot = (stage?: string) => sampleProcess(pid, performance.now() - start, stage);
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
            throw new Error(`Could not find a valid ${solokFrameClass} window for process ${pid}`);
          }
          run.preflight.windowHandle = frame;
          const windowClass = getClassName(frame);
          run.preflight.windowClass = windowClass;
          if (windowClass !== solokFrameClass) {
            throw new Error(`Window ${frame} has class ${windowClass}. Expected ${solokFrameClass}.`);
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
          for (let number = 0; number <= measuredCycles; number++) {
            run.stage = "cycle " + number + " start";
            const before = snapshot("cycle start");
            const cycle: Cycle = {
              number,
              before,
              operations: [],
              samples: [before],
              afterClose: [],
              completed: false,
            };
            run.cycles.push(cycle);
            save();
            const timer = setInterval(() => {
              if (interrupted) return;
              try {
                cycle.samples.push(snapshot());
              } catch (error) {
                interrupt(error);
              }
            }, sampleMs);
            const measure = async (kind: OperationKind, file: string, action: () => Promise<boolean>) => {
              const document = basename(file);
              const step = `${kind} ${document}`;
              run.stage = `cycle ${number} ${step}`;
              cycle.samples.push(snapshot(step + " before"));
              const began = performance.now();
              const render = await action();
              const uiAt = performance.now();
              const operation: Operation = { kind, document, startedAtMs: began - start, uiMs: uiAt - began };
              cycle.operations.push(operation);
              cycle.samples.push(snapshot(step + " UI complete"));
              if (render) {
                operation.renderState = await client.waitForRenderIdle(operationTimeoutMs);
                operation.renderIdleMs = performance.now() - began;
                cycle.samples.push(snapshot(step + " render idle"));
              }
              return uiAt;
            };
            try {
              if (work((await readTabs(client)).paths).length)
                throw new Error("Fixture tabs remained from the previous cycle");
              for (const { file } of fixtures) {
                await measure("open", file, async () => {
                  if (!sendCopyDataW(frame, ddeOpen, '[Open("' + file + '",0,1,0)]'))
                    throw new Error("Open failed for " + file);
                  await waitForDocument(client, file);
                  return true;
                });
              }
              const opened = await readTabs(client);
              if (work(opened.paths).length !== fixtures.length) throw new Error("Not all fixture PDFs opened as tabs");
              for (const { file } of fixtures.slice(0, 2)) {
                const index = opened.paths.findIndex((path) => pathKey(path) === pathKey(file));
                await measure("switch", file, async () => {
                  const selected = await client.selectTab(index);
                  if (selected.idx !== index) throw new Error("Cannot select " + file);
                  await waitForDocument(client, file);
                  return true;
                });
              }
              for (const zoom of [150, 100] as const) {
                await measure(zoom === 150 ? "zoom-150" : "zoom-100", fixtures[1]!.file, async () => {
                  await invoke(client, "CmdZoom" + zoom);
                  await pollUntil(
                    () => client.request(ControlCommand.TestCurrentPdf, ["zoom"]),
                    ([code, state]) => code === 0 && Number(String(state).split("=")[1]) === zoom,
                    { timeoutMs: operationTimeoutMs, intervalMs: 10, error: ([, state]) => "Unexpected zoom " + state },
                  );
                  return true;
                });
              }
              let lastCloseAt = 0;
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
              for (const delayMs of settleDelays) {
                await Bun.sleep(Math.max(0, lastCloseAt + delayMs - performance.now()));
                const sample = snapshot(`all tabs closed +${delayMs} ms`);
                cycle.afterClose.push({ delayMs, sample });
                cycle.samples.push(sample);
              }
              if (interrupted) throw interrupted;
              cycle.completed = true;
              save();
              console.log("Finished cycle " + number + "/" + measuredCycles);
            } finally {
              clearInterval(timer);
            }
          }
          run.stage = "quit";
        } catch (error) {
          throw interrupted ?? error;
        } finally {
          clearTimeout(deadline);
        }
      },
      ["-appdata", settings, "-window-pos", windowPosition, "-log-to-file", logfile],
      { env: { ...env, SOLOKPDF_ENGINE: "pdfium" } },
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
