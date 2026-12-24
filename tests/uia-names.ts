// Every interactive element a screen reader reaches has a name: Home, a
// document with the sidebar (Outline, Annotations), find bar, tabs and toolbar,
// AI Chat and Settings. Virtual controls get elements from VirtUia.cpp.
// UIA_NAMES_DUMP=1 prints each state's elements.
//
// Run: bun tests/uia-names.ts [--no-build]

import { mkdirSync, mkdtempSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { ControlCommand, type ControlClient, waitForHome } from "./control.ts";
import {
  APP_NAME,
  cmdId,
  makeMinimalPdf,
  makePdf,
  pollUntil,
  ROOT,
  runStandalone,
  SETTINGS_FILE,
  SLOW_BUILD_FACTOR,
  tmpPath,
  USE_NG,
  vcvarsPath,
  writeAppdata,
} from "./util.ts";
import {
  activateTestFrame,
  killAndWait,
  launchControlled,
  openFavoritesSearch,
  pressKey,
  sendCommandSync,
  waitToolWindow,
} from "./win-automation.ts";
import {
  enumChildWindows,
  enumWindows,
  findChildWindow,
  findVisibleChildWindow,
  getClassName,
  getControlText,
  getFocusedHwnd,
  getParentWindow,
  getRootWindow,
  getWindowPid,
  getWindowText,
  isWindowVisible,
  sendMessage,
  sendText,
  sleep,
  VK_DOWN,
} from "./winapi.ts";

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

type Elem = { type: number; name: string; offscreen: boolean; status: string };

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
      const [type = "", name = "", off = "", status = ""] = line.split("\t");
      return { type: Number(type), name, offscreen: off === "1", status };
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

async function checkUiaEvent(hwnd: number, kind: string, trigger: () => void | Promise<void>): Promise<void> {
  const observer = Bun.spawn([gClient, String(hwnd), `--observe-${kind}`], { stdout: "pipe", stderr: "pipe" });
  const error = new Response(observer.stderr).text();
  try {
    const { value } = await observer.stdout.getReader().read();
    if (!value || new TextDecoder().decode(value).trim() !== "READY") {
      throw new Error(`UIA ${kind} listener did not start: ${await error}`);
    }
    await trigger();
    if ((await observer.exited) !== 0) throw new Error(`UIA ${kind} event was not received: ${await error}`);
  } finally {
    if (observer.exitCode === null) observer.kill();
  }
}

async function checkPageAnnouncement(frame: number): Promise<void> {
  await checkUiaEvent(frame, "page", () => {
    sendCommandSync(frame, cmdId("CmdGoToNextPage"));
  });
  sendCommandSync(frame, cmdId("CmdGoToPrevPage"));
}

async function checkAnnotationEvents(client: ControlClient, frame: number): Promise<void> {
  const state = async () => String((await client.request(ControlCommand.TestAnnotFilter, ["state"]))[1]);
  const ready = await pollUntil(
    state,
    (out) => out.includes("nVisible=1") && out.includes("sel=-1") && out.includes("searchFocused=1"),
  );
  const search = Number(/\bsearch=(\d+)/.exec(ready)?.[1]);
  if (!search) throw new Error(`Annotations search missing: ${ready}`);
  const cardStatus = () => uiaElements(frame).find((el) => el.type === 50007 && el.name === "Square, Page 1")?.status;
  if (cardStatus() !== "Collapsed") throw new Error("Unselected compact card did not report Collapsed");
  await checkUiaEvent(frame, "annotation", () => pressKey(search, VK_DOWN, 0));
  if (cardStatus() !== "Expanded") throw new Error("Selected compact card did not report Expanded");
  sendText(search, "no matching annotation");
  await pollUntil(
    () => uiaElements(frame).find((el) => el.type === 50008 && el.name === "Annotations")?.status,
    (status) => status === "No matching annotations",
  );
  sendText(search, "");
  await pollUntil(state, (out) => out.includes("nVisible=1"));
}

async function checkSidebarStates(client: ControlClient, frame: number, pid: number): Promise<void> {
  const checkStatus = (name: string, status: string) =>
    pollUntil(
      () => uiaElements(frame).find((el) => el.type === 50023 && el.name === name && !el.offscreen)?.status,
      (value) => value === status,
      { error: (value) => `${name} status '${value}', expected '${status}'` },
    );
  const sidebarEdit = async (treeClass: string) => {
    const tree = await pollUntil(() => findVisibleChildWindow(frame, treeClass), Boolean);
    const panel = getParentWindow(getParentWindow(tree!));
    return (await pollUntil(() => findVisibleChildWindow(panel, "Edit"), Boolean))!;
  };
  const noMatch = "does not match";
  await activateTestFrame(client);
  sendCommandSync(frame, cmdId("CmdToggleOutlineSearch"));
  const outlineEdit = await sidebarEdit("SumatraVirtualBookmarksTree");
  await pollUntil(
    () => getFocusedHwnd(frame),
    (focus) => focus === outlineEdit,
    {
      error: (focus) => `Outline search did not take focus (${focus}, expected ${outlineEdit})`,
    },
  );
  sendText(outlineEdit, noMatch);
  await checkStatus("Outline", "No matching outline entries");

  const EM_GETSEL = 0x00b0;
  const EM_SETSEL = 0x00b1;
  sendMessage(outlineEdit, EM_SETSEL, 2, 5);
  const selection = sendMessage(outlineEdit, EM_GETSEL, 0, 0);
  sendCommandSync(frame, cmdId("CmdToggleFindWindow"));
  sendCommandSync(frame, cmdId("CmdFindFirst"));
  const find = await pollUntil(() => {
    let hwnd = 0;
    enumWindows((candidate) => {
      if (getWindowPid(candidate) === pid && isWindowVisible(candidate) && getWindowText(candidate) === "Find") {
        hwnd = candidate;
        return false;
      }
      return true;
    });
    return hwnd;
  }, Boolean);
  if ((await Bun.spawn([gClient, String(find), "Dock Find in Sidebar"]).exited) !== 0) {
    throw new Error("Find could not be docked over the Outline");
  }
  await pollUntil(() => !isWindowVisible(outlineEdit), Boolean);
  const combo = findChildWindow(find, "ComboBox");
  const findEdit = combo && findChildWindow(combo, "Edit");
  await client.request(ControlCommand.TestFocusState, ["find-edit"]);
  await pollUntil(
    () => getFocusedHwnd(frame),
    (focus) => focus === findEdit && !!findEdit,
    {
      error: (focus) => `Docked Find edit did not take focus (${focus}, expected ${findEdit})`,
    },
  );
  sendCommandSync(frame, cmdId("CmdCloseFindBar"));
  await pollUntil(
    () => ({ visible: isWindowVisible(outlineEdit), focus: getFocusedHwnd(frame), findVisible: isWindowVisible(find) }),
    (state) => state.visible && state.focus === outlineEdit,
    {
      error: (state) =>
        `Closing docked Find did not restore Outline focus (${JSON.stringify(state)}, expected ${outlineEdit})`,
    },
  );
  if (getControlText(outlineEdit) !== noMatch || sendMessage(outlineEdit, EM_GETSEL, 0, 0) !== selection) {
    throw new Error("Docking Find changed the Outline query or selection");
  }
  await checkStatus("Outline", "No matching outline entries");
  sendText(outlineEdit, "Target");
  await checkStatus("Outline", "");
  sendCommandSync(frame, cmdId("CmdToggleOutlineSearch"));
  sendCommandSync(frame, cmdId("CmdToggleFindWindow"));

  sendCommandSync(frame, cmdId("CmdFavoriteToggle"));
  const favoritesTree = await pollUntil(() => findVisibleChildWindow(frame, "SumatraVirtualFavoritesTree"), Boolean);
  await checkStatus("Favorites", "No favorites yet");
  const favoritesEdit = await openFavoritesSearch(client, favoritesTree);
  const [code, info] = await client.request(ControlCommand.TestFavoriteNav, ["add", 1]);
  if (code !== 0) throw new Error(`Could not add favorite: ${info}`);
  sendText(favoritesEdit, noMatch);
  await checkStatus("Favorites", "No matching favorites");
  sendText(favoritesEdit, "");
  await checkStatus("Favorites", "");
  sendCommandSync(frame, cmdId("CmdToggleBookmarks"));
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

async function checkFindDock(): Promise<void> {
  const appdata = writeAppdata(
    "uia-find-dock",
    "UiLanguage = en\nRestoreSession = false\nShowToc = false\nSidebarDx = 160\nScrollbars = windows\n",
  );
  const pdf = join(ROOT, "ext", "a-zlib", "zlib.3.pdf");
  const { proc, client, frame } = await launchControlled(["-appdata", appdata, pdf]);
  const term = "the";
  const getResults = async () => {
    const [, info] = await client.request(ControlCommand.TestFindResultsOrder, [term, 1]);
    return String(info);
  };
  const matchState = (output: string) => /^OK n=[1-9]\d* sel=\d+ pages=[\d,]+/.exec(output)?.[0];
  try {
    await client.waitForRenderIdle();
    const original = await pollUntil(getResults, (out) => !!matchState(out), {
      error: (out) => `Find results did not load: ${out}`,
    });
    let find = 0;
    enumWindows((hwnd) => {
      if (getWindowPid(hwnd) === proc.pid && isWindowVisible(hwnd) && getWindowText(hwnd) === "Find") {
        find = hwnd;
        return false;
      }
      return true;
    });
    const combo = find && findChildWindow(find, "ComboBox");
    const search = combo && findChildWindow(combo, "Edit");
    if (!find || !search) throw new Error("Floating Find controls are missing");
    const EM_GETSEL = 0x00b0;
    const EM_SETSEL = 0x00b1;
    sendMessage(search, EM_SETSEL, 1, 2);
    const selection = sendMessage(search, EM_GETSEL, 0, 0);
    const scrollbar = await pollUntil(() => findChildWindow(find, "ScrollBar"), Boolean, {
      error: "Find results scrollbar is missing",
    });
    const WM_VSCROLL = 0x0115;
    const SB_LINEDOWN = 1;
    sendMessage(find, WM_VSCROLL, SB_LINEDOWN, scrollbar);
    const scrollPosition = (out: string) => / scroll=(\d+)/.exec(out)?.[1];
    const scroll = scrollPosition(await getResults());
    if (!Number(scroll)) throw new Error("Find results did not scroll before docking");
    const invoke = async (name: string) => {
      if ((await Bun.spawn([gClient, String(find), name]).exited) !== 0) {
        throw new Error(`Could not invoke "${name}" through UI Automation`);
      }
    };
    const sidebar = () => {
      const parent = getParentWindow(find);
      return parent && parent !== frame && getParentWindow(parent) === frame && isWindowVisible(find);
    };
    const checkState = async () => {
      if (getControlText(search) !== term || sendMessage(search, EM_GETSEL, 0, 0) !== selection) {
        throw new Error("Moving Find changed the search field or its selection");
      }
      const results = await getResults();
      if (matchState(results) !== matchState(original) || scrollPosition(results) !== scroll) {
        throw new Error("Moving Find changed the result list or its selection");
      }
    };

    await invoke("Dock Find in Sidebar");
    await pollUntil(sidebar, Boolean, { error: "Find did not dock in the sidebar" });
    await checkState();
    check("docked Find", find, ["Find", "Page range", "Find Results", "Float Find"]);
    await invoke("Float Find");
    await pollUntil(() => getRootWindow(find) === find && isWindowVisible(find), Boolean, {
      error: "Find did not return to a floating window",
    });
    await checkState();

    await checkUiaEvent(find, "toggle", () => {
      sendCommandSync(frame, cmdId("CmdFindToggleMatchCase"));
    });
    await invoke("Dock Find in Sidebar");
    await pollUntil(sidebar, Boolean, { error: "Find did not dock a second time" });
    sendCommandSync(frame, cmdId("CmdNewTab"));
    await pollUntil(() => !isWindowVisible(find), Boolean, { error: "Find stayed visible after leaving the tab" });
    const [, state] = await client.request(ControlCommand.TestFindUiState, ["state"]);
    if (!String(state).includes("matches=0")) throw new Error("Find matches survived the tab switch");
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
    `UiLanguage = en\nRestoreSession = false\nShowToc = true\nCompactAnnotationCards = true\nFileStates [\n[\n FilePath = ${pdf}\n OpenCount = 3\n]\n]\n`,
  );

  // Home, then Settings over it
  {
    const { proc, client, frame } = await launchControlled(["-appdata", appdata]);
    try {
      await waitForHome(client, (s) => s.ready && s.entries === 1, "Home has no entry");
      check("Home", frame, ["Start Page", APP_NAME === "SolokPDF" ? "Open..." : "Open (Ctrl + O)"]);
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
      if (APP_NAME === "SolokPDF") {
        await checkPageAnnouncement(frame);
        await checkSidebarStates(client, frame, proc.pid!);
      }
      sendCommandSync(frame, cmdId("CmdFindFirst"));
      check("document", frame, [
        "Find",
        "Match Case",
        "Page",
        "Outline",
        "Search Outline",
        "Toggle Sidebar (Ctrl + Shift + B)",
      ]);
      sendCommandSync(frame, cmdId("CmdFindAnnotation"));
      if (APP_NAME === "SolokPDF") await checkAnnotationEvents(client, frame);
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
  if (APP_NAME === "SolokPDF") {
    await checkPropertiesDock();
    await checkFindDock();
  }
  if (failures.length) throw new Error(`${kTag}: ${failures.join("\n\n")}`);
}

if (import.meta.main) {
  await runStandalone(testit);
}
