// Contextual command reasons come from the same state as menu and toolbar enablement.

import { strict as assert } from "node:assert";
import { existsSync, mkdirSync, rmSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { ControlClient, ControlCommand } from "./control.ts";
import {
  APP_NAME,
  assemblePdf,
  cmdId,
  pollUntil,
  runStandalone,
  SLOW_BUILD_FACTOR,
  tmpPath,
  SETTINGS_FILE,
  USE_NG,
} from "./util.ts";
import {
  getPopupMenuHandle,
  getMenuItemAccel,
  getMenuItemChecked,
  getMenuItemCount,
  getMenuItemDisabled,
  getMenuItemId,
  getMenuItemText,
  getSubMenu,
  postChar,
  postMessage,
  sleep,
  VK_END,
  VK_ESCAPE,
  WM_KEYDOWN,
  WM_KEYUP,
} from "./winapi.ts";
import {
  killAndWait,
  launchControlled,
  openSolokToolsMenu,
  paletteSetText,
  paletteState,
  pressEnter,
  sendCommand,
  sendCommandSync,
  waitForContextMenu,
  waitForPalette,
} from "./win-automation.ts";

const SETTINGS = `UiLanguage = en
CheckForUpdates = false
RestoreSession = false
RememberOpenedFiles = false
ShowMenubarWithTabs = true
Shortcuts [
  [
    Cmd = CmdFindFirst
    Key = Ctrl+Shift+F
  ]
]
`;

function makePdf(): string {
  const stream = "BT /F1 24 Tf 72 720 Td (selectme here) Tj ET";
  return assemblePdf([
    "<< /Type /Catalog /Pages 2 0 R >>",
    "<< /Type /Pages /Count 1 /Kids [3 0 R] >>",
    "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] /Contents 4 0 R " +
      "/Resources << /Font << /F1 5 0 R >> >> >>",
    `<< /Length ${stream.length} >>\nstream\n${stream}\nendstream`,
    "<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica /Encoding /WinAnsiEncoding >>",
  ]);
}

async function expectVis(
  client: ControlClient,
  cmd: string,
  surface: "palette" | "menu" | "toolbar",
  want: string,
  reason?: string,
): Promise<void> {
  const res = await client.request(ControlCommand.TestCommandVisibility, [cmd, surface]);
  const raw = String(res[1] ?? "");
  if (res[0] !== 0) {
    throw new Error(`palette-command-availability: ${cmd} ${surface}: ${raw.trim()}`);
  }
  assert.equal(/vis=(\w+)/.exec(raw)?.[1], want, `${cmd} ${surface}: ${raw}`);
  if (reason !== undefined) {
    assert.equal(/reason=(.*)$/.exec(raw)?.[1], reason, raw);
  }
}

async function closePopup(popup: number, frame: number): Promise<void> {
  postMessage(popup, WM_KEYDOWN, VK_ESCAPE, 0);
  await pollUntil(
    () => waitForContextMenu(100, frame),
    (menu) => !menu,
  );
}

async function closePalette(client: ControlClient, edit: number): Promise<void> {
  postMessage(edit, WM_KEYDOWN, VK_ESCAPE, 0);
  await pollUntil(
    () => paletteState(client),
    (state) => !state.open,
  );
}

function findMenuItem(menu: bigint, cmd: number): number {
  const positions = Array.from({ length: getMenuItemCount(menu) }, (_, i) => i);
  const pos = positions.find((i) => getMenuItemId(menu, i) === cmd);
  assert.ok(pos !== undefined, `missing menu command ${cmd}`);
  return pos;
}

async function checkFindLabel(client: ControlClient, frame: number): Promise<void> {
  const goToMenu = 50002;
  const find = cmdId("CmdFindFirst");
  sendCommand(frame, goToMenu);
  const popup = await waitForContextMenu(3000, frame);
  assert.ok(popup, "Go To menu");
  const menu = getPopupMenuHandle(popup);
  const pos = findMenuItem(menu, find);
  const label = getMenuItemText(menu, pos);
  const key = getMenuItemAccel(menu, pos);
  assert.equal(label, "Find...");
  assert.equal(key, "Ctrl + Shift + F");
  await closePopup(popup, frame);

  const toolbar = String((await client.request(ControlCommand.TestToolbarButtons, []))[1] ?? "");
  const findRow = toolbar.split("\n").find((line) => line.startsWith("idx=") && line.includes(` cmd=${find} `));
  assert.ok(findRow?.endsWith(`text=${label} (${key})`), findRow);

  sendCommand(frame, cmdId("CmdCommandPalette"));
  const handles = await waitForPalette(client, frame);
  await paletteSetText(client, handles, ">Find...");
  const state = await paletteState(client);
  assert.equal(state.cmd, find, state.raw);
  assert.equal(state.selText, label, state.raw);
  assert.ok(state.raw.includes(`selMeta=${key} selValue=`), state.raw);
  await closePalette(client, handles.edit);
}

async function selectLineWithKeyboard(client: ControlClient, frame: number): Promise<void> {
  const deadline = Date.now() + 4_000 * SLOW_BUILD_FACTOR;
  sendCommandSync(frame, cmdId("CmdSelectTextViaKeyboard"));
  let dump = "";
  while (Date.now() < deadline) {
    dump = String((await client.request(ControlCommand.TestSelectTextKeyboard, []))[1] ?? "");
    if (/active=1/.test(dump)) {
      break;
    }
    await sleep(25);
  }
  if (!/active=1/.test(dump)) {
    throw new Error(`palette-command-availability: keyboard selection did not start\n${dump}`);
  }
  await postChar(frame, "v");
  while (Date.now() < deadline) {
    dump = String((await client.request(ControlCommand.TestSelectTextKeyboard, []))[1] ?? "");
    if (/visual=1/.test(dump)) {
      break;
    }
    await sleep(25);
  }
  if (!/visual=1/.test(dump)) {
    throw new Error(`palette-command-availability: visual mode did not start\n${dump}`);
  }
  postMessage(frame, WM_KEYDOWN, VK_END, 0);
  postMessage(frame, WM_KEYUP, VK_END, 0);
  await sleep(200);
}

async function checkTrimmedSave(client: ControlClient, frame: number, dir: string): Promise<void> {
  const command = cmdId("CmdSaveTrimmedPagesAs");
  const viewMenu = 50001;
  for (const mode of ["whole", "manual", "automatic"]) {
    if (mode === "manual") {
      await client.seedTextSelection(1);
      sendCommandSync(frame, cmdId("CmdTrimPagesToSelection"));
    } else if (mode === "automatic") {
      sendCommandSync(frame, cmdId("CmdShowWholePages"));
      sendCommandSync(frame, cmdId("CmdToggleTrimEmptyMargins"));
    }
    const trimmed = mode !== "whole";
    sendCommand(frame, viewMenu);
    const popup = await waitForContextMenu(3000, frame);
    assert.ok(popup, `${mode}: View menu`);
    const view = getPopupMenuHandle(popup);
    const positions = (menu: bigint) => Array.from({ length: getMenuItemCount(menu) }, (_, i) => i);
    const group = positions(view).find((i) => getMenuItemText(view, i) === "Page Display");
    assert.ok(group !== undefined, "Page Display submenu");
    const menu = getSubMenu(view, group);
    const margins = positions(menu).find((i) => getMenuItemId(menu, i) === cmdId("CmdToggleTrimEmptyMargins"));
    assert.ok(margins !== undefined, mode);
    assert.equal(getMenuItemChecked(menu, margins), mode === "automatic", mode);
    await closePopup(popup, frame);

    const toolsPopup = await openSolokToolsMenu(frame);
    const tools = getPopupMenuHandle(toolsPopup);
    const operations = positions(tools).find((i) => getMenuItemText(tools, i) === "PDF Operations");
    assert.ok(operations !== undefined, "PDF Operations submenu");
    const pdf = getSubMenu(tools, operations);
    const save = positions(pdf).find((i) => getMenuItemId(pdf, i) === command);
    assert.ok(save !== undefined, mode);
    assert.equal(!getMenuItemDisabled(pdf, save), trimmed, mode);
    const text = getMenuItemText(pdf, save).split("\t")[0];
    assert.equal(text, trimmed ? "Save Trimmed Pages As..." : "Save Trimmed Pages As... (Trim pages first)");
    await closePopup(toolsPopup, frame);

    sendCommand(frame, cmdId("CmdCommandPalette"));
    const handles = await waitForPalette(client, frame);
    assert.ok(handles.edit, mode);
    await paletteSetText(client, handles, "Save Trimmed Pages As");
    const state = await paletteState(client);
    assert.equal(state.cmd, command, state.raw);
    assert.equal(state.items, 1, state.raw);
    if (!trimmed) {
      assert.match(state.raw, /selMeta=Trim pages first/);
      await pressEnter(handles.edit);
      assert.equal((await paletteState(client)).cmd, command, "Enter keeps the unavailable row open");
    }
    await closePalette(client, handles.edit);

    const dst = join(dir, `${mode}.pdf`);
    await client.request(ControlCommand.TestSaveFileName, [dst]);
    sendCommandSync(frame, command);
    assert.equal(existsSync(dst), trimmed, mode);
    // Reopening the same menu within 500 ms toggles it closed.
    await sleep(510);
  }
  sendCommandSync(frame, cmdId("CmdToggleTrimEmptyMargins"));
}

export async function testit(): Promise<void> {
  const dir = tmpPath("palette-command-availability");
  rmSync(dir, { recursive: true, force: true });
  mkdirSync(dir, { recursive: true });
  const pdf = join(dir, "doc.pdf");
  writeFileSync(pdf, makePdf(), "latin1");
  writeFileSync(join(dir, SETTINGS_FILE), SETTINGS);

  const solok = APP_NAME === "SolokPDF" && !USE_NG;

  const { proc, client, frame } = await launchControlled([
    "-appdata",
    dir,
    "-view",
    "single page",
    "-zoom",
    "fit page",
    pdf,
  ]);
  try {
    await client.waitForRenderIdle();
    await client.setNotificationsEnabled(false);
    if (solok) {
      await checkTrimmedSave(client, frame, dir);
      await checkFindLabel(client, frame);
      await expectVis(client, "CmdShowSelectedText", "palette", "disable", "Select text first");
      await expectVis(client, "CmdCreateAnnotHighlight", "toolbar", "disable", "Select text or an area first");
      await expectVis(client, "CmdRunPDFScript", "palette", "show", "");
    }

    const paletteHide = [
      "CmdCopyAnnotation",
      "CmdCutAnnotation",
      "CmdPasteAnnotation",
      "CmdUndo",
      "CmdRedo",
      "CmdShowErrors",
      "CmdCopyLinkTarget",
      "CmdCopyComment",
      "CmdShowAnnotationText",
      "CmdCopyImage",
      "CmdFixDefaultApp",
      "CmdInstallPrereleaseUpdate",
      "CmdExpandToCurrentPage",
      "CmdSearchGoogleLens",
      "CmdGoToNextFavorite",
      "CmdGoToPrevFavorite",
      "CmdShowAnnotations",
    ];
    for (const cmd of paletteHide) {
      await expectVis(client, cmd, "palette", "hide");
    }
    for (const cmd of ["CmdSaveAnnotations", "CmdSaveAnnotationsNewFile", "CmdDiscardChanges"]) {
      await expectVis(client, cmd, "palette", solok ? "disable" : "hide", solok ? "No unsaved edits" : undefined);
    }
    await expectVis(client, "CmdHideAnnotations", "palette", "show");
    await expectVis(client, "CmdToggleShowAnnotations", "palette", "show");
    if (APP_NAME === "SolokPDF") {
      for (const cmd of ["CmdViewAsHex", "CmdOpenFileWithOSFilePicker", "CmdOpenFileWithSumatraFilePicker"]) {
        await expectVis(client, cmd, "palette", "show");
      }
    }

    await expectVis(client, "CmdUndo", "menu", "disable");
    await expectVis(client, "CmdCopyAnnotation", "menu", "disable");
    await expectVis(client, "CmdPasteAnnotation", "menu", "disable");
    await expectVis(client, "CmdSaveAnnotations", "menu", "disable");
    await expectVis(client, "CmdShowAnnotations", "menu", "disable");
    await expectVis(client, "CmdHideAnnotations", "menu", "show");

    await selectLineWithKeyboard(client, frame);
    await expectVis(client, "CmdSearchGoogleLens", "palette", "show");
    if (solok) await expectVis(client, "CmdShowSelectedText", "palette", "show", "");

    sendCommandSync(frame, cmdId("CmdCreateAnnotHighlight"));
    const deadline = Date.now() + 5_000 * SLOW_BUILD_FACTOR;
    let annots = 0;
    let raw = "";
    while (Date.now() < deadline) {
      raw = String((await client.request(ControlCommand.TestMarkupAnnots, []))[1] ?? "");
      annots = +(/annotations=(\d+)/.exec(raw)?.[1] ?? 0);
      if (annots === 1) {
        break;
      }
      await sleep(40);
    }
    if (annots !== 1) {
      throw new Error(`palette-command-availability: highlight was not created\n${raw}`);
    }
    await expectVis(client, "CmdUndo", "palette", "show");
    await expectVis(client, "CmdSaveAnnotations", "palette", "show");
    await expectVis(client, "CmdDiscardChanges", "palette", "show");
    await expectVis(client, "CmdCopyAnnotation", "palette", "hide");
    if (solok) {
      await expectVis(client, "CmdRunPDFScript", "menu", "disable", "Save current edits first");
      sendCommand(frame, cmdId("CmdRunPDFScript"));
      const script = await client.request(ControlCommand.TestPdfScript, ["state"]);
      assert.equal(script[1], "NOTREADY no-dialog", "direct invocation must also require saved edits");
      sendCommand(frame, cmdId("CmdCommandPalette"));
      const handles = await waitForPalette(client, frame);
      await paletteSetText(client, handles, ">Run PDF Script");
      const state = await paletteState(client);
      assert.equal(state.cmd, cmdId("CmdRunPDFScript"), state.raw);
      assert.match(state.raw, /selMeta=Save current edits first/);
      await closePalette(client, handles.edit);
      sendCommandSync(frame, cmdId("CmdUndo"));
      await expectVis(client, "CmdRunPDFScript", "palette", "show", "");
    }
  } finally {
    client.close();
    await killAndWait(proc);
  }

  console.log("palette-command-availability: OK");
}

if (import.meta.main) {
  await runStandalone(testit);
}
