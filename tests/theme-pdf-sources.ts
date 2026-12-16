import { mkdirSync, readFileSync, renameSync, rmSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { ControlCommand } from "./control.ts";
import { assemblePdf, EXE, loadPng, runStandalone, SETTINGS_FILE, tmpPath, USE_NG } from "./util.ts";
import { findCanvas, killAndWait, launchControlled } from "./win-automation.ts";
import { captureWindowToPng } from "./winapi.ts";

// smart document colors map black page ink to the theme's TextColor
const INK_A = [60, 180, 160];
const INK_B = [240, 200, 80];
const RED = [255, 0, 0];
const hex = (rgb: number[]) => "#" + rgb.map((c) => c.toString(16).padStart(2, "0")).join("");
const SETTINGS =
  "UiLanguage = en\nCheckForUpdates = false\nShowStartPage = false\nHighlightFormFields = false\nDefaultZoom = fit page\n" +
  "Theme = Ink A\nDocumentColorsFollowTheme = smart\nThemes [\n" +
  ` [\n Name = Ink A\n TextColor = ${hex(INK_A)}\n BackgroundColor = #14283c\n ]\n` +
  ` [\n Name = Ink B\n TextColor = ${hex(INK_B)}\n BackgroundColor = #3c1428\n ]\n]\n`;

async function expectColors(frame: number, png: string, ink: number[], label: string): Promise<void> {
  if (!captureWindowToPng(findCanvas(frame), png)) throw new Error("capture failed");
  const bitmap = loadPng(png);
  const colors = [ink, RED];
  const counts = colors.map(() => 0);
  for (let i = 0; i < bitmap.w * bitmap.h; i++) {
    const p = i * bitmap.nComp;
    for (const [index, rgb] of colors.entries()) {
      if (rgb.every((value, c) => Math.abs(bitmap.data[p + c]! - value) < 8)) counts[index]!++;
    }
  }
  if (counts.some((count) => count < 500)) throw new Error(`${label}: missing page colors ${counts}`);
}

// a file over the in-memory limit, renamed while open, still re-renders on a theme change
async function checkLarge(): Promise<void> {
  const dir = tmpPath("theme-pdf-sources-large");
  mkdirSync(dir, { recursive: true });
  const pdf = join(dir, "large.pdf");
  const renamed = join(dir, "renamed.pdf");
  rmSync(renamed, { force: true });
  const content = "q 0 g 0 0 100 100 re f Q q 100 0 0 100 100 0 cm /Im Do Q";
  const image = String.fromCharCode(255, 0, 0).repeat(64);
  const header = `%PDF-1.4\n%${"x".repeat(33 * 1024 * 1024)}\n`;
  writeFileSync(
    pdf,
    assemblePdf(
      [
        "<< /Type /Catalog /Pages 2 0 R >>",
        "<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
        "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 100] /Contents 4 0 R /Resources << /XObject << /Im 5 0 R >> >> >>",
        `<< /Length ${content.length} >>\nstream\n${content}\nendstream`,
        `<< /Type /XObject /Subtype /Image /Width 8 /Height 8 /ColorSpace /DeviceRGB /BitsPerComponent 8 /Length ${image.length} >>\nstream\n${image}\nendstream`,
      ],
      { header },
    ),
    "latin1",
  );
  writeFileSync(join(dir, SETTINGS_FILE), SETTINGS);
  const { proc, client, frame } = await launchControlled(["-appdata", dir, pdf], {
    env: { SOLOKPDF_ENGINE: "pdfium" },
  });
  try {
    await client.setNotificationsEnabled(false);
    await client.waitForRenderIdle();
    await expectColors(frame, join(dir, "before.png"), INK_A, "large");
    renameSync(pdf, renamed);
    const result = await client.request(ControlCommand.TestInvokeCommand, ["CmdSetTheme Ink B"]);
    if (result[0] !== 0) throw new Error(`theme change: ${result}`);
    await client.waitForRenderIdle();
    await expectColors(frame, join(dir, "renamed.png"), INK_B, "large renamed");
    await client.quit();
    await proc.exited;
  } finally {
    await killAndWait(proc);
  }
}

// a widget in a PDF whose xref PDFium has to repair, optionally encrypted
async function checkRepaired(encrypted: boolean): Promise<void> {
  const dir = tmpPath(`theme-pdf-sources-repaired-${encrypted}`);
  mkdirSync(dir, { recursive: true });
  let input = join(import.meta.dir, "theme-color-state-widget.pdf");
  const password = "repaired-theme-password";
  if (encrypted) {
    const output = join(dir, "encrypted.pdf");
    const result = Bun.spawnSync([EXE, "clean", "-E", "aes-256", "-U", password, "-O", "owner", input, output]);
    if (result.exitCode !== 0) throw new Error(`encrypt fixture: ${result.stderr}`);
    input = output;
  }
  const fixture = readFileSync(input, "latin1");
  const damaged = fixture.replace(/startxref\s+\d+/, "startxref\n1");
  if (damaged === fixture) throw new Error("fixture has no xref offset");
  const pdf = join(dir, "repaired.pdf");
  writeFileSync(pdf, damaged, "latin1");
  writeFileSync(join(dir, SETTINGS_FILE), SETTINGS);
  const { proc, client, frame } = await launchControlled(
    ["-appdata", dir, ...(encrypted ? ["-pwd", password] : []), pdf],
    { env: { SOLOKPDF_ENGINE: "pdfium" } },
  );
  try {
    await client.setNotificationsEnabled(false);
    await client.waitForRenderIdle();
    await expectColors(frame, join(dir, "canvas.png"), INK_A, `repaired${encrypted ? " encrypted" : ""}`);
    await client.quit();
    await proc.exited;
  } finally {
    await killAndWait(proc);
  }
}

export async function testit(): Promise<void> {
  if (USE_NG) return;
  await checkRepaired(false);
  await checkRepaired(true);
  await checkLarge();
}

if (import.meta.main) {
  await runStandalone(testit);
}
