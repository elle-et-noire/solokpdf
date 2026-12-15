// Theme drafts stay local until Apply. Versioned files reject invalid values,
// preserve both groups, and let the reader apply either group independently.
import { readFileSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { ControlCommand, type ControlClient } from "./control.ts";
import { APP_NAME, pollUntil, ROOT, runStandalone, SETTINGS_FILE, writeAppdata } from "./util.ts";
import { clickAt, killAndWait, launchControlled, waitToolWindow } from "./win-automation.ts";
import {
  captureWindowPixels,
  enumChildWindows,
  getClassName,
  getControlText,
  isWindowVisible,
  sendMessage,
  sendText,
  WM_CLOSE,
} from "./winapi.ts";

const kName = "Reading palette";
const kBackground = "#253849";
const kBundle = {
  Version: 1,
  Colors: {
    Name: "Light",
    TextColor: "#eeeeee",
    BackgroundColor: kBackground,
    AccentColor: "#62b5ef",
    SearchMatchColor: "#8055ffaa",
  },
  Display: {
    UIFontName: "",
    UIFontSize: 18,
    ChatLineSpacing: 1.8,
    CompactReaderLists: true,
    CompactAnnotationCards: true,
  },
};

function child(hwnd: number, cls: string, text: string): number {
  let result = 0;
  enumChildWindows(hwnd, (candidate) => {
    if (getClassName(candidate) === cls && getControlText(candidate) === text) {
      result = candidate;
      return false;
    }
    return true;
  });
  if (!result) throw new Error(`Theme editor control "${text}" is missing`);
  return result;
}

async function openEditor(client: ControlClient, pid: number): Promise<number> {
  await client.request(ControlCommand.TestInvokeCommand, ["CmdAdvancedSettings"]);
  if (!(await waitToolWindow(client, pid, "settings", { title: "Settings" }))) throw new Error("Settings did not open");
  const [, info] = await client.request(ControlCommand.TestAdvSettingsRows, ["activate=Themes"]);
  const editor = await waitToolWindow(client, pid, "theme-editor", { title: "Theme Editor" });
  if (!editor) throw new Error(`Theme editor did not open: ${info}`);
  return editor;
}

async function click(client: ControlClient, editor: number, label: string): Promise<void> {
  const button = (await client.virtTree()).find((n) => n.hwnd === editor && n.text === label);
  if (!button) throw new Error(`Theme editor button "${label}" is missing`);
  const { x, y, dx, dy } = button.rect;
  await clickAt(editor, x + Math.floor(dx / 2), y + Math.floor(dy / 2), 0, 0, client);
}

async function chooseFile(client: ControlClient, editor: number, label: string, path: string): Promise<void> {
  await client.request(ControlCommand.TestSaveFileName, [path]);
  await click(client, editor, label);
}

async function waitMessage(client: ControlClient, editor: number, message: string): Promise<void> {
  await pollUntil(
    async () => (await client.virtTree()).filter((n) => n.hwnd === editor).map((n) => n.text),
    (texts) => texts.some((s) => s.includes(message)),
    { error: (texts) => `Expected "${message}" in the theme editor. Visible text: ${texts.join(" | ")}` },
  );
}

async function savedTheme(client: ControlClient): Promise<string> {
  return String((await client.request(ControlCommand.TestAdvSettingsRows, ["value=Theme"]))[1]).trim();
}

export async function testit(): Promise<void> {
  if (APP_NAME !== "SolokPDF") return;
  const appdata = writeAppdata(
    "theme-editor",
    "UiLanguage = en\nTheme = Light\nRestoreSession = false\nCheckForUpdates = false\nUIFontSize = 14\nAIChat [\n LineSpacing = 1.25\n]\n",
  );
  const settings = () => readFileSync(join(appdata, SETTINGS_FILE), "utf8");
  const invalid = join(appdata, "invalid.soloktheme");
  const newer = join(appdata, "newer.soloktheme");
  const imported = join(appdata, "import.soloktheme");
  const exported = join(appdata, "export.soloktheme");
  writeFileSync(invalid, JSON.stringify({ ...kBundle, Display: { ...kBundle.Display, ChatLineSpacing: 12 } }));
  writeFileSync(newer, JSON.stringify({ ...kBundle, Version: 9 }));
  writeFileSync(imported, JSON.stringify(kBundle));
  const { proc, client } = await launchControlled(["-appdata", appdata, join(ROOT, "tests", "issue-1189.pdf")], {
    saveSettings: true,
  });
  try {
    await client.waitForRenderIdle();
    let editor = await openEditor(client, proc.pid!);
    const sample = (await client.virtTree()).find((node) => node.hwnd === editor && node.kind === "virtThemeSample");
    if (!sample) throw new Error("The theme preview is missing");
    // The page surround starts just to the right of the Outline column.
    const pixelX = sample.rect.x + Math.floor(sample.rect.dx / 3) + 2;
    const pixelY = sample.rect.y + Math.floor(sample.rect.dy / 2);
    const readSample = () => {
      const image = captureWindowPixels(editor);
      if (!image || pixelX >= image.w || pixelY >= image.h) return "";
      const offset = (pixelY * image.w + pixelX) * 4;
      return [2, 1, 0].map((channel) => image.data[offset + channel]!.toString(16).padStart(2, "0")).join("");
    };
    // Light uses white for the canvas. The text and accent use different colors.
    sendText(child(editor, "Edit", "#ffffff"), kBackground);
    await pollUntil(readSample, (color) => color === kBackground.slice(1), {
      error: (color) => `The theme sample did not repaint: #${color}`,
    });
    if ((await savedTheme(client)) !== "Theme=Light") throw new Error("Preview changed the selected theme");
    sendMessage(editor, WM_CLOSE, 0, 0);
    await pollUntil(() => !isWindowVisible(editor), Boolean);
    if (settings().includes(kBackground)) throw new Error("Closing the preview saved the sample colors");

    editor = await openEditor(client, proc.pid!);
    await chooseFile(client, editor, "Import...", invalid);
    await waitMessage(client, editor, "missing or invalid values");
    await chooseFile(client, editor, "Import...", newer);
    await waitMessage(client, editor, "version of the theme file is unsupported");
    child(editor, "Edit", "Light Copy");
    await chooseFile(client, editor, "Import...", imported);
    await waitMessage(client, editor, "already exists");
    await click(client, editor, "Apply");
    await waitMessage(client, editor, "Choose another name");
    if ((await savedTheme(client)) !== "Theme=Light") throw new Error("Import overwrote an existing theme");

    sendText(child(editor, "Edit", "Light"), kName);
    await chooseFile(client, editor, "Export...", exported);
    const exchange = JSON.parse(readFileSync(exported, "utf8"));
    if (
      exchange.Version !== 1 ||
      exchange.Colors.Name !== kName ||
      exchange.Colors.BackgroundColor !== kBackground ||
      exchange.Colors.SearchMatchColor !== "#8055ffaa" ||
      exchange.Display.UIFontSize !== 18 ||
      exchange.Display.ChatLineSpacing !== 1.8
    ) {
      throw new Error(`Export lost draft values: ${JSON.stringify(exchange)}`);
    }
    await click(client, editor, "Apply");
    await pollUntil(settings, (s) => s.includes(`Theme = ${kName}`));
    if (!settings().includes("UIFontSize = 14") || !settings().includes("LineSpacing = 1.25")) {
      throw new Error("Applying theme colors changed the display preferences");
    }
    await pollUntil(() => !isWindowVisible(editor), Boolean);

    editor = await openEditor(client, proc.pid!);
    await chooseFile(client, editor, "Import...", exported);
    await waitMessage(client, editor, "already exists");
    const BM_CLICK = 0x00f5;
    sendMessage(child(editor, "Button", "Apply Theme Colors"), BM_CLICK, 0, 0);
    sendMessage(child(editor, "Button", "Apply Display Settings"), BM_CLICK, 0, 0);
    await click(client, editor, "Apply");
    const both = await pollUntil(settings, (s) => s.includes("UIFontSize = 18") && s.includes("LineSpacing = 1.8"));
    for (const value of [`Theme = ${kName}`, "CompactReaderLists = true", "CompactAnnotationCards = true"]) {
      if (!both.includes(value)) throw new Error(`Applying display preferences lost ${value}`);
    }
    await pollUntil(() => !isWindowVisible(editor), Boolean);
  } finally {
    await client.quit().catch(() => {});
    client.close();
    await killAndWait(proc);
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
