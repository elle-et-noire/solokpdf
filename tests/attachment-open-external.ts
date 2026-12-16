// Ctrl+clicking a FileAttachment annotation whose file SumatraPDF can't open itself
// must do something: the file is extracted to the temp dir and handed to the
// shell, or, for a type the shell isn't allowed to open, shown in the file
// manager. The temp path used to be rejected as a URL, so nothing happened.
// A plain click selects the annotation (ADR-031).
//
// TMP points at a fresh dir so the extracted file can be checked. What happened
// to it is read from the log: Explorer is unreliable without an interactive
// desktop. With -for-testing the app logs the reveal but doesn't open Explorer.
import { existsSync, mkdirSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { APP_NAME, cmdId, pollUntil, runStandalone, tmpPath, USE_NG } from "./util.ts";
import {
  clientToScreen,
  getClientRect,
  getMenuItemCount,
  getMenuItemId,
  getMenuItemText,
  getPopupMenuHandle,
  MK_CONTROL,
  sleep,
} from "./winapi.ts";
import {
  choosePopupCommand,
  clickAt,
  findCanvas,
  killAndWait,
  launchControlled,
  openContextMenu,
  sendCommandSync,
  waitForContextMenu,
} from "./win-automation.ts";

// no perceived type, so the shell isn't allowed to run it: it's revealed instead
const kAttachName = "payload.bin";
const kAttachData = "hello attachment\n";

// one page with a FileAttachment icon in its center
function attachmentPdf(): string {
  const objs = [
    `<< /Type /Catalog /Pages 2 0 R >>`,
    `<< /Type /Pages /Kids [3 0 R] /Count 1 >>`,
    `<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 200] /Annots [4 0 R] >>`,
    `<< /Type /Annot /Subtype /FileAttachment /Rect [90 90 110 110] /FS 5 0 R >>`,
    `<< /Type /Filespec /F (${kAttachName}) /UF (${kAttachName}) /EF << /F 6 0 R >> >>`,
    `<< /Type /EmbeddedFile /Length ${kAttachData.length} >>\nstream\n${kAttachData}\nendstream`,
  ];
  let out = "%PDF-1.4\n";
  const offsets: number[] = [];
  objs.forEach((o, i) => {
    offsets.push(out.length);
    out += `${i + 1} 0 obj\n${o}\nendobj\n`;
  });
  const xref = out.length;
  out += `xref\n0 ${objs.length + 1}\n0000000000 65535 f \n`;
  for (const off of offsets) {
    out += `${String(off).padStart(10, "0")} 00000 n \n`;
  }
  out += `trailer\n<< /Size ${objs.length + 1} /Root 1 0 R >>\nstartxref\n${xref}\n%%EOF\n`;
  return out;
}

export async function testit(): Promise<void> {
  const dir = tmpPath("attachment-open-external");
  rmSync(dir, { recursive: true, force: true });
  const tempDir = join(dir, `attach-tmp-${process.pid}`);
  mkdirSync(tempDir, { recursive: true });
  const pdf = join(dir, "attachment.pdf");
  writeFileSync(pdf, attachmentPdf());

  const logPath = join(dir, "log.txt");
  // Windows reads TMP/TEMP. macOS and Linux read TMPDIR.
  const env = { TMP: tempDir, TEMP: tempDir, TMPDIR: tempDir };
  const { proc, client, frame } = await launchControlled(["-log-to-file", logPath, pdf], { env });
  try {
    await client.waitForRenderIdle();
    sendCommandSync(frame, cmdId("CmdZoomFitPage"));
    await client.waitForRenderIdle();
    const canvas = findCanvas(frame);
    const rc = getClientRect(canvas);
    const click = () => clickAt(canvas, Math.floor(rc.right / 2), Math.floor(rc.bottom / 2), 350, MK_CONTROL);
    await click();

    const extracted = join(tempDir, kAttachName);
    const handedOver = new RegExp(`LaunchEmbeddedDestination: (opened|showing) '.*${kAttachName}'`);
    const deadline = Date.now() + 10_000;
    let lastClick = Date.now();
    let log = "";
    while (Date.now() < deadline) {
      log = existsSync(logPath) ? readFileSync(logPath, "utf8") : "";
      if (handedOver.test(log)) {
        break;
      }
      // a click that didn't reach the link: try again
      if (!log.includes("GotoLink: opening file attachment") && Date.now() - lastClick > 2000) {
        await click();
        lastClick = Date.now();
      }
      await sleep(200);
    }
    if (!existsSync(extracted)) {
      throw new Error(`attachment-open-external: click did not extract ${extracted}`);
    }
    if (!handedOver.test(log)) {
      throw new Error("attachment-open-external: the extracted attachment was neither opened nor shown");
    }
    if (APP_NAME === "SolokPDF" && !USE_NG) {
      rmSync(extracted);
      const point = clientToScreen(canvas, Math.floor(rc.right / 2), Math.floor(rc.bottom / 2));
      openContextMenu(canvas, point.x, point.y);
      const popup = await waitForContextMenu(2000, frame);
      const menu = getPopupMenuHandle(popup);
      const ids = new Map(
        Array.from({ length: getMenuItemCount(menu) }, (_, i) => [getMenuItemText(menu, i), getMenuItemId(menu, i)]),
      );
      const open = ids.get("Open Attachment");
      if (!open || !ids.has("Save Attachment") || !choosePopupCommand(popup, open)) {
        throw new Error("attachment menu did not offer both Open and Save");
      }
      await pollUntil(() => existsSync(extracted), Boolean, { error: "Open Attachment did not extract the file" });
      if (readFileSync(extracted, "utf8") !== kAttachData) throw new Error("Open Attachment extracted the wrong file");
    }
    console.log("attachment-open-external: OK");
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
