// Every interactive element a screen reader reaches has a name: Home, a
// document with the sidebar (Outline, Annotations), find bar, tabs and toolbar,
// AI Chat and Settings. Virtual controls get elements from VirtUia.cpp.
// UIA_NAMES_DUMP=1 prints each state's elements.
//
// Run: bun tests/uia-names.ts [--no-build]

import { mkdirSync, mkdtempSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { waitForHome } from "./control.ts";
import {
  APP_NAME,
  cmdId,
  makeMinimalPdf,
  makePdf,
  ROOT,
  runStandalone,
  SETTINGS_FILE,
  SLOW_BUILD_FACTOR,
  tmpPath,
  USE_NG,
  vcvarsPath,
  writeAppdata,
} from "./util.ts";
import { killAndWait, launchControlled, sendCommandSync, waitToolWindow } from "./win-automation.ts";
import { enumChildWindows, getClassName, getControlText, isWindowVisible, sleep } from "./winapi.ts";

const kTag = "uia-names";
// UIA control type ids a screen reader announces by name (UIAutomationClient.h)
const kInteractive: Record<number, string> = {
  50000: "Button",
  50002: "CheckBox",
  50003: "ComboBox",
  50004: "Edit",
  50005: "Hyperlink",
  50007: "ListItem",
  50008: "List",
  50011: "MenuItem",
  50013: "RadioButton",
  50015: "Slider",
  50018: "Tab",
  50019: "TabItem",
  50023: "Tree",
  50024: "TreeItem",
  50031: "SplitButton",
};

type Elem = { type: number; name: string; offscreen: boolean };

let gClient = "";
const failures: string[] = [];

// the native UIA client, uia-names.cpp: what Narrator and NVDA see
function buildClient(): string {
  const dir = mkdtempSync(tmpPath(`${kTag}-`));
  const exe = join(dir, "uia-names.exe");
  const src = join(ROOT, "tests", "uia-names.cpp");
  const cl = `cl /nologo /EHsc "${src}" /Fe"${exe}" /Fo"${join(dir, "uia-names.obj")}" /link ole32.lib oleaut32.lib`;
  const vcvars = !Bun.which("cl") && vcvarsPath();
  const bat = join(dir, "compile.bat");
  writeFileSync(bat, `@echo off\r\n${vcvars ? `call "${vcvars}" x64 >nul && ` : ""}${cl}\r\n`);
  const res = Bun.spawnSync(["cmd.exe", "/d", "/c", bat], { cwd: dir });
  if (res.exitCode !== 0) throw new Error(`${kTag}: build: ${res.stdout.toString()}${res.stderr.toString()}`);
  return exe;
}

function uiaElements(hwnd: number): Elem[] {
  const res = Bun.spawnSync([gClient, String(hwnd)], { timeout: 30_000 });
  if (res.exitCode !== 0) throw new Error(`${kTag}: UIA client: ${res.stderr.toString()}`);
  return res.stdout
    .toString()
    .split(/\r?\n/)
    .filter((line) => line.includes("\t"))
    .map((line) => {
      const [type = "", name = "", off = ""] = line.split("\t");
      return { type: Number(type), name, offscreen: off === "1" };
    });
}

const typeName = (e: Elem) => kInteractive[e.type] ?? String(e.type);

// a state's elements: no interactive one on screen is unnamed, and each of `want` is there
function check(state: string, hwnd: number, want: string[]): void {
  const elems = uiaElements(hwnd);
  const dump = elems.map((e) => `${typeName(e)} "${e.name}"`).join("\n");
  if (process.env.UIA_NAMES_DUMP) console.log(`--- ${state}\n${dump}`);
  const unnamed = elems
    .map((e, i) => ({ e, after: elems[i - 1]?.name ?? "" }))
    .filter(({ e }) => kInteractive[e.type] && !e.offscreen && !e.name.trim())
    .map(({ e, after }) => `${typeName(e)} after "${after}"`);
  const missing = want.filter((name) => !elems.some((e) => e.name === name));
  if (unnamed.length || missing.length) {
    failures.push(
      `${state}: unnamed: ${unnamed.join(", ") || "none"}; missing: ${missing.join(", ") || "none"}\n${dump}`,
    );
    return;
  }
  console.log(`${kTag}: ${state}: ${elems.length} elements named`);
}

async function checkPageAnnouncement(frame: number): Promise<void> {
  const observer = Bun.spawn([gClient, String(frame), "--observe-page"], { stdout: "pipe" });
  try {
    const { value } = await observer.stdout.getReader().read();
    if (!value || new TextDecoder().decode(value).trim() !== "READY") throw new Error("UIA listener did not start");
    sendCommandSync(frame, cmdId("CmdGoToNextPage"));
    if ((await observer.exited) !== 0) throw new Error("Page 2 UIA notification was not received");
    sendCommandSync(frame, cmdId("CmdGoToPrevPage"));
  } finally {
    if (observer.exitCode === null) observer.kill();
  }
}

async function waitForDock(frame: number, name: string): Promise<number> {
  const deadline = Date.now() + 5000 * SLOW_BUILD_FACTOR;
  do {
    let edit = 0;
    enumChildWindows(frame, (hwnd) => {
      if (isWindowVisible(hwnd) && getClassName(hwnd) === "Edit" && getControlText(hwnd).includes(`Title: ${name}`)) {
        edit = hwnd;
        return false;
      }
      return true;
    });
    if (edit) return edit;
    await sleep(40);
  } while (Date.now() < deadline);
  throw new Error(`Properties dock did not show ${name}`);
}

async function checkPropertiesDock(): Promise<void> {
  const appdata = writeAppdata("uia-properties-dock", "RestoreSession = false\nShowToc = false\n");
  const titles = ["First report", "Second report"];
  const paths = titles.map((title) => {
    const file = join(appdata, `${title}.pdf`);
    writeFileSync(file, makeMinimalPdf(title));
    return file;
  });
  const { proc, client, frame } = await launchControlled(["-appdata", appdata, ...paths]);
  try {
    await client.waitForRenderIdle();
    const { count } = await client.selectTab();
    await client.selectTab(count - 2);
    await client.waitForRenderIdle();
    sendCommandSync(frame, cmdId("CmdProperties"));
    const opts = { title: "Document Properties" };
    const floating = await waitToolWindow(client, proc.pid!, "properties", opts);
    if (!floating) throw new Error("Document Properties window did not open");
    const invoked = await Bun.spawn([gClient, String(floating), "Dock in Sidebar"]).exited;
    if (invoked) throw new Error("Dock in Sidebar could not be invoked through UI Automation");
    const edit = await waitForDock(frame, titles[0]!);
    check("docked properties", frame, ["Document Properties"]);
    if (isWindowVisible(floating)) throw new Error("Floating Properties stayed open after docking");
    await client.selectTab(count - 1);
    await client.waitForRenderIdle();
    if ((await waitForDock(frame, titles[1]!)) !== edit) throw new Error("Switching tabs replaced the dock control");
    const text = getControlText(edit);
    for (const field of ["Number of Pages:", "File Size:", "Encrypted: No", "Signed: No"]) {
      if (!text.includes(field)) throw new Error(`Properties dock is missing ${field}`);
    }
    sendCommandSync(frame, cmdId("CmdProperties"));
    if (!(await waitToolWindow(client, proc.pid!, "properties", opts)) || isWindowVisible(edit)) {
      throw new Error("Properties did not switch back to the floating window");
    }
  } finally {
    await client.quit().catch(() => {});
    client.close();
    await killAndWait(proc);
  }
}

export async function testit(): Promise<void> {
  if (USE_NG || process.platform !== "win32") return;
  if (!Bun.which("cl") && !vcvarsPath()) {
    console.log(`SKIP ${kTag}: needs the Visual Studio C++ tools`);
    return;
  }
  gClient = buildClient();
  failures.length = 0;
  const appdata = writeAppdata(kTag, "");
  const pdf = join(appdata, "doc.pdf");
  writeFileSync(pdf, makePdf(3, 601, 2, 1), "latin1");
  writeFileSync(
    join(appdata, SETTINGS_FILE),
    `UiLanguage = en\nRestoreSession = false\nShowToc = true\nFileStates [\n[\n FilePath = ${pdf}\n OpenCount = 3\n]\n]\n`,
  );

  // Home, then Settings over it
  {
    const { proc, client, frame } = await launchControlled(["-appdata", appdata]);
    try {
      await waitForHome(client, (s) => s.ready && s.entries === 1, "Home has no entry");
      check("Home", frame, ["Start Page", "Open (Ctrl + O)"]);
      sendCommandSync(frame, cmdId("CmdAdvancedSettings"));
      const dialog = await waitToolWindow(client, proc.pid!, "advanced-settings", { title: "Settings" });
      if (!dialog) throw new Error(`${kTag}: Settings did not open`);
      check("Settings", dialog, ["Search settings", "Categories", "Theme"]);
    } finally {
      await client.quit().catch(() => {});
      client.close();
      await killAndWait(proc);
    }
  }

  // a document with the Outline and the find bar, then Annotations and AI Chat
  {
    // -zoom shows a notification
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
      if (APP_NAME === "SolokPDF") await checkPageAnnouncement(frame);
      sendCommandSync(frame, cmdId("CmdFindFirst"));
      check("document", frame, [
        "Find",
        "Match Case",
        "Page",
        "Outline",
        "Search Outline",
        "Sidebar (Ctrl + Shift + B)",
      ]);
      sendCommandSync(frame, cmdId("CmdFindAnnotation"));
      check("Annotations", frame, ["Annotations", "Square, Page 1"]);
      sendCommandSync(frame, cmdId("CmdAIChatWithCustomAPI"));
      check("AI Chat", frame, ["Ask about this document...", "Send", "Conversation", "Model"]);
      // a second tab shows the tab strip
      sendCommandSync(frame, cmdId("CmdNewTab"));
      check("tabs", frame, ["Tabs", "doc.pdf", "New Tab"]);
    } finally {
      await client.quit().catch(() => {});
      client.close();
      await killAndWait(proc);
    }
  }
  {
    const titleAppdata = writeAppdata("uia-tab-pdf-titles", "UsePdfTitleInTabs = true\nRestoreSession = false\n");
    const paths = ["Draft", "Final"].map((folder) => {
      const dir = join(titleAppdata, folder);
      mkdirSync(dir, { recursive: true });
      const file = join(dir, "report.pdf");
      writeFileSync(file, makeMinimalPdf("Annual Report"));
      return file;
    });
    const { proc, client, frame } = await launchControlled(["-appdata", titleAppdata, ...paths]);
    try {
      await client.waitForRenderIdle();
      sendCommandSync(frame, cmdId("CmdPrevTab"));
      await client.waitForRenderIdle();
      check("duplicate PDF tab titles", frame, ["Draft | Annual Report", "Final | Annual Report"]);
    } finally {
      await client.quit().catch(() => {});
      client.close();
      await killAndWait(proc);
    }
  }
  if (APP_NAME === "SolokPDF") await checkPropertiesDock();
  if (failures.length) throw new Error(`${kTag}: ${failures.join("\n\n")}`);
}

if (import.meta.main) {
  await runStandalone(testit);
}
