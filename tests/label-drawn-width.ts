// Labels are laid out at the width gdiplus draws them, not gdi's narrower
// measure: at 150% a tab or a button sized to its label must not get an "…".
//
// Run: bun tests/label-drawn-width.ts [--no-build]

import { writeFileSync } from "node:fs";
import { join } from "node:path";
import { ControlCommand } from "./control.ts";
import { makePdf, pollUntil, runStandalone, USE_NG, writeAppdata } from "./util.ts";
import { killAndWait, launchControlled } from "./win-automation.ts";
import { enumWindows, getWindowPid, getWindowText, isWindowVisible, sleep } from "./winapi.ts";

const kDpi = "150";
// gdi measures these a few px narrower than gdiplus draws them at 150%
const kTabName = "Configure Restricted Use Settings.pdf";
const kExpectWhole = [kTabName, "Open Settings File", "Configure Restricted Use..."];

export async function testit(): Promise<void> {
  if (USE_NG) {
    console.log("SKIP label-drawn-width: ng lays text out with GPUI");
    return;
  }
  const settings = "RestoreSession = false\nCheckForUpdates = false\nTabsEqualWidth = false\n";
  const appdata = writeAppdata("label-drawn-width", settings);
  const pdf = join(appdata, kTabName);
  writeFileSync(pdf, makePdf(1, 601, 0, 0), "latin1");
  const { proc, client, frame } = await launchControlled(["-appdata", appdata, pdf], {
    env: { SUMATRA_DPI_OVERRIDE: kDpi },
  });
  try {
    await client.waitForRenderIdle();
    await client.request(ControlCommand.TestInvokeCommand, ["CmdAdvancedSettings"]);
    await pollUntil(
      () => {
        let found = false;
        enumWindows((hwnd) => {
          if (hwnd === frame || getWindowPid(hwnd) !== proc.pid || !isWindowVisible(hwnd)) return true;
          found = getWindowText(hwnd) === "Advanced Settings";
          return !found;
        });
        return found;
      },
      Boolean,
      { error: "Advanced Settings did not open" },
    );
    await sleep(300);
    const res = await client.request(ControlCommand.TestThemeWindows, ["text-trims"]);
    const trimmed = String(res[1] ?? "")
      .split("\n")
      .filter(Boolean);
    const cut = kExpectWhole.filter((s) => trimmed.includes(s));
    if (cut.length > 0) {
      throw new Error(`labels sized to fit got an "…" at ${kDpi}%: ${cut.join(", ")}`);
    }
    console.log(`label-drawn-width: OK (trimmed elsewhere: ${trimmed.length})`);
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
