import { existsSync, renameSync, writeFileSync } from "node:fs";
import { join, resolve } from "node:path";
import { APP_NAME, EXE } from "../../tests/util";
import { FRAME_CLASS } from "../../tests/win-automation";

export const performanceFrameClass = "SOLOK_PDF_FRAME";
export const missingValue = "—";

export function requirePerformanceRunner() {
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
}

export function verifyPerformanceExe(exe: string) {
  const configured = process.env.SUMATRA_TEST_EXE;
  const expected = resolve(exe).toLowerCase();
  if (!configured || resolve(configured).toLowerCase() !== expected) {
    throw new Error(`SUMATRA_TEST_EXE must point to ${exe} before Bun starts`);
  }
  if (!existsSync(exe)) throw new Error(`Release executable does not exist: ${exe}`);
  if (resolve(EXE).toLowerCase() !== expected || APP_NAME !== "SolokPDF" || FRAME_CLASS !== performanceFrameClass) {
    throw new Error(
      `Expected SolokPDF and ${performanceFrameClass} at ${exe}, got ${APP_NAME} and ${FRAME_CLASS} at ${EXE}`,
    );
  }
}

export function summarizeValues(values: readonly number[]) {
  const sorted = values.filter(Number.isFinite).sort((a, b) => a - b);
  const count = sorted.length;
  if (!count) return undefined;
  return {
    count,
    median: (sorted[Math.floor((count - 1) / 2)]! + sorted[Math.floor(count / 2)]!) / 2,
    min: sorted[0]!,
    max: sorted[count - 1]!,
  };
}

export function formatValue(value: number | undefined, digits = 2) {
  return value !== undefined && Number.isFinite(value) ? value.toFixed(digits) : missingValue;
}

export function writePerformanceResults(out: string, report: object, summary: () => string) {
  const save = (name: string, data: string) => {
    const file = join(out, name);
    const temp = file + ".tmp";
    writeFileSync(temp, data);
    renameSync(temp, file);
  };
  save("results.json", JSON.stringify(report, null, 2) + "\n");
  save("summary.md", summary().trimEnd() + "\n");
}
