// Settings changed in the Settings window apply to every open tab at once
// (ADR-033): FullPathInTitle renames the frame and every tab, the one in the
// background too.
//
// Run: bun tests/settings-live-apply.ts [--no-build]

import { writeFileSync } from "node:fs";
import { join } from "node:path";
import { type ControlClient, ControlCommand } from "./control.ts";
import { cmdId, makeTopBottomPdf, pollUntil, runStandalone, USE_NG, writeAppdata } from "./util.ts";
import { killAndWait, launchControlled, sendCommand, waitToolWindow } from "./win-automation.ts";
import { getWindowText } from "./winapi.ts";

const kTag = "settings-live-apply";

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
    console.log(`${kTag}: OK`);
  } finally {
    await client.quit().catch(() => {});
    client.close();
    await killAndWait(proc);
  }
}

if (import.meta.main) await runStandalone(testit);
