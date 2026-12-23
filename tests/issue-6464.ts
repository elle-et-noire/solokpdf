// #6464: browser-like tabs.
// - startup without documents shows one compact Home tab
// - a "+" after the tabs is always there and takes its space from them
// - "+" adds a Home tab at the end, which can be closed and isn't restored
// - that tab gives the keys to its file list, not its filter (SolokPDF E88),
//   and a file opened from it replaces it

import { copyFileSync, writeFileSync } from "node:fs";
import { ControlCommand, type ControlClient, type VirtCtrlInfo } from "./control.ts";
import { APP_NAME, cmdId, makeTextPdf, pollUntil, runStandalone, tmpPath, writeAppdata } from "./util.ts";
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
    await waitForTabs(client, 2);
    await expectHomeFocus(client);
    check(!(await onDocument(client)), "Ctrl+T should select Home");
    await client.request(ControlCommand.TestShortcutsDialog, ["press", "", "Ctrl+T"]);
    await waitForTabs(client, 3);
    await expectHomeFocus(client);
  } finally {
    await killAndWait(proc);
  }
}

export async function testCtrlTShortcut(): Promise<void> {
  const pdf = tmpPath("issue-6464-ctrl-t.pdf");
  writeFileSync(pdf, makeTextPdf("new tab shortcut"));
  const appdata = writeAppdata("issue-6464-ctrl-t", "RestoreSession = false\nCheckForUpdates = false\n");
  await testCtrlT(pdf, appdata);
}

async function testOpenInHomeTab(paths: string[], appdata: string): Promise<void> {
  const { proc, client, frame } = await launchControlled(["-window-pos", WINDOW_POS, "-appdata", appdata, paths[0]!]);
  try {
    await client.waitForRenderIdle();
    await waitForTabs(client, 1);

    sendCommandSync(frame, cmdId("CmdNewTab"));
    await waitForTabs(client, 2);
    await expectHomeFocus(client);

    openFile(frame, paths[1]!);
    await waitForDocument(client);
    await waitForTabs(client, 2);

    sendCommandSync(frame, cmdId("CmdGoToHomePage"));
    await expectHomeFocus(client);
    await waitForTabs(client, 3);
    sendCommandSync(frame, cmdId("CmdGoToHomePage"));
    await waitForTabs(client, 3);
    openFile(frame, paths[2]!);
    await waitForDocument(client);
    await waitForTabs(client, 3);
  } finally {
    await killAndWait(proc);
  }
}

async function checkStartupHome(pdf: string, appdata: string): Promise<void> {
  const { proc, client, frame } = await launchControlled(["-appdata", appdata]);
  try {
    await expectHomeFocus(client);
    const home = await waitForTabs(client, 1);
    await pollUntil(
      () => client.layout(),
      ({ items }) => items.tabs.visible && items.tabs.rect.dy > 0,
      { error: ({ raw }) => `issue-6464: the startup Home tab strip is hidden\n${raw}` },
    );
    check(closeButtonIn(home, home.tabs[0]!), "the startup Home tab should show its ✕");
    check(!!home.plus, "startup Home should show the + button");
    openFile(frame, pdf);
    await waitForDocument(client);
    const doc = await waitForTabs(client, 1);
    check(home.tabs[0]!.rect.dx < doc.tabs[0]!.rect.dx, "the document should replace the compact Home tab");
  } finally {
    await killAndWait(proc);
  }
}

export async function testStartupHomeTab(): Promise<void> {
  const pdf = tmpPath("issue-6464-startup.pdf");
  writeFileSync(pdf, makeTextPdf("startup Home"));
  const settings = "RestoreSession = false\nCheckForUpdates = false\n";
  await checkStartupHome(pdf, writeAppdata("issue-6464-startup", settings));
  await checkStartupHome(
    pdf,
    writeAppdata("issue-6464-legacy", `${settings}ShowMenubarWithTabs = true\nNoHomeTab = false\n`),
  );
}

async function testLayoutAndPlus(pdf: string, appdata: string): Promise<void> {
  const { proc, client, frame } = await launchControlled(["-window-pos", WINDOW_POS, "-appdata", appdata, pdf]);
  try {
    await client.waitForRenderIdle();
    let b = await waitForTabs(client, 1);
    const doc = b.tabs[0]!;
    check(!!b.plus, "no + button");
    check(b.plus!.rect.x === doc!.rect.x + doc!.rect.dx, "+ should follow the last tab");

    await clickPlus(client, b.plus!);
    b = await waitForTabs(client, 2);
    const home = b.tabs[1]!;
    check(!(await onDocument(client)), "the new Home tab should be selected");
    check(home.rect.dx * HOME_TAB_MAX_DIVISOR < doc.rect.dx, `Home is ${home.rect.dx}, document ${doc.rect.dx}`);
    check(closeButtonIn(b, home), "the new Home tab should show its ✕");
    check(b.plus!.rect.x === home.rect.x + home.rect.dx, "+ should follow the new tab");

    sendCommandSync(frame, cmdId("CmdMoveTabLeft"));
    b = await waitForTabs(client, 2);
    check(b.tabs[0]!.rect.dx === home.rect.dx, "Home should move left of the document");
    sendCommandSync(frame, cmdId("CmdClose"));
    await waitForTabs(client, 1);
    check(await onDocument(client), "closing Home should select the document");

    sendCommandSync(frame, cmdId("CmdNewTab"));
    await waitForTabs(client, 2);
    sendCommandSync(frame, cmdId("CmdCloseAllTabs"));
    await waitForTabs(client, 0);
  } finally {
    await killAndWait(proc);
  }
}

async function testCrowded(paths: string[], appdata: string): Promise<void> {
  const { proc, client, frame } = await launchControlled(["-window-pos", WINDOW_POS, "-appdata", appdata, ...paths]);
  try {
    await client.waitForRenderIdle();
    const b = await waitForTabs(client, paths.length);
    const plusEnd = b.plus!.rect.x + b.plus!.rect.dx;
    check(
      plusEnd <= b.bar!.rect.x + b.bar!.rect.dx,
      `+ ends at ${plusEnd}, past the bar ${JSON.stringify(b.bar!.rect)}`,
    );

    await clickPlus(client, b.plus!);
    const withHome = await waitForTabs(client, paths.length + 1);
    sendCommandSync(frame, cmdId("CmdPrevTab"));
    check(await onDocument(client), "should be on the document next to the extra Home tab");
    const home = withHome.tabs.at(-1)!;
    if (APP_NAME === "SolokPDF") {
      const x = home.rect.x + Math.floor(home.rect.dx / 2);
      const y = home.rect.y + Math.floor(home.rect.dy / 2);
      const screen = clientToScreen(home.hwnd, x, y);
      await moveTestCursor(screen.x, screen.y);
      sendMessage(home.hwnd, WM_MOUSEMOVE, 0, packCoords(x, y));
    }
    const unselected = await readBar(client);
    check(closeButtonIn(unselected, home), "the narrow unselected Home tab should show its ✕ on hover");
  } finally {
    await killAndWait(proc);
  }
}

async function testNotRestored(pdf: string, appdata: string): Promise<void> {
  const first = await launchControlled(["-appdata", appdata, pdf], { saveSettings: true });
  try {
    await first.client.waitForRenderIdle();
    sendCommandSync(first.frame, cmdId("CmdNewTab"));
    await waitForTabs(first.client, 2);
    await first.client.quit();
  } finally {
    await killAndWait(first.proc);
  }

  const second = await launchControlled(["-appdata", appdata], { saveSettings: true });
  try {
    await second.client.waitForRenderIdle();
    await waitForTabs(second.client, 1);
    check(await onDocument(second.client), "the restored document should be selected");
  } finally {
    await killAndWait(second.proc);
  }
}

export async function testTabLayout(): Promise<void> {
  const pdf = tmpPath("issue-6464-layout.pdf");
  writeFileSync(pdf, makeTextPdf("home tab width"));
  const settings = "RestoreSession = false\nCheckForUpdates = false\n";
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
  const settings = "RestoreSession = false\nCheckForUpdates = false\n";
  await testCtrlTShortcut();
  await testOpenInHomeTab(paths, writeAppdata("issue-6464-open", settings));
  await testLayoutAndPlus(pdf, writeAppdata("issue-6464-appdata", settings));
  await testCrowded(paths, writeAppdata("issue-6464-crowded", settings));
  await testStartupHomeTab();
  // without -for-testing, ReuseInstance would hand the launch to any running instance
  const sessionSettings = "RestoreSession = true\nReuseInstance = false\nCheckForUpdates = false\n";
  await testNotRestored(pdf, writeAppdata("issue-6464-session", sessionSettings));
}

if (import.meta.main) {
  await runStandalone(testit);
}
