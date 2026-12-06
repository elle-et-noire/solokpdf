// The installer shows the app's theme (ADR-044): Theme from the settings in
// -appdata picks its background, and the installer never writes that file.
//
// Only drives the installer window; it never installs.
//
// Run: bun tests/installer-theme.ts [--no-build]
// Needs the regular (non-static) exe: SumatraPDF-static embeds no installer payload.

import { mkdirSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { basename, join } from "node:path";
import { IS_MAC } from "./host.ts";
import { EXE, runStandalone, SETTINGS_FILE, SLOW_BUILD_FACTOR, tmpPath, USE_NG } from "./util.ts";
import { killAndWait } from "./win-automation.ts";
import { captureWindowPixels, isWindowVisible, sleep, waitForTopWindow } from "./winapi.ts";

const INSTALLER_CLASS = "SUMATRA_PDF_INSTALLER_FRAME";
// a background of at most this luminance is dark, of at least 255 minus it light
const DARK_MAX_LUMA = 80;

function luma(b: number, g: number, r: number): number {
  return Math.round(0.299 * r + 0.587 * g + 0.114 * b);
}

// the luminance of the client's top-left pixel, once the window has painted
async function backgroundLuma(theme: string, installDir: string, appdata: string): Promise<number> {
  const proc = Bun.spawn([EXE, "-for-testing", "-lang", "en", "-install", "-d", installDir, "-appdata", appdata], {
    stdout: "ignore",
    stderr: "ignore",
  });
  try {
    const frame = await waitForTopWindow(proc.pid!, INSTALLER_CLASS, 12000);
    if (!frame) {
      throw new Error(`installer-theme ${theme}: installer window did not appear`);
    }
    const deadline = Date.now() + 3000 * SLOW_BUILD_FACTOR;
    while (!isWindowVisible(frame) && Date.now() < deadline) {
      await sleep(100);
    }
    await sleep(300);
    for (;;) {
      const shot = captureWindowPixels(frame, "client");
      if (shot && shot.w > 0) {
        const d = shot.data;
        return luma(d[0]!, d[1]!, d[2]!);
      }
      if (Date.now() >= deadline) {
        throw new Error(`installer-theme ${theme}: could not capture the installer`);
      }
      await sleep(100);
    }
  } finally {
    await killAndWait(proc);
  }
}

export async function testit(): Promise<void> {
  if (IS_MAC || USE_NG) {
    console.log("SKIP installer-theme: checks the Win32 installer window");
    return;
  }
  if (/static/i.test(basename(EXE))) {
    console.log("skip installer-theme: static exe has no installer payload");
    return;
  }
  const root = tmpPath("installer-theme");
  rmSync(root, { recursive: true, force: true });
  const installDir = join(root, "install");
  mkdirSync(installDir, { recursive: true });

  for (const theme of ["Dark", "Light"]) {
    const appdata = join(root, theme);
    mkdirSync(appdata, { recursive: true });
    const settingsPath = join(appdata, SETTINGS_FILE);
    const settings = `Theme = ${theme}\n`;
    writeFileSync(settingsPath, settings);

    const y = await backgroundLuma(theme, installDir, appdata);
    const isDark = y <= DARK_MAX_LUMA;
    const isLight = y >= 255 - DARK_MAX_LUMA;
    if (theme === "Dark" ? !isDark : !isLight) {
      throw new Error(`installer-theme: Theme = ${theme} painted a background of luminance ${y}`);
    }
    if (readFileSync(settingsPath, "utf8") !== settings) {
      throw new Error(`installer-theme: the installer rewrote ${settingsPath}`);
    }
  }
  rmSync(root, { recursive: true, force: true });
}

if (import.meta.main) {
  await runStandalone(testit);
}
