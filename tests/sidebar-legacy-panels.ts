// Settings saved with stacked sidebar panels (top, middle and bottom) load as
// one panel (ADR-027): a document with its bookmarks shown shows them alone,
// one whose own view is hidden shows the old bottom panel's view. The stacked
// state isn't written back.
//
// Run: bun tests/sidebar-legacy-panels.ts [--no-build]

import { readFileSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { ControlClient, ControlCommand } from "./control.ts";
import { SETTINGS_FILE, USE_NG, cmdId, makePdf, runStandalone, writeAppdata } from "./util.ts";
import { sleep } from "./winapi.ts";
import { killAndWait, launchControlled, sendCommand } from "./win-automation.ts";

const LEGACY_SETTINGS =
  "CheckForUpdates = false\nRestoreSession = false\nShowStartPage = false\nUseTabs = true\n" +
  "ShowToc = true\nShowFavorites = true\nSidebarBottomView = thumbnails\nShowSidebarMiddle = true\n" +
  "TocDy = 150\nSidebarMiddleDy = 120\n";

// the visible sidebar windows and the view the panel shows
async function sidebar(client: ControlClient): Promise<{ panels: string[]; view: string; raw: string }> {
  const layout = await client.layout();
  const panels = ["sidebar", "sidebarTop", "sidebarMiddle", "sidebarBottom"].filter((n) => layout.items[n]?.visible);
  const res = await client.request(ControlCommand.TestSidebarThumbnails, []);
  const raw = String(res[1] ?? "");
  const view = / panel=\d+,1,(\w+),/.exec(raw)?.[1] ?? "-";
  return { panels, view, raw };
}

async function want(client: ControlClient, what: string, view: string): Promise<void> {
  const deadline = Date.now() + 5000;
  let got = await sidebar(client);
  while (got.view !== view && Date.now() < deadline) {
    if (got.panels.length > 1) {
      break;
    }
    await sleep(50);
    got = await sidebar(client);
  }
  // let a stacked panel that would follow show up
  await client.waitForRenderIdle();
  await sleep(200);
  got = await sidebar(client);
  if (got.panels.length !== 1 || got.view !== view) {
    throw new Error(`sidebar-legacy-panels: ${what}: want one panel with ${view}, got ${got.panels} ${got.raw}`);
  }
}

export async function testit(): Promise<void> {
  if (USE_NG) {
    console.log("SKIP sidebar-legacy-panels: ng stacks sidebar panels");
    return;
  }
  const appdata = writeAppdata("sidebar-legacy-panels", LEGACY_SETTINGS);
  const withToc = join(appdata, "toc.pdf");
  const noToc = join(appdata, "no-toc.pdf");
  writeFileSync(withToc, makePdf(3, 601, 2, 0), "latin1");
  writeFileSync(noToc, makePdf(3, 601, 0, 0), "latin1");

  const { proc, client, frame } = await launchControlled(["-appdata", appdata, noToc, withToc], {
    saveSettings: true,
  });
  let quit = false;
  try {
    await client.waitForRenderIdle();
    await client.setNotificationsEnabled(false);
    await want(client, "the document with bookmarks", "bookmarks");
    sendCommand(frame, cmdId("CmdPrevTab"));
    await want(client, "the document without bookmarks", "thumbnails");
    await client.quit();
    quit = true;
    await proc.exited;
  } finally {
    client.close();
    if (!quit) {
      await killAndWait(proc);
    }
  }

  const saved = readFileSync(join(appdata, SETTINGS_FILE), "utf8");
  const stale = [/ShowFavorites = true/, /SidebarBottomView =/, /ShowSidebarMiddle = true/, /TocDy = [1-9]/];
  const kept = stale.filter((re) => re.test(saved));
  if (kept.length > 0) {
    throw new Error(`sidebar-legacy-panels: stacked panel settings written back: ${kept.join(", ")}`);
  }
  console.log("sidebar-legacy-panels: OK");
}

if (import.meta.main) {
  await runStandalone(testit);
}
