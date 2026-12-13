import { createHash } from "node:crypto";
import {
  appendFileSync,
  cpSync,
  existsSync,
  linkSync,
  mkdirSync,
  readFileSync,
  readdirSync,
  unlinkSync,
  writeFileSync,
} from "node:fs";
import { basename, isAbsolute, join, resolve } from "node:path";
import { dlopen, FFIType, ptr } from "bun:ffi";
import { ControlClient, uniquePipeName } from "../../tests/control";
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
  processMemoryMap,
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
const vaultPdb = resolve(process.argv[3]!);
const output = resolve(process.argv[4]!);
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
type Condition = "A" | "B" | "C" | "D";
const withPdb = (condition: Condition) => condition === "C" || condition === "D";
const deferred = (condition: Condition) => condition === "B" || condition === "D";
const env = { ...process.env, _NT_SYMBOL_PATH: "", _NT_ALT_SYMBOL_PATH: "", _NT_ALTERNATE_SYMBOL_PATH: "" };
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

// Read the PE debug directory, then the RSDS record that DbgHelp can use to find a PDB.
function codeViewPdb(path: string): string | null {
  const pe = readFileSync(path);
  const header = pe.readUInt32LE(60);
  const optional = header + 24;
  if (pe.readUInt32LE(header) !== 0x4550) throw new Error("Invalid PE image: " + path);
  const magic = pe.readUInt16LE(optional);
  if (magic !== 0x20b && magic !== 0x10b) throw new Error("Invalid PE optional header");
  const directories = optional + (magic === 0x20b ? 112 : 96);
  const debugRva = pe.readUInt32LE(directories + 6 * 8);
  const debugSize = pe.readUInt32LE(directories + 6 * 8 + 4);
  if (!debugRva || !debugSize) return null;
  const sections = optional + pe.readUInt16LE(header + 20);
  for (let i = 0; i < pe.readUInt16LE(header + 6); i++) {
    const section = sections + i * 40;
    const rva = pe.readUInt32LE(section + 12);
    const size = pe.readUInt32LE(section + 16);
    if (debugRva < rva || debugRva + debugSize > rva + size) continue;
    const start = pe.readUInt32LE(section + 20) + debugRva - rva;
    for (let entry = start; entry + 28 <= start + debugSize; entry += 28) {
      if (pe.readUInt32LE(entry + 12) !== 2) continue;
      const data = pe.readUInt32LE(entry + 24);
      const length = pe.readUInt32LE(entry + 16);
      if (length < 25 || pe.toString("ascii", data, data + 4) !== "RSDS") continue;
      return pe.toString("utf8", data + 24, data + length).split("\0", 1)[0]!;
    }
  }
  return null;
}

const stage = join(output, "..", "startup-stage2-trials");
const base = join(stage, "base");
mkdirSync(stage, { recursive: true });
const expand = Bun.spawnSync(
  [
    "pwsh",
    "-NoProfile",
    "-NonInteractive",
    "-Command",
    `Expand-Archive -LiteralPath '${input}' -DestinationPath '${base}' -ErrorAction Stop`,
  ],
  { timeout: 60000 },
);
if (expand.exitCode !== 0) throw new Error(expand.stderr.toString() || "ZIP extraction failed");
const exeName = "SolokPDF.exe";
const files = readdirSync(base, { recursive: true });
if (files.some((path) => path.toLowerCase().endsWith(".pdb"))) throw new Error("Distribution ZIP contains a PDB");
const embeddedPdbPaths = Object.fromEntries(
  files.filter((path) => /\.(dll|exe)$/i.test(path)).map((path) => [path, codeViewPdb(join(base, path))]),
);
const exePdbPath = embeddedPdbPaths[exeName];
if (!exePdbPath || !existsSync(vaultPdb)) throw new Error("Build PDB or CodeView path is missing");
const exePdbName = basename(exePdbPath);
const sha256 = (path: string) => createHash("sha256").update(readFileSync(path)).digest("hex");
const filesSha = {
  zip: sha256(input),
  exe: sha256(join(base, exeName)),
  pdfium: sha256(join(base, "pdfium.dll")),
  pdb: sha256(vaultPdb),
};

function visiblePdbPaths(dir: string) {
  return Object.values(embeddedPdbPaths)
    .filter((path): path is string => !!path)
    .map((path) => (isAbsolute(path) ? path : join(dir, path)))
    .filter((path) => existsSync(path));
}

function stageTrial(name: string, condition: Condition) {
  const dir = join(stage, name);
  cpSync(base, dir, { recursive: true });
  const pdb = join(dir, exePdbName);
  if (withPdb(condition)) linkSync(vaultPdb, pdb);
  if (visiblePdbPaths(dir).some((path) => path.toLowerCase() !== pdb.toLowerCase() || !withPdb(condition))) {
    throw new Error("An embedded PDB search path is accessible");
  }
  writeFileSync(
    join(dir, "SolokPDF-settings.txt"),
    [
      "UiLanguage = en",
      "CheckForUpdates = false",
      "RestoreSession = false",
      "RememberOpenedFiles = true",
      "ShowStartPage = true",
      "HomePageViewMode = thumbnails",
      "ThumbnailsType = full",
      "Theme = Light",
      "FileStates [",
      "]",
      "",
    ].join("\n"),
  );
  return { dir, pdb };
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

const measured = ["A", "B", "C", "D", "B", "D", "A", "C", "C", "A", "D", "B"] as const;

async function trial(condition: Condition, index: number, diagnostic = false) {
  const name = diagnostic ? `diagnostic-${condition}` : `${index + 1}-${condition}`;
  const { dir, pdb } = stageTrial(name, condition);
  const exe = join(dir, exeName);
  const log = join(dir, "diagnostic.log");
  const pipe = diagnostic ? uniquePipeName() : "";
  const args = [exe, "-for-testing", "-appdata", dir, "-window-pos", "900x700@20x20"];
  if (diagnostic) args.push("-log-to-file", log, "-dbg-control", pipe);
  const trialEnv = { ...env, SOLOKPDF_TEST_DEFER_DBGHELP: deferred(condition) ? "1" : "0" };
  const start = clock.ticks();
  const proc = Bun.spawn(args, { cwd: dir, env: trialEnv, stdout: "ignore", stderr: "ignore" });
  const spawnMs = timed(start);
  const seen = new Map<number, Entry & { firstSeenMs: number }>();
  let snapshotFailures = 0;
  let firstVisibleHomeMs: number | null = null;
  let homePaintObservedMs: number | null = null;
  let control: ControlClient | null = null;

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
    if (diagnostic) {
      control = await ControlClient.connect(pipe, 12000);
      await control.waitForHomePainted();
      homePaintObservedMs = timed(start);
    }
    const samples = [];
    for (const delay of diagnostic ? [2000] : times) {
      const target = settleTarget(start, clock.frequency, delay);
      for (let left = target - clock.ticks(); left > 0n; left = target - clock.ticks()) {
        descendants();
        if (firstVisibleHomeMs === null && geometry(proc.pid)?.title.startsWith("Home"))
          firstVisibleHomeMs = timed(start);
        await Bun.sleep(
          Math.max(
            1,
            Math.min(firstVisibleHomeMs === null ? 8 : 125, Math.ceil(qpcMilliseconds(left, clock.frequency))),
          ),
        );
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
      !diagnostic && index < 4 && gui?.canvas
        ? captureWindowToPng(gui.canvas, join(output, `home-${condition}.png`))
        : null;
    // After the last timed sample, check file mappings and Heap without perturbing any counters above.
    const mappedPdbs = samples.at(-1)!.processes.map(({ pid }) => ({
      pid,
      mappings: maybe(() => processMemoryMap(pid).filter(({ file }) => /\.pdb$/i.test(file))),
    }));
    const vmmapExports = diagnostic ? [] : [await vmmap(proc.pid, name)];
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
      firstVisibleHomeMs,
      homePaintObservedMs,
      mappedPdbs,
      embeddedPathsAccessible: visiblePdbPaths(dir),
      samples,
      seen: [...seen.values()],
      snapshotFailures,
      details,
      screenshot,
      vmmapExports,
      logs,
    };
  } finally {
    control?.close();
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
    if (withPdb(condition)) unlinkSync(pdb);
  }
}

const results: unknown[] = [];
const failed: { name: string; reason: string }[] = [];
const nonFatalReports: unknown[] = [];

async function probeNonFatalReport(condition: "B" | "D") {
  const name = `nonfatal-${condition}`;
  const { dir, pdb } = stageTrial(name, condition);
  const log = join(dir, "report.log");
  // A synthetic display-only shortcut trips the existing Unknown key report.
  appendFileSync(
    join(dir, "SolokPDF-settings.txt"),
    "Shortcuts [\n  [\n    Cmd = CmdOpenFile\n    Key = \x7f\n  ]\n]\n",
  );
  const proc = Bun.spawn(
    [join(dir, exeName), "-for-testing", "-appdata", dir, "-window-pos", "900x700@20x20", "-log-to-file", log],
    { cwd: dir, env: { ...env, SOLOKPDF_TEST_DEFER_DBGHELP: "1" }, stdout: "ignore", stderr: "pipe" },
  );
  const stderr = new Response(proc.stderr).text();
  const exitCode = await Promise.race([proc.exited, Bun.sleep(7000).then(() => null)]);
  if (exitCode === null) {
    const frame = geometry(proc.pid)?.frame;
    if (frame) postMessage(frame, WM_CLOSE, 0, 0);
    if ((await Promise.race([proc.exited, Bun.sleep(2000).then(() => null)])) === null) proc.kill();
  }
  await proc.exited;
  if (withPdb(condition)) unlinkSync(pdb);
  const report = await stderr;
  const appLog = existsSync(log) ? readFileSync(log, "utf8") : "";
  const stack = report.match(/--- reporting thread ---\r?\n([\s\S]*?)\r?\n\r?\n/)?.[1] ?? null;
  return {
    condition,
    exitCode,
    unknownKey: appLog.includes("Unknown key: 0x7f"),
    report: report.includes("Type: debug report (not crash)"),
    stack,
    log: appLog
      .split(/\r?\n/)
      .filter((line) => /InitializeDbgHelp|DynSymInitializeW|Unknown key|_uploadDebugReport/.test(line)),
  };
}

function save() {
  writeFileSync(
    join(output, "samples.json"),
    JSON.stringify(
      {
        sourceSha: "8236ac2457d9e675241cc15fe9e4bfaf2a934dc4",
        measurementSha: process.env.GITHUB_SHA,
        embeddedPdbPaths,
        filesSha,
        runnerImage: process.env.ImageVersion,
        runnerOS: process.env.ImageOS,
        results,
        nonFatalReports,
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
for (const condition of ["A", "B", "C", "D"] as const) {
  try {
    results.push(await trial(condition, 12, true));
  } catch (error) {
    failed.push({ name: `diagnostic-${condition}`, reason: String(error) });
  }
  save();
}
for (const condition of ["B", "D"] as const) {
  try {
    nonFatalReports.push(await probeNonFatalReport(condition));
  } catch (error) {
    nonFatalReports.push({ condition, error: String(error) });
  }
  save();
}
if (failed.length) {
  console.error(failed);
  process.exitCode = 1;
}
