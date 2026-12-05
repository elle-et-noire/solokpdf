// Home without a document shows the sidebar's Favorites view (ADR-027): the
// command opens and closes it without a tab, and Favorites shown with the last
// document stay shown when that document closes.
//
// Run: bun tests/sidebar-home-favorites.ts [--no-build]

import { writeFileSync } from "node:fs";
import { join } from "node:path";
import { ControlCommand, type ControlClient } from "./control.ts";
import { cmdId, makePdf, pollUntil, runStandalone, USE_NG, writeAppdata } from "./util.ts";
import { killAndWait, launchControlled, sendCommandSync } from "./win-automation.ts";

const SETTINGS = "CheckForUpdates = false\nRestoreSession = false\nNoHomeTab = true\n";

// "favorites" when the sidebar shows Favorites, "-" when it's hidden
async function shown(client: ControlClient): Promise<string> {
  const layout = await client.layout();
  if (!layout.items["sidebar"]?.visible) {
    return "-";
  }
  const res = await client.request(ControlCommand.TestSidebarThumbnails, []);
  return / panel=\d+,1,(\w+),/.exec(String(res[1] ?? ""))?.[1] ?? "?";
}

async function want(client: ControlClient, what: string, view: string): Promise<void> {
  await pollUntil(
    () => shown(client),
    (got) => got === view,
    { error: (got) => `sidebar-home-favorites: ${what}: want ${view}, got ${got}` },
  );
}

async function withApp(args: string[], fn: (client: ControlClient, frame: number) => Promise<void>): Promise<void> {
  const { proc, client, frame } = await launchControlled(args);
  try {
    await fn(client, frame);
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

export async function testit(): Promise<void> {
  if (USE_NG) {
    console.log("SKIP sidebar-home-favorites: ng has its own sidebar");
    return;
  }
  const appdata = writeAppdata("sidebar-home-favorites", SETTINGS);
  const pdf = join(appdata, "doc.pdf");
  writeFileSync(pdf, makePdf(3, 601, 2, 0), "latin1");
  const favorites = cmdId("CmdFavoriteToggle");

  await withApp(["-appdata", appdata], async (client, frame) => {
    await want(client, "Home at start", "-");
    sendCommandSync(frame, favorites);
    await want(client, "Home after Show Favorites", "favorites");
    sendCommandSync(frame, favorites);
    await want(client, "Home after hiding Favorites", "-");
  });

  await withApp(["-appdata", appdata, pdf], async (client, frame) => {
    await client.waitForRenderIdle();
    sendCommandSync(frame, favorites);
    await want(client, "the document after Show Favorites", "favorites");
    sendCommandSync(frame, cmdId("CmdClose"));
    await want(client, "Home after closing the document", "favorites");
  });
  console.log("sidebar-home-favorites: OK");
}

if (import.meta.main) {
  await runStandalone(testit);
}
