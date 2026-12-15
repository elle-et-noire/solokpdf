// Search in the compact find bar, let it finish, then pop out into the
// floating find window: the results list must fill with the matches already
// found, without pressing Enter again. And back: docking keeps the search.
//
// Run: bun tests/find-float-switch-results.ts [--no-build] [-ng]

import { resolve } from "node:path";
import { ControlCommand, withControlledSumatra, type ControlClient } from "./control.ts";
import { APP_NAME, EXE, pollUntil, runStandalone, SLOW_BUILD_FACTOR } from "./util.ts";
import { getClientRect, getWindowText, sleep } from "./winapi.ts";

const PDF = resolve("ext/a-zlib/zlib.3.pdf");
const TERM = "the";

type UiState = { compact: number; floating: number; queryLength: number; matches: number; busy: number };

async function uiState(client: ControlClient, action = "state"): Promise<UiState> {
  const res = await client.request(ControlCommand.TestFindUiState, [action]);
  const raw = String(res[1] ?? "");
  const m = /compact=(\d+) floating=(\d+) firstTextLen=(-?\d+) matches=(\d+) hitPage=\d+ busy=(\d)/.exec(raw);
  if (res[0] !== 0 || !m) {
    throw new Error(`find-float-switch-results: TestFindUiState ${action}: ${raw.trim()}`);
  }
  return { compact: +m[1]!, floating: +m[2]!, queryLength: +m[3]!, matches: +m[4]!, busy: +m[5]! };
}

async function waitUi(client: ControlClient, what: string, pred: (s: UiState) => boolean): Promise<UiState> {
  const deadline = Date.now() + 15000 * SLOW_BUILD_FACTOR;
  let s = await uiState(client);
  while (!pred(s)) {
    if (Date.now() > deadline) {
      throw new Error(`find-float-switch-results: ${what}; ${JSON.stringify(s)}`);
    }
    await sleep(50);
    s = await uiState(client);
  }
  return s;
}

// the floating window's results list: "OK term=.. n=.. snippets=.." once it
// has the matches with their snippets
async function waitResults(client: ControlClient): Promise<string> {
  const deadline = Date.now() + 5000 * SLOW_BUILD_FACTOR;
  let last = "";
  while (Date.now() < deadline) {
    const res = await client.request(ControlCommand.TestFindWindowContents);
    last = String(res[1] ?? "").trim();
    if (res[0] === 0 && /^OK term=the n=\d+ snippets=[1-9]/.test(last)) {
      return last;
    }
    await sleep(100);
  }
  throw new Error(`find-float-switch-results: the floating window never listed the results: ${last}`);
}

async function checkFindButtonTargets(client: ControlClient): Promise<void> {
  const findButtons = async () =>
    (await client.virtTree()).filter((row) => row.kind === "virtCtrlIconButton" && getWindowText(row.hwnd) === "Find");
  const buttons = await pollUntil(findButtons, (rows) => rows.length === 6);
  const hwnd = buttons[0]!.hwnd;
  for (const dpi of [96, 120, 144, 192]) {
    const [status, report] = await client.request(ControlCommand.TestDpi, ["window", hwnd, dpi]);
    if (status !== 0) throw new Error(`Find DPI change failed: ${report}`);
    const target = Math.round((28 * dpi) / 96);
    const clientRect = getClientRect(hwnd);
    await pollUntil(
      findButtons,
      (rows) =>
        rows.length === 6 &&
        rows.every(
          ({ rect }) =>
            rect.dx === target &&
            rect.dy === target &&
            rect.x >= 0 &&
            rect.y >= 0 &&
            rect.x + rect.dx <= clientRect.right &&
            rect.y + rect.dy <= clientRect.bottom,
        ),
      { error: (rows) => `Find targets at ${dpi} DPI: ${JSON.stringify(rows.map(({ rect }) => rect))}` },
    );
  }
}

export async function testit(): Promise<void> {
  await withControlledSumatra(
    EXE,
    async (client) => {
      await client.waitForRenderIdle();
      await client.setNotificationsEnabled(false);
      // -search runs the term in the compact bar (the default find UI)
      let s = await waitUi(
        client,
        "the compact bar search did not finish",
        (st) => st.compact === 1 && !st.busy && st.matches > 0,
      );
      const nMatches = s.matches;

      // pop out: the list must show what the bar already found
      await uiState(client, "toggle-first");
      s = await waitUi(client, "the floating window did not open", (st) => st.floating === 1 && st.compact === 0);
      const out = await waitResults(client);
      const n = +(/ n=(\d+)/.exec(out)?.[1] ?? 0);
      if (n !== nMatches) {
        throw new Error(`find-float-switch-results: the list has ${n} rows, the bar found ${nMatches}: ${out}`);
      }
      if (APP_NAME === "SolokPDF") await checkFindButtonTargets(client);

      await uiState(client, "toggle-first");
      s = await waitUi(
        client,
        "the compact bar did not restore the query and matches",
        (st) =>
          st.compact === 1 &&
          !st.busy &&
          (APP_NAME !== "SolokPDF" || (st.queryLength === TERM.length && st.matches === nMatches)),
      );
      console.log(`find-float-switch-results: OK (${nMatches} matches)`);
    },
    ["-search", TERM, PDF],
  );
}

if (import.meta.main) {
  await runStandalone(testit);
}
