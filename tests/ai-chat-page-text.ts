// Page text past the old 32,000-byte cap: Codex gets every selected page in a
// text file; Custom AI gets it inline up to its budget and says what was cut.
import { copyFileSync, existsSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { addChatPdf, chatPdfRange, toggleChatPdfOption } from "./ai-chat-ui.ts";
import {
  buildCodexMock,
  chatEdit,
  evalChat,
  findChatPanel,
  waitChat,
  waitForAnswer,
  waitForChatIdle,
} from "./codex-provider.ts";
import { assemblePdf, cmdId, pollUntil, runStandalone, SETTINGS_FILE, tmpPath, USE_NG } from "./util.ts";
import { killAndWait, launchControlled, sendCommandSync } from "./win-automation.ts";
import { sendMessage, sendText, VK_RETURN, WM_KEYDOWN } from "./winapi.ts";

const kPages = 43;
const kLines = 60;

// about 4.8 KB of text a page, each line naming its page: "p7 line 12 ..."
function bigTextPdf(): Buffer {
  const objs = ["<< /Type /Catalog /Pages 2 0 R >>", "", "<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>"];
  const kids: string[] = [];
  const filler = "lorem ipsum dolor sit amet consectetur adipiscing elit sed do eiusmod";
  for (let page = 1; page <= kPages; page++) {
    const lines: string[] = [];
    for (let i = 1; i <= kLines; i++) lines.push(`(p${page} line ${i} ${filler}) Tj T*`);
    const content = `BT /F1 6 Tf 7 TL 20 780 Td ${lines.join(" ")} ET`;
    kids.push(`${objs.length + 1} 0 R`);
    objs.push(
      `<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] ` +
        `/Resources << /Font << /F1 3 0 R >> >> /Contents ${objs.length + 2} 0 R >>`,
    );
    objs.push(`<< /Length ${content.length} >>\nstream\n${content}\nendstream`);
  }
  objs[1] = `<< /Type /Pages /Kids [${kids.join(" ")}] /Count ${kPages} >>`;
  return Buffer.from(assemblePdf(objs), "latin1");
}

type Context = {
  documents: { textFile?: string; textPages?: number[] }[];
  pages: { page?: number; text?: string; source: string }[];
};

function readContext(prompt: string): Context {
  const json = prompt.split("\n").find((line) => line.startsWith('{"documents":'));
  if (!json) throw new Error("No PDF context in the prompt");
  return JSON.parse(json);
}

async function send(input: number, text: string): Promise<void> {
  sendText(input, text);
  sendMessage(input, WM_KEYDOWN, VK_RETURN, 0);
}

async function checkCodexFile(dir: string, pdf: string): Promise<void> {
  const root = mkdtempSync(join(dir, "codex-"));
  const bin = join(root, ".local", "bin");
  const appdata = join(root, "appdata");
  for (const d of [bin, appdata]) mkdirSync(d, { recursive: true });
  copyFileSync(join(dir, "codex.exe"), join(bin, "codex.exe"));
  writeFileSync(join(appdata, SETTINGS_FILE), "RestoreSession = false\nAIChatSidebarDx = 500\n");
  const trace = join(root, "native.jsonl");
  const hold = `${trace}.hold-files`;
  const keepJob = `${trace}.keep-job`;
  const env = { CODEX_HOME: root, SOLOKPDF_TEST_AI_HOME: root, SOLOKPDF_NATIVE_CHAT_TRACE: trace };
  const run = await launchControlled(["-appdata", appdata, pdf], { env });
  try {
    await run.client.waitForRenderIdle();
    sendCommandSync(run.frame, cmdId("CmdAIChatWithOpenAICodex"));
    const chat = await waitChat(run.client);
    const panel = await findChatPanel(run.frame);
    const input = chatEdit(panel, true);
    const contextFor = async (question: string, range: string, index: number) => {
      await addChatPdf(run.client, run.frame, panel, pdf);
      await toggleChatPdfOption(run.client, panel, 0, "text");
      sendText(await chatPdfRange(run.client, panel, 0), range);
      writeFileSync(hold, "");
      await send(input, question);
      const turn = await pollUntil(
        () =>
          existsSync(trace)
            ? readFileSync(trace, "utf8")
                .split("\n")
                .slice(0, -1)
                .filter(Boolean)
                .map((line) => JSON.parse(line))
                .filter((e) => e.method === "turn/start")[index]
            : undefined,
        Boolean,
      );
      return readContext(turn.params.input[0].text);
    };
    writeFileSync(keepJob, "");
    const context = await contextFor("Summarize the PDF", `1-${kPages}`, 0);
    const doc = context.documents[0]!;
    if (!doc.textFile || JSON.stringify(doc.textPages) !== `[1,${kPages}]`)
      throw new Error("Codex got no text file for every page: " + JSON.stringify(doc));
    if (context.pages.length !== kPages || context.pages.some((p, i) => p.text || p.page !== i + 1))
      throw new Error("Page entries must keep page numbers and leave the text to the file");
    const text = readFileSync(doc.textFile, "utf8");
    for (let page = 1; page <= kPages; page++) {
      if (!text.includes(`--- page ${page} ---\np${page} line 1 `) || !text.includes(`p${page} line ${kLines} `))
        throw new Error(`The text file lacks page ${page}`);
    }
    rmSync(hold);
    await waitForAnswer(chat, "native follow-up");
    await waitForChatIdle(chat);
    if (!existsSync(doc.textFile)) throw new Error("Text removed before the provider exited");
    const next = await contextFor("Summarize page two again", "2", 1);
    const nextText = next.documents[0]?.textFile;
    if (!nextText || dirname(nextText) === dirname(doc.textFile)) throw new Error("Two turns shared a text directory");
    if (readFileSync(doc.textFile, "utf8") !== text) throw new Error("Later turn changed an active text file");
    rmSync(keepJob);
    await pollUntil(
      () => existsSync(doc.textFile!),
      (exists) => !exists,
      { error: "First turn's text file leaked" },
    );
    if (!readFileSync(nextText, "utf8").includes("--- page 2 ---")) throw new Error("New turn lost its selected text");
    rmSync(hold);
    await waitForChatIdle(chat);
    await pollUntil(
      () => existsSync(nextText),
      (exists) => !exists,
      { error: "Second turn's text file leaked" },
    );
    const status = `Text of pages 1–${kPages} saved for the AI (big.txt).`;
    if (!(await evalChat<boolean>(chat, `document.body.innerText.includes(${JSON.stringify(status)})`)))
      throw new Error("Missing status: " + status);
  } finally {
    rmSync(hold, { force: true });
    rmSync(keepJob, { force: true });
    try {
      await run.client.quit();
    } finally {
      run.client.close();
      await killAndWait(run.proc);
    }
  }
}

export function serveChatFixture(answer: (req: Request) => Promise<string>) {
  return Bun.serve({
    hostname: "127.0.0.1",
    port: 0,
    async fetch(req) {
      const reply = JSON.stringify({ choices: [{ delta: { content: await answer(req) } }] });
      return new Response(`data: ${reply}\n\ndata: [DONE]\n\n`, { headers: { "content-type": "text/event-stream" } });
    },
  });
}

async function checkCustomCut(dir: string, pdf: string): Promise<void> {
  const prompts: string[] = [];
  const server = serveChatFixture(async (req) => {
    const { messages } = (await req.json()) as { messages: { content: string }[] };
    prompts.push(messages.at(-1)!.content);
    return "Custom answered";
  });
  const appdata = join(dir, "custom-appdata");
  mkdirSync(appdata, { recursive: true });
  writeFileSync(
    join(appdata, SETTINGS_FILE),
    `RestoreSession = false\nAIChatSidebarDx = 500\nCustomAI [\n BaseURL = http://127.0.0.1:${server.port}/v1\n Model = fixture\n IncludeCurrentPage = true\n]\n`,
  );
  const run = await launchControlled(["-appdata", appdata, pdf], {});
  try {
    await run.client.waitForRenderIdle();
    sendCommandSync(run.frame, cmdId("CmdAIChatWithCustomAPI"));
    const chat = await waitChat(run.client, "custom");
    const panel = await findChatPanel(run.frame);
    const input = chatEdit(panel, true);
    await addChatPdf(run.client, run.frame, panel, pdf);
    sendText(await chatPdfRange(run.client, panel, 0), `1-${kPages}`);
    await send(input, "Summarize the PDF");
    await waitForAnswer(chat, "Custom answered");
    await waitForChatIdle(chat);

    const pages = readContext(prompts[0]!).pages.filter((p) => p.text);
    const bytes = pages.reduce((n, p) => n + Buffer.byteLength(p.text!), 0);
    if (bytes <= 32000 || bytes > 128 * 1024) throw new Error(`Custom AI got ${bytes} bytes of text`);
    if (pages.length >= kPages) throw new Error("Every page fit; the PDF is too small to test the cut");
    // the last page sent is shortened; the message names the pages after it
    const shown = await evalChat<string>(chat, "document.body.innerText");
    const cut = new RegExp(`big\\.pdf: text omitted for pages (\\d+)–${kPages} because of the attachment size limit`);
    if (Number(cut.exec(shown)?.[1]) !== pages.length + 1) throw new Error("Missing or wrong cut message: " + shown);
  } finally {
    server.stop(true);
    try {
      await run.client.quit();
    } finally {
      run.client.close();
      await killAndWait(run.proc);
    }
  }
}

export async function testit(): Promise<void> {
  if (process.platform !== "win32" || USE_NG) return;
  const dir = tmpPath("ai-chat-page-text");
  rmSync(dir, { recursive: true, force: true });
  if (!buildCodexMock(dir)) return;
  const pdf = join(dir, "big.pdf");
  if (!existsSync(pdf)) writeFileSync(pdf, bigTextPdf());
  await checkCodexFile(dir, pdf);
  await checkCustomCut(dir, pdf);
}

if (import.meta.main) {
  await runStandalone(testit);
}
