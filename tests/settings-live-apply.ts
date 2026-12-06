// Settings changed in the Settings window apply to every open tab at once
// (ADR-033): FullPathInTitle renames the frame and every tab, the one in the
// background too; ReloadModifiedDocuments stops and starts watching open files;
// TabWidth resizes the tabs; SearchUIFloating swaps an open find bar for the window.
//
// Run: bun tests/settings-live-apply.ts [--no-build]

import { writeFileSync } from "node:fs";
import { join } from "node:path";
import { type ControlClient, ControlCommand } from "./control.ts";
import { cmdId, makeTopBottomPdf, pollUntil, runStandalone, USE_NG, writeAppdata } from "./util.ts";
import { killAndWait, launchControlled, sendCommand, waitToolWindow } from "./win-automation.ts";
import { getWindowText } from "./winapi.ts";

const kTag = "settings-live-apply";
// a reload takes two 500 ms auto-reload ticks after the change notification
const kNoReloadWaitMs = 2500;

async function adv(client: ControlClient, action: string): Promise<string> {
  const res = await pollUntil(
    () => client.request(ControlCommand.TestAdvSettingsRows, [action, 0]),
    (r) => r[0] !== 2,
    { error: (r) => `${kTag}: ${action}: ${r[1]}` },
  );
  if (res[0] !== 0) throw new Error(`${kTag}: ${action}: ${res[1]}`);
  return String(res[1]);
}

async function tabTexts(client: ControlClient): Promise<string[]> {
  const res = await client.request(ControlCommand.TestTabWidths, []);
  return [...String(res[1]).matchAll(/^dx=\d+ text=(.*)$/gm)].map((m) => m[1]!);
}

async function widestTab(client: ControlClient): Promise<number> {
  const res = await client.request(ControlCommand.TestTabWidths, []);
  return Math.max(...[...String(res[1]).matchAll(/^dx=(\d+) /gm)].map((m) => Number(m[1])));
}

async function findUi(client: ControlClient, action = "state"): Promise<string> {
  return String((await client.request(ControlCommand.TestFindUiState, [action]))[1]);
}

export async function testit(): Promise<void> {
  if (USE_NG) {
    console.log(`SKIP ${kTag}: ng has no settings window`);
    return;
  }
  const dir = writeAppdata(kTag, "UiLanguage = en\nUseTabs = true\nFullPathInTitle = false\nRestoreSession = false\n");
  const a = join(dir, "alpha.pdf");
  const b = join(dir, "beta.pdf");
  writeFileSync(a, makeTopBottomPdf(1));
  writeFileSync(b, makeTopBottomPdf(1));
  const { proc, client, frame } = await launchControlled(["-appdata", dir, a, b]);
  try {
    await client.waitForRenderIdle();
    const before = await tabTexts(client);
    if (!before.includes("alpha.pdf") || !before.includes("beta.pdf")) {
      throw new Error(`${kTag}: tabs at start: ${before.join(", ")}`);
    }
    sendCommand(frame, cmdId("CmdAdvancedSettings"));
    await waitToolWindow(client, proc.pid!, "advanced-settings", { title: "Settings" });
    await adv(client, "activate=FullPathInTitle");
    const after = await pollUntil(
      () => tabTexts(client),
      (t) => t.includes(a) && t.includes(b),
      { error: (t) => `${kTag}: FullPathInTitle left the tabs as ${t.join(", ")}` },
    );
    if (!getWindowText(frame).startsWith(b)) {
      throw new Error(`${kTag}: frame title is "${getWindowText(frame)}" (tabs: ${after.join(", ")})`);
    }

    // ReloadModifiedDocuments off: a change on disk leaves the open document alone
    await adv(client, "activate=ReloadModifiedDocuments");
    writeFileSync(b, makeTopBottomPdf(2));
    await Bun.sleep(kNoReloadWaitMs);
    const off = await client.chapterInfo();
    if (off.pageCount !== 1) throw new Error(`${kTag}: reloaded with ReloadModifiedDocuments off`);
    // on again: the open document is watched
    await adv(client, "activate=ReloadModifiedDocuments");
    writeFileSync(b, makeTopBottomPdf(3));
    await pollUntil(
      () => client.chapterInfo(),
      (i) => i.pageCount === 3,
      { error: (i) => `${kTag}: not reloaded after ReloadModifiedDocuments on (pages: ${i.pageCount})` },
    );

    const wide = await widestTab(client);
    await adv(client, "set=TabWidth=80");
    await pollUntil(
      () => widestTab(client),
      (dx) => dx < wide,
      { error: (dx) => `${kTag}: TabWidth left the tabs at ${dx}px (was ${wide}px)` },
    );

    await findUi(client, "show-all");
    if (!/ compact=1 floating=0 /.test(await findUi(client))) throw new Error(`${kTag}: find bar did not open`);
    await adv(client, "activate=SearchUIFloating");
    await pollUntil(
      () => findUi(client),
      (state) => / compact=0 floating=1 /.test(state),
      { error: (state) => `${kTag}: SearchUIFloating left the find UI as ${state}` },
    );
    console.log(`${kTag}: OK`);
  } finally {
    await client.quit().catch(() => {});
    client.close();
    await killAndWait(proc);
  }
}

if (import.meta.main) await runStandalone(testit);
