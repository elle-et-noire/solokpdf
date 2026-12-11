// #6464: browser-like tabs.
// - the first Home tab is only as wide as its label plus margins
// - a "+" after the tabs is always there and takes its space from them
// - "+" adds a Home tab at the end, which can be closed and isn't restored
// - that tab gives the keys to its file list, not its filter (SolokPDF E88),
//   and a file opened from it replaces it

import { copyFileSync, writeFileSync } from "node:fs";
import { ControlCommand, type ControlClient, type VirtCtrlInfo } from "./control.ts";
import { APP_NAME, cmdId, makeTextPdf, runStandalone, tmpPath, writeAppdata } from "./util.ts";
import {
  packCoords,
  clientToScreen,
  sendCopyDataW,
  sendMessage,
  sleep,
  WM_LBUTTONDOWN,
  WM_LBUTTONUP,
  WM_MOUSEMOVE,
  MK_LBUTTON,
} from "./winapi.ts";
import { killAndWait, launchControlled, moveTestCursor, sendCommandSync } from "./win-automation.ts";

const TAB_KIND = "tabCtrl";
const PLUS_KIND = "tabsPlus";
const BAR_KIND = "tabs";
const WINDOW_POS = "900x700@40x40";
const HOME_TAB_MAX_DIVISOR = 2;
const TABS_READY_MS = 10_000;
const CROWDED_DOCS = 14;
const DDE_COPYDATA_ID = 0x44646557;

const CLOSE_KIND = "virtCtrlCloseButton";

type Bar = {
  tabs: VirtCtrlInfo[];
  plus: VirtCtrlInfo | undefined;
  bar: VirtCtrlInfo | undefined;
  closes: VirtCtrlInfo[];
};

// a shown ✕ whose center is in the tab
function closeButtonIn(b: Bar, tab: VirtCtrlInfo): boolean {
  return b.closes.some((c) => {
    const x = c.rect.x + Math.floor(c.rect.dx / 2);
    return x >= tab.rect.x && x < tab.rect.x + tab.rect.dx;
  });
}

function check(cond: boolean, what: string): void {
  if (!cond) {
    throw new Error(`issue-6464: ${what}`);
  }
}

async function readBar(client: ControlClient): Promise<Bar> {
  const all = await client.virtTree();
  return {
    tabs: all.filter((c) => c.kind === TAB_KIND).sort((a, b) => a.rect.x - b.rect.x),
    plus: all.find((c) => c.kind === PLUS_KIND),
    bar: all.find((c) => c.kind === BAR_KIND),
    closes: all.filter((c) => c.kind === CLOSE_KIND),
  };
}

async function waitForTabs(client: ControlClient, want: number): Promise<Bar> {
  const deadline = Date.now() + TABS_READY_MS;
  for (;;) {
    const b = await readBar(client);
    if (b.tabs.length === want) {
      return b;
    }
    if (Date.now() > deadline) {
      throw new Error(`issue-6464: want ${want} tabs, got ${b.tabs.length}`);
    }
    await sleep(50);
  }
}

// true when the current tab shows a document, false on Home
async function onDocument(client: ControlClient): Promise<boolean> {
  const res = await client.request(ControlCommand.TestCurrentTab, []);
  return res[0] === 0;
}

async function clickPlus(client: ControlClient, plus: VirtCtrlInfo): Promise<void> {
  const x = plus.rect.x + Math.floor(plus.rect.dx / 2);
  const y = plus.rect.y + Math.floor(plus.rect.dy / 2);
  const pt = packCoords(x, y);
  const screen = clientToScreen(plus.hwnd, x, y);
  await moveTestCursor(screen.x, screen.y);
  const hit = await client.virtHit(plus.className, x, y);
  check(hit?.kind === PLUS_KIND && hit.hwnd === plus.hwnd, `+ hit ${hit?.kind ?? "none"}`);
  sendMessage(plus.hwnd, WM_MOUSEMOVE, 0, pt);
  sendMessage(plus.hwnd, WM_LBUTTONDOWN, MK_LBUTTON, pt);
  sendMessage(plus.hwnd, WM_LBUTTONUP, 0, pt);
}

// the way a file arrives from outside: LoadDocument with no reuse requested
function openFile(frame: number, path: string): void {
  check(sendCopyDataW(frame, DDE_COPYDATA_ID, `[Open("${path}", 0, 1, 0)]`), "could not send Open");
}

// SolokPDF E88: a shown Home keeps the focus out of its filter (upstream focused it)
async function expectHomeFocus(client: ControlClient): Promise<void> {
  const deadline = Date.now() + TABS_READY_MS;
  for (;;) {
    const h = await client.homeSelection();
    if (h.ready && h.open[2]! > 0 && !(await onDocument(client))) {
      const wantFilter = APP_NAME !== "SolokPDF" || h.entries > 0;
      check(h.searchBox === wantFilter, "the Home filter should follow the file history");
      check(!h.searchFocus, "the Home filter should not have focus");
      return;
    }
    check(Date.now() < deadline, "Home should be shown");
    await sleep(50);
  }
}

async function waitForDocument(client: ControlClient): Promise<void> {
  const deadline = Date.now() + TABS_READY_MS;
  while (!(await onDocument(client))) {
    check(Date.now() < deadline, "the document should be the current tab");
    await sleep(50);
  }
  await client.waitForRenderIdle();
}

async function testCtrlT(pdf: string, appdata: string): Promise<void> {
  const { proc, client } = await launchControlled(["-appdata", appdata, pdf]);
  try {
    await client.waitForRenderIdle();
    check(await onDocument(client), "Ctrl+T should start in a document");
    for (const [key, want] of [
      ["Ctrl+T", "CmdNewTab"],
      ["Ctrl+Shift+T", "CmdReopenLastClosedFile"],
      ["T", "key unbound"],
      ["Shift+T", "key unbound"],
    ]) {
      const res = await client.request(ControlCommand.TestShortcutsDialog, ["resolve", "", key]);
      check(res[1] === want, `${key} maps to ${res[1]}, want ${want}`);
    }
    const pressed = await client.request(ControlCommand.TestShortcutsDialog, ["press", "", "Ctrl+T"]);
    check(pressed[1] === "CmdNewTab", "Ctrl+T should open Home from a document");
    await waitForTabs(client, 3);
    await expectHomeFocus(client);
    check(!(await onDocument(client)), "Ctrl+T should select Home");
    await client.request(ControlCommand.TestShortcutsDialog, ["press", "", "Ctrl+T"]);
    await waitForTabs(client, 4);
    await expectHomeFocus(client);
  } finally {
    await killAndWait(proc);
  }
}

export async function testCtrlTShortcut(): Promise<void> {
  const pdf = tmpPath("issue-6464-ctrl-t.pdf");
  writeFileSync(pdf, makeTextPdf("new tab shortcut"));
  const appdata = writeAppdata(
    "issue-6464-ctrl-t",
    "NoHomeTab = false\nRestoreSession = false\nCheckForUpdates = false\n",
  );
  await testCtrlT(pdf, appdata);
}

async function testOpenInHomeTab(paths: string[], appdata: string): Promise<void> {
  const { proc, client, frame } = await launchControlled(["-window-pos", WINDOW_POS, "-appdata", appdata, paths[0]!]);
  try {
    await client.waitForRenderIdle();
    const homeDx = (await waitForTabs(client, 2)).tabs[0]!.rect.dx;

    sendCommandSync(frame, cmdId("CmdNewTab"));
    await waitForTabs(client, 3);
    await expectHomeFocus(client);

    // the extra Home tab turns into the document
    openFile(frame, paths[1]!);
    await waitForDocument(client);
    await waitForTabs(client, 3);

    // the pinned Home tab stays: the file gets a tab of its own
    sendCommandSync(frame, cmdId("CmdGoToHomePage"));
    await expectHomeFocus(client);
    openFile(frame, paths[2]!);
    await waitForDocument(client);
    const b = await waitForTabs(client, 4);
    check(b.tabs[0]!.rect.dx === homeDx, "the pinned Home should have stayed compact");
    check(b.tabs[0]!.rect.dx * HOME_TAB_MAX_DIVISOR < b.tabs[1]!.rect.dx, "the pinned Home should still be compact");
    sendCommandSync(frame, cmdId("CmdGoToHomePage"));
    await expectHomeFocus(client);
    await waitForTabs(client, 4);
    check(!(await onDocument(client)), "the pinned Home should have stayed");
  } finally {
    await killAndWait(proc);
  }
}

// NoHomeTab: "+" still works, and opening a file leaves no Home tab behind
async function testNoHomeTab(paths: string[], appdata: string): Promise<void> {
  const withDoc = await launchControlled(["-appdata", appdata, paths[0]!]);
  try {
    await withDoc.client.waitForRenderIdle();
    const docDx = (await waitForTabs(withDoc.client, 1)).tabs[0]!.rect.dx;
    sendCommandSync(withDoc.frame, cmdId("CmdNewTab"));
    await waitForTabs(withDoc.client, 2);
    await expectHomeFocus(withDoc.client);
    openFile(withDoc.frame, paths[1]!);
    await waitForDocument(withDoc.client);
    const b = await waitForTabs(withDoc.client, 2);
    check(b.tabs[0]!.rect.dx === b.tabs[1]!.rect.dx, "neither tab should be a compact Home");
    check(b.tabs[0]!.rect.dx <= docDx, "tabs shouldn't grow");

    sendCommandSync(withDoc.frame, cmdId("CmdGoToHomePage"));
    await waitForTabs(withDoc.client, 3);
    await expectHomeFocus(withDoc.client);
    openFile(withDoc.frame, paths[2]!);
    await waitForDocument(withDoc.client);
    await waitForTabs(withDoc.client, 3);
  } finally {
    await killAndWait(withDoc.proc);
  }

  // an empty window: the Home tab it gets is replaced too
  const empty = await launchControlled(["-appdata", appdata]);
  try {
    const deadline = Date.now() + TABS_READY_MS;
    while (!(await empty.client.homeSelection()).ready) {
      check(Date.now() < deadline, "the Home page should have appeared");
      await sleep(50);
    }
    sendCommandSync(empty.frame, cmdId("CmdNewTab"));
    await expectHomeFocus(empty.client);
    openFile(empty.frame, paths[0]!);
    await waitForDocument(empty.client);
    await waitForTabs(empty.client, 1);
  } finally {
    await killAndWait(empty.proc);
  }
}

async function testNoHomeSetting(setting: string): Promise<void> {
  const pdf = tmpPath("issue-6464-default.pdf");
  writeFileSync(pdf, makeTextPdf("default Home behavior"));
  const paths = [pdf];
  for (let i = 1; i < 3; i++) {
    const path = tmpPath(`issue-6464-default-${i}.pdf`);
    copyFileSync(pdf, path);
    paths.push(path);
  }
  const appdata = writeAppdata("issue-6464-default", `RestoreSession = false\nCheckForUpdates = false\n${setting}`);
  await testNoHomeTab(paths, appdata);
}

export async function testNoHomeDefault(): Promise<void> {
  await testNoHomeSetting("");
}

export async function testNoHomeCommand(): Promise<void> {
  await testNoHomeSetting("NoHomeTab = true\n");
}

async function expectPinnedHomeKept(client: ControlClient, frame: number): Promise<void> {
  sendCommandSync(frame, cmdId("CmdNewTab"));
  const b = await waitForTabs(client, 2);
  check(b.tabs[0]!.rect.dx < b.tabs[1]!.rect.dx, "the pinned Home should have stayed compact");
}

async function testLayoutAndPlus(pdf: string, appdata: string): Promise<void> {
  const { proc, client, frame } = await launchControlled(["-window-pos", WINDOW_POS, "-appdata", appdata, pdf]);
  try {
    await client.waitForRenderIdle();
    let b = await waitForTabs(client, 2);
    const [home, doc] = b.tabs;
    check(home!.rect.dx * HOME_TAB_MAX_DIVISOR < doc!.rect.dx, `Home is ${home!.rect.dx}, document ${doc!.rect.dx}`);
    check(doc!.rect.x === home!.rect.x + home!.rect.dx, "document tab should follow Home");
    check(!!b.plus, "no + button");
    check(b.plus!.rect.x === doc!.rect.x + doc!.rect.dx, "+ should follow the last tab");

    // a real click adds a selected Home tab at the end, sized to its label like
    // the pinned one but with room for its ✕, which it shows (#6469)
    await clickPlus(client, b.plus!);
    b = await waitForTabs(client, 3);
    const extra = b.tabs[2]!;
    check(!(await onDocument(client)), "the new Home tab should be selected");
    check(
      extra.rect.dx > home!.rect.dx && extra.rect.dx < doc!.rect.dx,
      `new Home is ${extra.rect.dx}, pinned Home ${home!.rect.dx}, document ${doc!.rect.dx}`,
    );
    check(closeButtonIn(b, extra), "the new Home tab should show its ✕");
    check(!closeButtonIn(b, home!), "the pinned Home tab has no ✕");
    check(b.plus!.rect.x === extra.rect.x + extra.rect.dx, "+ should follow the new tab");

    // the pinned Home neither moves nor lets anything take its place
    sendCommandSync(frame, cmdId("CmdMoveTabLeft"));
    sendCommandSync(frame, cmdId("CmdMoveTabLeft"));
    await waitForTabs(client, 3);

    // closing the document leaves two Home tabs, and the window stays
    sendCommandSync(frame, cmdId("CmdNextTab"));
    check(await onDocument(client), "should be on the document");
    sendCommandSync(frame, cmdId("CmdClose"));
    b = await waitForTabs(client, 2);

    // closing the extra Home tab keeps the pinned one: it isn't "the last document".
    // A lone Home hides the bar, so its presence shows when the next Home appears
    check(b.tabs[1]!.rect.dx > b.tabs[0]!.rect.dx, "should be on the extra Home");
    sendCommandSync(frame, cmdId("CmdClose"));
    await expectPinnedHomeKept(client, frame);

    // "close all" takes extra Home tabs along and keeps the pinned one
    sendCommandSync(frame, cmdId("CmdNewTab"));
    await waitForTabs(client, 3);
    sendCommandSync(frame, cmdId("CmdCloseAllTabs"));
    await expectPinnedHomeKept(client, frame);
  } finally {
    await killAndWait(proc);
  }
}

async function testCrowded(paths: string[], appdata: string): Promise<void> {
  const { proc, client, frame } = await launchControlled(["-window-pos", WINDOW_POS, "-appdata", appdata, ...paths]);
  try {
    await client.waitForRenderIdle();
    const b = await waitForTabs(client, paths.length + 1);
    const plusEnd = b.plus!.rect.x + b.plus!.rect.dx;
    check(
      plusEnd <= b.bar!.rect.x + b.bar!.rect.dx,
      `+ ends at ${plusEnd}, past the bar ${JSON.stringify(b.bar!.rect)}`,
    );

    await clickPlus(client, b.plus!);
    const withHome = await waitForTabs(client, paths.length + 2);
    sendCommandSync(frame, cmdId("CmdPrevTab"));
    check(await onDocument(client), "should be on the document next to the extra Home tab");
    const unselected = await readBar(client);
    check(closeButtonIn(unselected, withHome.tabs.at(-1)!), "the narrow unselected Home tab should show its ✕");
  } finally {
    await killAndWait(proc);
  }
}

async function testNotRestored(pdf: string, appdata: string): Promise<void> {
  const first = await launchControlled(["-appdata", appdata, pdf], { saveSettings: true });
  try {
    await first.client.waitForRenderIdle();
    sendCommandSync(first.frame, cmdId("CmdNewTab"));
    await waitForTabs(first.client, 3);
    await first.client.quit();
  } finally {
    await killAndWait(first.proc);
  }

  const second = await launchControlled(["-appdata", appdata], { saveSettings: true });
  try {
    await second.client.waitForRenderIdle();
    await waitForTabs(second.client, 2);
    check(await onDocument(second.client), "the restored document should be selected");
  } finally {
    await killAndWait(second.proc);
  }
}

export async function testTabLayout(): Promise<void> {
  const pdf = tmpPath("issue-6464-layout.pdf");
  writeFileSync(pdf, makeTextPdf("home tab width"));
  const settings = "RestoreSession = false\nCheckForUpdates = false\nNoHomeTab = false\n";
  await testLayoutAndPlus(pdf, writeAppdata("issue-6464-layout", settings));
}

export async function testit(): Promise<void> {
  const pdf = tmpPath("issue-6464.pdf");
  writeFileSync(pdf, makeTextPdf("home tab width"));
  const paths = [pdf];
  for (let i = 1; i < CROWDED_DOCS; i++) {
    const p = tmpPath(`issue-6464-${i}.pdf`);
    copyFileSync(pdf, p);
    paths.push(p);
  }
  const settings = "RestoreSession = false\nCheckForUpdates = false\nNoHomeTab = false\n";
  await testCtrlTShortcut();
  await testOpenInHomeTab(paths, writeAppdata("issue-6464-open", settings));
  await testLayoutAndPlus(pdf, writeAppdata("issue-6464-appdata", settings));
  await testCrowded(paths, writeAppdata("issue-6464-crowded", settings));
  await testNoHomeDefault();
  await testNoHomeCommand();
  // without -for-testing, ReuseInstance would hand the launch to any running instance
  const sessionSettings = "RestoreSession = true\nReuseInstance = false\nCheckForUpdates = false\nNoHomeTab = false\n";
  await testNotRestored(pdf, writeAppdata("issue-6464-session", sessionSettings));
}

if (import.meta.main) {
  await runStandalone(testit);
}
