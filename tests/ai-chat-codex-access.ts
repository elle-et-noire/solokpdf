// Codex's Sandbox, approval policy and Windows sandbox mode reach the CLI, and
// an approval request waits in the chat for Allow once, Deny (Esc) or Stop.
import { copyFileSync, existsSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import {
  buildCodexMock,
  chatEdit,
  clickChatStop,
  evalChat,
  findChatPanel,
  waitChat,
  waitForAnswer,
  waitForChatIdle,
} from "./codex-provider.ts";
import { cmdId, makeTopBottomPdf, pollUntil, runStandalone, SETTINGS_FILE, tmpPath, USE_NG } from "./util.ts";
import { activateTestFrame, killAndWait, launchControlled, sendCommandSync } from "./win-automation.ts";
import { getControlText, sendMessage, sendText, VK_ESCAPE, VK_RETURN, WM_KEYDOWN } from "./winapi.ts";

type Rpc = { id?: number | string; method?: string; params?: Record<string, unknown>; result?: unknown };

const settings =
  "RestoreSession = false\nAIChatSidebarDx = 500\nCodexBuild [\n Sandbox = 0\n Approval = on-request\n WindowsSandbox = unelevated\n]\n";

export async function testit(): Promise<void> {
  if (process.platform !== "win32" || USE_NG) return;
  const dir = tmpPath("ai-chat-codex-access");
  if (!buildCodexMock(dir)) return;
  const root = mkdtempSync(join(dir, "run-"));
  const bin = join(root, ".local", "bin");
  const appdata = join(root, "appdata");
  for (const d of [bin, appdata]) mkdirSync(d, { recursive: true });
  copyFileSync(join(dir, "codex.exe"), join(bin, "codex.exe"));
  writeFileSync(join(appdata, SETTINGS_FILE), settings);
  const pdf = join(root, "a.pdf");
  writeFileSync(pdf, makeTopBottomPdf(1));
  const trace = join(root, "native.jsonl");
  const env = { CODEX_HOME: root, SOLOKPDF_TEST_AI_HOME: root, SOLOKPDF_NATIVE_CHAT_TRACE: trace };
  const rpc = (): Rpc[] =>
    existsSync(trace)
      ? readFileSync(trace, "utf8")
          .split("\n")
          .filter(Boolean)
          .map((line) => JSON.parse(line))
      : [];
  const answers = () => rpc().filter((e) => e.result !== undefined);

  const run = await launchControlled(["-appdata", appdata, pdf], { env });
  try {
    await run.client.waitForRenderIdle();
    await activateTestFrame(run.client);
    sendCommandSync(run.frame, cmdId("CmdAIChatWithOpenAICodex"));
    const chat = await waitChat(run.client);
    const panel = await findChatPanel(run.frame);
    const input = chatEdit(panel, true);
    const send = (text: string) => {
      sendText(input, text);
      sendMessage(input, WM_KEYDOWN, VK_RETURN, 0);
    };
    const waitCard = (text: string) =>
      pollUntil(
        () => evalChat<string>(chat, "document.querySelector('.approval:not(.resolved)')?.textContent ?? ''"),
        (shown) => shown.includes(text),
        { error: `No approval card with ${text}` },
      );

    // Allow once answers the numeric request id with accept
    send("needs approval");
    await waitCard("type probe.txt");
    await evalChat(chat, "(document.querySelector('.approval button.allow').click(), true)");
    await waitForAnswer(chat, "approval accepted");
    await waitForChatIdle(chat);
    const started = rpc().find((e) => e.method === "thread/start")?.params ?? {};
    if (started.sandbox !== "read-only" || started.approvalPolicy !== "on-request")
      throw new Error("thread/start lacks the chosen Sandbox or approval policy: " + JSON.stringify(started));
    if (started.approvalsReviewer !== "user") throw new Error("Approval requests must come to the chat");
    const allowed = answers()[0] as { id: unknown; result: { decision?: string } };
    if (allowed?.id !== 0 || allowed.result.decision !== "accept") throw new Error("Allow: " + JSON.stringify(allowed));

    // Esc denies; a permissions request echoes its string id and grants nothing
    send("needs access");
    await waitCard("read: C:\\probe\\a.pdf");
    sendMessage(input, WM_KEYDOWN, VK_ESCAPE, 0);
    await waitForAnswer(chat, "approval refused");
    await waitForChatIdle(chat);
    const denied = answers()[1] as { id: unknown; result: { permissions?: object; scope?: string } };
    if (denied?.id !== "p-1" || JSON.stringify(denied.result.permissions) !== "{}" || denied.result.scope !== "turn")
      throw new Error("Deny: " + JSON.stringify(denied));

    // Stop cancels the waiting request and interrupts the turn
    send("needs approval");
    await waitCard("type probe.txt");
    await clickChatStop(run.client, input);
    await pollUntil(() => rpc().some((e) => e.method === "turn/interrupt"), Boolean, {
      error: "Stop sent no interrupt",
    });
    await waitForChatIdle(chat);
    const cancelled = answers()[2] as { result: { decision?: string } };
    if (cancelled?.result.decision !== "cancel") throw new Error("Stop: " + JSON.stringify(cancelled));
    const outcomes = await evalChat<string[]>(
      chat,
      "[...document.querySelectorAll('.approval .approval-actions')].map((e) => e.textContent)",
    );
    if (outcomes.join("|") !== "Allowed once|Denied|Cancelled") throw new Error("Card outcomes: " + outcomes);
    const sandboxMode = 'windows.sandbox=\\"unelevated\\"';
    if (!readFileSync(trace + ".cmd", "utf8").includes(sandboxMode)) throw new Error("app-server lacks " + sandboxMode);

    const turns = rpc().filter((e) => e.method === "turn/start").length;
    writeFileSync(trace + ".never", "");
    send("check server approval");
    await waitForAnswer(chat, "Codex did not confirm Ask on request");
    await waitForChatIdle(chat);
    if (rpc().filter((e) => e.method === "turn/start").length !== turns)
      throw new Error("The question was sent with an unconfirmed approval policy");

    // If the app-server stops responding, preserve the approval choice and the draft.
    writeFileSync(trace + ".exec", "");
    send("check exec flags");
    await waitForAnswer(chat, "Ask on request requires it");
    await waitForChatIdle(chat);
    const command = readFileSync(trace + ".cmd", "utf8");
    if (command.includes(" exec ")) throw new Error("An unavailable app-server changed the approval policy");
    if (getControlText(input) !== "check exec flags") throw new Error("The question is missing from the draft");
  } finally {
    try {
      await run.client.quit();
    } finally {
      run.client.close();
      await killAndWait(run.proc);
    }
  }
  rmSync(root, { recursive: true, force: true });
}

if (import.meta.main) {
  await runStandalone(testit);
}
