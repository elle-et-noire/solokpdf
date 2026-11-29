// Opt-in check: themes change from the keyboard alone. The command palette finds a theme by name
// ("solarized dark", Enter), the Change Theme dialog previews with Down and applies with Enter,
// and T / Shift+T step through the list, wrapping at both ends.
// Uses SolokPDF's settings file; build with solok-build.ts, then use --no-build.
import { mkdirSync, rmSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { ControlCommand } from "./control.ts";
import { assemblePdf, cmdId, loadPng, pollUntil, runStandalone, tmpPath } from "./util.ts";
import {
  findCanvas,
  FRAME_CLASS,
  killAndWait,
  launchControlled,
  paletteState,
  paletteSetText,
  pressEscape,
  sendCommand,
  sendCommandSync,
  waitForPalette,
} from "./win-automation.ts";
import {
  captureWindowToPng,
  enumChildWindows,
  enumWindows,
  getClassName,
  getWindowPid,
  getWindowText,
  isWindowVisible,
  postMessage,
  sendCopyDataW,
  setProcessDpiAware,
  sleep,
} from "./winapi.ts";

const WM_KEYDOWN = 0x0100;
const VK_RETURN = 0x0d;
const VK_DOWN = 0x28;
const VK_T = 0x54;

// canvas backgrounds: Solarized Dark, Dracula and Nebula are consecutive; Sepia is the last theme
const kSolarizedDarkBg = [0x00, 0x2b, 0x36];
const kDraculaBg = [0x28, 0x2a, 0x36];
const kNebulaBg = [0x10, 0x0e, 0x23];
const kSepiaBg = [0xf4, 0xec, 0xd8];

function plainPdf(form = ""): string {
  const text = "BT /F1 24 Tf 72 700 Td (Hello) Tj ET";
  return assemblePdf([
    `<< /Type /Catalog /Pages 2 0 R ${form} >>`,
    "<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
    "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] /Contents 4 0 R /Resources << /Font << /F1 5 0 R >> >> >>",
    `<< /Length ${text.length} >>\nstream\n${text}\nendstream`,
    "<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>",
  ]);
}

// color of the canvas's bottom-left corner, outside the page
async function canvasCorner(frame: number, dir: string, name: string): Promise<number[]> {
  const png = join(dir, `${name}.png`);
  if (!captureWindowToPng(findCanvas(frame), png)) throw new Error(`${name}: capture failed`);
  const img = loadPng(png);
  const p = ((img.h - 3) * img.w + 3) * img.nComp;
  return [img.data[p]!, img.data[p + 1]!, img.data[p + 2]!];
}

// polls until the corner turns `want` (theme changes rebuild the window asynchronously)
async function expectCorner(frame: number, dir: string, name: string, want: number[]): Promise<string> {
  let got: number[] = [];
  for (let i = 0; i < 40; i++) {
    got = await canvasCorner(frame, dir, name);
    if (got.every((v, c) => Math.abs(v - want[c]!) <= 2)) return "";
    await sleep(100);
  }
  return `${name}: canvas corner ${got.join(",")}, want ${want.join(",")} (${join(dir, `${name}.png`)})`;
}

function findDialog(title: string): number {
  let found = 0;
  enumWindows((h: number) => {
    if (getWindowText(h) === title) found = h;
    return true;
  });
  return found;
}

function writeSettings(dir: string, theme: string) {
  writeFileSync(
    join(dir, "SolokPDF-settings.txt"),
    `UiLanguage = en\nCheckForUpdates = false\nShowStartPage = false\nTheme = ${theme}\nDefaultZoom = 50\n`,
  );
}

function pressT(frame: number) {
  postMessage(findCanvas(frame), WM_KEYDOWN, VK_T, 0);
}

function findNotification(frame: number, matches: (title: string) => boolean): number {
  let notification = 0;
  enumChildWindows(findCanvas(frame), (hwnd) => {
    if (!isWindowVisible(hwnd) || !matches(getWindowText(hwnd))) return true;
    notification = hwnd;
    return false;
  });
  return notification;
}

async function expectEscDismisses(frame: number, command: string, title: string) {
  sendCommandSync(frame, cmdId(command));
  const notification = findNotification(frame, (s) => s === title);
  if (!notification) throw new Error(`${command}: notification "${title}" did not appear`);

  await pressEscape(frame);
  if (!isWindowVisible(frame)) throw new Error(`${command}: Esc closed the window`);
  if (isWindowVisible(notification)) throw new Error(`${command}: Esc left "${title}" visible`);
  console.log(`${command}: Esc dismissed "${title}"`);
}

export async function testit(): Promise<void> {
  setProcessDpiAware();
  const dir = tmpPath("theme-keyboard");
  rmSync(dir, { recursive: true, force: true });
  mkdirSync(dir, { recursive: true });
  const pdf = join(dir, "plain.pdf");
  writeFileSync(pdf, plainPdf(), "latin1");

  if (process.argv.includes("--stack-only")) {
    await checkNotificationStack(dir, pdf);
    await checkNotificationScope(dir, pdf);
    return;
  }
  const failures = await checkPaletteAndDialog(dir, pdf);
  failures.push(...(await checkCycleWraps(dir, pdf)));
  if (failures.length > 0) throw new Error(failures.join("\n"));
  await checkNotificationStack(dir, pdf);
  await checkNotificationScope(dir, pdf);
}

async function checkNotificationStack(dir: string, pdf: string): Promise<void> {
  writeSettings(dir, "Light");
  const { proc, client, frame } = await launchControlled(["-appdata", dir, pdf]);
  const command = (name: string) => sendCommandSync(frame, cmdId(name));
  const shown = (title: RegExp) => findNotification(frame, (s) => title.test(s)) !== 0;
  const zoom = /^Zoom: 125%$/;
  const oldZoom = /^Zoom: 150%$/;
  const theme = /^Sepia$/;
  const page = /^Page: 1 \/ 1/;
  try {
    await client.waitForRenderIdle();
    command("CmdZoom150");
    if (!shown(oldZoom)) throw new Error("missing initial zoom notification");
    command("CmdZoom125");
    if (!shown(zoom) || shown(oldZoom)) throw new Error("the new zoom notification did not replace the previous one");
    command("CmdPrevTheme");
    if (!shown(zoom) || !shown(theme)) throw new Error("theme cycling replaced the zoom notification");
    command("CmdTogglePageInfo");
    command("CmdFindFirst");
    await pressEscape(frame);
    if (!shown(page) || !shown(theme) || !shown(zoom)) throw new Error("Esc closed a notification before Find");
    await pressEscape(frame);
    if (shown(page) || !shown(theme) || !shown(zoom)) throw new Error("Esc did not dismiss only page information");
    await pressEscape(frame);
    if (shown(theme) || !shown(zoom)) throw new Error("Esc did not dismiss only the newest display notification");
    await pressEscape(frame);
    if (shown(zoom)) throw new Error("Esc left the zoom notification visible");
    command("CmdTogglePageInfo");
    if (!shown(page)) throw new Error("Esc left page information enabled after dismissal");
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

async function checkNotificationScope(dir: string, otherPdf: string): Promise<void> {
  const xfa = join(dir, "xfa.pdf");
  writeFileSync(xfa, plainPdf("/AcroForm << /Fields [] /XFA [] >>"), "latin1");
  const { proc, client, frame } = await launchControlled(["-appdata", dir, xfa], {
    env: { ...process.env, SOLOKPDF_ENGINE: "mupdf" } as Record<string, string>,
  });
  const warning = (hwnd: number) => findNotification(hwnd, (s) => s === "XFA not supported");
  try {
    await pollUntil(() => warning(frame), Boolean, { error: "no XFA warning in first window" });
    sendCommandSync(frame, cmdId("CmdDuplicateInNewWindow"));
    const otherFrame = await pollUntil(
      () => {
        let other = 0;
        enumWindows((hwnd) => {
          if (hwnd === frame || getClassName(hwnd) !== FRAME_CLASS || getWindowPid(hwnd) !== proc.pid || !warning(hwnd))
            return true;
          other = hwnd;
          return false;
        });
        return other;
      },
      Boolean,
      { error: "no XFA warning in second window" },
    );
    await pressEscape(otherFrame);
    if (warning(otherFrame) || !warning(frame))
      throw new Error("Esc did not dismiss the warning in the second window only");

    const DDE_COPYDATA = 0x44646557;
    sendCopyDataW(frame, DDE_COPYDATA, `[Open("${otherPdf}", 0, 0, 0)]`);
    await pollUntil(
      () => getWindowText(frame),
      (s) => /\bplain\.pdf\b/i.test(s),
      { error: "plain tab did not open" },
    );
    if (warning(frame)) throw new Error("the XFA warning stayed visible on the plain tab");
    await expectEscDismisses(frame, "CmdZoom125", "Zoom: 125%");
    sendCommandSync(frame, cmdId("CmdPrevTab"));
    await pollUntil(() => warning(frame), Boolean, { error: "Esc on the plain tab removed the XFA warning" });
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

async function checkPaletteAndDialog(dir: string, pdf: string): Promise<string[]> {
  writeSettings(dir, "Light");
  const { proc, client, frame } = await launchControlled(["-appdata", dir, pdf]);
  const failures: string[] = [];
  try {
    await client.setNotificationsEnabled(false);
    await client.waitForRenderIdle(30000);

    // palette: type the theme's name, Enter runs the first match
    sendCommand(frame, cmdId("CmdCommandPalette"));
    const handles = await waitForPalette(client, frame);
    if (!handles.edit) throw new Error("palette did not open");
    const query = "solarized dark";
    await paletteSetText(client, handles, query);
    let st = await paletteState(client);
    for (let i = 0; i < 50 && st.queryLen !== query.length; i++) {
      await sleep(40);
      st = await paletteState(client);
    }
    console.log(`palette: items=${st.items} selText=${st.selText}`);
    if (!st.selText.includes("Solarized Dark")) {
      failures.push(`palette: "${query}" selects "${st.selText}", not the Solarized Dark theme`);
    } else {
      postMessage(handles.edit, WM_KEYDOWN, VK_RETURN, 0);
      const f = await expectCorner(frame, dir, "palette", kSolarizedDarkBg);
      if (f) failures.push(f);
    }

    // dialog: the theme list has the focus; Down previews the next theme, Enter keeps it
    sendCommand(frame, cmdId("CmdChangeTheme"));
    let dlg = 0;
    for (let i = 0; i < 50 && !dlg; i++) {
      await sleep(100);
      dlg = findDialog("Change Theme");
    }
    if (!dlg) throw new Error("Change Theme dialog did not open");
    postMessage(dlg, WM_KEYDOWN, VK_DOWN, 0);
    let f = await expectCorner(frame, dir, "dialog-preview", kDraculaBg);
    if (f) failures.push(f);
    postMessage(dlg, WM_KEYDOWN, VK_RETURN, 0);
    for (let i = 0; i < 30 && findDialog("Change Theme"); i++) await sleep(100);
    if (findDialog("Change Theme")) failures.push("dialog: Enter did not close it");
    f = await expectCorner(frame, dir, "dialog-applied", kDraculaBg);
    if (f) failures.push(f);

    // T steps forward, Shift+T back
    pressT(frame);
    f = await expectCorner(frame, dir, "key-next", kNebulaBg);
    if (f) failures.push(f);
    await client.request(ControlCommand.TestFocusState, ["shift-down"]);
    try {
      pressT(frame);
      f = await expectCorner(frame, dir, "key-prev", kDraculaBg);
    } finally {
      await client.request(ControlCommand.TestFocusState, ["shift-up"]);
    }
    if (f) failures.push(f);

    await client.quit();
    await proc.exited;
  } catch (e) {
    await killAndWait(proc);
    throw e;
  }
  return failures;
}

// Light is the first theme: previous wraps to the last one (Sepia), next wraps back
async function checkCycleWraps(dir: string, pdf: string): Promise<string[]> {
  writeSettings(dir, "Light");
  const { proc, client, frame } = await launchControlled(["-appdata", dir, pdf]);
  const failures: string[] = [];
  try {
    await client.setNotificationsEnabled(false);
    await client.waitForRenderIdle(30000);
    const lightBg = await canvasCorner(frame, dir, "wrap-start");

    sendCommand(frame, cmdId("CmdPrevTheme"));
    let f = await expectCorner(frame, dir, "wrap-prev", kSepiaBg);
    if (f) failures.push(f);
    pressT(frame);
    f = await expectCorner(frame, dir, "wrap-next", lightBg);
    if (f) failures.push(f);

    await client.setNotificationsEnabled(true);
    await expectEscDismisses(frame, "CmdZoom125", "Zoom: 125%");
    await expectEscDismisses(frame, "CmdPrevTheme", "Sepia");
    await expectEscDismisses(frame, "CmdNextTheme", "Light");

    await client.quit();
    await proc.exited;
  } catch (e) {
    await killAndWait(proc);
    throw e;
  }
  return failures;
}

if (import.meta.main) await runStandalone(testit);
