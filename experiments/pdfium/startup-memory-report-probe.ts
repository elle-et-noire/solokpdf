import { existsSync, readFileSync, writeFileSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { killAndWait } from "../../tests/winapi";

if (
  process.env.GITHUB_ACTIONS !== "true" ||
  process.env.RUNNER_ENVIRONMENT !== "github-hosted" ||
  process.env.GITHUB_EVENT_NAME !== "workflow_dispatch" ||
  process.platform !== "win32"
) {
  throw new Error("Run this diagnosis on the GitHub-hosted measurement runner");
}
const exe = resolve(process.argv[2]!);
const out = resolve(process.argv[3]!);
const dir = dirname(exe);
const log = join(dir, "report.log");

// Exercise the existing nonfatal report with the same synthetic shortcut as stage 2.
writeFileSync(
  join(dir, "SolokPDF-settings.txt"),
  "UiLanguage = en\nCheckForUpdates = false\nShortcuts [\n  [\n    Cmd = CmdOpenFile\n    Key = \x7f\n  ]\n]\n",
);
const proc = Bun.spawn([exe, "-for-testing", "-appdata", dir, "-log-to-file", log], {
  cwd: dir,
  stdout: "ignore",
  stderr: "pipe",
});
const reading = new Response(proc.stderr).text();
const exitCode = await Promise.race([proc.exited, Bun.sleep(15000).then(() => null)]);
if (exitCode === null) await killAndWait(proc);
const report = await reading;
const appLog = existsSync(log) ? readFileSync(log, "utf8") : "";
const stack = report.match(/--- reporting thread ---\r?\n([\s\S]*?)\r?\n\r?\n/)?.[1] ?? "";
const onset = appLog.indexOf("_uploadDebugReport: true");
const symbols = appLog.indexOf("InitializeDbgHelp");
const passed =
  exitCode === 105 &&
  report.includes("Type: debug report (not crash)") &&
  /solokpdf\.exe\+0x[0-9a-f]+/i.test(stack) &&
  onset >= 0 &&
  symbols > onset &&
  appLog.includes("InitializeDbgHelp(): dbghelp::HasSymbols()") &&
  appLog.includes("Unknown key: 0x7f");
writeFileSync(
  out,
  JSON.stringify(
    {
      passed,
      exitCode,
      stack,
      logs: appLog.split(/\r?\n/).filter((line) => /InitializeDbgHelp|_uploadDebugReport|Unknown key/.test(line)),
    },
    null,
    2,
  ) + "\n",
);
if (!passed) throw new Error("The Release nonfatal report did not initialize symbols on demand or lacked a stack");
