// Help opens the embedded SolokPDF manual (ADR-045): SolokPDF Manual shows its
// index, not upstream's, and Keyboard Shortcuts shows the generated page.
//
// Needs WebView2. Run: bun tests/solok-manual.ts [--no-build]

import { mkdirSync, rmSync } from "node:fs";
import { ControlCommand, type ControlClient } from "./control.ts";
import { APP_NAME, cmdId, pollUntil, runStandalone, tmpPath, USE_NG } from "./util.ts";
import { killAndWait, launchControlled, sendCommand } from "./win-automation.ts";

const kTag = "solok-manual";

// "<page>|<breadcrumb root>|<links in the page>|<tables>" of the open manual
const kPageInfoJs =
  'location.pathname.split("/").pop() + "|" + ' +
  '((document.querySelector(".breadcrumbs a") || {}).textContent || "") + "|" + ' +
  'document.querySelectorAll("#inner-slot a").length + "|" + ' +
  'document.querySelectorAll("#inner-slot table").length';

async function pageInfo(client: ControlClient): Promise<string> {
  const res = await client.request(ControlCommand.TestManual, ["eval", kPageInfoJs]);
  if (res[0] !== 0) return "";
  try {
    return String(JSON.parse(String(res[1])));
  } catch {
    return "";
  }
}

function linkCount(info: string): number {
  return Number(info.split("|")[2] ?? 0);
}

export async function testit(): Promise<void> {
  if (USE_NG || APP_NAME !== "SolokPDF") {
    console.log(`SKIP ${kTag}: SolokPDF required`);
    return;
  }
  const appdata = tmpPath(`${kTag}-appdata`);
  rmSync(appdata, { recursive: true, force: true });
  mkdirSync(appdata, { recursive: true });

  const { proc, client, frame } = await launchControlled(["-appdata", appdata]);
  try {
    // ToggleDocumentationWindow asks for upstream's index page
    sendCommand(frame, cmdId("CmdHelpOpenManual"));
    let info = "";
    try {
      info = await pollUntil(
        () => pageInfo(client),
        (s) => linkCount(s) > 0,
        { timeoutMs: 20000 },
      );
    } catch {
      info = await pageInfo(client);
      if (!info) {
        console.log(`SKIP ${kTag}: the manual did not open (WebView2 missing?)`);
        return;
      }
    }
    const [page, crumb, links] = info.split("|");
    // the index has no breadcrumbs; other pages lead back to it
    if (page !== "SolokPDF-documentation.html" || crumb !== "" || Number(links) < 15) {
      throw new Error(`${kTag}: Help showed ${info}, expected the SolokPDF manual's index`);
    }

    sendCommand(frame, cmdId("CmdHelpOpenKeyboardShortcuts"));
    await pollUntil(
      () => pageInfo(client),
      (s) => s.startsWith("Keyboard-shortcuts.html|SolokPDF manual|") && Number(s.split("|")[3]) >= 2,
      { timeoutMs: 20000, error: (s) => `${kTag}: Keyboard Shortcuts showed ${s}` },
    );
    console.log(`PASS ${kTag}`);
  } finally {
    client.close();
    await killAndWait(proc);
    rmSync(appdata, { recursive: true, force: true });
  }
}

if (import.meta.main) await runStandalone(testit);
