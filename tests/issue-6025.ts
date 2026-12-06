// #6025: installer SUMATRAPDF letters overflowed the window at 150% on
// Windows 7: their font used a different DPI than the already-sized window.
// The header is now the app's brand (ADR-044); at 75%, 100%, 150% and legacy
// 150% it must still be painted inside the window, which must scale with DPI.
//
// Run: bun tests/issue-6025.ts [--no-build]
// Needs the regular (non-static) exe: SumatraPDF-static embeds no installer payload.

import { mkdirSync, rmSync } from "node:fs";
import { basename } from "node:path";
import { IS_MAC } from "./host.ts";
import { EXE, runStandalone, SLOW_BUILD_FACTOR, tmpPath, USE_NG } from "./util.ts";
import { killAndWait } from "./win-automation.ts";
import {
  captureWindowDCToPng,
  captureWindowDCRegionPixels,
  captureWindowPixels,
  clientToScreen,
  getClientRect,
  getWindowRect,
  postMessage,
  sleep,
  waitForTopWindow,
  WM_CLOSE,
} from "./winapi.ts";

const INSTALLER_CLASS = USE_NG ? "GpuiSystemMonitor" : "SUMATRA_PDF_INSTALLER_FRAME";

function pixelAt(data: Uint8Array, w: number, x: number, y: number): [number, number, number] {
  const i = (y * w + x) * 4;
  return [data[i]!, data[i + 1]!, data[i + 2]!];
}

// anti-aliased text differs from the background by more than this, summed over channels
const BG_TOLERANCE = 24;

// the band's painted content (anything not the background of its top-left
// pixel) stays inside the window's margins; false while nothing is painted
function headerFits(label: string, data: Uint8Array, w: number, h: number): boolean {
  const bg = pixelAt(data, w, 0, 0);
  let left = w;
  let right = -1;
  for (let y = 0; y < h; y++) {
    for (let x = 0; x < w; x++) {
      const px = pixelAt(data, w, x, y);
      const diff = Math.abs(px[0] - bg[0]) + Math.abs(px[1] - bg[1]) + Math.abs(px[2] - bg[2]);
      if (diff <= BG_TOLERANCE) {
        continue;
      }
      left = Math.min(left, x);
      right = Math.max(right, x);
    }
  }
  if (right < 0) {
    return false;
  }
  const margin = Math.max(4, Math.round(w * 0.015));
  if (left < margin || right > w - 1 - margin) {
    throw new Error(
      `issue-6025 ${label}: the header overflows the window (left=${left} right=${right} w=${w} margin=${margin})`,
    );
  }
  return true;
}

async function captureLogoBand(hwnd: number): Promise<{ w: number; h: number; data: Uint8Array }> {
  // the ng frame has no redirection bitmap, so GetWindowDC is empty
  if (USE_NG) {
    const shot = captureWindowPixels(hwnd, "client");
    if (!shot) {
      throw new Error("issue-6025: failed to capture installer logo band");
    }
    const bandH = Math.max(40, Math.round(shot.h * 0.35));
    return { w: shot.w, h: bandH, data: shot.data.slice(0, shot.w * bandH * 4) };
  }
  const wr = getWindowRect(hwnd);
  const cr = getClientRect(hwnd);
  const origin = clientToScreen(hwnd, 0, 0);
  const ncLeft = origin.x - wr.left;
  const ncTop = origin.y - wr.top;
  const w = cr.right - cr.left;
  const bandH = Math.max(40, Math.round((cr.bottom - cr.top) * 0.35));
  const data = captureWindowDCRegionPixels(hwnd, ncLeft, ncTop, w, bandH);
  if (!data) {
    throw new Error("issue-6025: failed to capture installer logo band");
  }
  return { w, h: bandH, data };
}

async function runAtDpi(dpiPercent: number, installDir: string, legacy = false): Promise<number> {
  // 100% is overridden too: the legacy width is compared to it, not to the machine's scale
  const env = { ...process.env, SUMATRA_DPI_OVERRIDE: legacy ? `legacy:${dpiPercent}` : String(dpiPercent) };
  const proc = Bun.spawn([EXE, "-for-testing", "-lang", "en", "-install", "-d", installDir], {
    stdout: "ignore",
    stderr: "ignore",
    env,
  });
  try {
    const hwnd = await waitForTopWindow(proc.pid!, INSTALLER_CLASS, 12000);
    if (!hwnd) {
      throw new Error(`issue-6025: installer window did not appear at ${dpiPercent}%`);
    }
    const label = `${legacy ? "legacy " : ""}${dpiPercent}%`;
    const deadline = Date.now() + 2500 * SLOW_BUILD_FACTOR;
    let lastError: unknown = null;
    for (;;) {
      try {
        const band = await captureLogoBand(hwnd);
        if (headerFits(label, band.data, band.w, band.h)) {
          break;
        }
        lastError = null;
      } catch (e) {
        lastError = e;
      }
      if (Date.now() >= deadline) {
        if (lastError) {
          throw lastError;
        }
        throw new Error(`issue-6025 ${label}: no installer header painted in the logo band`);
      }
      await sleep(50);
    }
    const png = tmpPath(`issue-6025-${legacy ? "legacy-" : ""}${dpiPercent}.png`);
    captureWindowDCToPng(hwnd, png);
    const clientWidth = getClientRect(hwnd).right;
    postMessage(hwnd, WM_CLOSE, 0, 0);
    await killAndWait(proc);
    return clientWidth;
  } catch (e) {
    await killAndWait(proc);
    throw e;
  }
}

export async function testit(): Promise<void> {
  if (IS_MAC) {
    console.log("SKIP issue-6025: the installer is a Win32 window and the check reads its header pixels");
    return;
  }
  if (/static/i.test(basename(EXE))) {
    console.log("skip issue-6025: static exe has no installer payload (libsumatrapdf.dll)");
    return;
  }

  const installDir = tmpPath("issue-6025-install");
  rmSync(installDir, { recursive: true, force: true });
  mkdirSync(installDir, { recursive: true });

  const width100 = await runAtDpi(100, installDir);
  await runAtDpi(75, installDir);
  // 150% is the scale reported in the issue
  await runAtDpi(150, installDir);
  // Windows 7 has neither GetDpiForMonitor nor GetDpiForWindow. Its system DPI
  // must be read from the desktop DC instead of falling back to 96.
  const widthLegacy150 = await runAtDpi(150, installDir, true);
  const expectedLegacyWidth = Math.round(width100 * 1.5);
  if (Math.abs(widthLegacy150 - expectedLegacyWidth) > 1) {
    throw new Error(
      `issue-6025 legacy 150%: installer width ${widthLegacy150}, expected ${expectedLegacyWidth} from ${width100}`,
    );
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
