// Lint: wait for a control instead of looking it up once.
//
// `const x = findChildWindow(...); if (!x) throw` passes on a fast machine and
// fails on a slow CI runner, where the control appears a moment later. Wrap
// the lookup in pollUntil(...) instead.
//
// Run standalone: bun tests/lint-single-lookups.ts

import { readdirSync, readFileSync } from "node:fs";
import { join } from "node:path";

const LOOKUP = /^\s*(?:const|let)\s+(\w+)\s*=\s*(?:findChild\w*|findVisibleChild\w*|findWindow\w*)\(/;

export async function testit(): Promise<void> {
  const dir = import.meta.dir;
  const violations: string[] = [];
  for (const name of readdirSync(dir)) {
    if (!name.endsWith(".ts")) continue;
    const lines = readFileSync(join(dir, name), "utf-8").split("\n");
    lines.forEach((line, i) => {
      const m = LOOKUP.exec(line);
      if (!m) return;
      const next = lines[i + 1] ?? "";
      if (new RegExp(`^\\s*if \\(!${m[1]}\\)\\s*throw`).test(next)) {
        violations.push(`${name}:${i + 1}: ${line.trim()}`);
      }
    });
  }
  if (violations.length > 0) {
    throw new Error("single-shot control lookups found - wrap them in pollUntil(...):\n" + violations.join("\n"));
  }
  console.log("PASS: no single-shot control lookups in tests");
}

if (import.meta.main) {
  await testit();
}
