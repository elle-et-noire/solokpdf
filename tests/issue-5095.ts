// Test for issue #5095: "Option to remove existing buttons from the toolbar".
//
// The toolbar could be given custom buttons but its built-in ones were fixed,
// in a fixed order. The `ToolbarCustomLayout` advanced setting now says which
// built-in buttons the toolbar has and in what order, e.g.
//
//     ToolbarCustomLayout = CmdFindFirst | CmdGoToPrevPage CmdGoToNextPage PageInfo
//
// Leaving a button out is how you hide it; empty (the default) is the standard
// layout.
//
// The toolbar is a Virt* tree (no ToolbarWindow32 HWND), so the test reads
// button order and visibility through -dbg-control TestToolbarButtons.

import { mkdirSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { ControlCommand, withControlledSumatra, type ControlClient } from "./control.ts";
import { APP_NAME, SETTINGS_FILE, cmdId, EXE, runStandalone, tmpPath, assemblePdf, pollUntil } from "./util.ts";
import {
  clickAt,
  findChildByClass,
  killAndWait,
  launchControlled,
  moveTestCursor,
  pressKey,
  waitToolWindow,
} from "./win-automation.ts";
import {
  clientToScreen,
  isWindowVisible,
  MK_LBUTTON,
  packCoords,
  sendMessage,
  VK_SPACE,
  WM_CLOSE,
  WM_LBUTTONDOWN,
  WM_LBUTTONUP,
  WM_MOUSEMOVE,
} from "./winapi.ts";

type Button = { visible: boolean; idx: number };

// the standard toolbar written out as a layout; sumatra-website/www/docs/Customize-toolbar.md
// gives users this string as the starting point for their own
const DEFAULT_LAYOUT =
  "CmdOpenFile CmdPrint | PageInfo CmdGoToPrevPage CmdGoToNextPage | " +
  "CmdNavigateBack CmdNavigateForward | CmdToggleReadAloud | " +
  "CmdZoomFitWidthAndContinuous CmdZoomFitPageAndSinglePage CmdRotateLeft CmdRotateRight " +
  "CmdZoomOut CmdZoomIn | CmdFindFirst | CmdToggleEditPDF";

// SolokPDF's: three groups, pushed apart by Spacer (ADR-029)
const SOLOK_LAYOUT =
  "CmdToggleSidebar | CmdZoomOut ZoomField CmdZoomIn CmdZoomFitPage CmdZoomFitWidth | " +
  "PageView CmdToggleTrimEmptyMargins CmdToggleReadAloud | " +
  "CmdGoToPrevPage CmdGoToNextPage PageInfo | CmdNavigateBack CmdNavigateForward Spacer Spacer " +
  "CmdOpenFile CmdPrint CmdShowInFolder CmdProperties | CmdFindFirst CmdCommandPalette CmdToggleAIChat";

function makePdf(): string {
  // a bookmark, so the chapter buttons have something to go to
  const objs = [
    `<< /Type /Catalog /Pages 2 0 R /Outlines 4 0 R >>`,
    `<< /Type /Pages /Count 1 /Kids [3 0 R] >>`,
    `<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] >>`,
    `<< /Type /Outlines /First 5 0 R /Last 5 0 R /Count 1 >>`,
    `<< /Title (Start) /Parent 4 0 R /Dest [3 0 R /Fit] >>`,
  ];
  return assemblePdf(objs);
}

type DumpBtn = { idx: number; cmd: number; hidden: boolean };

function parseButtons(dump: string): DumpBtn[] {
  const buttons: DumpBtn[] = [];
  for (const line of dump.split("\n")) {
    const m = /^idx=(\d+) cmd=(-?\d+) hidden=(\d)/.exec(line);
    if (m) {
      buttons.push({ idx: +m[1]!, cmd: +m[2]!, hidden: m[3] === "1" });
    }
  }
  return buttons;
}

function buttonsByName(dump: string, cmds: string[]): Map<string, Button> {
  const parsed = parseButtons(dump);
  const res = new Map<string, Button>();
  for (const name of cmds) {
    const id = cmdId(name);
    const b = parsed.find((x) => x.cmd === id);
    res.set(name, b ? { visible: !b.hidden, idx: b.idx } : { visible: false, idx: -1 });
  }
  return res;
}

async function readToolbar(appdata: string, pdf: string, cmds: string[]): Promise<Map<string, Button>> {
  return withControlledSumatra(
    EXE,
    async (client) => {
      const deadline = Date.now() + 15_000;
      for (;;) {
        const res = await client.request(ControlCommand.TestToolbarButtons, []);
        const exitCode = res[0] as number;
        const dump = String(res[1] ?? "");
        if (exitCode === 0 && parseButtons(dump).length > 0) {
          return buttonsByName(dump, cmds);
        }
        if (exitCode !== 0 && exitCode !== 1 && exitCode !== 2) {
          throw new Error(`issue-5095: TestToolbarButtons failed: ${dump.trim()}`);
        }
        if (Date.now() > deadline) {
          throw new Error(`issue-5095: could not read the document toolbar: ${dump.trim() || "empty"}`);
        }
        await new Promise((r) => setTimeout(r, 100));
      }
    },
    ["-appdata", appdata, pdf],
  );
}

function writeSettings(dir: string, layout: string) {
  const lines = [
    `RestoreSession = false`,
    `ShowStartPage = false`,
    `CheckForUpdates = false`,
    layout ? `ToolbarCustomLayout = ${layout}` : ``,
    ``,
  ];
  writeFileSync(join(dir, SETTINGS_FILE), lines.join("\n"));
}

async function editToolbar(dir: string, pdf: string): Promise<void> {
  const file = join(dir, SETTINGS_FILE);
  const original = "CmdPrint, FutureReaderButton; | CmdFindFirst CmdFindFirst";
  const readLayout = () => /^ToolbarCustomLayout = (.*)$/m.exec(readFileSync(file, "utf8"))?.[1] ?? "";
  const writeLayout = (layout: string, levels: number[]) => {
    const buttons = levels.map((n) => `[\n Cmd = CmdZoomCustom ${n}\n ToolbarText = Zoom ${n}\n]`);
    writeFileSync(
      file,
      `UiLanguage = en\nRestoreSession = false\nToolbarCustomLayout = ${layout}\nShortcuts [\n${buttons.join("\n")}\n]\n`,
    );
  };
  const start = () => launchControlled(["-appdata", dir, pdf], { saveSettings: true });
  const openEditor = async (client: ControlClient, pid: number) => {
    await client.request(ControlCommand.TestInvokeCommand, ["CmdAdvancedSettings"]);
    const settings = await waitToolWindow(client, pid, "settings", { title: "Settings" });
    if (!settings) throw new Error("Settings did not open");
    const [, info] = await client.request(ControlCommand.TestAdvSettingsRows, ["activate=ToolbarCustomLayout"]);
    const editor = await waitToolWindow(client, pid, "toolbar-buttons", { title: "Toolbar Buttons" });
    if (!editor) throw new Error(`The toolbar editor did not open: ${info}`);
    return { editor, settings };
  };
  const clickButton = async (client: ControlClient, editor: number, text: string) => {
    const button = (await client.virtTree()).find((n) => n.hwnd === editor && n.text === text);
    if (!button) throw new Error(`Toolbar editor button "${text}" is missing`);
    const { x, y, dx, dy } = button.rect;
    await clickAt(editor, x + Math.floor(dx / 2), y + Math.floor(dy / 2), 0, 0, client);
  };
  const dump = async (client: ControlClient) => String((await client.request(ControlCommand.TestToolbarButtons))[1]);
  writeLayout(original, [125, 150]);
  let edited = "";
  {
    const { proc, client } = await start();
    try {
      await client.waitForRenderIdle();
      const { editor } = await openEditor(client, proc.pid!);
      if (readLayout() !== original) throw new Error("Opening the editor rewrote the existing layout");
      const list = (await client.virtTree()).find((n) => n.hwnd === editor && n.kind === "virtCtrlListBox");
      if (!list) throw new Error("Toolbar editor list is missing");
      const rowHeight = Math.floor(list.rect.dy / 12);
      const rowY = (i: number) => list.rect.y + Math.floor((i + 0.5) * rowHeight);
      const x = list.rect.x + Math.floor(list.rect.dx / 2);
      async function mouse(msg: number, i: number, keys: number) {
        const y = rowY(i);
        const point = clientToScreen(editor, x, y);
        await moveTestCursor(point.x, point.y, client);
        sendMessage(editor, msg, keys, packCoords(x, y));
      }

      await mouse(WM_LBUTTONDOWN, 5, MK_LBUTTON);
      await mouse(WM_MOUSEMOVE, 0, MK_LBUTTON);
      await mouse(WM_LBUTTONUP, 0, 0);
      await pollUntil(
        () => dump(client),
        (s) => /^idx=0 .* text=Zoom 125$/m.test(s),
        {
          error: (s) => `Dragging did not place the argument button first\n${s}`,
        },
      );

      await clickAt(editor, x, rowY(1), 0, 0, client);
      await pressKey(editor, VK_SPACE, 0);
      await pollUntil(
        () => dump(client),
        (s) => parseButtons(s).every((b) => b.cmd !== cmdId("CmdPrint")),
        {
          error: "Space did not remove Print from the toolbar",
        },
      );
      await clickAt(editor, x, rowY(4), 0, 0, client);
      await clickButton(client, editor, "Add Another");
      await pollUntil(
        () => dump(client),
        (s) => parseButtons(s).filter((b) => b.cmd === cmdId("CmdFindFirst")).length === 3,
        { error: "The editor did not add another Find button" },
      );
      edited = await pollUntil(
        readLayout,
        (s) => s.startsWith("@Explicit Custom/") && s.split("CmdFindFirst").length === 4,
      );
      if (!edited.includes("FutureReaderButton") || !edited.includes(" | ")) {
        throw new Error(`Editing dropped the unknown item or separator: ${edited}`);
      }
    } finally {
      await client.quit().catch(() => {});
      client.close();
      await killAndWait(proc);
    }
  }
  writeLayout(edited, [150, 125]);
  const { proc, client, frame } = await start();
  try {
    await client.waitForRenderIdle();
    const buttons = await dump(client);
    const first = /^idx=0 cmd=-?\d+ hidden=0 rect=(\d+),(\d+),(\d+),(\d+) text=Zoom 125$/m.exec(buttons);
    const toolbar = findChildByClass(frame, "SUMATRA_VIRT_TOOLBAR");
    if (!first || !toolbar) throw new Error("The layout changed when the configured shortcuts were reordered");
    const [, left, top, right, bottom] = first;
    await clickAt(toolbar, Math.floor((+left! + +right!) / 2), Math.floor((+top! + +bottom!) / 2), 0, 0, client);
    const [, zoom] = await client.request(ControlCommand.TestCurrentPdf, ["zoom"]);
    if (zoom !== "zoom=125") throw new Error(`The reordered custom button ran with the wrong argument: ${zoom}`);
    const { editor } = await openEditor(client, proc.pid!);
    await clickButton(client, editor, "Restore Default");
    await pollUntil(readLayout, (s) => s === "", { error: "Restoring the standard toolbar was not saved" });
    const restored = parseButtons(await dump(client));
    if (!restored.some((b) => b.cmd === cmdId("CmdPrint"))) throw new Error("Restore Default did not restore Print");
    sendMessage(editor, WM_CLOSE, 0, 0);
    await pollUntil(() => !isWindowVisible(editor), Boolean);
  } finally {
    await client.quit().catch(() => {});
    client.close();
    await killAndWait(proc);
  }
  console.log("  Toolbar editor preserves unknown entries and custom arguments ✓");
}

export async function testit(): Promise<void> {
  const pdf = tmpPath("issue-5095.pdf");
  writeFileSync(pdf, makePdf(), "latin1");
  const appdata = tmpPath("issue-5095-appdata");
  rmSync(appdata, { recursive: true, force: true });
  mkdirSync(appdata, { recursive: true });

  const cmds = ["CmdOpenFile", "CmdPrint", "CmdGoToPrevPage", "CmdGoToNextPage", "CmdFindFirst", "CmdToggleEditPDF"];

  // the standard layout: everything is there, Open comes before Find
  writeSettings(appdata, "");
  const std = await readToolbar(appdata, pdf, cmds);
  const solok = APP_NAME === "SolokPDF";
  for (const name of cmds) {
    // neither default toolbar has Edit PDF; SolokPDF has no such mode (ADR-031)
    if (name === "CmdToggleEditPDF") {
      if (std.get(name)!.visible) throw new Error("Edit PDF is on the default toolbar");
      continue;
    }
    if (!std.get(name)!.visible) {
      throw new Error(`${name} has no visible toolbar button in the standard layout`);
    }
  }
  if (std.get("CmdOpenFile")!.idx >= std.get("CmdFindFirst")!.idx) {
    throw new Error("expected Open to come before Find in the standard layout");
  }

  // a custom layout: Find first, then the page buttons; no Open, no Print
  writeSettings(appdata, "CmdFindFirst | CmdGoToNextPage CmdGoToPrevPage CmdToggleEditPDF");
  const custom = await readToolbar(appdata, pdf, cmds);
  for (const name of ["CmdOpenFile", "CmdPrint"]) {
    if (custom.get(name)!.visible) {
      throw new Error(`${name} is on the toolbar although the layout leaves it out`);
    }
  }
  for (const name of ["CmdFindFirst", "CmdGoToNextPage", "CmdGoToPrevPage", "CmdToggleEditPDF"]) {
    // an old layout naming Edit PDF still loads; SolokPDF skips the button (ADR-031)
    const want = !(solok && name === "CmdToggleEditPDF");
    if (custom.get(name)!.visible !== want) {
      throw new Error(`${name} is ${want ? "missing although the layout lists it" : "on the toolbar"}`);
    }
  }
  const find = custom.get("CmdFindFirst")!.idx;
  const next = custom.get("CmdGoToNextPage")!.idx;
  const prev = custom.get("CmdGoToPrevPage")!.idx;
  if (!(find < next && next < prev)) {
    throw new Error(`the buttons are not in the order the layout asks for: Find=${find}, Next=${next}, Prev=${prev}`);
  }
  if (solok) await editToolbar(appdata, pdf);

  // the layout documented as "the standard one, written out" must really be it
  writeSettings(appdata, solok ? SOLOK_LAYOUT : DEFAULT_LAYOUT);
  const explicit = await readToolbar(appdata, pdf, cmds);
  for (const name of cmds) {
    const a = std.get(name)!;
    const b = explicit.get(name)!;
    if (a.idx !== b.idx) {
      throw new Error(
        `the documented default layout places ${name} at ${b.idx}, but the standard toolbar uses ${a.idx}`,
      );
    }
    if (solok && a.idx >= 0 && !b.visible) {
      throw new Error(`The custom layout hid the listed button ${name}`);
    }
  }
  // optional buttons: not in the standard layout, on the toolbar when listed
  const chapterCmds = ["CmdGoToPrevChapter", "CmdGoToNextChapter"];
  writeSettings(appdata, "");
  const stdChapters = await readToolbar(appdata, pdf, chapterCmds);
  writeSettings(appdata, "CmdGoToPrevChapter CmdGoToNextChapter | PageInfo");
  const chapters = await readToolbar(appdata, pdf, chapterCmds);
  for (const name of chapterCmds) {
    if (stdChapters.get(name)!.visible) {
      throw new Error(`${name} is on the standard toolbar`);
    }
    if (!chapters.get(name)!.visible) {
      throw new Error(`${name} is missing although the layout lists it`);
    }
  }
  console.log(`  ToolbarCustomLayout orders and hides buttons: Find=${find} < Next=${next} < Prev=${prev} ✓`);
  console.log(`  the documented default layout reproduces the standard toolbar ✓`);
}

if (import.meta.main) {
  await runStandalone(testit);
}
