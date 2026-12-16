// Generates the SolokPDF manual's reference pages from the code, so they can't
// go stale: Keyboard-shortcuts.md from the default accelerator table and
// Commands.md from cmd/gen-commands.ts. tests/lint-manual.ts fails when they
// differ from what this writes.
//
// bun cmd/solok-gen-manual.ts          write the pages
// bun cmd/solok-gen-manual.ts -check   exit 1 if a page is stale
import { existsSync, readFileSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { commands } from "./gen-commands";

export const manualDir = join("docs", "solokpdf", "manual");
const kAcceleratorsCpp = join("src", "shared", "Accelerators.cpp");
const kAvailabilityCpp = join("src", "shared", "CommandAvailability.cpp");
const kCommandsCpp = join("src", "shared", "Commands.cpp");

// what the SolokPDF Windows build defines when it compiles Accelerators.cpp
const kBuildDefines: Record<string, boolean> = {
  SOLOKPDF_PDFIUM: true,
  SUMATRA_NG: false,
  OS_WIN: true,
  OS_DARWIN: false,
  OS_LINUX: false,
  OS_WASM: false,
};

// commands SolokPDF hides everywhere (CommandAvailability.cpp)
const kHiddenCmds = new Set([
  "CmdCheckUpdate",
  "CmdInstallPrereleaseUpdate",
  "CmdChangeLanguage",
  "CmdContributeTranslation",
  "CmdToggleEditPDF",
]);

const kKeyNames: Record<string, string> = {
  VK_UP: "Up",
  VK_DOWN: "Down",
  VK_LEFT: "Left",
  VK_RIGHT: "Right",
  VK_NEXT: "PageDown",
  VK_PRIOR: "PageUp",
  VK_HOME: "Home",
  VK_END: "End",
  VK_SPACE: "Space",
  VK_RETURN: "Enter",
  VK_BACK: "Backspace",
  VK_TAB: "Tab",
  VK_INSERT: "Insert",
  VK_DELETE: "Delete",
  VK_OEM_COMMA: ",",
  VK_OEM_PLUS: "+",
  VK_OEM_MINUS: "-",
  VK_ADD: "Numpad +",
  VK_SUBTRACT: "Numpad -",
  VK_OEM_4: "[",
  VK_OEM_6: "]",
};
// the shifted glyph Windows menus show instead of Shift + key
const kShiftedGlyphs: Record<string, string> = { VK_OEM_2: "?" };

type Accel = { keys: string; cmd: string };

// evaluates a preprocessor condition with kBuildDefines
function evalCondition(cond: string): boolean {
  const expr = cond
    .replace(/defined\s*\(\s*(\w+)\s*\)/g, (_, name) => String(kBuildDefines[name] ?? false))
    .replace(/\b[A-Z_][A-Z0-9_]*\b/g, (name) => {
      if (!(name in kBuildDefines)) throw new Error(`${kAcceleratorsCpp}: unknown macro ${name} in #if ${cond}`);
      return String(kBuildDefines[name]);
    });
  if (!/^[\s!&|()truefals]*$/.test(expr)) throw new Error(`${kAcceleratorsCpp}: can't evaluate #if ${cond}`);
  return Function(`return (${expr});`)() as boolean;
}

// the lines of a C array initializer the build compiles
function arrayLines(src: string, name: string): string[] {
  const start = src.indexOf(`${name}[] = {`);
  if (start < 0) throw new Error(`${name} not found`);
  const end = src.indexOf("\n};", start);
  const active: boolean[] = [];
  const out: string[] = [];
  for (const raw of src.slice(start, end).split("\n").slice(1)) {
    const line = raw.trim();
    const directive = /^#\s*(if|ifdef|ifndef|else|endif)\b\s*(.*)$/.exec(line);
    if (directive) {
      const [, kind, rest] = directive;
      if (kind === "if") active.push(evalCondition(rest));
      if (kind === "ifdef") active.push(evalCondition(`defined(${rest})`));
      if (kind === "ifndef") active.push(!evalCondition(`defined(${rest})`));
      if (kind === "else") active.push(!active.pop());
      if (kind === "endif") active.pop();
      continue;
    }
    if (active.every(Boolean)) out.push(line);
  }
  return out;
}

function formatKey(mods: string, key: string): string {
  const parts: string[] = [];
  const has = (m: string) => mods.includes(m);
  let name: string;
  if (key.startsWith("'")) {
    name = key.slice(1, -1).replace(/^\\/, "");
  } else if (kShiftedGlyphs[key] && has("kShift")) {
    return kShiftedGlyphs[key];
  } else if (/^VK_F\d+$/.test(key)) {
    name = key.slice(3);
  } else if (/^VK_NUMPAD\d$/.test(key)) {
    name = `Numpad ${key.slice(-1)}`;
  } else if (kKeyNames[key]) {
    name = kKeyNames[key];
  } else {
    throw new Error(`${kAcceleratorsCpp}: no name for key ${key}`);
  }
  if (has("kCtrl")) parts.push("Ctrl");
  if (has("kShift")) parts.push("Shift");
  if (has("kAlt")) parts.push("Alt");
  parts.push(name);
  return parts.join(" + ");
}

function parseAccelerators(name: string): Accel[] {
  const src = readFileSync(kAcceleratorsCpp, "utf8");
  const res: Accel[] = [];
  const re = /^\{\{([^,]+),\s*('(?:\\.|[^'])'|\w+)\},\s*(Cmd\w+)\},/;
  for (const line of arrayLines(src, name)) {
    if (!line || line.startsWith("//")) continue;
    const m = re.exec(line);
    if (!m) throw new Error(`${kAcceleratorsCpp}: can't parse ${name} line: ${line}`);
    res.push({ keys: formatKey(m[1], m[2]), cmd: m[3] });
  }
  return res;
}

function debugOnlyCmds(): Set<string> {
  const src = readFileSync(kAvailabilityCpp, "utf8");
  return new Set(arrayLines(src, "gCommandsDebugOnly").flatMap((l) => /^(Cmd\w+),/.exec(l)?.[1] ?? []));
}

// names SolokPDF gives commands instead of gen-commands.ts's (GetCommandDescription)
function solokDescriptions(): Map<string, string> {
  const src = readFileSync(kCommandsCpp, "utf8");
  const res = new Map<string, string>();
  const block = /#if defined\(SOLOKPDF_PDFIUM\)\n([\s\S]*?)#endif/.exec(
    src.slice(src.indexOf("Str GetCommandDescription(")),
  );
  for (const m of block?.[1].matchAll(/commandId == (Cmd\w+)\) \{\s*return TrN\("([^"]+)"\)/g) ?? []) {
    res.set(m[1], m[2]);
  }
  return res;
}

// command -> its default keys, in table order
function keysByCmd(accels: Accel[]): Map<string, string[]> {
  const res = new Map<string, string[]>();
  for (const a of accels) {
    const keys = res.get(a.cmd) ?? [];
    if (!keys.includes(a.keys)) keys.push(a.keys);
    res.set(a.cmd, keys);
  }
  return res;
}

function commandNames(): Map<string, string> {
  const overrides = solokDescriptions();
  const res = new Map<string, string>();
  for (let i = 0; i < commands.length; i += 2) {
    res.set(commands[i], overrides.get(commands[i]) ?? commands[i + 1]);
  }
  return res;
}

const kGeneratedNote = "<!-- Generated by cmd/solok-gen-manual.ts. Don't edit. -->";

function code(s: string): string {
  return s.includes("`") ? "`` " + s + " ``" : "`" + s + "`";
}

function shortcutsTable(byCmd: Map<string, string[]>, names: Map<string, string>): string[] {
  const rows = ["| Keys | Command | Command ID |", "| --- | --- | --- |"];
  for (const [cmd, keys] of byCmd) {
    const name = names.get(cmd);
    if (!name) throw new Error(`${cmd} is bound to a key but missing in cmd/gen-commands.ts`);
    rows.push(`| ${keys.map(code).join(", ")} | ${name.replace(/\|/g, "\\|")} | ${code(cmd)} |`);
  }
  return rows;
}

function genKeyboardShortcuts(): string {
  const names = commandNames();
  const builtIn = keysByCmd(parseAccelerators("gBuiltInAccelerators"));
  const vim = keysByCmd(parseAccelerators("gVimAccelerators"));
  return [
    "# Keyboard shortcuts",
    "",
    // after the title: the manual's renderer moves the title only from the first line
    kGeneratedNote,
    "",
    "The keys SolokPDF assigns by default. Change them under **Settings → Hotkeys**; see",
    "[Hotkeys and command palette](Hotkeys-and-command-palette.md).",
    "",
    "Press `F1` or `?` to show your current keys in the app.",
    "",
    "## Default keys",
    "",
    ...shortcutsTable(builtIn, names),
    "",
    "Note: `Shift + A` and `Shift + U` also select the new annotation.",
    "",
    "`F6` cycles focus through the document, sidebar, AI Chat, tabs and open Find.",
    "`Shift + F6` moves in reverse.",
    "",
    "## Vim keys",
    "",
    "With **Vim-style keyboard shortcuts** on (`VimKeys`), these keys take over. Mouse",
    "and menus are unchanged.",
    "",
    ...shortcutsTable(vim, names),
    "",
    "Vim mode also has key sequences such as `gg`, `zz` and `yy`; see",
    "[Hotkeys and command palette](Hotkeys-and-command-palette.md#use-vim-keys).",
    "",
  ].join("\n");
}

function csvField(s: string): string {
  return /[",]/.test(s) ? `"${s.replace(/"/g, '""')}"` : s;
}

function genCommands(): string {
  const names = commandNames();
  const keys = keysByCmd(parseAccelerators("gBuiltInAccelerators"));
  const debugOnly = debugOnlyCmds();
  const rows = ["Command ID,Keyboard shortcuts,Command Palette"];
  for (const [cmd, name] of names) {
    if (kHiddenCmds.has(cmd) || debugOnly.has(cmd)) continue;
    rows.push([cmd, (keys.get(cmd) ?? []).join(", "), name].map(csvField).join(","));
  }
  return [
    "# Commands",
    "",
    // after the title: the manual's renderer moves the title only from the first line
    kGeneratedNote,
    "",
    "Every command SolokPDF runs, with its default keys and its name in the",
    "[command palette](Hotkeys-and-command-palette.md). Use a command ID to bind a key",
    "or a toolbar button in the settings file (`Shortcuts`).",
    "",
    ":search:",
    "",
    "```commands",
    ...rows,
    "```",
    "",
  ].join("\n");
}

// page file name -> generated text
export function genManualPages(): Map<string, string> {
  return new Map([
    [join(manualDir, "Keyboard-shortcuts.md"), genKeyboardShortcuts()],
    [join(manualDir, "Commands.md"), genCommands()],
  ]);
}

// the generated pages that differ from what's on disk
export function staleManualPages(): string[] {
  const stale: string[] = [];
  for (const [path, text] of genManualPages()) {
    if (!existsSync(path) || readFileSync(path, "utf8") !== text) stale.push(path);
  }
  return stale;
}

if (import.meta.main) {
  if (process.argv.includes("-check")) {
    const stale = staleManualPages();
    if (stale.length) {
      console.error(`stale, run bun cmd/solok-gen-manual.ts: ${stale.join(", ")}`);
      process.exit(1);
    }
  } else {
    for (const [path, text] of genManualPages()) writeFileSync(path, text);
  }
}
