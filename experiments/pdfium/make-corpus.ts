import { createHash } from "node:crypto";
import { existsSync, mkdirSync, readFileSync, renameSync, statSync, writeFileSync } from "node:fs";
import { basename, dirname, join, resolve } from "node:path";
import corpus from "../../.github/solokpdf-perf-corpus.json";
import { assemblePdf } from "../../tests/util";

const sourcePages = 15;
const repetitions = 20;
const vectorPages = sourcePages * repetitions;
const pages = `1-${sourcePages}`;
const sha256 = (file: string) => createHash("sha256").update(readFileSync(file)).digest("hex");

export type ReadingFixture = {
  name: string;
  file: string;
  bytes: number;
  sha256: string;
  pages?: number;
  source: string;
  search: { term: string; expectMatch: boolean };
};

async function makeCorpus(source: string, tool: string, out: string, mode: "phase4" | "reading") {
  const sourceSha256 = sha256(source);
  if (sourceSha256 !== corpus[0]!.sha256) throw new Error("Expected Attention Is All You Need arXiv:1706.03762v7");
  mkdirSync(out, { recursive: true });
  const commands: string[][] = [];
  async function run(args: string[]) {
    commands.push([tool, ...args]);
    const proc = Bun.spawn([tool, ...args], { stdout: "inherit", stderr: "inherit" });
    if ((await proc.exited) !== 0) throw new Error(`Corpus command failed: ${args.join(" ")}`);
  }
  const vector = join(out, `attention-vector-${vectorPages}.pdf`);
  await run([
    "merge",
    "-o",
    vector,
    "-O",
    "reproducible",
    ...Array.from({ length: repetitions }, () => [source, pages]).flat(),
  ]);
  const raster = join(out, `attention-raster-${sourcePages}.pdf`);
  if (mode === "phase4") {
    await run(["draw", "-q", "-r", "144", "-c", "gray", "-F", "pclm", "-o", raster, source, pages]);
  } else {
    // At 100 dpi the original 15 letter-sized pages give about 40 MiB of distinct RGB image streams.
    await run(["draw", "-q", "-r", "100", "-c", "rgb", "-F", "ppm", "-o", join(out, "scan-%d.ppm"), source, pages]);
    const objects = ["<< /Type /Catalog /Pages 2 0 R >>", ""];
    const kids = [];
    for (let page = 1; page <= sourcePages; page++) {
      const ppm = readFileSync(join(out, `scan-${page}.ppm`));
      const header = /^P6\n(\d+) (\d+)\n255\n/.exec(ppm.toString("latin1", 0, 64));
      if (!header) throw new Error(`Invalid RGB PPM header on page ${page}`);
      const width = Number(header[1]);
      const height = Number(header[2]);
      const pixels = ppm.subarray(header[0].length);
      if (pixels.length !== width * height * 3) throw new Error(`Invalid RGB PPM length on page ${page}`);
      const id = objects.length + 1;
      kids.push(`${id} 0 R`);
      const content = "q 612 0 0 792 0 0 cm /Im Do Q\n";
      objects.push(
        `<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] /Resources << /XObject << /Im ${id + 2} 0 R >> >> /Contents ${id + 1} 0 R >>`,
        `<< /Length ${content.length} >>\nstream\n${content}endstream`,
        `<< /Type /XObject /Subtype /Image /Width ${width} /Height ${height} /ColorSpace /DeviceRGB /BitsPerComponent 8 /Length ${pixels.length} >>\nstream\n${pixels.toString("latin1")}\nendstream`,
      );
    }
    objects[1] = `<< /Type /Pages /Count ${sourcePages} /Kids [${kids.join(" ")}] >>`;
    writeFileSync(raster, assemblePdf(objects), "latin1");
    const bytes = statSync(raster).size;
    if (bytes < 30 * 1024 ** 2 || bytes > 50 * 1024 ** 2) throw new Error(`Unexpected image PDF size: ${bytes}`);
  }
  const files = [vector, raster].map((file) => ({ file, bytes: statSync(file).size, sha256: sha256(file) }));
  writeFileSync(
    join(out, "manifest.json"),
    JSON.stringify(
      {
        source,
        sourceSha256,
        tool,
        toolSha256: sha256(tool),
        commands,
        note: "Derived fixtures with repeated vector content or rasterized pages. No PDFs are redistributed.",
        files,
      },
      null,
      2,
    ) + "\n",
  );
  return { vector: files[0]!, raster: files[1]! };
}

// Keep document bytes and hit counts identical across runners and scripts.
export function makeShortSearchCorpus(out: string) {
  const pages = 300;
  const kids = Array.from({ length: pages }, (_, i) => `${i + 8} 0 R`).join(" ");
  // 設計書, 設計, 設 and their alphanumeric counterparts give 1, 2 or 3 hits per page.
  const content =
    "BT /J 18 Tf 72 720 Td <8A2D8A0866F8> Tj 100 0 Td <8A2D8A08> Tj 100 0 Td <8A2D> Tj ET\nBT /L 18 Tf 72 680 Td (A12 A1 A) Tj ET\n";
  const pdf = assemblePdf([
    "<< /Type /Catalog /Pages 2 0 R >>",
    `<< /Type /Pages /Kids [${kids}] /Count ${pages} /MediaBox [0 0 612 792] /Resources << /Font << /J 3 0 R /L 6 0 R >> >> >>`,
    "<< /Type /Font /Subtype /Type0 /BaseFont /HeiseiMin-W3 /Encoding /UniJIS-UCS2-H /DescendantFonts [4 0 R] >>",
    "<< /Type /Font /Subtype /CIDFontType0 /BaseFont /HeiseiMin-W3 /CIDSystemInfo << /Registry (Adobe) /Ordering (Japan1) /Supplement 6 >> /FontDescriptor 5 0 R /DW 1000 >>",
    "<< /Type /FontDescriptor /FontName /HeiseiMin-W3 /Flags 6 /FontBBox [-100 -250 1100 1000] /ItalicAngle 0 /Ascent 900 /Descent -250 /CapHeight 700 /StemV 80 >>",
    "<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>",
    `<< /Length ${content.length} >>\nstream\n${content}endstream`,
    ...Array(pages).fill("<< /Type /Page /Parent 2 0 R /Contents 7 0 R >>"),
  ]);
  mkdirSync(out, { recursive: true });
  return [
    { name: "ja-1", term: "設" },
    { name: "ja-2", term: "設計" },
    { name: "latin-1", term: "A" },
    { name: "latin-2", term: "A1" },
    { name: "typing-300", term: "A12", intervalMs: 300 },
    { name: "typing-500", term: "A12", intervalMs: 500 },
  ].map(({ name, term, intervalMs }) => {
    const file = join(out, name + ".pdf");
    writeFileSync(file, pdf);
    return {
      name: basename(file),
      file,
      pages,
      bytes: statSync(file).size,
      sha256: sha256(file),
      search: { term, expectMatch: true, intervalMs },
    };
  });
}

export async function makeReadingCorpus(out: string, tool: string): Promise<ReadingFixture[]> {
  const papers: ReadingFixture[] = [];
  for (const [i, item] of corpus.entries()) {
    const file = resolve(item.path);
    if (!existsSync(file)) {
      mkdirSync(dirname(file), { recursive: true });
      const response = await fetch(item.url, { signal: AbortSignal.timeout(60_000) });
      if (!response.ok) throw new Error(`Corpus request failed with HTTP ${response.status}: ${item.url}`);
      const data = new Uint8Array(await response.arrayBuffer());
      if (createHash("sha256").update(data).digest("hex") !== item.sha256)
        throw new Error(`Downloaded corpus SHA-256 mismatch: ${item.path}`);
      writeFileSync(file + ".tmp", data);
      renameSync(file + ".tmp", file);
    }
    if (sha256(file) !== item.sha256) throw new Error(`Cached corpus SHA-256 mismatch: ${item.path}`);
    papers.push({
      name: basename(file),
      file,
      bytes: statSync(file).size,
      sha256: item.sha256,
      source: item.url,
      search: { term: i === 0 ? "Attention" : "BERT", expectMatch: true },
    });
  }
  const { vector, raster } = await makeCorpus(papers[0]!.file, tool, out, "reading");
  return [
    ...papers,
    {
      ...vector,
      name: basename(vector.file),
      pages: vectorPages,
      source: papers[0]!.source,
      search: papers[0]!.search,
    },
    {
      ...raster,
      name: basename(raster.file),
      pages: sourcePages,
      source: papers[0]!.source,
      search: { term: "SolokImageOnlyProbe", expectMatch: false },
    },
  ];
}

if (import.meta.main) {
  const out = resolve(".work/corpus/phase4");
  await makeCorpus(
    resolve(process.argv[2] ?? corpus[0]!.path),
    resolve("out/solokpdf-portable/sumatrapdf-tool.exe"),
    out,
    "phase4",
  );
  console.log(join(out, "manifest.json"));
}
