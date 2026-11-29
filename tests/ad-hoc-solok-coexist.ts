import { mkdtempSync, rmSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { ControlCommand } from "./control.ts";
import { assemblePdf, EXE, runStandalone, tmpPath } from "./util.ts";
import { killAndWait, launchControlled } from "./win-automation.ts";
import { createFakeFrame, enumWindows, getClassName, sleep } from "./winapi.ts";

const kSumatraFrame = "SUMATRA_PDF_FRAME";
const kSolokFrame = "SOLOK_PDF_FRAME";

export async function testit(): Promise<void> {
  const dir = mkdtempSync(tmpPath("solok-coexist-"));
  try {
    await checkForwarding(dir);
  } finally {
    rmSync(dir, { recursive: true, force: true });
  }
}

async function checkForwarding(dir: string): Promise<void> {
  writeFileSync(
    join(dir, "SolokPDF-settings.txt"),
    "ReuseInstance = true\nRestoreSession = false\nCheckForUpdates = false\nShowStartPage = false\n",
  );
  const pdf = (name: string) => {
    const path = join(dir, name);
    writeFileSync(
      path,
      assemblePdf([
        "<< /Type /Catalog /Pages 2 0 R >>",
        "<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
        "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 200] >>",
      ]),
      "latin1",
    );
    return path;
  };
  const { proc, client, frame } = await launchControlled(["-appdata", dir, pdf("first.pdf")], { saveSettings: true });
  let fake: ReturnType<typeof createFakeFrame> | undefined;
  let reject: ReturnType<typeof createFakeFrame> | undefined;
  try {
    await client.waitForRenderIdle();
    const sumatra = createFakeFrame(kSumatraFrame);
    fake = sumatra;
    if (getClassName(frame) !== kSolokFrame) throw new Error(`SolokPDF frame class is ${getClassName(frame)}`);
    const frames: number[] = [];
    enumWindows((hwnd) => {
      if (getClassName(hwnd) === kSumatraFrame) frames.push(hwnd);
      return true;
    });
    if (frames[0] !== sumatra.hwnd) throw new Error("fake SumatraPDF window was not first");
    const forward = async (mode: string, args: string[], path: string) => {
      const child = Bun.spawn([EXE, "-appdata", dir, ...args], { stdout: "ignore", stderr: "ignore" });
      try {
        const deadline = Date.now() + 15000;
        while (child.exitCode === null && Date.now() < deadline) {
          sumatra.pump();
          await sleep(10);
        }
        if (child.exitCode === null) throw new Error(`${mode}: forwarding process did not exit`);
      } finally {
        await killAndWait(child);
      }
      for (let i = 0; i < 100; i++) {
        const result = await client.request(ControlCommand.TestCurrentTab);
        if (result[0] === 0 && result[1] === `path=${path} page=1`) return;
        await sleep(30);
      }
      throw new Error(`${mode}: did not open ${path} in the existing SolokPDF`);
    };
    const reuse = pdf("reuse.pdf");
    await forward("-reuse-instance", ["-reuse-instance", reuse], reuse);
    const dde = pdf("dde.pdf");
    await forward("-dde via WM_COPYDATA", ["-dde", `[Open("${dde}")]`], dde);

    // Normal reuse selects the registered process even with a same-class decoy.
    reject = createFakeFrame(kSolokFrame, "reject");
    const normal = pdf("normal.pdf");
    await forward("ReuseInstance setting", [normal], normal);
    if (reject.copyDataCount() !== 0) throw new Error("normal reuse sent WM_COPYDATA to the decoy SolokPDF frame");

    // Explicit -dde finds the decoy by class and falls back to the real DDE server.
    const fallback = pdf("fallback.pdf");
    await forward("-dde fallback", ["-dde", `[Open("${fallback}")]`], fallback);
    if (reject.copyDataCount() !== 1)
      throw new Error(`expected one WM_COPYDATA rejection, got ${reject.copyDataCount()}`);
    if (sumatra.copyDataCount() !== 0) throw new Error(`SumatraPDF fake received ${sumatra.copyDataCount()} messages`);
    await client.quit();
    await proc.exited;
  } finally {
    reject?.close();
    fake?.close();
    client.close();
    await killAndWait(proc);
  }
}

if (import.meta.main) await runStandalone(testit);
