// File attachment property row: Attach File always, Save Attachment once a
// file is embedded (issue #6103).

import { mkdirSync, rmSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { ControlClient, ControlCommand } from "./control.ts";
import { assemblePdf, cmdId, runStandalone, SLOW_BUILD_FACTOR, tmpPath, USE_NG, SETTINGS_FILE } from "./util.ts";
import { packCoords, sendMessage, sleep, WM_COMMAND } from "./winapi.ts";
import { clickAt, killAndWait, launchControlled, sendCommandSync, prepareAnnotEditing } from "./win-automation.ts";

function makePdfWithAttachment(): string {
  const payload = "hello";
  return assemblePdf([
    "<< /Type /Catalog /Pages 2 0 R >>",
    "<< /Type /Pages /Count 1 /Kids [3 0 R] >>",
    "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] /Annots [4 0 R] >>",
    "<< /Type /Annot /Subtype /FileAttachment /P 3 0 R /Rect [298 388 314 404] /FS 5 0 R /Name /PushPin >>",
    "<< /Type /Filespec /F (hello.txt) /UF (hello.txt) /EF << /F 6 0 R >> >>",
    `<< /Type /EmbeddedFile /Length ${payload.length} /Params << /Size ${payload.length} >> >>\nstream\n${payload}\nendstream`,
  ]);
}

async function markupDump(client: ControlClient): Promise<string> {
  const res = await client.request(ControlCommand.TestMarkupAnnots, []);
  return String(res[1] ?? "");
}

async function toolbarDump(client: ControlClient, what: string): Promise<string> {
  const deadline = Date.now() + 5_000 * SLOW_BUILD_FACTOR;
  let raw = "";
  for (;;) {
    raw = await markupDump(client);
    const m = /annotEditToolbar .*/.exec(raw);
    if (m && /visible=1/.test(m[0]!)) {
      return m[0]!;
    }
    if (Date.now() > deadline) {
      throw new Error(`issue-6103: ${what}\n${raw}`);
    }
    await sleep(40);
  }
}

export async function testit(): Promise<void> {
  const dir = tmpPath("issue-6103");
  rmSync(dir, { recursive: true, force: true });
  mkdirSync(dir, { recursive: true });
  const pdf = join(dir, "attach.pdf");
  const appdata = join(dir, "appdata");
  mkdirSync(appdata, { recursive: true });
  writeFileSync(pdf, makePdfWithAttachment(), "latin1");
  writeFileSync(
    join(appdata, SETTINGS_FILE),
    "UiLanguage = en\nRestoreSession = false\nShowStartPage = false\nCheckForUpdates = false\n",
  );

  const { proc, client, frame } = await launchControlled([
    "-appdata",
    appdata,
    "-view",
    "single page",
    "-zoom",
    "fit page",
    pdf,
  ]);
  try {
    await client.waitForRenderIdle();
    await client.setNotificationsEnabled(false);
    await prepareAnnotEditing(client);

    sendCommandSync(frame, cmdId("CmdFindAnnotation"));
    const listDeadline = Date.now() + 5_000 * SLOW_BUILD_FACTOR;
    let listRaw = "";
    let card: RegExpExecArray | null = null;
    for (;;) {
      listRaw = await markupDump(client);
      const nAll = +(/nAll=(\d+)/.exec(listRaw)?.[1] ?? 0);
      card = /^annotCard i=0 .* rect=(-?\d+),(-?\d+),(\d+),(\d+) /m.exec(listRaw);
      // ng draws the list in the frame and does not report a row
      const rowReady = USE_NG || card !== null;
      if (/annotFilter (?:float|sidebar)Visible=1/.test(listRaw) && nAll >= 1 && rowReady) {
        break;
      }
      if (Date.now() > listDeadline) {
        throw new Error(`issue-6103: annotation list did not open\n${listRaw}`);
      }
      await sleep(40);
    }
    if (USE_NG) {
      // a double-click applies the row now; a single click waits out a timer
      const picked = await client.request(ControlCommand.TestAnnotFilter, ["dblclick", 0]);
      if (picked[0] !== 0) {
        throw new Error(`issue-6103: could not select the attachment row: ${String(picked[1] ?? picked[0])}`);
      }
    } else {
      // a card of the sidebar's Annotations view, in its panel's coordinates
      const panel = +(/ panel=(\d+)/.exec(listRaw)?.[1] ?? 0);
      await clickAt(panel, +card![1]! + (+card![3]! >> 1), +card![2]! + (+card![4]! >> 1));
    }

    const withFile = await toolbarDump(client, "file attachment toolbar did not appear");
    if (!/attachFile/.test(withFile) || !/saveAttachment/.test(withFile) || !/icon/.test(withFile)) {
      throw new Error(`issue-6103: file attachment toolbar missing attach/save/icon chips\n${withFile}`);
    }

    sendMessage(frame, WM_COMMAND, cmdId("CmdCreateAnnotFileAttachment"), packCoords(40, 40));
    await client.waitForRenderIdle();

    const empty = await toolbarDump(client, "empty file attachment toolbar did not appear");
    if (!/attachFile/.test(empty) || !/icon/.test(empty)) {
      throw new Error(`issue-6103: empty file attachment toolbar missing attach/icon chips\n${empty}`);
    }
    if (/saveAttachment/.test(empty)) {
      throw new Error(`issue-6103: Save Attachment shown before a file is embedded\n${empty}`);
    }
  } finally {
    client.close();
    await killAndWait(proc);
  }

  console.log("issue-6103: OK");
}

if (import.meta.main) {
  await runStandalone(testit);
}
