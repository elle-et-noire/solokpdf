// Resuming a long conversation sends its history to the chat page in one
// script and renders every message once, in order.
import assert from "node:assert/strict";
import { mkdirSync, readFileSync, utimesSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { chatSessions, selectChatSession } from "./ai-chat-ui.ts";
import { type ControlClient, ControlCommand, withControlledSumatra } from "./control.ts";
import { APP_NAME, cmdId, EXE, pollUntil, runStandalone, SLOW_BUILD_FACTOR, USE_NG, writeAppdata } from "./util.ts";
import { FRAME_CLASS, sendCommandSync } from "./win-automation.ts";
import {
  enumChildWindows,
  ES_MULTILINE,
  getClassName,
  getParentWindow,
  getWindowLong,
  GWL_STYLE,
  waitForTopWindow,
} from "./winapi.ts";

const kCustomAPI = 4;
const kTurns = 200;
// streamed answers are stored as the deltas the provider sent, a couple of characters each
const kDeltaChars = 2;
const kMaxResumeEvals = 3;
const kWebViewStartMs = 30000;
const kLong = { id: "00000000-0000-4000-8000-000000000001", title: "Long conversation" };
const kShort = { id: "ffffffff-0000-4000-8000-000000000002", title: "Short conversation" };

function question(i: number): string {
  return `Question ${i}: why is $x_${i}^2$ positive?`;
}

function answer(i: number): string {
  return [
    `### Step ${i}`,
    "",
    `The sum $S_{${i}} = \\sum_{k=1}^{${i}} k^2$ grows like $\\frac{n^3}{3}$.`,
    "",
    "$$",
    `\\int_0^1 x^{${i}}\\,dx = \\frac{1}{${i + 1}}`,
    "$$",
    "",
    "| n | value |",
    "|---|---|",
    `| ${i} | ${i * i} |`,
    "",
    "```python",
    "def f(n):",
    "    return sum(k * k for k in range(1, n + 1))",
    "```",
    "",
    `- point ${i} with **bold** text`,
  ].join("\n");
}

type ChatEvent = { kind: string; text: string; details: string };

function conversation(title: string, turns: number): string {
  const events: ChatEvent[] = [];
  const event = (kind: string, text = "") => events.push({ kind, text, details: "" });
  for (let i = 1; i <= turns; i++) {
    event("user", question(i));
    const text = answer(i);
    for (let at = 0; at < text.length; at += kDeltaChars) event("text", text.slice(at, at + kDeltaChars));
    event("flush");
  }
  return JSON.stringify({ provider: kCustomAPI, session: "", title, cwd: "", events });
}

function fnv1a(s: string): number {
  let h = 0x811c9dc5;
  for (let i = 0; i < s.length; i++) h = Math.imul(h ^ s.charCodeAt(i), 16777619) >>> 0;
  return h;
}

async function chatResult<T>(client: ControlClient, script: string): Promise<T | undefined> {
  const [status, res] = await client.request(ControlCommand.TestAIChat, ["eval", script]);
  if (status !== 0) return undefined;
  return JSON.parse(String(res)) as T;
}

async function chatEvals(client: ControlClient): Promise<number> {
  const [status, res] = await client.request(ControlCommand.TestAIChat, ["eval-count"]);
  return status === 0 ? Number(res) : NaN;
}

function chatInput(frame: number): number {
  let input = 0;
  enumChildWindows(frame, (h) => {
    if (getClassName(h) !== "Edit" || !(getWindowLong(h, GWL_STYLE) & ES_MULTILINE)) return true;
    input = h;
    return false;
  });
  return input;
}

export async function testit(): Promise<void> {
  if (process.platform !== "win32" || USE_NG || APP_NAME !== "SolokPDF") return;
  const appdata = writeAppdata(
    "ai-chat-resume",
    "AIChatSidebarDx = 560\nRestoreSession = false\nCustomAI [\n BaseURL = http://127.0.0.1:9/v1\n Model = fixture\n]\n",
  );
  const store = join(appdata, "AIChatConversations");
  mkdirSync(store, { recursive: true });
  writeFileSync(join(store, `${kLong.id}.json`), conversation(kLong.title, kTurns));
  writeFileSync(join(store, `${kShort.id}.json`), conversation("Short\r\nconversation", 1));
  // files without "used" are ordered by modification time, newest first
  const old = new Date(2020, 0, 1);
  utimesSync(join(store, `${kLong.id}.json`), old, old);

  await withControlledSumatra(
    EXE,
    async (client, proc) => {
      const frame = await waitForTopWindow(proc.pid!, FRAME_CLASS);
      sendCommandSync(frame, cmdId("CmdAIChatWithCustomAPI"));
      const input = await pollUntil(() => chatInput(frame), Boolean, { error: "Chat input did not open" });
      const panel = getParentWindow(input);
      assert.equal(chatSessions(panel).selected, "New conversation");
      selectChatSession(panel, kShort.title);
      await pollUntil(
        () => chatResult<string>(client, "document.querySelector('.user .message-body')?.markdown"),
        (v) => v === question(1),
        { timeoutMs: kWebViewStartMs * SLOW_BUILD_FACTOR, error: "The short conversation did not open" },
      );
      assert.deepEqual(chatSessions(panel).items, [kShort.title, kLong.title]);

      const evals = await chatEvals(client);
      const started = performance.now();
      selectChatSession(panel, kLong.title);
      // hashes keep the reply small: the control pipe stalls on large results
      const shown = await pollUntil(
        () =>
          chatResult<{ users: number[]; answers: number[] }>(
            client,
            `(() => {
              const hash = (s) => { let h = 0x811c9dc5; for (const c of s ?? '') h = Math.imul(h ^ c.charCodeAt(0), 16777619) >>> 0; return h; };
              const of = (sel) => [...document.querySelectorAll(sel)].map(x => hash(x.markdown));
              return {users: of('.user .message-body'), answers: of('.assistant .message-body')};
            })()`,
          ),
        (v) => v?.answers.length === kTurns,
        { timeoutMs: 120000 * SLOW_BUILD_FACTOR, error: "The long conversation did not show every answer" },
      );
      console.log(`resumed ${kTurns} turns in ${Math.round(performance.now() - started)} ms`);
      const resumeEvals = (await chatEvals(client)) - evals;
      assert.ok(resumeEvals <= kMaxResumeEvals, `resuming took ${resumeEvals} WebView scripts`);
      const turns = Array.from({ length: kTurns }, (_, i) => i + 1);
      assert.deepEqual(
        shown!.users,
        turns.map((i) => fnv1a(question(i))),
      );
      assert.deepEqual(
        shown!.answers,
        turns.map((i) => fnv1a(answer(i))),
      );
      const math = await chatResult<number>(client, "document.querySelectorAll('.math-display .katex').length");
      assert.equal(math, kTurns, "display math was not typeset in every answer");
      const atEnd = await chatResult<boolean>(
        client,
        "(v => v.scrollHeight - v.clientHeight - v.scrollTop <= 1)(document.scrollingElement)",
      );
      assert.equal(atEnd, true, "the resumed conversation did not scroll to its end");
    },
    ["-appdata", appdata],
  );

  // saved again, a streamed answer is one event: user, text and flush per turn
  const saved = JSON.parse(readFileSync(join(store, `${kLong.id}.json`), "utf8")) as { events: ChatEvent[] };
  assert.equal(saved.events.length, 3 * kTurns);
  assert.equal(saved.events[1]?.text, answer(1));
}

if (import.meta.main) await runStandalone(testit);
