import { createHash } from "node:crypto";
import { existsSync, mkdirSync, readFileSync, readdirSync, writeFileSync } from "node:fs";
import { join, resolve } from "node:path";
import { dlopen, FFIType, ptr } from "bun:ffi";
import { makePng, makeTextPdf } from "../../tests/util";
import {
  captureWindowToPng,
  enumWindows,
  getClassName,
  getClientRect,
  getWindowPid,
  getWindowRect,
  getWindowText,
  isWindowVisible,
  postMessage,
  processEntries,
  processGuiResources,
  processMemory,
  setProcessDpiAware,
  WM_CLOSE,
} from "../../tests/winapi";
import { findCanvas } from "../../tests/win-automation";
import { openQpcClock, qpcMilliseconds, settleTarget } from "./process-performance-sampler";

if (
  process.platform !== "win32" ||
  process.arch !== "x64" ||
  process.env.GITHUB_ACTIONS !== "true" ||
  process.env.GITHUB_EVENT_NAME !== "workflow_dispatch" ||
  process.env.RUNNER_ENVIRONMENT !== "github-hosted"
)
  throw new Error("Requires a manually dispatched GitHub-hosted Windows x64 runner");

const input = resolve(process.argv[2]!);
const output = resolve(process.argv[3]!);
mkdirSync(output, { recursive: true });
setProcessDpiAware();

const { symbols: kernel } = dlopen("kernel32.dll", {
  OpenProcess: { args: [FFIType.u32, FFIType.bool, FFIType.u32], returns: FFIType.u64 },
  CloseHandle: { args: [FFIType.u64], returns: FFIType.bool },
});
const { symbols: psapi } = dlopen("psapi.dll", {
  GetProcessMemoryInfo: { args: [FFIType.u64, FFIType.ptr, FFIType.u32], returns: FFIType.bool },
});
const { symbols: user } = dlopen("user32.dll", {
  GetDpiForWindow: { args: [FFIType.u64], returns: FFIType.u32 },
});
const clock = openQpcClock();
const times = [2000, 5000, 10000];
type Entry = NonNullable<ReturnType<typeof processEntries>>[number];
type Condition = "A" | "B";
const timed = (start: bigint) => qpcMilliseconds(clock.ticks() - start, clock.frequency);

function maybe<T>(read: () => T): T | null {
  try {
    return read();
  } catch {
    return null;
  }
}

function memory(pid: number) {
  // Windows x64 PROCESS_MEMORY_COUNTERS_EX2. All three counters are bytes.
  const queryLimitedInformation = 0x1000;
  const handle = kernel.OpenProcess(queryLimitedInformation, false, pid);
  const counters = Buffer.alloc(96);
  counters.writeUInt32LE(counters.length);
  try {
    if (handle && psapi.GetProcessMemoryInfo(handle, ptr(counters), counters.length)) {
      return {
        privateWorkingSetBytes: Number(counters.readBigUInt64LE(80)),
        privateBytes: Number(counters.readBigUInt64LE(72)),
        workingSetBytes: Number(counters.readBigUInt64LE(16)),
      };
    }
  } finally {
    if (handle) kernel.CloseHandle(handle);
  }
  return {
    privateWorkingSetBytes: null,
    privateBytes: null,
    workingSetBytes: null,
    ...maybe(() => processMemory(pid)),
  };
}

function geometry(pid: number) {
  let frame = 0;
  enumWindows((hwnd) => {
    if (getWindowPid(hwnd) !== pid || !["SOLOK_PDF_FRAME", "SUMATRA_PDF_FRAME"].includes(getClassName(hwnd)))
      return true;
    if (!isWindowVisible(hwnd)) return true;
    frame = hwnd;
    return false;
  });
  if (!frame) return null;
  const canvas = findCanvas(frame);
  return {
    frame,
    canvas,
    frameRect: getWindowRect(frame),
    canvasClient: canvas ? getClientRect(canvas) : null,
    dpi: user.GetDpiForWindow(frame) || null,
    title: getWindowText(frame),
  };
}

const docs = join(output, "..", "synthetic-docs");
mkdirSync(docs, { recursive: true });
const fixture = Array.from({ length: 32 }, (_, i) => {
  const title = `Home fixture ${String(i + 1).padStart(2, "0")}`;
  const path = join(docs, title + ".pdf");
  writeFileSync(path, makeTextPdf(title));
  return {
    path,
    pngName: createHash("md5").update(path).digest("hex") + ".png",
    png: makePng(150, 212, [7, 137 + (i % 5), 179]),
  };
});

function installFixture(dir: string, condition: Condition) {
  const records = condition === "B" ? fixture : [];
  const settings = [
    "UiLanguage = en",
    "CheckForUpdates = false",
    "RestoreSession = false",
    "RememberOpenedFiles = true",
    "ShowStartPage = true",
    "HomePageViewMode = thumbnails",
    "ThumbnailsType = full",
    "Theme = Light",
    "FileStates [",
    ...records.flatMap(({ path }, i) => ["  [", `    FilePath = ${path}`, `    OpenCount = ${32 - i}`, "  ]"]),
    "]",
    "",
  ].join("\n");
  writeFileSync(join(dir, "SolokPDF-settings.txt"), settings);
  if (records.length) {
    const cache = join(dir, "sumatrapdfcache");
    mkdirSync(cache);
    for (const { pngName, png } of records) writeFileSync(join(cache, pngName), png);
  }
}

function processDetails(ids: number[]) {
  const source = `
    $rows = foreach ($targetId in @(${ids.join(",")})) {
      $p = Get-CimInstance Win32_Process -Filter "ProcessId=$targetId" -ErrorAction SilentlyContinue
      $dlls = $null
      try {
        $observed = Get-Process -Id $targetId -ErrorAction Stop
        $dlls = @($observed.Modules | Where-Object { $_.ModuleName -match '^(dbghelp|dbgcore|pdfium|WebView2Loader|EmbeddedBrowserWebView)\\.dll$' } |
          ForEach-Object { @{name=$_.ModuleName; path=$_.FileName} })
      } catch { }
      @{pid=$targetId; name=$p.Name; helperFlag=if ($p.CommandLine) { $p.CommandLine -match '(^| )-crash-dump-helper( |$)' } else { $null }; modules=$dlls}
    }
    ConvertTo-Json -InputObject @($rows) -Depth 5 -Compress
  `;
  const proc = Bun.spawnSync(["powershell.exe", "-NoProfile", "-NonInteractive", "-Command", source], {
    timeout: 10000,
  });
  return proc.exitCode === 0 ? maybe(() => JSON.parse(proc.stdout.toString())) : null;
}

async function vmmap(pid: number, name: string) {
  const exe = process.env.STARTUP_VMMAP;
  if (!exe || !existsSync(exe)) return { pid, status: "tool unavailable" };
  const csv = join(output, `vmmap-${name}.csv`);
  const proc = Bun.spawn([exe, "-accepteula", "-p", String(pid), csv], { stdout: "ignore", stderr: "ignore" });
  const code = await Promise.race([proc.exited, Bun.sleep(15000).then(() => null)]);
  if (code === null) proc.kill();
  await proc.exited;
  return { pid, status: code === 0 && existsSync(csv) ? "exported" : "unavailable", code };
}

const stage = join(output, "..", "startup-trials");
mkdirSync(stage, { recursive: true });
const measured = ["A", "B", "B", "A", "A", "B"] as const;

async function trial(condition: Condition, index: number, diagnostic = false) {
  const name = diagnostic ? "diagnostic" : `${index + 1}-${condition}`;
  const dir = join(stage, name);
  const expand = Bun.spawnSync(
    [
      "pwsh",
      "-NoProfile",
      "-NonInteractive",
      "-Command",
      `Expand-Archive -LiteralPath '${input}' -DestinationPath '${dir}' -ErrorAction Stop`,
    ],
    { timeout: 30000 },
  );
  if (expand.exitCode !== 0) throw new Error(expand.stderr.toString() || "ZIP extraction failed");
  if (readdirSync(dir, { recursive: true }).some((path) => path.toLowerCase().endsWith(".pdb"))) {
    throw new Error("External PDB found in extracted ZIP");
  }
  const exe = join(dir, "SolokPDF.exe");
  if (!existsSync(exe) || !existsSync(join(dir, "pdfium.dll"))) throw new Error("Unexpected ZIP contents");
  installFixture(dir, condition);
  const log = join(dir, "diagnostic.log");
  const args = [exe, "-for-testing", "-appdata", dir, "-window-pos", "900x700@20x20"];
  if (diagnostic) args.push("-log-to-file", log);
  const start = clock.ticks();
  const proc = Bun.spawn(args, { cwd: dir, stdout: "ignore", stderr: "ignore" });
  const spawnMs = timed(start);
  const seen = new Map<number, Entry & { firstSeenMs: number }>();
  let snapshotFailures = 0;

  const descendants = () => {
    const entries = processEntries();
    if (!entries) {
      snapshotFailures++;
      return null;
    }
    const parents = new Set([proc.pid, ...seen.keys()]);
    const children: Entry[] = [];
    // A snapshot can report a descendant before its parent.
    for (let added = true; added; ) {
      added = false;
      for (const entry of entries) {
        if (parents.has(entry.parentPid) && !parents.has(entry.pid)) {
          parents.add(entry.pid);
          if (!seen.has(entry.pid)) seen.set(entry.pid, { ...entry, firstSeenMs: timed(start) });
          added = true;
        }
      }
    }
    for (const entry of entries) if (entry.pid !== proc.pid && parents.has(entry.pid)) children.push(entry);
    return children;
  };

  try {
    const samples = [];
    for (const delay of diagnostic ? [5000] : times) {
      const target = settleTarget(start, clock.frequency, delay);
      for (let left = target - clock.ticks(); left > 0n; left = target - clock.ticks()) {
        descendants();
        await Bun.sleep(Math.max(1, Math.min(125, Math.ceil(qpcMilliseconds(left, clock.frequency)))));
      }
      const observedAtMs = timed(start);
      const children = descendants();
      const pids = [{ pid: proc.pid, parentPid: process.pid, exe: "SolokPDF.exe" }, ...(children ?? [])];
      const processes = pids.map((entry) => {
        const atMs = timed(start);
        const gui = maybe(() => processGuiResources(entry.pid));
        return {
          ...entry,
          atMs,
          ...memory(entry.pid),
          gdi: gui?.gdi ?? null,
          user: gui?.user ?? null,
          handles: gui?.handles ?? null,
        };
      });
      const totalPrivateWorkingSetBytes =
        children !== null && processes.every((p) => p.privateWorkingSetBytes !== null)
          ? processes.reduce((sum, p) => sum + p.privateWorkingSetBytes!, 0)
          : null;
      samples.push({
        delay,
        observedAtMs,
        geometry: geometry(proc.pid),
        childrenObserved: children !== null,
        processes,
        totalPrivateWorkingSetBytes,
      });
    }
    const details = processDetails([proc.pid, ...seen.keys()]);
    const gui = geometry(proc.pid);
    const screenshot =
      !diagnostic && (index === 0 || index === 1) && gui?.canvas
        ? captureWindowToPng(gui.canvas, join(output, `home-${condition}.png`))
        : null;
    const vmmapExports = [];
    if (diagnostic) {
      for (const { pid } of samples[0]!.processes)
        vmmapExports.push(await vmmap(pid, pid === proc.pid ? "main" : `child-${pid}`));
    }
    const logs =
      diagnostic && existsSync(log)
        ? readFileSync(log, "utf8")
            .split(/\r?\n/)
            .filter((line) => /InitializeDbgHelp|DynSymInitializeW|LoadSettings/.test(line))
        : null;
    return {
      name,
      condition,
      diagnostic,
      pid: proc.pid,
      spawnMs,
      fixtureCount: condition === "B" ? fixture.length : 0,
      samples,
      seen: [...seen.values()],
      snapshotFailures,
      details,
      screenshot,
      vmmapExports,
      logs,
    };
  } finally {
    const gui = geometry(proc.pid);
    if (gui) postMessage(gui.frame, WM_CLOSE, 0, 0);
    const exit = await Promise.race([proc.exited, Bun.sleep(2500).then(() => null)]);
    if (exit === null) proc.kill();
    await proc.exited;
    for (let i = 0; i < 20; i++) {
      if (descendants()?.length === 0) break;
      await Bun.sleep(50);
    }
    if (descendants()?.length) throw new Error("Previous app descendants still running");
  }
}

const results: unknown[] = [];
const failed: { name: string; reason: string }[] = [];
function save() {
  writeFileSync(
    join(output, "samples.json"),
    JSON.stringify(
      {
        sourceSha: "8236ac2457d9e675241cc15fe9e4bfaf2a934dc4",
        sourceRun: 49073445644,
        runnerImage: process.env.ImageVersion,
        runnerOS: process.env.ImageOS,
        results,
        failed,
      },
      null,
      2,
    ) + "\n",
  );
}
save();
for (const [index, condition] of measured.entries()) {
  console.log(`Run ${index + 1}: ${condition}`);
  try {
    results.push(await trial(condition, index));
  } catch (error) {
    failed.push({ name: `${index + 1}-${condition}`, reason: String(error) });
  }
  save();
}
try {
  results.push(await trial("A", 6, true));
} catch (error) {
  failed.push({ name: "diagnostic", reason: String(error) });
}
save();
if (failed.length) console.error(failed);
if (failed.some(({ name }) => name !== "diagnostic")) process.exitCode = 1;
