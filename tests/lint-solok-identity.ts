// Product names and recovery links in the Windows reader. Run with bun tests/lint-solok-identity.ts.
import { readdirSync, readFileSync } from "node:fs";
import { join, relative } from "node:path";

const root = join(import.meta.dir, "..");
const manual = "docs/solokpdf/manual";
const upstreamLink =
  /github\.com\/sumatrapdfreader\/sumatrapdf\b|sumatrapdfreader\.org\/(?:settings\/|download-free-pdf-viewer|prerelease|docs\/(?:Failed-to-load|Corrupted-installation|Submit-crash-report|Installation))/i;
const buildCommand = /\bbun(?:\.exe)?\s+(?:run\s+)?(?:\.\\|\.\/)?cmd[\\/](?:solok-)?build\.ts\b/i;

// Only exempt the specific attribution, compatibility name or protocol token in its own file.
const reviewed: Record<string, RegExp> = {
  "cmd/gen-settings.ts": /apptranslator\.org\/app\/SumatraPDF/g,
  "src/HomePage.cpp": /based on SumatraPDF |SumatraPDF website/g,
  "src/SumatraPDF.cpp": /\/SumatraPDF-documentation|SumatraPDF-image-%d-%d\.png/g,
  "src/SumatraPDF.h": /Contribute-to-SumatraPDF/g,
  "src/SumatraPDF.rc": /SumatraPDF\.exe\.manifest/g,
  "src/SumatraPDFWebDialog.cpp": /^SumatraPDF-web$/,
  "src/UpdateCheck.cpp": /^SumatraPDF\.exe$/,
  "src/shared/GoogleLens.cpp": /SumatraPDF-Lens-%d\.html/g,
  "src/shared/HangDetector.cpp": /^SumatraPDF hang detector$/,
  "src/shared/HomePageCommon.cpp": /\(SumatraPDF v%s\)/g,
  "src/shared/PngOptimizer.cpp": /SumatraPDF zopfli/g,
  "src/shared/SelectionHandlers.cpp": /SumatraPDF-(?:selection-%d%s|post-%d\.html)/g,
  "src/shared/SumatraPDFCommon.cpp": /^SumatraPDF-documentation$/,
  "src/shared/SumatraPDFCommon.h": /^\/SumatraPDF-documentation$/,
  "src/shared/UpdateCheckCommon.cpp": /^\[?SumatraPDF\]?$/,
};

// Unknown conditions (including Debug vs Release) leave both paths open for review.
function forkCondition(expr: string): boolean | undefined {
  const condition = expr
    .split("//")[0]
    .replace(/\s/g, "")
    .replace(/defined\((\w+)\)/g, "$1");
  switch (condition) {
    case "SOLOKPDF_PDFIUM":
    case "SOLOKPDF_PDFIUM&&!SUMATRA_NG":
    case "SOLOKPDF_PDFIUM||SOLOKPDF_SHELL":
      return true;
    case "0":
    case "SUMATRA_NG":
    case "!SOLOKPDF_PDFIUM":
    case "!SOLOKPDF_PDFIUM||SUMATRA_NG":
      return false;
  }
}

// Consume comments and includes before looking for quoted and raw C++ strings.
const token =
  /\/\/[^\n]*|\/\*[\s\S]*?\*\/|^[ \t]*#\s*(if|ifdef|ifndef|elif|else|endif|include)\b([^\n]*)|'(?:\\.|[^'\\\n])'|R"(\w*)\([\s\S]*?\)\3"|"(?:\\[\s\S]|[^"\\\n])*"|\x60[^\x60\n]*\x60/gm;
function* literals(text: string) {
  const stack: { skip: boolean; taken: boolean }[] = [];
  for (const m of text.matchAll(token)) {
    const [raw, op, expr, delimiter] = m;
    if (op === "include") continue;
    if (op === "endif") {
      stack.pop();
      continue;
    }
    if (op) {
      const taken = (op === "else" || op === "elif") && stack.pop()?.taken === true;
      let yes = forkCondition(expr);
      if (op === "ifndef" && yes !== undefined) yes = !yes;
      stack.push({ skip: taken || yes === false, taken: taken || yes === true });
      continue;
    }
    if (stack.some((s) => s.skip)) continue;
    if (raw.startsWith('"') || raw.startsWith("\x60")) yield { offset: m.index, value: raw.slice(1, -1) };
    if (delimiter !== undefined)
      yield { offset: m.index, value: raw.slice(delimiter.length + 3, -delimiter.length - 2) };
  }
}

function problem(file: string, value: string): string {
  if (buildCommand.test(value)) return "Give users recovery steps for their SolokPDF package";
  if (upstreamLink.test(value)) {
    if (
      file === "src/UpdateCheck.cpp" &&
      /^https:\/\/www\.sumatrapdfreader\.org\/(download-free-pdf-viewer|prerelease)$/.test(value)
    )
      return "";
    return "Check the SolokPDF documentation or repository link";
  }
  // Handwritten pages also cover attribution and running both readers side by side.
  if (file.startsWith(manual + "/") && !file.endsWith("/Commands.md") && !file.endsWith("/Keyboard-shortcuts.md"))
    return "";
  if ((file === "cmd/gen-commands.ts" || file === "src/shared/Commands.cpp") && value === "Help: SumatraPDF Website")
    return ""; // overridden in GetCommandDescription
  const allowed = reviewed[file];
  const name = value.replace(/\\[nrt0]/g, " ").replace(/SumatraPDF Web\b/g, "");
  if (/\bSumatraPDF\b/.test(allowed ? name.replace(allowed, "") : name))
    return "Use the build's app name or review this upstream reference";
  return "";
}

function* sources() {
  yield "cmd/gen-commands.ts";
  yield "cmd/gen-settings.ts";
  yield "cmd/helper/solok-portable.ts";
  for (const name of readdirSync(join(root, manual))) {
    if (name.endsWith(".md")) yield manual + "/" + name;
  }
  for (const entry of readdirSync(join(root, "src"), { recursive: true, withFileTypes: true })) {
    if (!entry.isFile() || !/\.(cpp|h|rc)$/.test(entry.name)) continue;
    const file = relative(root, join(entry.parentPath, entry.name)).replaceAll("\\", "/");
    if (!/\/(tests|tools)\/|\/TestPlugin\.cpp$/.test(file)) yield file;
  }
}

function* references(file: string, src: string) {
  if (file.endsWith(".md")) {
    for (const m of src.matchAll(/[^\r\n]+/g)) yield { offset: m.index, value: m[0] };
  } else if (file === "cmd/helper/solok-portable.ts") {
    // The README template is separate from upstream build output names.
    for (const m of src.matchAll(/return\s+\x60([^\x60]+)\x60/g)) yield { offset: m.index, value: m[1] };
  } else {
    yield* literals(src);
  }
}

function checkLaunchers(errors: string[]) {
  function check(file: string, pattern: RegExp, reason: string) {
    const src = readFileSync(join(root, file), "utf8");
    for (const m of src.matchAll(pattern)) {
      const line = src.slice(0, m.index).split("\n").length;
      errors.push(file + ":" + line + ": " + reason + " — " + m[0]);
    }
  }
  for (const file of [
    ".vscode/launch.json",
    ".vscode/tasks.json",
    "cmd/solok-build.ts",
    "cmd/helper/solok-portable.ts",
  ]) {
    check(file, /\bSumatraPDF(?:-dll|-static)?\.(?:exe|pdb)\b/gi, "Use the SolokPDF build output");
  }
  check(".vscode/tasks.json", /\bSumatraPDF(?:-dll)?\.(?:slnx?|vcxproj)\b/gi, "Use cmd/solok-build.ts");

  // A test must never terminate another reader instance, even with a computed executable name.
  for (const entry of readdirSync(join(root, "tests"), { recursive: true, withFileTypes: true })) {
    if (!entry.isFile() || !entry.name.endsWith(".ts")) continue;
    const file = relative(root, join(entry.parentPath, entry.name)).replaceAll("\\", "/");
    check(
      file,
      /\bkillProcessesNamed\s*\(|\btaskkill\b[^\r\n]*\/im\b|\bStop-Process\s+-Name\b/gi,
      "Stop only the process launched by the test",
    );
  }
}

export async function testit(): Promise<void> {
  const errors: string[] = [];
  checkLaunchers(errors);
  for (const file of sources()) {
    const src = readFileSync(join(root, file), "utf8");
    if (!/SumatraPDF|sumatrapdfreader|bun\b/i.test(src)) continue;
    for (const { offset, value } of references(file, src)) {
      const reason = problem(file, value);
      if (!reason) continue;
      const prefix = src.slice(src.lastIndexOf("\n", offset) + 1, offset);
      // Legacy profile cleanup and the upstream-only settings help constant.
      if (file === "src/SumatraPDF.cpp" && value === "SumatraPDF" && prefix.includes("path::JoinTemp(local,")) continue;
      if (file === "src/shared/AdvancedSettingsDialogCommon.h" && prefix.includes("kSettingsDocsUrl =")) continue;
      const line = src.slice(0, offset).split("\n").length;
      errors.push(file + ":" + line + ": " + reason + " — " + value.trim().replace(/\s+/g, " ").slice(0, 160));
    }
  }
  if (errors.length) throw new Error(errors.sort().join("\n"));
  console.log("PASS: SolokPDF product references");
}

if (import.meta.main) {
  try {
    await testit();
  } catch (e) {
    console.error((e as Error).message);
    process.exit(1);
  }
}
