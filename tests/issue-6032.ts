// #6032: the Bookmarks/Favorites headers must follow the frame DPI (their close
// button stayed at the previous monitor's size after a DPI change).
import { IS_MAC } from "./host.ts";
import { cmdId, requireDpiShrank, runStandalone, waitForDpiFrame, writeAppdata } from "./util.ts";
import { killAndWait, launchControlled, sendCommandSync } from "./win-automation.ts";

export async function testit(): Promise<void> {
  if (IS_MAC) {
    console.log("SKIP issue-6032: header DPI follows WM_DPICHANGED");
    return;
  }
  const dir = writeAppdata(
    "issue-6032",
    "UiLanguage = en\nCheckForUpdates = false\nRestoreSession = false\nShowToc = true\nShowFavorites = true\n",
  );

  const { proc, client, frame } = await launchControlled(["-appdata", dir]);
  try {
    sendCommandSync(frame, cmdId("CmdDebugToggleDpiOverride")); // system -> 125%
    sendCommandSync(frame, cmdId("CmdDebugToggleDpiOverride")); // 125% -> 150%
    const high = await waitForDpiFrame(client, 144, (s) => (s.tocSearch ?? 0) > 0 && (s.favHeader ?? 0) > 0);
    sendCommandSync(frame, cmdId("CmdDebugToggleDpiOverride")); // 150% -> 75%
    const low = await waitForDpiFrame(client, 72, (s) => (s.tocSearch ?? 0) > 0 && (s.favHeader ?? 0) > 0);
    requireDpiShrank("Outline search button", high.fields.tocSearch ?? 0, low.fields.tocSearch ?? 0);
    requireDpiShrank("Favorites header", high.fields.favHeader ?? 0, low.fields.favHeader ?? 0);
    console.log("issue-6032: OK");
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
