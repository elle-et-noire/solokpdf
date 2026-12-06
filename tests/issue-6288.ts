import { mkdirSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { ControlCommand } from "./control.ts";
import { assemblePdf, runStandalone, tmpPath, SETTINGS_FILE } from "./util.ts";
import { killAndWait, launchControlled, prepareAnnotEditing } from "./win-automation.ts";

const dates = ["2026-01-15T23:30:00Z", "2026-07-15T23:30:00Z"];

function localDate(iso: string): string {
  const d = new Date(iso);
  const pad = (n: number) => String(n).padStart(2, "0");
  return `${d.getFullYear()}-${pad(d.getMonth() + 1)}-${pad(d.getDate())} ${pad(d.getHours())}:${pad(d.getMinutes())}`;
}

export async function testit(): Promise<void> {
  const dir = tmpPath("issue-6288");
  mkdirSync(dir, { recursive: true });
  const pdf = join(dir, "dates.pdf");
  const annots = dates.map((date, i) => {
    const x = 72 + i * 220;
    const stamp = date.replace(/[-:TZ]/g, "");
    return `<< /Type /Annot /Subtype /Square /P 3 0 R /Rect [${x} 420 ${x + 120} 540] /C [1 0 0] /BS << /W 2 >> /M (D:${stamp}Z) >>`;
  });
  writeFileSync(
    pdf,
    assemblePdf([
      "<< /Type /Catalog /Pages 2 0 R >>",
      "<< /Type /Pages /Count 1 /Kids [3 0 R] >>",
      "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] /Annots [4 0 R 5 0 R] >>",
      ...annots,
    ]),
    "latin1",
  );
  const appdata = join(dir, "appdata");
  mkdirSync(appdata, { recursive: true });
  writeFileSync(join(appdata, SETTINGS_FILE), "UiLanguage = en\nRestoreSession = false\nCheckForUpdates = false\n");
  const { proc, client } = await launchControlled([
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
    // the dump carries each date as the comment card shows it
    const raw = String((await client.request(ControlCommand.TestMarkupAnnots, []))[1] ?? "");
    const shown = [...raw.matchAll(/type=Square[^\n]*\nannotDate=([^\r\n]+)/g)].map((m) => m[1]!.trim());
    if (shown.length !== dates.length) {
      throw new Error(`issue-6288: missing annotations\n${raw}`);
    }
    for (const [i, actual] of shown.entries()) {
      const expected = localDate(dates[i]!);
      if (actual !== expected) {
        throw new Error(`issue-6288: date=${actual}, want ${expected}\n${raw}`);
      }
      console.log(`issue-6288: ${dates[i]} -> ${actual}`);
    }
  } finally {
    await killAndWait(proc, client);
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
