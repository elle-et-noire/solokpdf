// Regression test: the toolbar's first button stays put when switching document <-> Home,
// and a background tab's GoToPage must not crash UpdateScrollbars. Home keeps
// the toolbar's height but shows only buttons that work without a document,
// none disabled (ADR-027).
//
// Run: bun tests/toolbar-tab-switch-pos.ts [--no-build]

import { existsSync } from "node:fs";
import { ControlCommand, withControlledSumatra } from "./control.ts";
import { APP_NAME, cmdId, EXE, runStandalone, USE_NG, writeAppdata } from "./util.ts";
import { sleep } from "./winapi.ts";

function parseToolbarX(layoutOutput: string): number {
  return parseToolbarRect(layoutOutput).x;
}

function parseToolbarRect(layoutOutput: string): { x: number; y: number; dx: number; dy: number } {
  for (const line of layoutOutput.split("\n")) {
    if (line.startsWith("item name=toolbar")) {
      const match = line.match(/rect=(-?\d+),(-?\d+),(\d+),(\d+)/);
      if (match) {
        return { x: +match[1]!, y: +match[2]!, dx: +match[3]!, dy: +match[4]! };
      }
    }
  }
  throw new Error(`toolbar item not found in layout:\n${layoutOutput}`);
}

function homeButtons(raw: string): { disabled: string[]; shown: (cmd: number) => boolean } {
  const enabled = new Map<string, boolean>();
  for (const m of raw.matchAll(/^button-enabled idx=(\d+) enabled=(\d)/gm)) enabled.set(m[1]!, m[2] === "1");
  const disabled: string[] = [];
  const shownCmds = new Set<number>();
  for (const m of raw.matchAll(/^idx=(\d+) cmd=(\d+) hidden=0 .* text=(.*)$/gm)) {
    shownCmds.add(+m[2]!);
    if (m[2] !== "0" && enabled.get(m[1]!) === false) disabled.push(`${m[3]} (cmd=${m[2]})`);
  }
  return { disabled, shown: (cmd) => shownCmds.has(cmd) };
}

function parseButtonRect(buttonsOutput: string, id: number): { x: number; y: number; dx: number; dy: number } {
  for (const line of buttonsOutput.split("\n")) {
    if (line.includes(`cmd=${id}`)) {
      const match = line.match(/rect=(-?\d+),(-?\d+),(-?\d+),(-?\d+)/);
      if (match) {
        const x1 = parseInt(match[1]!, 10);
        const y1 = parseInt(match[2]!, 10);
        const x2 = parseInt(match[3]!, 10);
        const y2 = parseInt(match[4]!, 10);
        return { x: x1, y: y1, dx: x2 - x1, dy: y2 - y1 };
      }
    }
  }
  throw new Error(`button cmd=${cmdId} not found in toolbar buttons:\n${buttonsOutput}`);
}

async function waitHiddenTabGoToPage(client: { hiddenTabGoToPage: () => Promise<void> }): Promise<void> {
  const deadline = Date.now() + 5000;
  let lastErr: unknown;
  while (Date.now() < deadline) {
    try {
      await client.hiddenTabGoToPage();
      return;
    } catch (e) {
      lastErr = e;
      await sleep(50);
    }
  }
  throw lastErr instanceof Error ? lastErr : new Error(String(lastErr));
}

async function checkHomeChatButton(): Promise<void> {
  const appdata = writeAppdata("toolbar-startup-home", "RestoreSession = false\n");
  await withControlledSumatra(
    EXE,
    async (client) => {
      const chat = cmdId("CmdToggleAIChat");
      const [, startup] = await client.request(ControlCommand.TestToolbarButtons, []);
      await client.request(ControlCommand.TestInvokeCommand, ["CmdNewTab"]);
      const [, newTab] = await client.request(ControlCommand.TestToolbarButtons, []);
      if (homeButtons(String(startup)).shown(chat) !== homeButtons(String(newTab)).shown(chat)) {
        throw new Error(`AI Chat visibility differs between startup and a new Home tab:\n${startup}\n${newTab}`);
      }
    },
    ["-appdata", appdata, "-window-pos", "1280x640@100x100"],
  );
}

export async function testit(): Promise<void> {
  if (APP_NAME === "SolokPDF") await checkHomeChatButton();

  const mobi = "C:\\Users\\kjk\\OneDrive\\!sumatra\\1000.mobi";
  const docPath = existsSync(mobi) ? mobi : "tests/issue-5846.epub";
  const cmdOpen = cmdId("CmdOpenFile");
  const first = APP_NAME === "SolokPDF" ? cmdId("CmdToggleSidebar") : cmdOpen;
  const cmdPrint = cmdId("CmdPrint");
  const appdata = writeAppdata("toolbar-tab-switch-pos", "RestoreSession = false\n");
  await withControlledSumatra(
    EXE,
    async (client) => {
      const [, layoutDoc] = await client.request(ControlCommand.TestLayout, []);
      const [, buttonsDoc] = await client.request(ControlCommand.TestToolbarButtons, []);
      const tbXDoc = parseToolbarX(String(layoutDoc));
      const firstDoc = parseButtonRect(String(buttonsDoc), first);

      await client.request(ControlCommand.TestInvokeCommand, ["CmdGoToHomePage"]);
      await waitHiddenTabGoToPage(client);

      const [, layoutHome] = await client.request(ControlCommand.TestLayout, []);
      const [, buttonsHome] = await client.request(ControlCommand.TestToolbarButtons, []);
      const tbXHome = parseToolbarX(String(layoutHome));
      const firstHome = parseButtonRect(String(buttonsHome), first);

      const tbDoc = parseToolbarRect(String(layoutDoc));
      const tbHome = parseToolbarRect(String(layoutHome));
      if (tbDoc.y + tbDoc.dy !== tbHome.y + tbHome.dy) {
        throw new Error(`Home moved the toolbar's bottom: doc=${JSON.stringify(tbDoc)} home=${JSON.stringify(tbHome)}`);
      }
      if (!USE_NG) {
        const home = homeButtons(String(buttonsHome));
        if (home.disabled.length > 0) throw new Error(`Home shows disabled buttons: ${home.disabled.join(", ")}`);
        for (const cmd of ["CmdPrint", "CmdGoToNextPage", "CmdZoomIn", "CmdFindFirst"]) {
          if (home.shown(cmdId(cmd))) throw new Error(`Home shows ${cmd}`);
        }
        if (home.shown(cmdOpen) !== (APP_NAME !== "SolokPDF"))
          throw new Error(`Unexpected Home Open button:\n${buttonsHome}`);
        if (tbXDoc !== tbXHome || tbXDoc + firstDoc.x !== tbXHome + firstHome.x) {
          throw new Error(`First icon shifted: doc=${tbXDoc + firstDoc.x} home=${tbXHome + firstHome.x}`);
        }
        return;
      }
      const printDoc = parseButtonRect(String(buttonsDoc), cmdPrint);
      const printHome = parseButtonRect(String(buttonsHome), cmdPrint);

      if (tbXDoc !== tbXHome) {
        throw new Error(`Toolbar X shifted: doc=${tbXDoc} home=${tbXHome}`);
      }

      const openScreenXDoc = tbXDoc + firstDoc.x;
      const openScreenXHome = tbXHome + firstHome.x;
      if (openScreenXDoc !== openScreenXHome) {
        throw new Error(`Open icon shifted: doc=${openScreenXDoc} home=${openScreenXHome}`);
      }

      const printScreenXDoc = tbXDoc + printDoc.x;
      const printScreenXHome = tbXHome + printHome.x;
      if (printScreenXDoc !== printScreenXHome) {
        throw new Error(`Print icon shifted: doc=${printScreenXDoc} home=${printScreenXHome}`);
      }
    },
    ["-appdata", appdata, docPath],
  );
}

if (import.meta.main) {
  await runStandalone(testit);
}
