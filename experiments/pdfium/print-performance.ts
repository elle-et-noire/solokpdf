import { createHash } from "node:crypto";
import { mkdirSync, readFileSync, renameSync, writeFileSync } from "node:fs";
import { release } from "node:os";
import { basename, dirname, join, resolve } from "node:path";
import { pdfiumPin } from "../../cmd/solok-fetch-pdfium";
import { ControlCommand, type ControlArg, type ControlClient, withControlledSumatra } from "../../tests/control";
import { APP_NAME, EXE, SETTINGS_FILE, assemblePdf, pollUntil } from "../../tests/util";
import { FRAME_CLASS, findCanvas, waitForFrame } from "../../tests/win-automation";
import { getClientRect, getWindowPid, getWindowRect, setProcessDpiAware } from "../../tests/winapi";
import {
  qpcMilliseconds,
  readQpc,
  settleDelays,
  settleTarget,
  type PrintSample,
  withPrintSampler,
} from "./print-performance-sampler";

const sizes = [
  { name: "small", pages: 4, width: 256, height: 192 },
  { name: "medium", pages: 8, width: 1024, height: 768 },
] as const;
const edits = ["clean", "form", "annotation", "redaction"] as const;
const repetitions = 5;
const caseTimeoutMs = 90_000;
const windowPosition = "900x800@0x0";
const frameClass = "SOLOK_PDF_FRAME";
const formValue = "Committed form value";
const redactedText = "REDACTME";
const remainingText = "KEEPWORD";
type Edit = (typeof edits)[number];

function makeFixture({ pages, width, height }: (typeof sizes)[number]): Buffer {
  const pageObjects: string[] = [];
  const objects = [
    "<< /Type /Catalog /Pages 2 0 R /AcroForm << /Fields [4 0 R] /DR << /Font << /F1 3 0 R >> >> /DA (/F1 18 Tf 0 g) >> >>",
    "",
    "<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>",
    "<< /Type /Annot /Subtype /Widget /FT /Tx /T (entry) /V (Original) /Rect [50 80 360 130] /P 6 0 R /F 4 /DA (/F1 18 Tf 0 g) >>",
    "<< /Type /Annot /Subtype /Redact /P 6 0 R /Rect [66 690 250 725] /QuadPoints [66 725 250 725 66 690 250 690] >>",
  ];
  for (let page = 1; page <= pages; page++) {
    const pageObject = objects.length + 1;
    pageObjects.push(`${pageObject} 0 R`);
    const annots = page === 1 ? " /Annots [4 0 R 5 0 R]" : "";
    const text =
      page === 1
        ? `BT /F1 24 Tf 72 700 Td (${redactedText}) Tj ET\nBT /F1 24 Tf 300 700 Td (${remainingText}) Tj ET`
        : `BT /F1 24 Tf 72 700 Td (Page ${page}) Tj ET`;
    const content = `${text}\nq 480 0 0 360 66 205 cm /Im Do Q\n`;
    // Distinct uncompressed image streams keep the input size deterministic.
    const image = Buffer.alloc(width * height * 3);
    let seed = page;
    for (let i = 0; i < image.length; i++) {
      seed ^= seed << 13;
      seed ^= seed >>> 17;
      seed ^= seed << 5;
      image[i] = seed & 255;
    }
    objects.push(
      `<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] /Resources << /Font << /F1 3 0 R >> /XObject << /Im ${pageObject + 2} 0 R >> >> /Contents ${pageObject + 1} 0 R${annots} >>`,
      `<< /Length ${content.length} >>\nstream\n${content}endstream`,
      `<< /Type /XObject /Subtype /Image /Width ${width} /Height ${height} /ColorSpace /DeviceRGB /BitsPerComponent 8 /Length ${image.length} >>\nstream\n${image.toString("latin1")}\nendstream`,
    );
  }
  objects[1] = `<< /Type /Pages /Count ${pages} /Kids [${pageObjects.join(" ")}] >>`;
  return Buffer.from(assemblePdf(objects), "latin1");
}

async function query(client: ControlClient, command: ControlCommand, args: ControlArg[] = []): Promise<string> {
  const [code, value] = await client.request(command, args);
  if (code !== 0) throw new Error(`${ControlCommand[command]} ${JSON.stringify(args)}: ${value}`);
  return String(value);
}

async function applyEdit(client: ControlClient, frame: number, edit: Edit) {
  switch (edit) {
    case "clean":
      return;
    case "form": {
      const [code, state] = await client.setFormField(1, 0, formValue);
      if (code !== 0 || !String(state).includes(`after='${formValue}'`) || !String(state).includes("refreshFailed=0")) {
        throw new Error(`Form value did not commit: ${state}`);
      }
      return;
    }
    case "annotation": {
      const canvas = findCanvas(frame);
      if (!canvas) throw new Error("Missing annotation canvas");
      const rect = getClientRect(canvas);
      if (rect.right <= 0 || rect.bottom <= 0) throw new Error("Empty annotation canvas");
      await query(client, ControlCommand.TestInvokeCommand, [
        "CmdCreateAnnotSquare",
        rect.right >> 1,
        rect.bottom >> 1,
      ]);
      await pollUntil(
        () => query(client, ControlCommand.TestMarkupAnnots),
        (state) => state.includes("type=Square page=1") && state.includes("modified=1"),
        { error: (state) => "Square annotation was not added: " + state },
      );
      return;
    }
    case "redaction": {
      await pollUntil(
        () => query(client, ControlCommand.TestMarkupAnnots),
        (state) => state.includes("type=Redact page=1") && state.includes(redactedText),
        { error: (state) => "Redaction fixture did not load: " + state },
      );
      await query(client, ControlCommand.TestInvokeCommand, ["CmdApplyRedactions"]);
      await pollUntil(
        () => query(client, ControlCommand.TestMarkupAnnots),
        (state) => {
          const text = /^page1text=(.*)$/m.exec(state)?.[1] ?? "";
          return (
            !state.includes("type=Redact") &&
            state.includes("modified=1") &&
            !text.includes(redactedText) &&
            text.includes(remainingText)
          );
        },
        { error: (state) => "Redaction was not applied: " + state },
      );
    }
  }
}

type BoundaryMemory = Pick<PrintSample, "privateBytes" | "workingSetBytes">;
type PrintProfile = {
  pdfium: number;
  edited: number;
  independent: number;
  copyStart: string;
  copyEnd: string;
  renderStart: string;
  renderEnd: string;
  releaseEnd: string;
  before: BoundaryMemory;
  copied: BoundaryMemory;
  released: BoundaryMemory;
};
type MemoryPhase = "before" | "copied" | "released";
type ProfileReply = Omit<PrintProfile, MemoryPhase> & Record<MemoryPhase, Record<keyof BoundaryMemory, string>>;
type FailedTrial = {
  number: number;
  frequency: number;
  response?: string;
  samples?: PrintSample[];
  settled?: { delayMs: number; sample: PrintSample }[];
  error?: string;
};
type SampleMetrics = Omit<PrintSample, "from" | "to">;
type Measurement = {
  number: number;
  profile: PrintProfile;
  createMs: number;
  renderMs: number;
  firstPageMs: number;
  releaseMs: number;
  copySamples: number;
  copyPeak: SampleMetrics | null;
  sampledBefore: PrintSample;
  sampledReleased: PrintSample;
  sampledReleaseLagMs: number;
  samples: PrintSample[];
  settled: { delayMs: number; actualMs: number; sample: PrintSample }[];
};
type PrintCase = {
  size: string;
  edit: Edit;
  fixture: string;
  rectangle?: ReturnType<typeof getWindowRect>;
  frequency?: number;
  requestedSampleMs?: number;
  measurements: Measurement[];
  failedTrial?: FailedTrial;
};

function readBytes(value: string): number {
  const bytes = Number(value);
  if (typeof value !== "string" || !/^\d+$/.test(value) || !Number.isSafeInteger(bytes)) {
    throw new Error("Byte count exceeds JavaScript integer precision or is invalid: " + value);
  }
  return bytes;
}

function readMemory(memory: ProfileReply[MemoryPhase]): BoundaryMemory {
  return {
    privateBytes: readBytes(memory.privateBytes),
    workingSetBytes: readBytes(memory.workingSetBytes),
  };
}

function sampleInterval(sample: PrintSample, previousEnd: bigint) {
  const from = readQpc(sample.from);
  const to = readQpc(sample.to);
  if (from < previousEnd || to < from) throw new Error("Non-monotonic print sampler ticks");
  return { from, to };
}

function maxMetrics(samples: PrintSample[]): SampleMetrics | null {
  if (!samples.length) return null;
  return {
    privateBytes: Math.max(...samples.map((s) => s.privateBytes)),
    workingSetBytes: Math.max(...samples.map((s) => s.workingSetBytes)),
    gdi: Math.max(...samples.map((s) => s.gdi)),
    user: Math.max(...samples.map((s) => s.user)),
    handles: Math.max(...samples.map((s) => s.handles)),
  };
}

function median(values: number[]): string {
  if (!values.length) return "—";
  const sorted = [...values].sort((a, b) => a - b);
  return ((sorted[Math.floor((sorted.length - 1) / 2)]! + sorted[Math.floor(sorted.length / 2)]!) / 2).toFixed(2);
}

function summary(status: string, sha: string, cases: PrintCase[]) {
  const lines = [
    "## SolokPDF print snapshot performance",
    "",
    `Commit ${sha} · Release x64 · PDFium ${pdfiumPin.version} · **${status}**`,
    "",
    "| Case | Measured | Create median (ms) | Render median (ms) | To first page median (ms) | Copy sampled trials | Max sampled Δ PB / WS (MiB) |",
    "| --- | ---: | ---: | ---: | ---: | ---: | ---: |",
  ];
  const mib = 1024 ** 2;
  for (const c of cases) {
    const rows = c.measurements.filter((m) => m.number > 0);
    const sampled = rows.filter((m) => m.copyPeak !== null);
    const peak = (key: keyof BoundaryMemory) =>
      sampled.length
        ? (Math.max(...sampled.map((m) => m.copyPeak![key] - m.profile.before[key])) / mib).toFixed(2)
        : "—";
    lines.push(
      `| ${c.size} / ${c.edit} | ${rows.length}/${repetitions} | ${median(rows.map((m) => m.createMs))} | ${median(rows.map((m) => m.renderMs))} | ${median(rows.map((m) => m.firstPageMs))} | ${sampled.length} | ${peak("privateBytes")} / ${peak("workingSetBytes")} |`,
    );
  }
  lines.push(
    "",
    "| Case | Before copy PB / WS | After copy PB / WS | Released PB / WS | +2 s PB / WS | +5 s PB / WS |",
    "| --- | ---: | ---: | ---: | ---: | ---: |",
  );
  const memoryMedian = (points: BoundaryMemory[]) =>
    `${median(points.map((m) => m.privateBytes / mib))} / ${median(points.map((m) => m.workingSetBytes / mib))}`;
  for (const c of cases) {
    const rows = c.measurements.filter((m) => m.number > 0);
    const values = [
      ...(["before", "copied", "released"] as const).map((phase) => memoryMedian(rows.map((m) => m.profile[phase]))),
      ...[0, 1].map((i) => memoryMedian(rows.map((m) => m.settled[i]!.sample))),
    ];
    lines.push(`| ${c.size} / ${c.edit} | ${values.join(" | ")} |`);
  }
  lines.push(
    "",
    "| Case | Last +5 s PB / WS (MiB) | Last +5 s GDI / USER / handles | +5 s Δ from warm-up PB / WS (MiB) | Δ GDI / USER / handles |",
    "| --- | ---: | ---: | ---: | ---: |",
  );
  for (const c of cases) {
    const first = c.measurements.find((m) => m.number === 0)?.settled.at(-1)?.sample;
    const last = c.measurements.findLast((m) => m.number > 0)?.settled.at(-1)?.sample;
    if (!first || !last) continue;
    lines.push(
      `| ${c.size} / ${c.edit} | ${(last.privateBytes / mib).toFixed(2)} / ${(last.workingSetBytes / mib).toFixed(2)} | ${last.gdi} / ${last.user} / ${last.handles} | ${((last.privateBytes - first.privateBytes) / mib).toFixed(2)} / ${((last.workingSetBytes - first.workingSetBytes) / mib).toFixed(2)} | ${last.gdi - first.gdi} / ${last.user - first.user} / ${last.handles - first.handles} |`,
    );
  }
  lines.push(
    "",
    "First page is rendered to an in-memory pixmap at scale 1. Creation, rendering and release are timed on the UI thread. PB and WS are in MiB.",
    "The sampler requests 1 ms intervals. A dash means no complete sample fell within the copy phase.",
    "results.json contains exact phase boundary memory readings, timed sampler points and all post-release checkpoints.",
    "",
  );
  return lines.join("\n");
}

function hash(data: Buffer) {
  return createHash("sha256").update(data).digest("hex");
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
  if (!env.GITHUB_SHA || !env.SUMATRA_TEST_EXE || !process.argv[2]) {
    throw new Error("Expected a workflow SHA, SUMATRA_TEST_EXE and output directory");
  }
  const exe = resolve(env.SUMATRA_TEST_EXE);
  const out = resolve(process.argv[2]);
  mkdirSync(out, { recursive: true });
  const run = {
    sha: env.GITHUB_SHA,
    runId: env.GITHUB_RUN_ID,
    runAttempt: env.GITHUB_RUN_ATTEMPT,
    runnerImage: env.ImageOS,
    runnerImageVersion: env.ImageVersion,
    os: release(),
    build: "Release x64",
    pdfiumVersion: pdfiumPin.version,
    executable: exe,
    binaries: [] as { name: string; sha256: string }[],
    status: "incomplete",
    stage: "executable preflight",
    error: null as string | null,
    fixtures: [] as { name: string; bytes: number; sha256: string; pages: number; width: number; height: number }[],
    cases: [] as PrintCase[],
  };
  const save = () => {
    const temp = join(out, "results.json.tmp");
    writeFileSync(temp, JSON.stringify(run, null, 2) + "\n");
    renameSync(temp, join(out, "results.json"));
    writeFileSync(join(out, "summary.md"), summary(run.status, run.sha, run.cases));
  };
  save();
  try {
    if (resolve(EXE).toLowerCase() !== exe.toLowerCase() || APP_NAME !== "SolokPDF" || FRAME_CLASS !== frameClass) {
      throw new Error(`Expected SolokPDF and ${frameClass} at ${exe}, got ${APP_NAME} and ${FRAME_CLASS} at ${EXE}`);
    }
    run.binaries = [exe, join(dirname(exe), "pdfium.dll"), join(dirname(exe), "libsumatrapdf.dll")].map((file) => ({
      name: basename(file),
      sha256: hash(readFileSync(file)),
    }));
    setProcessDpiAware();
    for (const size of sizes) {
      run.stage = `generate ${size.name} PDF`;
      const name = `${size.name}.pdf`;
      const file = join(out, name);
      const pdf = makeFixture(size);
      const digest = hash(pdf);
      writeFileSync(file, pdf);
      run.fixtures.push({ ...size, name, bytes: pdf.length, sha256: digest });
      for (const edit of edits) {
        const tag = `${size.name}-${edit}`;
        const settings = join(out, "settings", tag);
        const printCase: PrintCase = { size: size.name, edit, fixture: name, measurements: [] };
        run.cases.push(printCase);
        run.stage = `${tag} startup`;
        save();
        mkdirSync(settings, { recursive: true });
        writeFileSync(
          join(settings, SETTINGS_FILE),
          "RestoreSession = false\nRememberStatePerDocument = false\nShowToc = false\n",
        );
        await withControlledSumatra(
          exe,
          async (client, proc) => {
            const deadline = setTimeout(() => {
              client.close();
              proc.kill();
            }, caseTimeoutMs);
            try {
              const frame = await waitForFrame(proc.pid);
              if (!frame || getWindowPid(frame) !== proc.pid) throw new Error("Missing SolokPDF frame");
              const rectangle = getWindowRect(frame);
              if (rectangle.right <= rectangle.left || rectangle.bottom <= rectangle.top) {
                throw new Error("Empty SolokPDF frame rectangle");
              }
              printCase.rectangle = rectangle;
              const document = await query(client, ControlCommand.TestCurrentTab);
              if (document.toLowerCase() !== `path=${file} page=1`.toLowerCase()) {
                throw new Error("Unexpected input " + document);
              }
              await client.setNotificationsEnabled(false);
              await client.waitForRenderIdle();
              run.stage = `${tag} prepare edit`;
              await applyEdit(client, frame, edit);
              await client.waitForRenderIdle();
              await withPrintSampler(proc.pid, async (sampler) => {
                printCase.frequency = sampler.frequency;
                printCase.requestedSampleMs = sampler.sampleMs;
                const ms = (ticks: bigint) => qpcMilliseconds(ticks, sampler.frequency);
                for (let number = 0; number <= repetitions; number++) {
                  run.stage = `${tag} print ${number || "warm-up"}`;
                  const trial: FailedTrial = { number, frequency: sampler.frequency };
                  try {
                    await sampler.start();
                    let response: string;
                    let samples: PrintSample[];
                    try {
                      response = await query(client, ControlCommand.TestCurrentPdf, ["print-page", 1, "profile"]);
                      trial.response = response;
                    } finally {
                      samples = await sampler.stop();
                      trial.samples = samples;
                    }
                    const reply: ProfileReply = JSON.parse(response);
                    const profile: PrintProfile = {
                      ...reply,
                      before: readMemory(reply.before),
                      copied: readMemory(reply.copied),
                      released: readMemory(reply.released),
                    };
                    if (
                      profile.pdfium !== 1 ||
                      profile.independent !== 1 ||
                      profile.edited !== Number(edit !== "clean")
                    ) {
                      throw new Error("Unexpected print snapshot route: " + response);
                    }
                    const copyStart = readQpc(profile.copyStart);
                    const copyEnd = readQpc(profile.copyEnd);
                    const renderStart = readQpc(profile.renderStart);
                    const renderEnd = readQpc(profile.renderEnd);
                    const releaseEnd = readQpc(profile.releaseEnd);
                    if (
                      copyEnd < copyStart ||
                      renderStart < copyEnd ||
                      renderEnd < renderStart ||
                      releaseEnd < renderEnd
                    ) {
                      throw new Error("Non-monotonic print phase ticks");
                    }
                    const duringCopy: PrintSample[] = [];
                    let sampledBefore: PrintSample | undefined;
                    let sampledReleased: PrintSample | undefined;
                    let previousEnd = 0n;
                    for (const sample of samples) {
                      const { from, to } = sampleInterval(sample, previousEnd);
                      previousEnd = to;
                      if (to <= copyStart) sampledBefore = sample;
                      if (from >= releaseEnd) sampledReleased ??= sample;
                      if (from >= copyStart && to <= copyEnd) duringCopy.push(sample);
                    }
                    if (!sampledBefore || !sampledReleased) {
                      throw new Error(
                        `Sampler did not bracket ${profile.copyStart}–${profile.releaseEnd} with ${samples.length} samples`,
                      );
                    }
                    trial.settled = await sampler.settle(releaseEnd);
                    if (trial.settled.length !== settleDelays.length) throw new Error("Missing post-release samples");
                    const settled = trial.settled.map(({ delayMs, sample }, i) => {
                      const { from, to } = sampleInterval(sample, previousEnd);
                      previousEnd = to;
                      const next = settleDelays[i + 1];
                      const actualMs = ms(from - releaseEnd);
                      if (
                        delayMs !== settleDelays[i] ||
                        from < settleTarget(releaseEnd, sampler.frequency, delayMs) ||
                        (next !== undefined && to > settleTarget(releaseEnd, sampler.frequency, next))
                      ) {
                        throw new Error(`Invalid +${delayMs} ms sample at +${actualMs.toFixed(3)} ms`);
                      }
                      return { delayMs, actualMs, sample };
                    });
                    printCase.measurements.push({
                      number,
                      profile,
                      createMs: ms(copyEnd - copyStart),
                      renderMs: ms(renderEnd - renderStart),
                      firstPageMs: ms(renderEnd - copyStart),
                      releaseMs: ms(releaseEnd - renderEnd),
                      copySamples: duringCopy.length,
                      copyPeak: maxMetrics(duringCopy),
                      sampledBefore,
                      sampledReleased,
                      sampledReleaseLagMs: ms(readQpc(sampledReleased.from) - releaseEnd),
                      samples,
                      settled,
                    });
                    save();
                    if (number === 0) {
                      console.log(
                        `${tag}: warm-up clock validated, release samples at ${settled.map((s) => s.actualMs.toFixed(2)).join(", ")} ms`,
                      );
                    }
                  } catch (error) {
                    trial.error = error instanceof Error ? error.message : String(error);
                    printCase.failedTrial = trial;
                    save();
                    throw error;
                  }
                }
              });
              run.stage = `${tag} quit`;
            } finally {
              clearTimeout(deadline);
            }
          },
          [
            "-appdata",
            settings,
            "-window-pos",
            windowPosition,
            "-view",
            "single page",
            "-zoom",
            "fit page",
            "-log-to-file",
            join(out, tag + ".log"),
            file,
          ],
          { env: { ...env, SOLOKPDF_ENGINE: "pdfium" } },
        );
        if (hash(readFileSync(file)) !== digest) throw new Error("The original PDF changed during " + tag);
        console.log(`${tag}: warm-up and ${repetitions} measured copies complete`);
      }
    }
    run.status = "complete";
    run.stage = "done";
  } catch (error) {
    run.status = "failed";
    run.error = `${run.stage}: ${error instanceof Error ? error.message : error}`;
    throw new Error(run.error, { cause: error });
  } finally {
    save();
  }
}

await main();
