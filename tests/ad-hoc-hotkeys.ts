// The Hotkeys page of Settings (ADR-033 addendum): Customize Keyboard Shortcuts
// opens it; its search finds commands by name and by key; "+" records a key,
// asking before taking one from another command; x removes a key (a default one
// stays removed after a restart); the reset icon restores the defaults. Every
// change works at once and lands in the settings file. Captures of the page,
// recording and a search, Light and Dark at 100%, go to tests/tmp/hotkeys/. A
// key recorded with an argument ("CmdScrollDown 4") gets a row of its own.
//
// Run: bun tests/ad-hoc-hotkeys.ts [--no-build]

import { readFileSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { ControlCommand, type ControlClient } from "./control.ts";
import { assemblePdf, cmdId, pollUntil, runStandalone, SETTINGS_FILE, tmpPath, USE_NG, writeAppdata } from "./util.ts";
import { clickAt, killAndWait, launchControlled, sendCommandSync } from "./win-automation.ts";
import {
  captureWindowToPng,
  enumChildWindows,
  findChildWindow,
  getClassName,
  getWindowTextFull,
  isWindowVisible,
  postMessage,
  sleep,
  VK_ESCAPE,
  waitForTopWindow,
  WM_KEYDOWN,
} from "./winapi.ts";

const kTag = "hotkeys";
const VK_J = 0x4a;
const VK_F23 = 0x86;
const WM_COMMAND = 0x0111;
const IDYES = 6;

function makePdf(): string {
  const pages = Array.from({ length: 4 }, (_, i) => `${3 + i} 0 R`);
  return assemblePdf([
    "<< /Type /Catalog /Pages 2 0 R >>",
    `<< /Type /Pages /Kids [${pages.join(" ")}] /Count ${pages.length} >>`,
    ...pages.map(() => "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] >>"),
  ]);
}

async function hk(client: ControlClient, action: string, command = "", key = ""): Promise<string> {
  const res = await client.request(ControlCommand.TestShortcutsDialog, [action, command, key]);
  if (res[0] !== 0) throw new Error(`${kTag} ${action} ${command} ${key}: ${res[1]}`);
  return String(res[1]);
}

async function resolve(client: ControlClient, key: string): Promise<string> {
  return String((await client.request(ControlCommand.TestShortcutsDialog, ["resolve", "", key]))[1]);
}

// settings are saved on the UI queue
async function savedSettings(file: string, ok: (text: string) => boolean, what: string): Promise<string> {
  return pollUntil(() => readFileSync(file, "utf8"), ok, {
    error: (t) => `${kTag}: ${what} not in the settings file:\n${t}`,
  });
}

async function openHotkeys(client: ControlClient, frame: number): Promise<number> {
  sendCommandSync(frame, cmdId("CmdCustomizeShortcuts"));
  const state = await pollUntil(
    () => client.request(ControlCommand.TestShortcutsDialog, ["state"]),
    (r) => r[0] === 0,
    { error: (r) => `${kTag}: Customize Keyboard Shortcuts did not open Hotkeys: ${r[1]}` },
  );
  return Number(/hwnd=(\d+)/.exec(String(state[1]))![1]);
}

function rect(s: string, name: string): { x: number; y: number; dx: number; dy: number } {
  const m = new RegExp(`${name}=(-?\\d+),(-?\\d+),(\\d+),(\\d+)`).exec(s);
  if (!m) throw new Error(`${kTag}: no ${name} in ${s}`);
  return { x: Number(m[1]), y: Number(m[2]), dx: Number(m[3]), dy: Number(m[4]) };
}

async function captures(client: ControlClient, wnd: number, theme: string, shots: string): Promise<void> {
  await hk(client, "search", "");
  await sleep(100);
  captureWindowToPng(wnd, join(shots, `${theme}-page.png`));
  await hk(client, "begin", "CmdZoomIn");
  await sleep(100);
  captureWindowToPng(wnd, join(shots, `${theme}-recording.png`));
  postMessage(wnd, WM_KEYDOWN, VK_ESCAPE, 0);
  await pollUntil(
    () => hk(client, "state"),
    (s) => s.includes("recording=none"),
    { error: (s) => `${kTag}: Esc did not cancel recording: ${s}` },
  );
  await hk(client, "search", "ctrl+");
  await sleep(100);
  captureWindowToPng(wnd, join(shots, `${theme}-search.png`));
  await hk(client, "search", "");
}

export async function testit(): Promise<void> {
  if (USE_NG) {
    console.log(`SKIP ${kTag}: ng has no settings window`);
    return;
  }
  const dir = writeAppdata(kTag, "UiLanguage = en\nShowStartPage = false\nTheme = Light\n");
  const settings = join(dir, SETTINGS_FILE);
  const pdf = join(dir, "pages.pdf");
  writeFileSync(pdf, makePdf(), "latin1");
  const shots = tmpPath(kTag);
  const launch = () =>
    launchControlled(["-appdata", dir, pdf], { saveSettings: true, env: { SUMATRA_DPI_OVERRIDE: "96" } });

  let { proc, client, frame } = await launch();
  try {
    await client.waitForRenderIdle();
    await client.setNotificationsEnabled(false);
    const wnd = await openHotkeys(client, frame);
    await captures(client, wnd, "Light", shots);

    // the search finds a command by its name and by its key
    for (const [query, want] of [
      ["command palette", "CmdCommandPalette|"],
      ["ctrl+k", "CmdCommandPalette|ctrl-k"],
    ]) {
      await hk(client, "search", query);
      const rows = await hk(client, "rows");
      if (!rows.split("\n").some((r) => r.startsWith(want))) throw new Error(`${kTag}: "${query}" found:\n${rows}`);
    }
    await hk(client, "search", "");

    // "+" (a click) records; J runs Scroll Down, so taking it asks first
    const row = await hk(client, "row", "CmdScrollDownHalfPage");
    const add = rect(row, "add");
    await clickAt(wnd, add.x + add.dx / 2, add.y + add.dy / 2);
    await pollUntil(
      () => hk(client, "state"),
      (s) => s.includes("recording=CmdScrollDownHalfPage"),
      { error: (s) => `${kTag}: + did not record: ${s}` },
    );
    postMessage(wnd, WM_KEYDOWN, VK_J, 0);
    const prompt = await waitForTopWindow(proc.pid!, "#32770", 5000);
    let text = "";
    enumChildWindows(prompt, (h) => {
      if (getClassName(h) === "Static" && isWindowVisible(h)) text += getWindowTextFull(h);
      return true;
    });
    if (!/^J is assigned to .*Scroll Down.*Reassign it\?$/.test(text)) throw new Error(`${kTag}: prompt: ${text}`);
    postMessage(prompt, WM_COMMAND, IDYES, 0);
    await pollUntil(
      () => resolve(client, "j"),
      (c) => c === "CmdScrollDownHalfPage",
      { error: (c) => `${kTag}: J runs ${c} after the reassignment` },
    );
    await savedSettings(settings, (t) => /Cmd = CmdScrollDownHalfPage\s+Key = j/.test(t), "the J shortcut");

    // a default key removed (its x) stays removed after a restart
    const palette = await hk(client, "row", "CmdCommandPalette");
    const chip = /chip=ctrl-k:[^ ]*:(\d+),(\d+),(\d+),(\d+)/.exec(palette);
    if (!chip) throw new Error(`${kTag}: Ctrl+K not shown on Command Palette: ${palette}`);
    await clickAt(wnd, Number(chip[1]) + Number(chip[3]) / 2, Number(chip[2]) + Number(chip[4]) / 2);
    await pollUntil(
      () => resolve(client, "ctrl+k"),
      (c) => c === "key unbound",
      { error: (c) => `${kTag}: x left Ctrl+K on ${c}` },
    );
    await savedSettings(settings, (t) => /Cmd = CmdNone\s+Key = ctrl-k/.test(t), "the removed Ctrl+K");
    if (!(await hk(client, "keys", "CmdCommandPalette")).includes("custom=1")) {
      throw new Error(`${kTag}: Command Palette not marked customized`);
    }
    const customized = (await hk(client, "customized")) && (await hk(client, "rows"));
    if (!customized.includes("CmdCommandPalette|") || customized.includes("CmdZoomIn|")) {
      throw new Error(`${kTag}: Customized only shows:\n${customized}`);
    }
    await hk(client, "customized");
  } finally {
    await client.quit().catch(() => {});
    client.close();
    await killAndWait(proc);
  }

  ({ proc, client, frame } = await launch());
  try {
    await client.waitForRenderIdle();
    if ((await resolve(client, "ctrl+k")) !== "key unbound") throw new Error(`${kTag}: Ctrl+K came back on restart`);
    if ((await resolve(client, "j")) !== "CmdScrollDownHalfPage") throw new Error(`${kTag}: J lost on restart`);
    const wnd = await openHotkeys(client, frame);

    // reset restores the defaults, and gives back a default key another command took
    await hk(client, "reset", "CmdCommandPalette");
    if ((await resolve(client, "ctrl+k")) !== "CmdCommandPalette") throw new Error(`${kTag}: reset left Ctrl+K off`);
    await hk(client, "reset", "CmdScrollDown");
    if ((await resolve(client, "j")) !== "CmdScrollDown") throw new Error(`${kTag}: reset did not give J back`);
    await savedSettings(settings, (t) => !/Key = (ctrl-k|j)\b/.test(t), "the reset");

    // a command that takes an argument shows a box for it while recording; the
    // key then runs "CmdScrollDown 4" and has a row of its own
    await hk(client, "begin", "CmdScrollDown");
    if (rect(await hk(client, "row", "CmdScrollDown"), "argBox").dx <= 0) throw new Error(`${kTag}: no argument box`);
    if ((await hk(client, "add", "CmdScrollDown 4", "f21")) !== "added") throw new Error(`${kTag}: F21 with 4`);
    const argRows = (await hk(client, "rows")).split("\n");
    if (!argRows.includes("CmdScrollDown 4|f21") || argRows.some((r) => /^CmdScrollDown\|.*f21/.test(r)))
      throw new Error(`${kTag}: rows after adding F21 with 4:\n${argRows.join("\n")}`);
    await savedSettings(settings, (t) => /Cmd = CmdScrollDown 4\s+Key = f21/.test(t), "the F21 shortcut with 4");
    await hk(client, "remove", "CmdScrollDown 4", "f21");
    if ((await hk(client, "rows")).includes("CmdScrollDown 4|")) throw new Error(`${kTag}: removed key kept its row`);

    // a key typed into the search box while recording is not recorded (E51)
    await hk(client, "begin", "CmdScrollUp");
    const search = findChildWindow(wnd, "Edit");
    postMessage(search, WM_KEYDOWN, VK_F23, 0);
    await sleep(300);
    if ((await hk(client, "keys", "CmdScrollUp")).includes("f23")) throw new Error(`${kTag}: F23 in an edit recorded`);

    const res = await client.request(ControlCommand.TestInvokeCommand, ["CmdSetTheme Dark"]);
    if (res[0] !== 0) throw new Error(`${kTag}: theme change failed: ${res[1]}`);
    await client.waitForRenderIdle();
    await captures(client, wnd, "Dark", shots);
  } finally {
    await client.quit().catch(() => {});
    client.close();
    await killAndWait(proc);
  }
  await checkNamedShortcut(pdf);
  console.log(`${kTag}: OK (captures in ${shots})`);
}

// E49: reassigning or removing a named toolbar shortcut's key keeps its name and button
async function checkNamedShortcut(pdf: string): Promise<void> {
  const namedBlock = (text: string) => /\[\s*Cmd = CmdScrollDown\s*([^\]]*)\]/.exec(text)?.[1] ?? "";
  for (const action of ["reassign", "remove"]) {
    const dir = writeAppdata(
      `${kTag}-named-${action}`,
      "UiLanguage = en\nShortcuts [\n  [\n    Cmd = CmdScrollDown\n    Key = f22\n    Name = Named scroll\n    ToolbarText = NamedScroll\n  ]\n]\n",
    );
    const settings = join(dir, SETTINGS_FILE);
    const { proc, client, frame } = await launchControlled(["-appdata", dir, pdf], { saveSettings: true });
    try {
      await client.waitForRenderIdle();
      await openHotkeys(client, frame);
      if (action === "remove") await hk(client, "remove", "CmdScrollDown", "f22");
      else await hk(client, "add", "CmdScrollUp", "f22");
      const text = await savedSettings(settings, (t) => !/Key = f22/.test(namedBlock(t)), `${action} of F22`);
      if (!/ToolbarText = NamedScroll/.test(text) || !/Name = Named scroll/.test(text))
        throw new Error(`${kTag}: ${action} dropped the shortcut's name or toolbar text:\n${text}`);
    } finally {
      await client.quit().catch(() => {});
      client.close();
      await killAndWait(proc);
    }
  }
}

if (import.meta.main) await runStandalone(testit);
