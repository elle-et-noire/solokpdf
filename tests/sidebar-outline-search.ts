// The sidebar header has no close button, and the Outline search shows only
// when asked for (ADR-032): its header button (CmdToggleOutlineSearch) shows
// and focuses the field, Esc clears the text, then hides the field. Saves Light
// and Dark captures of the panel to tests/tmp/sidebar-search/.
//
// Run: bun tests/sidebar-outline-search.ts [--no-build]

import { mkdirSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { assemblePdf, cmdId, pollUntil, runStandalone, tmpPath, USE_NG, writeAppdata } from "./util.ts";
import { ControlCommand } from "./control.ts";
import {
  activateTestFrame,
  captureWindowToPng,
  killAndWait,
  launchControlled,
  outlineSearchButton,
  sendCommandSync,
  toggleOutlineSearch,
} from "./win-automation.ts";
import {
  findChildWindow,
  findVisibleChildWindow,
  getControlText,
  getFocusedHwnd,
  getParentWindow,
  getWindowRect,
  isWindowVisible,
  sendMessage,
  sendText,
  VK_ESCAPE,
  WM_KEYDOWN,
} from "./winapi.ts";

export async function testit(): Promise<void> {
  if (USE_NG) {
    console.log("SKIP sidebar-outline-search: ng has its own sidebar");
    return;
  }
  const pdf = tmpPath("sidebar-outline-search.pdf");
  writeFileSync(
    pdf,
    assemblePdf([
      "<< /Type /Catalog /Pages 2 0 R /Outlines 4 0 R >>",
      "<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
      "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 300 400] >>",
      "<< /Type /Outlines /First 5 0 R /Last 6 0 R /Count 2 >>",
      "<< /Title (Alpha) /Parent 4 0 R /Next 6 0 R /Dest [3 0 R /Fit] >>",
      "<< /Title (Beta) /Parent 4 0 R /Prev 5 0 R /Dest [3 0 R /Fit] >>",
    ]),
    "latin1",
  );
  const shots = tmpPath("sidebar-search");
  mkdirSync(shots, { recursive: true });
  const dir = writeAppdata(
    "sidebar-outline-search",
    "UiLanguage = en\nCheckForUpdates = false\nRestoreSession = false\nShowToc = true\nTheme = Light\n",
  );
  const { proc, client, frame } = await launchControlled(["-appdata", dir, pdf]);
  try {
    await client.waitForRenderIdle();
    await client.setNotificationsEnabled(false);
    await activateTestFrame(client);
    const tree = await pollUntil(() => findVisibleChildWindow(frame, "SumatraVirtualBookmarksTree"), Boolean, {
      error: "Outline tree not shown",
    });
    const panel = getParentWindow(getParentWindow(tree!));
    const edit = (await pollUntil(() => findChildWindow(panel, "Edit"), Boolean, {
      error: "Outline search field missing",
    }))!;
    const top = () => getWindowRect(tree!).top;
    const shown = () => isWindowVisible(edit);

    const raw = (await client.layout()).raw;
    if (/^layout path=sidebar\/\S+ kind=virtCtrlCloseButton /m.test(raw)) throw new Error("sidebar has a close button");
    if (shown()) throw new Error("Outline search shown at start");
    const closedTop = top();

    const open = async (what: string): Promise<void> => {
      await toggleOutlineSearch(client, frame);
      await pollUntil(() => shown() && getFocusedHwnd(frame) === edit, Boolean, {
        error: `${what}: the button did not show and focus the search`,
      });
      if (top() <= closedTop) throw new Error(`${what}: the tree did not move below the search`);
    };
    const expectClosed = (what: string): void => {
      if (shown()) throw new Error(`${what}: search still shown`);
      if (getControlText(edit) !== "") throw new Error(`${what}: filter not cleared`);
      if (top() !== closedTop) throw new Error(`${what}: tree top ${top()}, expected ${closedTop}`);
    };

    captureWindowToPng(panel, join(shots, "light-closed.png"));
    await open("Light");
    captureWindowToPng(panel, join(shots, "light-open.png"));

    // Esc clears the text first, then hides the field
    sendText(edit, "Beta");
    sendMessage(edit, WM_KEYDOWN, VK_ESCAPE, 0);
    if (getControlText(edit) !== "" || !shown()) throw new Error("first Esc did not only clear the search");
    sendMessage(edit, WM_KEYDOWN, VK_ESCAPE, 0);
    expectClosed("second Esc");
    if (getFocusedHwnd(frame) !== tree) throw new Error("Esc did not return the keyboard to the tree");

    // the button turns it off again, filter cleared
    await open("toggle");
    sendText(edit, "Alpha");
    await toggleOutlineSearch(client, frame);
    expectClosed("button off");

    // another view hides it: it starts hidden when the Outline comes back
    await open("view switch");
    sendCommandSync(frame, cmdId("CmdToggleThumbnails"));
    await pollUntil(async () => (await outlineSearchButton(client)) === null, Boolean, {
      error: "the search button stayed in the Thumbnails view",
    });
    sendCommandSync(frame, cmdId("CmdToggleBookmarks"));
    await pollUntil(() => isWindowVisible(tree!), Boolean, { error: "Outline did not come back" });
    expectClosed("view switch");

    // CmdToggleOutlineSearch does what the button does, from another view too
    sendCommandSync(frame, cmdId("CmdToggleThumbnails"));
    sendCommandSync(frame, cmdId("CmdToggleOutlineSearch"));
    await pollUntil(() => shown() && getFocusedHwnd(frame) === edit, Boolean, {
      error: "CmdToggleOutlineSearch did not show and focus the search",
    });
    sendCommandSync(frame, cmdId("CmdToggleOutlineSearch"));
    expectClosed("CmdToggleOutlineSearch off");

    const res = await client.request(ControlCommand.TestInvokeCommand, ["CmdSetTheme Dark"]);
    if (res[0] !== 0) throw new Error(`theme change failed: ${res[1]}`);
    await client.waitForRenderIdle();
    captureWindowToPng(panel, join(shots, "dark-closed.png"));
    await open("Dark");
    captureWindowToPng(panel, join(shots, "dark-open.png"));
    console.log(`sidebar-outline-search: OK (captures in ${shots})`);
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

if (import.meta.main) await runStandalone(testit);
