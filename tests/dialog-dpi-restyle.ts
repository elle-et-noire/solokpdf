// A monitor scale change restyles a window's chrome buttons and fields: at
// 150% they are 1.5x their 100% size, padding included. Save Image, Translate
// and the manual have their own WM_DPICHANGED handlers; Zoom and Page Grid
// use the one every NewDlgButton dialog shares. The change is delivered with
// TestDpi "window", as Windows sends it.
//
// Run: bun tests/dialog-dpi-restyle.ts [--no-build]

import { mkdirSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { ControlClient, ControlCommand } from "./control.ts";
import { cmdId, makePng, makeTextPdf, pollUntil, runStandalone, tmpPath, USE_NG, writeAppdata } from "./util.ts";
import { killAndWait, launchControlled, sendCommand } from "./win-automation.ts";
import {
  captureWindowToPng,
  enumChildWindows,
  enumWindows,
  getClassName,
  getParentWindow,
  getWindowPid,
  getWindowRect,
  isWindowVisible,
  postMessage,
  sendMessage,
  WM_CLOSE,
  WM_COMMAND,
} from "./winapi.ts";

const kLowDpi = 96;
const kHighDpi = 144;
// rounding of the font's line and the scaled padding
const kSlackPx = 2;

type Sizes = { buttons: Map<string, { dx: number; dy: number }>; fields: number[] };

async function deliverDpi(client: ControlClient, hwnd: number, dpi: number): Promise<void> {
  const [code, raw] = await client.request(ControlCommand.TestDpi, ["window", hwnd, dpi]);
  if (code !== 0) throw new Error(`TestDpi window ${hwnd} ${dpi} failed: ${String(raw).trim()}`);
}

// the window's drawn buttons by label, and its fields' and drop-downs' heights
async function measure(client: ControlClient, hwnd: number): Promise<Sizes> {
  const buttons = new Map<string, { dx: number; dy: number }>();
  for (const c of await client.virtTree(getClassName(hwnd))) {
    if (c.hwnd !== hwnd || !c.kind.toLowerCase().includes("button") || !c.text) continue;
    buttons.set(c.text, { dx: c.rect.dx, dy: c.rect.dy });
  }
  const fields: number[] = [];
  enumChildWindows(hwnd, (h) => {
    const cls = getClassName(h);
    const inCombo = getClassName(getParentWindow(h)) === "ComboBox";
    if ((cls === "Edit" || cls === "ComboBox") && isWindowVisible(h) && !inCombo) {
      const r = getWindowRect(h);
      fields.push(r.bottom - r.top);
    }
    return true;
  });
  return { buttons, fields };
}

// what didn't grow by the ratio, one line each
function grew(what: string, low: number, high: number, failures: string[]): void {
  const want = Math.round((low * kHighDpi) / kLowDpi) - kSlackPx;
  if (high < want) failures.push(`${what}: ${low} at 100% -> ${high} at 150%, want >= ${want}`);
}

// 100% then 150%: every button and field grows by the ratio
async function checkRestyle(
  client: ControlClient,
  hwnd: number,
  name: string,
  dir: string,
  failures: string[],
): Promise<void> {
  await deliverDpi(client, hwnd, kLowDpi);
  const low = await measure(client, hwnd);
  captureWindowToPng(hwnd, join(dir, `${name}-100.png`));
  await deliverDpi(client, hwnd, kHighDpi);
  const high = await measure(client, hwnd);
  captureWindowToPng(hwnd, join(dir, `${name}-150.png`));
  const before = failures.length;
  if (low.buttons.size === 0) failures.push(`${name}: no buttons found`);
  for (const [text, b] of low.buttons) {
    const h = high.buttons.get(text) ?? { dx: 0, dy: 0 };
    grew(`${name} button '${text}' width`, b.dx, h.dx, failures);
    grew(`${name} button '${text}' height`, b.dy, h.dy, failures);
  }
  if (low.fields.length !== high.fields.length) {
    failures.push(`${name}: fields ${low.fields} at 100%, ${high.fields} at 150%`);
  }
  low.fields.forEach((dy, i) => grew(`${name} field ${i} height`, dy, high.fields[i] ?? 0, failures));
  const ok = failures.length === before ? "OK" : "FAILED";
  console.log(`dialog-dpi-restyle: ${name} ${ok} (${low.buttons.size} buttons, ${low.fields.length} fields)`);
}

// the visible window the command opened: a tool window, or Save Image's own class
async function openTool(pid: number, frame: number, cmd: string): Promise<number> {
  const before = new Set<number>();
  enumWindows((h) => (before.add(h), true));
  sendCommand(frame, cmdId(cmd));
  const classes = ["SumatraWgDefaultWinClass", "SUMATRA_PDF_IMAGE_EDIT"];
  return await pollUntil(
    () => {
      let found = 0;
      enumWindows((h) => {
        const fresh = !before.has(h) && getWindowPid(h) === pid && isWindowVisible(h);
        if (fresh && classes.includes(getClassName(h))) found = h;
        return !found;
      });
      return found;
    },
    Boolean,
    { error: `${cmd} opened no window` },
  );
}

export async function testit(): Promise<void> {
  if (USE_NG) {
    console.log("SKIP dialog-dpi-restyle: ng has its own dialogs");
    return;
  }
  const appdata = writeAppdata("dialog-dpi-restyle", "RestoreSession = false\nCheckForUpdates = false\n");
  const dir = tmpPath("theme-unify4");
  mkdirSync(dir, { recursive: true });
  const pdf = join(appdata, "doc.pdf");
  writeFileSync(pdf, makeTextPdf("hello translation window"));
  const png = join(appdata, "image.png");
  writeFileSync(png, makePng(64, 48, [40, 120, 200]));

  const { proc, client, frame } = await launchControlled(["-appdata", appdata, pdf, png]);
  const pid = proc.pid!;
  const failures: string[] = [];
  try {
    await client.waitForRenderIdle();

    // Save Image: the image tab is the current one
    const save = await openTool(pid, frame, "CmdSaveImage");
    await checkRestyle(client, save, "save-image", dir, failures);
    postMessage(save, WM_CLOSE, 0, 0);

    // Translate: a selection on the PDF tab
    await client.selectTab(0);
    await client.waitForRenderIdle();
    sendMessage(frame, WM_COMMAND, BigInt(cmdId("CmdSelectTextViaKeyboard")), 0n);
    for (let i = 0; i < 3; i++) sendMessage(frame, WM_COMMAND, BigInt(cmdId("CmdExtendSelectionWordRight")), 0n);
    const translate = await openTool(pid, frame, "CmdTranslateSelection");
    await checkRestyle(client, translate, "translate", dir, failures);
    postMessage(translate, WM_CLOSE, 0, 0);

    // the dialogs sharing OnDlgDpiChanged
    for (const [cmd, name] of [
      ["CmdZoomCustom", "zoom"],
      ["CmdConfigurePageGrid", "page-grid"],
    ]) {
      const dlg = await openTool(pid, frame, cmd!);
      await checkRestyle(client, dlg, name!, dir, failures);
      postMessage(dlg, WM_CLOSE, 0, 0);
      await pollUntil(() => !isWindowVisible(dlg), Boolean, { error: `${name} did not close` });
    }

    // the manual's window: the manual needs the website's docs, so on a blank page
    const [code, raw] = await client.request(ControlCommand.TestDpi, ["browser"]);
    const manual = Number(/hwnd=(-?\d+)/.exec(String(raw))?.[1] ?? 0);
    if (code !== 0 || !manual) {
      console.log("SKIP dialog-dpi-restyle: the manual's window needs WebView2");
    } else {
      await checkRestyle(client, manual, "manual", dir, failures);
    }
    if (failures.length > 0) throw new Error(`dialog-dpi-restyle:\n${failures.join("\n")}`);
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
