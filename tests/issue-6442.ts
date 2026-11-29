// Installer options for Explorer previews and thumbnails are separate (issue #6442):
//  - -with-thumbnails checks "thumbnails", -with-preview checks "previews"
//  - choosing one leaves the other's default in place
//  - SolokPDF's replacement option is opt-in
//  - the option checkboxes don't overlap and fit above the button row
//
// Only drives the installer window; it never installs.
// Registration itself is covered by PreviewHandlersTest in src/tests/Sumatra_ut.cpp.
//
// Run: bun tests/issue-6442.ts [--no-build]
// Needs the regular (non-static) exe: SumatraPDF-static embeds no installer payload.

import { mkdirSync, rmSync } from "node:fs";
import { basename } from "node:path";
import { IS_MAC } from "./host.ts";
import { buttons, checkLayout, showOptions } from "./installer-desktop-shortcut.ts";
import { APP_NAME, EXE, runStandalone, tmpPath, USE_NG } from "./util.ts";
import { killAndWait } from "./win-automation.ts";
import { postMessage, sendMessage, waitForTopWindow, WM_CLOSE } from "./winapi.ts";

const BM_GETCHECK = 0x00f0;
const BST_CHECKED = 1;
const replaceLabel = "Replace existing handlers";

type Options = { preview: boolean; thumbnails: boolean; replace?: boolean };

async function installerOptions(installDir: string, extra: string[]): Promise<Options> {
  const proc = Bun.spawn([EXE, "-for-testing", "-lang", "en", "-install", "-d", installDir, ...extra], {
    stdout: "ignore",
    stderr: "ignore",
  });
  try {
    const frame = await waitForTopWindow(proc.pid!, "SUMATRA_PDF_INSTALLER_FRAME", 12000);
    if (!frame) {
      throw new Error("issue-6442: installer window did not appear");
    }
    const checks = await showOptions(frame);
    const opts = buttons(frame).find((b) => b.text.endsWith("Options"));
    if (!opts) {
      throw new Error("issue-6442: no Options button");
    }
    checkLayout(frame, checks, opts.r);
    const isChecked = (label: string): boolean => {
      const c = checks.find((c) => c.text.includes(label));
      if (!c) {
        throw new Error(`issue-6442: no '${label}' option in ${JSON.stringify(checks.map((c) => c.text))}`);
      }
      return Number(sendMessage(c.hwnd, BM_GETCHECK, 0, 0)) === BST_CHECKED;
    };
    const res: Options = { preview: isChecked("show previews"), thumbnails: isChecked("show thumbnails") };
    if (checks.some((c) => c.text.includes(replaceLabel))) {
      res.replace = isChecked(replaceLabel);
    }
    postMessage(frame, WM_CLOSE, 0, 0);
    return res;
  } finally {
    await killAndWait(proc);
  }
}

export async function testit(): Promise<void> {
  if (IS_MAC || USE_NG) {
    console.log("SKIP issue-6442: ng's installer doesn't register Explorer handlers");
    return;
  }
  if (/static/i.test(basename(EXE))) {
    console.log("skip issue-6442: static exe has no installer payload");
    return;
  }
  const installDir = tmpPath("issue-6442");
  rmSync(installDir, { recursive: true, force: true });
  mkdirSync(installDir, { recursive: true });

  const baseline = await installerOptions(installDir, []);
  const thumbs = await installerOptions(installDir, ["-with-thumbnails"]);
  if (!thumbs.thumbnails) {
    throw new Error("issue-6442: -with-thumbnails left the thumbnails option unchecked");
  }
  if (thumbs.preview !== baseline.preview) {
    throw new Error("issue-6442: -with-thumbnails changed the previews option");
  }

  const preview = await installerOptions(installDir, ["-with-preview"]);
  if (!preview.preview) {
    throw new Error("issue-6442: -with-preview left the previews option unchecked");
  }
  if (preview.thumbnails !== baseline.thumbnails) {
    throw new Error("issue-6442: -with-preview changed the thumbnails option");
  }
  if (APP_NAME === "SolokPDF") {
    const replace = await installerOptions(installDir, ["-with-preview", "-replace-shell-handlers"]);
    if (baseline.replace !== false || preview.replace !== false || replace.replace !== true) {
      throw new Error("issue-6442: replacing existing handlers requires explicit selection");
    }
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
