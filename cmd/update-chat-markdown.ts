// Refresh the offline Markdown extensions bundled with the chat page.
import { mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";

const packages = [
  ["katex", "0.19.1", "LICENSE"],
  ["markdown-it-cjk-friendly", "3.0.0", "LICENSE"],
  ["get-east-asian-width", "1.4.0", "license"],
  ["@mdit/plugin-tex", "0.22.2", "LICENSE"],
  ["markdown-it", "14.1.0", "LICENSE"],
] as const;

const tmp = mkdtempSync(join(tmpdir(), "chat-markdown-"));
const out = join(import.meta.dir, "../ext");
try {
  const args = packages.map(([name, version]) => `${name}@${version}`);
  const npm = Bun.spawnSync(["npm", "install", "--ignore-scripts", "--no-audit", "--no-fund", ...args], {
    cwd: tmp,
    stdout: "inherit",
    stderr: "inherit",
  });
  if (npm.exitCode !== 0) throw new Error("npm install failed");

  const entry = join(tmp, "entry.js");
  writeFileSync(
    entry,
    `import cjk from 'markdown-it-cjk-friendly';
import { tex } from '@mdit/plugin-tex';
import katex from 'katex';
globalThis.chatMarkdown = { cjk, tex, katex };
`,
  );
  const bundle = await Bun.build({ entrypoints: [entry], minify: true, format: "iife", target: "browser" });
  if (!bundle.success) throw new AggregateError(bundle.logs, "Chat Markdown bundle failed");
  const modules = join(tmp, "node_modules");
  const licenses = packages.map(([name, version, file]) => {
    const license = readFileSync(join(modules, name, file), "utf-8").trim();
    return `${name} ${version}\n${license}`;
  });
  const notice = `/*!\n${licenses.join("\n\n")}\n*/\n`;
  writeFileSync(join(out, "chat-markdown.min.js"), notice + (await bundle.outputs[0]!.text()));

  // The browser only needs WOFF2. Data URLs keep the stylesheet portable.
  const dist = join(modules, "katex/dist");
  const css = readFileSync(join(dist, "katex.min.css"), "utf-8").replaceAll(
    /url\((fonts\/[^)]+\.woff2)\) format\("woff2"\),url\([^)]+\) format\("woff"\),url\([^)]+\) format\("truetype"\)/g,
    (_, path: string) =>
      `url(data:font/woff2;base64,${readFileSync(join(dist, path)).toString("base64")}) format("woff2")`,
  );
  if (css.includes("url(fonts/")) throw new Error("KaTeX stylesheet still references font files");
  writeFileSync(
    join(out, "chat-math.min.css"),
    `/*! KaTeX ${packages[0][1]} | MIT | See chat-markdown.min.js */\n${css}`,
  );
} finally {
  rmSync(tmp, { recursive: true, force: true });
}
