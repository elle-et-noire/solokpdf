// Lint: a window kept in a file-scope pointer goes in SingleWindow<T> (src/gui/win/WinGui.h).
//
// A raw "the open window" pointer kept naming a window whose delete was scheduled, so
// reopening right after closing focused the closing window and showed nothing (5ff876682c).
// SingleWindow empties itself when the delete is scheduled.

import { readdirSync, readFileSync } from "node:fs";
import { join, relative } from "node:path";
import { runStandalone } from "./util.ts";

// file:pointer -> why it may stay a raw pointer
const allowed: Record<string, string> = {
  "CommandPalette.cpp:gCommandPaletteWnd": "own delete path; a closing palette is deleted at once on reopen",
  "SumatraPDF.cpp:gManualBrowserWindow": "destroyed synchronously; the object is deleted on the next open",
  "Uninstaller.cpp:gWin": "the uninstaller's only window, never reopened",
  "testcode/TestTree.cpp:gTreeTestTarget": "test code",
  "tools/logview/logview.cpp:gWnd": "the tool's only window, never reopened",
};

const typeDecl = /^(?:struct|class)\s+(\w+)\s*(?:final\s*)?:\s*([^{;]+)\{/gm;
const filePointer = /^(?:static\s+)?(\w+)\s*\*\s*(\w+)\s*(?:=\s*nullptr\s*)?;/;

// WindowBase and every type derived from it, by name
function windowTypes(texts: string[]): Set<string> {
  const bases = new Map<string, string[]>();
  for (const text of texts) {
    for (const m of text.matchAll(typeDecl)) {
      const names = m[2]!.split(",").map((b) =>
        b
          .replace(/\b(?:public|private|protected|virtual)\b/g, "")
          .trim()
          .replace(/<.*$/, ""),
      );
      bases.set(m[1]!, names);
    }
  }
  const types = new Set(["WindowBase"]);
  for (let grew = true; grew; ) {
    grew = false;
    for (const [type, names] of bases) {
      if (types.has(type) || !names.some((b) => types.has(b))) continue;
      types.add(type);
      grew = true;
    }
  }
  return types;
}

export async function testit(): Promise<void> {
  const srcDir = join(import.meta.dir, "..", "src");
  const files = (readdirSync(srcDir, { recursive: true }) as string[])
    .filter((name) => /\.(?:cpp|h)$/.test(name))
    .map((name) => join(srcDir, name));
  const texts = new Map(files.map((path) => [path, readFileSync(path, "utf-8")]));
  const types = windowTypes([...texts.values()]);

  const violations: string[] = [];
  const used = new Set<string>();
  for (const [path, text] of texts) {
    const name = relative(srcDir, path).replaceAll("\\", "/");
    text.split("\n").forEach((line, i) => {
      const m = filePointer.exec(line);
      if (!m || !types.has(m[1]!)) return;
      const key = `${name}:${m[2]}`;
      if (key in allowed) {
        used.add(key);
        return;
      }
      violations.push(`src/${name}:${i + 1}: ${line.trim()}`);
    });
  }

  const stale = Object.keys(allowed).filter((key) => !used.has(key));
  if (stale.length) throw new Error(`lint-single-window: stale allowed entries: ${stale.join(", ")}`);
  if (violations.length) {
    throw new Error(`keep these windows in SingleWindow<T> (src/gui/win/WinGui.h):\n${violations.join("\n")}`);
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
