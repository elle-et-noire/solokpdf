// The settings screen (ADR-033): categories on the left, one row per setting on
// the right, and every change applied and saved at once. Covers a category
// switch, a switch click and Space that persist, a number committed with Enter
// and a refused one, search across categories, a theme pick, and saves
// Light / Dark screenshots under the tests tmp dir (settings-obsidian/).
//
// Run: bun tests/ad-hoc-settings-obsidian.ts [--no-build]

import assert from "node:assert/strict";
import { mkdirSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { ControlCommand, type ControlClient } from "./control.ts";
import { cmdId, pollUntil, runStandalone, SETTINGS_FILE, tmpPath } from "./util.ts";
import {
  findChildByClass,
  killAndWait,
  launchControlled,
  moveTestCursor,
  pressKey,
  sendCommand,
  waitToolWindow,
} from "./win-automation.ts";
import {
  CB_SETCURSEL,
  captureWindowToPng,
  clientToScreen,
  enumChildWindows,
  getClassName,
  getControlText,
  getFocusedHwnd,
  isWindowVisible,
  MK_LBUTTON,
  packCoords,
  postMessage,
  sendMessage,
  sendText,
  sleep,
  VK_DOWN,
  VK_RETURN,
  VK_SPACE,
  VK_TAB,
  WM_KEYDOWN,
  WM_LBUTTONDOWN,
  WM_LBUTTONUP,
} from "./winapi.ts";

const kTag = "settings-obsidian";
const kCategories = 13;
// Theme's index in the Commonly used list (kCommonNames)
const kThemeCommon = 10;
// categories, search, rows, Open Settings File, Configure Restricted Use, Help
const kTabStops = 6;

async function adv(client: ControlClient, action: string, arg = 0): Promise<string> {
  const deadline = Date.now() + 8000;
  for (;;) {
    const res = await client.request(ControlCommand.TestAdvSettingsRows, [action, arg]);
    if (res[0] === 0) return String(res[1]);
    if (res[0] !== 2 || Date.now() > deadline) throw new Error(`${kTag}: ${action}: ${res[1]}`);
    await sleep(50);
  }
}

async function value(client: ControlClient, name: string): Promise<string> {
  return (await adv(client, `value=${name}`)).trim().slice(name.length + 1);
}

function savedLine(path: string, line: RegExp): Promise<string> {
  return pollUntil(
    () => readFileSync(path, "utf8"),
    (text) => line.test(text),
    { error: () => `${kTag}: ${line} never reached the settings file` },
  );
}

async function shoot(client: ControlClient, dialog: number, dir: string, name: string, show: () => Promise<unknown>) {
  await show();
  await adv(client, "geom");
  await sleep(150);
  assert.ok(captureWindowToPng(dialog, join(dir, `${name}.png`)), `${kTag}: screenshot ${name}`);
}

export async function testit(): Promise<void> {
  const appdata = tmpPath(`${kTag}-appdata`);
  const shots = tmpPath(kTag);
  rmSync(appdata, { recursive: true, force: true });
  mkdirSync(appdata, { recursive: true });
  mkdirSync(shots, { recursive: true });
  const settings = join(appdata, SETTINGS_FILE);
  writeFileSync(settings, "UiLanguage = en\nTheme = Light\nCheckForUpdates = false\nRestoreSession = false\n");

  const { proc, client, frame } = await launchControlled(["-appdata", appdata], {
    saveSettings: true,
    env: { SUMATRA_DPI_OVERRIDE: "96" },
  });
  try {
    sendCommand(frame, cmdId("CmdAdvancedSettings"));
    const dialog = await waitToolWindow(client, proc.pid!, "advanced-settings", { title: "Advanced Settings" });
    assert.ok(dialog, `${kTag}: settings did not open`);

    // every setting is on a category page; inverse search only with the TeX enhancements on
    const names = (await adv(client, "names")).trim().split("\n");
    const listed = new Set<string>();
    for (let cat = 0; cat < kCategories; cat++) {
      const page = await adv(client, "category", cat);
      assert.match(page, /^# \S/, `${kTag}: category ${cat} has no title`);
      for (const line of page.split("\n")) {
        const bar = line.indexOf("|");
        if (bar > 0) listed.add(line.slice(0, bar));
      }
    }
    assert.deepEqual(
      names.filter((n) => !listed.has(n) && n !== "InverseSearchCmdLine"),
      [],
      `${kTag}: settings on no page`,
    );
    await adv(client, "category", 0);

    // the categories have the keys first: Down shows the next one
    postMessage(dialog, WM_KEYDOWN, VK_DOWN, 0);
    await pollUntil(
      () => adv(client, "state"),
      (s) => s.includes("category=1"),
      { error: (s) => `${kTag}: Down did not switch category: ${s}` },
    );

    // a click on a switch applies and saves at once
    const row = await adv(client, "row=ShowLinks");
    assert.match(row, /value=false/, row);
    const [x, y, dx, dy] = /ctrlRect=(-?\d+),(-?\d+),(\d+),(\d+)/.exec(row)!.slice(1).map(Number);
    const cx = x + Math.floor(dx / 2);
    const cy = y + Math.floor(dy / 2);
    const screen = clientToScreen(dialog, cx, cy);
    await moveTestCursor(screen.x, screen.y, client);
    postMessage(dialog, WM_LBUTTONDOWN, MK_LBUTTON, packCoords(cx, cy));
    postMessage(dialog, WM_LBUTTONUP, 0, packCoords(cx, cy));
    await pollUntil(
      () => value(client, "ShowLinks"),
      (v) => v === "true",
      {
        error: (v) => `${kTag}: the click left ShowLinks=${v}`,
      },
    );
    await savedLine(settings, /^ShowLinks = true$/m);

    // the click gave the rows the keys: Space flips the selected switch back
    await pressKey(dialog, VK_SPACE);
    await pollUntil(
      () => value(client, "ShowLinks"),
      (v) => v === "false",
      {
        error: (v) => `${kTag}: Space left ShowLinks=${v}`,
      },
    );
    await savedLine(settings, /^ShowLinks = false$/m);

    // Tab goes rows -> buttons -> categories -> search
    for (let i = 0; i < kTabStops - 1; i++) await pressKey(dialog, VK_TAB, 100);
    assert.equal(getClassName(getFocusedHwnd(dialog)), "Edit", `${kTag}: Tab did not reach the search box`);

    // a number commits on Enter
    assert.match(await adv(client, "activate=TabWidth"), /editing=1/);
    let editor = 0;
    enumChildWindows(dialog, (hwnd) => {
      if (getClassName(hwnd) === "Edit" && isWindowVisible(hwnd) && getControlText(hwnd) === "300") editor = hwnd;
      return !editor;
    });
    assert.ok(editor, `${kTag}: no text box for TabWidth`);
    sendText(editor, "333");
    postMessage(editor, WM_KEYDOWN, VK_RETURN, 0);
    await pollUntil(
      () => value(client, "TabWidth"),
      (v) => v === "333",
      {
        error: (v) => `${kTag}: Enter left TabWidth=${v}`,
      },
    );
    await savedLine(settings, /^TabWidth = 333$/m);

    // a refused value keeps the old one and says why under the row
    const refused = await adv(client, "set=TabWidth=abc");
    assert.match(refused, /^TabWidth=333 editing=1 error=Enter a whole number\./, refused);
    await shoot(client, dialog, shots, "light-refused", async () => {});
    assert.match(await adv(client, "esc"), /closed=0/);
    assert.match(await adv(client, "state"), /editing=0 .* error=$/m);

    // search lists matches from every category under their titles
    const found = await adv(client, "search=zoom");
    for (const title of ["# Commonly used", "# Reading and navigation", "# Document types"]) {
      assert.ok(found.includes(`${title}\n`), `${kTag}: search missed ${title}: ${found}`);
    }
    assert.ok(found.includes("ComicBookUI.DefaultZoom|"), found);

    await shoot(client, dialog, shots, "light-search", async () => {});
    await shoot(client, dialog, shots, "light-common", () => adv(client, "category", 0));
    await shoot(client, dialog, shots, "light-appearance", () => adv(client, "category", 1));

    // a theme pick applies at once
    const themes = (await adv(client, "choices", kThemeCommon)).trim().split("\n");
    const dark = themes.indexOf("Dark");
    assert.ok(dark >= 0, `${kTag}: no Dark theme: ${themes}`);
    await adv(client, "open-choice", kThemeCommon);
    const combo = findChildByClass(dialog, "ComboBox");
    assert.ok(combo, `${kTag}: no theme list`);
    sendMessage(combo, CB_SETCURSEL, dark, 0);
    await pressKey(combo, VK_RETURN);
    await savedLine(settings, /^Theme = Dark$/m);

    await shoot(client, dialog, shots, "dark-common", () => adv(client, "category", 0));
    await shoot(client, dialog, shots, "dark-appearance", () => adv(client, "category", 1));
    await shoot(client, dialog, shots, "dark-search", () => adv(client, "search=zoom"));

    assert.match(await adv(client, "esc"), /closed=1/);
    console.log(`${kTag}: OK, screenshots in ${shots}`);
  } finally {
    await client.quit().catch(() => {});
    await killAndWait(proc);
    rmSync(appdata, { recursive: true, force: true });
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
