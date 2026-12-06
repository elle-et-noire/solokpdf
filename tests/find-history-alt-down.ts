// Alt+Down in the find field drops the find history list, Alt+Up closes it.
// The find bar is an owned popup, whose system keys go to the frame so that
// Alt+<mnemonic> opens the menu; these two have to stay with the combo.
import { join } from "node:path";
import { ControlCommand, type ControlClient } from "./control";
import { APP_NAME, ROOT, USE_NG, cmdId, runStandalone, writeAppdata } from "./util";
import {
  clientToScreen,
  getClientRect,
  getMenuItemCount,
  getMenuItemId,
  getMenuItemText,
  getParentWindow,
  getPopupMenuHandle,
  postMessage,
  sendMessage,
  sleep,
  VK_DOWN,
  VK_UP,
} from "./winapi";
import {
  choosePopupCommand,
  killAndWait,
  launchControlled,
  ngFind,
  openContextMenu,
  pressKey,
  sendCommand,
  sendCommandSync,
  typeIntoInput,
  waitFindOpen,
  waitForFocusClass,
  waitForContextMenu,
} from "./win-automation";

const VK_RETURN = 0x0d;
const WM_SYSKEYDOWN = 0x0104;
const WM_SYSKEYUP = 0x0105;
const KEY_RELEASE = 0xc0000001;
const CB_GETDROPPEDSTATE = 0x0157;
// lParam bit 29: Alt is down
const ALT_DOWN_LPARAM = 1 << 29;

async function waitDropped(combo: number, want: boolean, what: string): Promise<void> {
  const deadline = Date.now() + 3000;
  while (Date.now() < deadline) {
    if ((Number(sendMessage(combo, CB_GETDROPPEDSTATE, 0, 0)) !== 0) === want) {
      return;
    }
    await sleep(50);
  }
  throw new Error(`find-history-alt-down: ${what}: history list dropped should be ${want}`);
}

async function historyKey(client: ControlClient, edit: number, combo: number, key: number): Promise<void> {
  await client.request(ControlCommand.TestFocusState, ["alt-down"]);
  try {
    postMessage(edit, WM_SYSKEYDOWN, key, ALT_DOWN_LPARAM | 1);
    await waitDropped(combo, key === VK_DOWN, key === VK_DOWN ? "Alt+Down" : "Alt+Up");
    postMessage(edit, WM_SYSKEYUP, key, ALT_DOWN_LPARAM | KEY_RELEASE);
    await client.request(ControlCommand.TestFocusState, []);
  } finally {
    await client.request(ControlCommand.TestFocusState, ["alt-up"]);
  }
}

async function waitHistoryOpen(client: ControlClient, what: string): Promise<void> {
  const deadline = Date.now() + 5000;
  let last = "";
  while (Date.now() < deadline) {
    last = String((await client.request(ControlCommand.TestFindUiState, ["state"]))[1] ?? "");
    if (last.includes("historyOpen=1")) {
      return;
    }
    await sleep(50);
  }
  throw new Error(`find-history-alt-down: ${what}: history list didn't open: ${last.trim()}`);
}

// CmdFindHistory, Alt+Down outside the find field: opens find and its history
async function testCommand(pdf: string): Promise<void> {
  const { proc, client, frame } = await launchControlled([pdf]);
  try {
    await client.waitForRenderIdle();
    // nothing to show yet
    sendCommand(frame, cmdId("CmdFindHistory"));
    if (USE_NG) {
      await waitFindOpen(client);
      await ngFind(client, "set", "deflate");
      await ngFind(client, "enter");
    } else {
      const edit = await waitForFocusClass(frame, "Edit");
      await typeIntoInput(getParentWindow(edit), "deflate", false);
      await pressKey(edit, VK_RETURN);
    }
    await sleep(300);

    sendCommand(frame, cmdId("CmdFindHistory"));
    await waitHistoryOpen(client, "find bar");

    // the floating window, as the user may have chosen
    await client.request(ControlCommand.TestFindUiState, ["toggle-first"]);
    await sleep(500);
    sendCommand(frame, cmdId("CmdFindHistory"));
    await waitHistoryOpen(client, "find window");
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

export async function testit(): Promise<void> {
  const pdf = join(ROOT, "ext", "a-zlib", "zlib.3.pdf");
  await testCommand(pdf);
  if (USE_NG) {
    // gpui reads Alt from the keyboard state, which a posted message doesn't set
    console.log("find-history-alt-down: OK (the keys are orig only)");
    return;
  }
  for (const floating of [false, true]) {
    const appdata = writeAppdata(
      `find-history-alt-down-${floating}`,
      `SearchUIFloating = ${floating}\nRestoreSession = false\n`,
    );
    const { proc, client, frame } = await launchControlled(["-appdata", appdata, pdf]);
    try {
      await client.waitForRenderIdle();
      sendCommand(frame, cmdId("CmdFindFirst"));
      const edit = await waitForFocusClass(frame, "Edit");
      const combo = getParentWindow(edit);
      await typeIntoInput(combo, "deflate", false);
      await pressKey(edit, VK_RETURN);

      await historyKey(client, edit, combo, VK_DOWN);
      await historyKey(client, edit, combo, VK_UP);
      if (!floating && APP_NAME === "SolokPDF") {
        const bar = getParentWindow(combo);
        const rc = getClientRect(bar);
        const pt = clientToScreen(bar, rc.right - 2, rc.bottom - 2);
        openContextMenu(bar, pt.x, pt.y);
        const popup = await waitForContextMenu(2000);
        const nativeMenu = getPopupMenuHandle(popup);
        const menu = new Map(
          Array.from({ length: getMenuItemCount(nativeMenu) }, (_, pos) => [
            getMenuItemText(nativeMenu, pos).split("\t")[0],
            getMenuItemId(nativeMenu, pos),
          ]),
        );
        if (!menu.has("Find History") || !menu.has("Match Case") || !menu.has("Match Whole Word")) {
          throw new Error("compact find menu lacks history or search options");
        }
        const open = menu.get("Open Find Window");
        if (!open || !choosePopupCommand(popup, open)) throw new Error("compact find menu lacks Open Find Window");
        await sleep(300);
        const report = String((await client.request(ControlCommand.TestFindUiState, ["state"]))[1]);
        if (!report.includes("floating=1")) throw new Error("Open Find Window did not switch the search UI");
        // CmdToggleFindWindow, the menu item's command, docks it back
        sendCommandSync(frame, cmdId("CmdToggleFindWindow"));
        const docked = String((await client.request(ControlCommand.TestFindUiState, ["state"]))[1]);
        if (!docked.includes("floating=0")) throw new Error(`CmdToggleFindWindow did not dock the search: ${docked}`);
      }
      console.log(`find-history-alt-down: OK (floating=${floating})`);
    } finally {
      client.close();
      await killAndWait(proc);
    }
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
