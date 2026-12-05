// The AI Chat transcript shows only its background while its page loads: no
// frame of WebView2's dark color-scheme canvas (#121212) before the page paints.
//
// Run: bun tests/chat-transcript-first-paint.ts [--no-build]

import { writeFileSync } from "node:fs";
import { join } from "node:path";
import { ControlCommand } from "./control.ts";
import { cmdId, makePdf, pollUntil, runStandalone, USE_NG, writeAppdata } from "./util.ts";
import { killAndWait, launchControlled, sendCommandSync } from "./win-automation.ts";
import { captureWindowPixels, enumChildWindows, getClassName, getParentWindow, isWindowVisible } from "./winapi.ts";

const kSettleMs = 1000;
const kTimeoutMs = 20000;

// the WebView host and whether WebView2's own windows show yet
function chatWebView(frame: number): { host: number; shown: boolean } {
  let host = 0;
  let shown = false;
  enumChildWindows(frame, (hwnd) => {
    if (!getClassName(hwnd).startsWith("Chrome_WidgetWin")) return true;
    host ||= getParentWindow(hwnd);
    shown ||= isWindowVisible(hwnd);
    return true;
  });
  return { host, shown };
}

function hex(data: Uint8Array, i: number): string {
  return [data[i + 2]!, data[i + 1]!, data[i]!].map((v) => v.toString(16).padStart(2, "0")).join("");
}

// the colors at the transcript's center and its bottom-left corner
function transcriptColors(host: number): string[] | null {
  const cap = captureWindowPixels(host, "window");
  if (!cap) return null;
  const center = (Math.floor(cap.h / 2) * cap.w + Math.floor(cap.w / 2)) * 4;
  const corner = ((cap.h - 5) * cap.w + 5) * 4;
  return [hex(cap.data, center), hex(cap.data, corner)];
}

async function checkTheme(theme: string): Promise<void> {
  const settings = `RestoreSession = false\nCheckForUpdates = false\nTheme = ${theme}\n`;
  const appdata = writeAppdata(`chat-transcript-first-paint-${theme}`, settings);
  const pdf = join(appdata, "doc.pdf");
  writeFileSync(pdf, makePdf(1, 601, 0, 0), "latin1");
  const { proc, client, frame } = await launchControlled(["-appdata", appdata, pdf]);
  try {
    await client.waitForRenderIdle();
    sendCommandSync(frame, cmdId("CmdAIChatWithCustomAPI"));
    const host = await pollUntil(() => chatWebView(frame).host, Boolean, {
      timeoutMs: kTimeoutMs,
      intervalMs: 5,
      error: `${theme}: chat WebView missing`,
    });
    const bg = String((await client.request(ControlCommand.TestAIChat, ["background"]))[1] ?? "");

    // sample until WebView2 has shown the page for a while
    const start = performance.now();
    let shownAt = 0;
    let samples = 0;
    while (!shownAt || performance.now() - shownAt < kSettleMs) {
      if (performance.now() - start > kTimeoutMs) throw new Error(`${theme}: chat page never showed`);
      if (!shownAt && chatWebView(frame).shown) shownAt = performance.now();
      const colors = transcriptColors(host);
      if (!colors) continue;
      samples++;
      const off = colors.find((c) => c !== bg);
      if (off) {
        const at = Math.round(performance.now() - start);
        throw new Error(`${theme}: the transcript showed #${off} at ${at} ms while loading, expected #${bg}`);
      }
    }
    console.log(`${theme}: transcript stayed #${bg} over ${samples} samples`);
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

export async function testit(): Promise<void> {
  if (USE_NG) {
    console.log("SKIP chat-transcript-first-paint: ng has its own chat panel");
    return;
  }
  await checkTheme("Dark");
}

if (import.meta.main) {
  await runStandalone(testit);
}
