// Test for https://github.com/sumatrapdfreader/sumatrapdf/issues/6118
//
// With EscToExit on, Esc while adding an annotation cancelled the placement,
// and the next Esc closed the document. Esc is the cancel key the placement
// notification advertises, so a press that cancels must never also quit.
// SolokPDF has no Edit PDF mode (ADR-031): a press that cancels a placement or
// deselects an annotation is spent, and the next one quits.
//
// Run: bun tests/issue-6118.ts [--no-build]

import { copyFileSync, mkdirSync, rmSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { ControlClient, ControlCommand } from "./control";
import { IS_MAC } from "./host";
import { ROOT, cmdId, pollUntil, runStandalone, SETTINGS_FILE, tmpPath } from "./util";
import {
  getFocusedHwnd,
  isWindowVisible,
  packCoords,
  postMessage,
  sendMessage,
  WM_COMMAND,
  WM_KEYDOWN,
} from "./winapi";
import { clickAt, findChildByClass, killAndWait, launchControlled, sendCommandSync } from "./win-automation";

const VK_ESCAPE = 0x1b;
const SRC_PDF = join(ROOT, "ext", "a-zlib", "zlib.3.pdf");

async function placementActive(client: ControlClient): Promise<boolean> {
  const res = await client.request(ControlCommand.TestMarkupAnnots, []);
  const raw = String(res[1] ?? "");
  const m = /textPlacement active=(\d+)/.exec(raw);
  if (!m) {
    throw new Error(`issue-6118: could not read the placement state\n${raw}`);
  }
  return m[1] === "1";
}

async function annotSelected(client: ControlClient): Promise<boolean> {
  const res = await client.request(ControlCommand.TestMarkupAnnots, []);
  return /state selected=1/.test(String(res[1] ?? ""));
}

// Only WM_KEYDOWN: the app's own message loop calls TranslateMessage, which
// makes the WM_CHAR. Posting both would be two Esc presses, not one.
function pressEsc(hwnd: number): void {
  postMessage(hwnd, WM_KEYDOWN, VK_ESCAPE, 0);
}

export async function testit(): Promise<void> {
  const appData = tmpPath("issue-6118");
  rmSync(appData, { recursive: true, force: true });
  mkdirSync(appData, { recursive: true });
  const pdf = join(appData, "doc.pdf");
  copyFileSync(SRC_PDF, pdf);
  writeFileSync(
    join(appData, SETTINGS_FILE),
    [
      "UiLanguage = en",
      "CheckForUpdates = false",
      "RestoreSession = false",
      "EscToExit = true",
      // one main button leaves the row to the annotation tools in a narrow work area
      "ToolbarCustomLayout = CmdOpenFile",
      "",
    ].join("\n"),
  );

  const { proc, client, frame } = await launchControlled(["-appdata", appData, pdf], {
    saveSettings: true,
  });
  try {
    await client.waitForRenderIdle();
    await client.setNotificationsEnabled(false);

    // start placement from the toolbar button, the way a user does.
    // ng lays the annotation row out on the next frame, so the rect is 0,0 until then.
    const id = cmdId("CmdCreateAnnotText");
    const re = new RegExp(`annotation-idx=\\d+ cmd=${id} hidden=0 enabled=1 rect=(-?\\d+),(-?\\d+),(-?\\d+),(-?\\d+)`);
    const center = await pollUntil(
      async () => {
        const dump = String((await client.request(ControlCommand.TestToolbarButtons, []))[1] ?? "");
        const hit = re.exec(dump);
        if (!hit) {
          return null;
        }
        const x = +hit[1]!;
        const y = +hit[2]!;
        const x2 = +hit[3]!;
        const y2 = +hit[4]!;
        if (x2 <= x || y2 <= y) {
          return null;
        }
        return { x: x + Math.floor((x2 - x) / 2), y: y + Math.floor((y2 - y) / 2) };
      },
      (c) => c !== null,
      { error: "issue-6118: Text toolbar button not found" },
    );
    if (IS_MAC) {
      const opened = await client.request(ControlCommand.TestInput, ["click", center!.x, center!.y, 0, 0]);
      if (opened[0] !== 0 || !String(opened[1] ?? "").startsWith("OK")) {
        throw new Error(`issue-6118: toolbar click failed: ${String(opened[1] ?? "")}`);
      }
    } else {
      const toolbar = findChildByClass(frame, "SUMATRA_VIRT_TOOLBAR");
      await clickAt(toolbar, center!.x, center!.y, 0);
    }
    await pollUntil(
      () => placementActive(client),
      (active) => active,
      {
        error: "issue-6118: the toolbar button did not start placement mode",
      },
    );

    const focus = getFocusedHwnd(frame);
    pressEsc(focus);
    await pollUntil(
      () => placementActive(client),
      (active) => !active,
      {
        error: "issue-6118: Esc did not cancel the placement",
      },
    );
    if (!isWindowVisible(frame)) {
      throw new Error("issue-6118: the Esc that cancelled the placement also closed the document");
    }

    // a new annotation is selected; the Esc that deselects it doesn't quit
    sendMessage(frame, WM_COMMAND, cmdId("CmdCreateAnnotText"), packCoords(150, 300));
    await pollUntil(
      () => annotSelected(client),
      (selected) => selected,
      { error: "issue-6118: the new annotation is not selected" },
    );
    pressEsc(getFocusedHwnd(frame));
    await pollUntil(
      () => annotSelected(client),
      (selected) => !selected,
      { error: "issue-6118: Esc did not deselect the annotation" },
    );
    // a round trip: the press's Esc char, if any, is handled by now
    await annotSelected(client);
    if (!isWindowVisible(frame) || proc.exitCode !== null) {
      throw new Error("issue-6118: the Esc that deselected the annotation also closed the document");
    }

    // with nothing left to cancel, EscToExit quits; discarded first, or the
    // unsaved note would make closing ask (ADR-002)
    sendCommandSync(frame, cmdId("CmdDiscardChanges"));
    pressEsc(getFocusedHwnd(frame));
    await pollUntil(
      () => isWindowVisible(frame),
      (visible) => !visible,
      {
        error: "issue-6118: EscToExit stopped working",
      },
    );
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
