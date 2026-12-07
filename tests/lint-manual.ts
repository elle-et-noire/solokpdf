// Lint: the embedded SolokPDF manual (docs/solokpdf/manual, ADR-045) has no
// broken links and its generated pages match the code.
//
// - every link between manual pages names an existing page and heading
// - every manual page the app opens (LaunchDocumentation, docUri, Help/ tips,
//   About) resolves through gSolokManualPages to an existing page and heading
// - Keyboard-shortcuts.md and Commands.md equal what cmd/solok-gen-manual.ts writes
//
// Run standalone: bun tests/lint-manual.ts

import { existsSync, readdirSync, readFileSync } from "node:fs";
import { join, relative } from "node:path";
import { manualDir, staleManualPages } from "../cmd/solok-gen-manual.ts";
const ROOT = join(import.meta.dir, "..");
const kCommonCpp = join("src", "shared", "SumatraPDFCommon.cpp");
const kDefaultDocURI = "/SumatraPDF-documentation";

// how the manual's renderer (docs/gen_docs.render.js) names heading anchors
function slugify(text: string): string {
  return text
    .toLowerCase()
    .replace(/[^\w -]/g, "")
    .replace(/ /g, "-");
}

function withoutCode(text: string): string {
  return text.replace(/```[\s\S]*?```/g, "").replace(/`[^`\n]*`/g, "");
}

// page name (no .md) -> its heading anchors
function manualAnchors(): Map<string, Set<string>> {
  const res = new Map<string, Set<string>>();
  for (const file of readdirSync(join(ROOT, manualDir))) {
    if (!file.endsWith(".md")) continue;
    const text = withoutCode(readFileSync(join(ROOT, manualDir, file), "utf8"));
    const anchors = [...text.matchAll(/^#{1,6} (.+)$/gm)].map((m) => slugify(m[1].trim()));
    res.set(file.slice(0, -3), new Set(anchors));
  }
  return res;
}

// "Reading#zoom-in-and-out" -> an error, or "" when page and anchor exist
function checkTarget(pages: Map<string, Set<string>>, target: string): string {
  const [page, anchor] = target.split("#");
  const anchors = pages.get(page);
  if (!anchors) return `no page ${page}.md`;
  if (anchor && !anchors.has(anchor)) return `no heading #${anchor} in ${page}.md`;
  return "";
}

function checkManualLinks(pages: Map<string, Set<string>>, errors: string[]): void {
  for (const page of pages.keys()) {
    const text = withoutCode(readFileSync(join(ROOT, manualDir, `${page}.md`), "utf8"));
    for (const m of text.matchAll(/\]\(([^)\s]+)\)/g)) {
      const href = m[1];
      if (/^(https?|mailto):/.test(href)) continue;
      const target = href.startsWith("#") ? page + href : href.replace(/\.md(?=#|$)/, "");
      if (!href.startsWith("#") && !/\.md(#|$)/.test(href)) {
        errors.push(`${page}.md: link ${href} is not a manual page`);
        continue;
      }
      const err = checkTarget(pages, target);
      if (err) errors.push(`${page}.md: link ${href}: ${err}`);
    }
  }
}

// gSolokManualPages: upstream page (or page#anchor) -> SolokPDF page
function parseManualMap(src: string): [string, string][] {
  const start = src.indexOf("gSolokManualPages[] = {");
  if (start < 0) throw new Error(`${kCommonCpp}: gSolokManualPages not found`);
  const body = src.slice(start, src.indexOf("};", start));
  const res = [...body.matchAll(/\{StrL\("([^"]+)"\), StrL\("([^"]+)"\)\}/g)].map((m): [string, string] => [
    m[1],
    m[2],
  ]);
  if (res.length < 10) throw new Error(`${kCommonCpp}: only ${res.length} gSolokManualPages entries`);
  return res;
}

// mirrors SolokManualDocURITemp in SumatraPDFCommon.cpp
function resolveDocURI(map: [string, string][], docURI: string): string {
  const uri = (docURI || kDefaultDocURI).replace(/^\//, "");
  const hash = uri.indexOf("#");
  const page = hash < 0 ? uri : uri.slice(0, hash);
  const fragment = hash < 0 ? "" : uri.slice(hash);
  for (const [from, to] of map) {
    if (from !== uri && from !== page) continue;
    return to.includes("#") ? to : to + fragment;
  }
  return uri;
}

function sourceFiles(dir: string): string[] {
  const res: string[] = [];
  for (const e of readdirSync(dir, { withFileTypes: true })) {
    const path = join(dir, e.name);
    if (e.isDirectory() && e.name !== "tests") res.push(...sourceFiles(path));
    else if (/\.(cpp|h)$/.test(e.name)) res.push(path);
  }
  return res;
}

// the manual pages the app opens, as "file: docURI"
function appDocURIs(): [string, string][] {
  const patterns = [
    /LaunchDocumentation\(StrL\("([^"]+)"\)\)/g,
    /docUri = StrL\("([^"]+)"\)/g,
    /HelpDocUri\[\] = "([^"]+)"/g,
    /\]\(Help\/([^)\s]+)\)/g,
    /kManualDefaultDocURI = "([^"]+)"/g,
    /kSolokManualUrl "([^"]+)\.md(#[^"]*)?"/g,
  ];
  const res: [string, string][] = [];
  for (const path of sourceFiles(join(ROOT, "src"))) {
    const text = readFileSync(path, "utf8");
    for (const re of patterns) {
      for (const m of text.matchAll(re)) res.push([relative(ROOT, path), m[1] + (m[2] ?? "")]);
    }
  }
  return res;
}

export async function testit(): Promise<void> {
  const errors: string[] = [];
  const pages = manualAnchors();
  checkManualLinks(pages, errors);

  const map = parseManualMap(readFileSync(join(ROOT, kCommonCpp), "utf8"));
  for (const [from, to] of map) {
    const err = checkTarget(pages, to);
    if (err) errors.push(`${kCommonCpp}: ${from} -> ${to}: ${err}`);
  }
  const uris = appDocURIs();
  if (uris.length < 20) errors.push(`found only ${uris.length} manual links in src/`);
  for (const [file, uri] of uris) {
    const target = resolveDocURI(map, uri);
    const err = checkTarget(pages, target);
    if (err) errors.push(`${file}: ${uri} -> ${target}: ${err}`);
  }

  const cwd = process.cwd();
  process.chdir(ROOT);
  try {
    for (const path of staleManualPages()) {
      errors.push(`${path} is stale: run bun cmd/solok-gen-manual.ts`);
    }
  } finally {
    process.chdir(cwd);
  }

  if (!existsSync(join(ROOT, manualDir, "SolokPDF-documentation.md"))) errors.push("manual index missing");
  if (errors.length) throw new Error("manual lint failed:\n" + errors.join("\n"));
  console.log(`PASS: ${pages.size} manual pages, ${uris.length} app links`);
}

if (import.meta.main) {
  // pure static lint - no app build needed
  try {
    await testit();
  } catch (e) {
    console.error(`❌ ${(e as Error)?.message ?? e}`);
    process.exit(1);
  }
}
