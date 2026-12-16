import { mkdirSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { ControlCommand } from "./control.ts";
import {
  cmdId,
  APP_NAME,
  assemblePdf,
  loadPng,
  makeTextPdf,
  pngPixel,
  runStandalone,
  SETTINGS_FILE,
  SLOW_BUILD_FACTOR,
  tmpPath,
  USE_NG,
} from "./util.ts";
import {
  clickAt,
  findCanvas,
  killAndWait,
  launchControlled,
  pressVKey,
  sendCommandSync,
  waitForFocusClass,
} from "./win-automation.ts";
import { captureWindowToPng, getWindowRect, postChar, repaintWindow, sendMessage, sleep, WM_CHAR } from "./winapi.ts";
import { getTestClipboardText } from "./test-clipboard.ts";

const VK_ESCAPE = 0x1b;
const VK_RIGHT = 0x27;
const SELECTED = "Selected";
// TextSelectionColor of the test themes
const OVERLAY = [0, 102, 204];
const ALPHA = 128;

const blend = (source: number[], overlay = OVERLAY, alpha = ALPHA) =>
  source.map((c, i) => (c * (255 - alpha) + overlay[i]! * alpha) / 255);
const matches = (pixel: number[], color: number[], tolerance = 2) =>
  color.every((c, i) => Math.abs(pixel[i]! - c) <= tolerance);

// the overlay over gray ink darker than mid-gray, e.g. black text under the selection
function isSelectedInk(pixel: number[]): boolean {
  const v = (pixel[0]! * 255 - OVERLAY[0]! * ALPHA) / (255 - ALPHA);
  return v < 128 && matches(pixel, blend([v, v, v]), 3);
}

type Variant = { mode?: "off" | "smart"; dark?: boolean; engine?: string; uiSelectionBg?: boolean };

async function check(
  kind: "ordinary" | "single" | "multiple" | "tagged",
  { mode = "off", dark = false, engine = "pdfium", uiSelectionBg = true }: Variant = {},
): Promise<void> {
  const smart = mode === "smart";
  const dir = tmpPath(
    `selection-document-colors-${kind}-${engine}-${mode}${dark ? "-dark" : ""}${uiSelectionBg ? "" : "-nouibg"}`,
  );
  mkdirSync(dir, { recursive: true });
  const pdf = join(dir, "text.pdf");
  if (kind === "ordinary") {
    writeFileSync(pdf, makeTextPdf("Selected text remains legible"));
  } else {
    const words =
      kind === "multiple"
        ? "(Sele) Tj (ctedX) Tj"
        : kind === "tagged"
          ? "/Span << /MCID 1 >> BDC (SelectedX) Tj EMC"
          : "(SelectedX) Tj";
    const content = `BT /F1 18 Tf 1.4 Tc 72 700 Td ${words} ET`;
    const objects = [
      "<< /Type /Catalog /Pages 2 0 R >>",
      "<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
      "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] /Resources << /Font << /F1 4 0 R >> >> /Contents 5 0 R >>",
      "<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>",
      `<< /Length ${content.length} >>\nstream\n${content}\nendstream`,
    ];
    writeFileSync(pdf, assemblePdf(objects), "latin1");
  }
  const themeBg = dark ? [25, 50, 71] : [255, 255, 255];
  writeFileSync(
    join(dir, SETTINGS_FILE),
    "Theme = Selection Test\nRestoreSession = false\nCheckForUpdates = false\nSelectionToolbar = false\n" +
      `DocumentColorsFollowTheme = ${mode}\nThemes [\n [\n Name = Selection Test\n TextColor = ${dark ? "#ffffff" : "#000000"}\n` +
      ` BackgroundColor = ${dark ? "#193247" : "#ffffff"}\n ControlBackgroundColor = ${dark ? "#193247" : "#ffffff"}\n LinkColor = ${dark ? "#ffffff" : "#000000"}\n` +
      `${uiSelectionBg ? " SelectionBackgroundColor = #0066cc\n" : ""} SelectionTextColor = #ff0000\n TextSelectionColor = #800066cc\n ]\n]\n`,
  );
  const { proc, client, frame } = await launchControlled(
    ["-appdata", dir, "-log-to-file", join(dir, "selection.log"), pdf],
    { env: { SOLOKPDF_ENGINE: engine } },
  );
  try {
    await client.waitForRenderIdle();
    await client.setNotificationsEnabled(false);
    const canvas = findCanvas(frame);
    const shot = join(dir, "canvas.png");
    if (!captureWindowToPng(canvas, shot)) throw new Error("cannot capture initial canvas");
    const before = loadPng(shot);
    if (kind === "ordinary") {
      sendCommandSync(frame, cmdId("CmdSelectTextViaKeyboard"));
      let ready = false;
      const activeDeadline = Date.now() + 4000 * SLOW_BUILD_FACTOR;
      while (Date.now() < activeDeadline) {
        const state = String((await client.request(ControlCommand.TestSelectTextKeyboard, []))[1] ?? "");
        if ((ready = /active=1/.test(state))) break;
        await sleep(25);
      }
      if (!ready) throw new Error("keyboard selection did not start");
      await postChar(frame, "v");
      ready = false;
      const visualDeadline = Date.now() + 4000 * SLOW_BUILD_FACTOR;
      while (Date.now() < visualDeadline) {
        const state = String((await client.request(ControlCommand.TestSelectTextKeyboard, []))[1] ?? "");
        if ((ready = /visual=1/.test(state))) break;
        await sleep(25);
      }
      if (!ready) throw new Error("visual selection did not start");
      for (let i = 0; i < SELECTED.length; i++) pressVKey(frame, VK_RIGHT);
    } else {
      await client.seedTextSelection(1, 0, SELECTED.length);
      repaintWindow(canvas);
    }
    let selection = "";
    let deadline = Date.now() + 4000 * SLOW_BUILD_FACTOR;
    while (Date.now() < deadline) {
      selection = String((await client.request(ControlCommand.TestSelectionVars, ["${selection}"]))[1] ?? "");
      if (/^expanded=Selected$/m.test(selection)) break;
      await sleep(25);
    }
    if (!/^expanded=Selected$/m.test(selection)) throw new Error(`selection missing: ${selection}`);
    const pageBg = smart ? themeBg : [255, 255, 255];
    const position = String(
      (await client.request(ControlCommand.TestSelectionVars, ["${selectionPosition}"]))[1] ?? "",
    );
    const match = /^expanded=(-?\d+),(-?\d+),(\d+),(\d+)$/m.exec(position);
    if (!match) throw new Error(`selection position missing: ${position}`);
    const windowRect = getWindowRect(canvas);
    const left = +match[1]! - windowRect.left;
    const top = +match[2]! - windowRect.top;
    const right = left + +match[3]!;
    const bottom = top + +match[4]!;
    let inkPixels = 0;
    let bgPixels = 0;
    let selectedImage = before;
    deadline = Date.now() + 4000 * SLOW_BUILD_FACTOR;
    while (Date.now() < deadline) {
      if (!captureWindowToPng(canvas, shot)) throw new Error("cannot capture canvas");
      const image = loadPng(shot);
      selectedImage = image;
      inkPixels = 0;
      bgPixels = 0;
      for (let y = Math.max(0, top); y < Math.min(image.h, bottom); y++) {
        for (let x = Math.max(0, left); x < Math.min(image.w, right); x++) {
          const original = pngPixel(before, x, y).slice(0, 3);
          const pixel = pngPixel(image, x, y);
          if (matches(pixel, original) || !matches(pixel, blend(original))) continue;
          if (matches(original, pageBg)) bgPixels++;
          else inkPixels++;
        }
      }
      if (inkPixels > 10 && bgPixels > 10) break;
      await sleep(50);
    }
    if (inkPixels <= 10) throw new Error(`selected text has ${inkPixels} blended ink pixels`);
    if (bgPixels <= 10) throw new Error(`selection background has ${bgPixels} blended background pixels`);
    let red = 0;
    for (let y = 0; y < selectedImage.h; y++)
      for (let x = 0; x < selectedImage.w; x++) {
        const [r, g, b] = pngPixel(selectedImage, x, y);
        if (r! > 180 && g! < 80 && b! < 80) red++;
      }
    if (red) throw new Error(`${red} UI selection-text pixels in the document`);
    const caretMargin = kind === "ordinary" ? 12 : 4;
    const x0 = +match[1]! - windowRect.left - caretMargin;
    const y0 = +match[2]! - windowRect.top - caretMargin;
    const x1 = x0 + +match[3]! + 2 * caretMargin;
    const y1 = y0 + +match[4]! + 2 * caretMargin;
    let changed = 0;
    let minX = before.w,
      minY = before.h,
      maxX = 0,
      maxY = 0;
    for (let y = 0; y < before.h; y++) {
      for (let x = 0; x < before.w; x++) {
        if (x >= x0 && x < x1 && y >= y0 && y < y1) continue;
        const a = pngPixel(before, x, y),
          b = pngPixel(selectedImage, x, y);
        if (a[0] !== b[0] || a[1] !== b[1] || a[2] !== b[2]) {
          changed++;
          minX = Math.min(minX, x);
          minY = Math.min(minY, y);
          maxX = Math.max(maxX, x);
          maxY = Math.max(maxY, y);
        }
      }
    }
    if (changed)
      throw new Error(
        `${changed} pixels changed outside the selection: ${minX},${minY}..${maxX},${maxY}; selected ${x0},${y0}..${x1},${y1}`,
      );
    await client.request(ControlCommand.TestClipboardText, ["enable"]);
    sendCommandSync(frame, cmdId("CmdCopySelection"));
    const copied = (await getTestClipboardText(client)).trim();
    if (copied !== SELECTED.trim()) throw new Error(`copied '${copied}', want '${SELECTED.trim()}'`);
    pressVKey(frame, VK_ESCAPE);
    pressVKey(frame, VK_ESCAPE);
    const clearDeadline = Date.now() + 4000 * SLOW_BUILD_FACTOR;
    while (Date.now() < clearDeadline) {
      captureWindowToPng(canvas, shot);
      const image = loadPng(shot);
      let remaining = 0;
      for (let y = Math.max(0, y0); y < Math.min(image.h, y1); y++) {
        for (let x = Math.max(0, x0); x < Math.min(image.w, x1); x++) {
          const [r, g, b] = pngPixel(image, x, y);
          if (kind === "ordinary") {
            const original = pngPixel(before, x, y).slice(0, 3);
            if (!matches([r, g, b], original) && matches([r, g, b], blend(original))) remaining++;
          } else {
            const original = pngPixel(before, x, y);
            if (r !== original[0] || g !== original[1] || b !== original[2]) remaining++;
          }
        }
      }
      if (!remaining) return;
      await sleep(25);
    }
    throw new Error("selection pixels did not return to baseline after Escape");
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

export async function testit(): Promise<void> {
  if (USE_NG || APP_NAME !== "SolokPDF") {
    console.log("SKIP selection-document-colors: SolokPDF only");
    return;
  }
  const cases: [string, () => Promise<void>][] = [
    ["partial-many", () => checkManyLines(true)],
    ["viewport", checkViewport],
    ["ordinary", () => check("ordinary")],
    ["smart-dark", () => check("ordinary", { mode: "smart", dark: true })],
    ["single", () => check("single")],
    ["multiple", () => check("multiple")],
    ["tagged", () => check("tagged")],
    ["mupdf-smart-light", () => check("single", { mode: "smart", engine: "mupdf" })],
    ["mupdf-smart-dark", () => check("single", { mode: "smart", dark: true, engine: "mupdf" })],
    ["mupdf-off-dark", () => check("single", { dark: true, engine: "mupdf" })],
    ["mupdf-off-dark-no-ui-bg", () => check("single", { dark: true, engine: "mupdf", uiSelectionBg: false })],
    ["opacity", checkOpacity],
    ["search-needle", () => checkSearch("needle")],
    ["search-same-word", () => checkSearch("Selected")],
    ["visible-space", checkVisibleSpace],
    ["unsafe-effects", checkActualText],
    ["many", () => checkManyLines(false)],
    ["partial-many-spaced", () => checkManyLines(true, true)],
  ];
  for (const [name, run] of cases) {
    console.log(`selection-document-colors: ${name} start`);
    await run();
    console.log(`selection-document-colors: ${name} passed`);
  }
}

async function checkVisibleSpace(): Promise<void> {
  const dir = tmpPath("selection-document-visible-space");
  mkdirSync(dir, { recursive: true });
  const content = "BT /F1 24 Tf 8 Tc 72 700 Td (A A X) Tj ET";
  const cmap =
    "/CIDInit /ProcSet findresource begin 12 dict begin begincmap /CIDSystemInfo << /Registry (Adobe) /Ordering (UCS) /Supplement 0 >> def /CMapName /SelectionTest def /CMapType 2 def 1 begincodespacerange <00> <ff> endcodespacerange 3 beginbfchar <20> <0020> <41> <0041> <58> <0058> endbfchar endcmap CMapName currentdict /CMap defineresource pop end end";
  const pdf = join(dir, "space.pdf");
  writeFileSync(
    pdf,
    assemblePdf([
      "<< /Type /Catalog /Pages 2 0 R >>",
      "<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
      "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] /Resources << /Font << /F1 4 0 R >> >> /Contents 5 0 R >>",
      "<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica /Encoding << /Type /Encoding /BaseEncoding /WinAnsiEncoding /Differences [32 /A] >> /ToUnicode 6 0 R >>",
      `<< /Length ${content.length} >>\nstream\n${content}\nendstream`,
      `<< /Length ${cmap.length} >>\nstream\n${cmap}\nendstream`,
    ]),
    "latin1",
  );
  writeFileSync(
    join(dir, SETTINGS_FILE),
    "Theme = Selection Test\nRestoreSession = false\nCheckForUpdates = false\nSelectionToolbar = false\nDocumentColorsFollowTheme = off\nThemes [\n [\n Name = Selection Test\n TextColor = #000000\n BackgroundColor = #ffffff\n SelectionBackgroundColor = #0066cc\n SelectionTextColor = #ff0000\n TextSelectionColor = #800066cc\n ]\n]\n",
  );
  const { proc, client, frame } = await launchControlled(["-appdata", dir, pdf]);
  try {
    await client.waitForRenderIdle();
    await client.setNotificationsEnabled(false);
    const canvas = findCanvas(frame),
      shot = join(dir, "canvas.png");
    await client.seedTextSelection(1, 0, 3);
    const selection = String((await client.request(ControlCommand.TestSelectionVars, ["${selection}"]))[1] ?? "");
    if (!/^expanded=A A$/m.test(selection)) throw new Error(`unexpected visible-space selection: ${selection}`);
    repaintWindow(canvas);
    const deadline = Date.now() + 6000 * SLOW_BUILD_FACTOR;
    let bands = 0;
    while (Date.now() < deadline) {
      if (!captureWindowToPng(canvas, shot)) throw new Error("cannot capture visible space");
      const image = loadPng(shot);
      let previous = false;
      bands = 0;
      for (let x = 0; x < image.w; x++) {
        let red = false;
        for (let y = 0; y < image.h; y++) {
          if (isSelectedInk(pngPixel(image, x, y))) {
            red = true;
            break;
          }
        }
        if (red && !previous) bands++;
        previous = red;
      }
      if (bands >= 3) return;
      await sleep(50);
    }
    throw new Error(`visible-space selection has only ${bands} blended glyph bands`);
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

async function checkViewport(): Promise<void> {
  const dir = tmpPath("selection-document-colors-viewport");
  mkdirSync(dir, { recursive: true });
  const text = "M".repeat(120);
  const content = `BT /F1 18 Tf 72 700 Td (${text}) Tj ET`;
  const pdf = join(dir, "text.pdf");
  writeFileSync(
    pdf,
    assemblePdf([
      "<< /Type /Catalog /Pages 2 0 R >>",
      "<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
      "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 2400 792] /Resources << /Font << /F1 4 0 R >> >> /Contents 5 0 R >>",
      "<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>",
      `<< /Length ${content.length} >>\nstream\n${content}\nendstream`,
    ]),
    "latin1",
  );
  writeFileSync(
    join(dir, SETTINGS_FILE),
    "Theme = Selection Test\nRestoreSession = false\nCheckForUpdates = false\nSelectionToolbar = false\n" +
      "DocumentColorsFollowTheme = off\nThemes [\n [\n Name = Selection Test\n TextColor = #000000\n" +
      " BackgroundColor = #ffffff\n ControlBackgroundColor = #ffffff\n LinkColor = #000000\n" +
      " SelectionBackgroundColor = #0066cc\n SelectionTextColor = #ff0000\n TextSelectionColor = #800066cc\n ]\n]\n",
  );
  const { proc, client, frame } = await launchControlled(["-appdata", dir, "-zoom", "200", pdf]);
  try {
    await client.waitForRenderIdle();
    await client.setNotificationsEnabled(false);
    await client.seedTextSelection(1, 0, 100);
    const canvas = findCanvas(frame),
      shot = join(dir, "canvas.png");
    const position = String(
      (await client.request(ControlCommand.TestSelectionVars, ["${selectionPosition}"]))[1] ?? "",
    );
    const m = /^expanded=(-?\d+),(-?\d+),(\d+),(\d+)$/m.exec(position);
    if (!m || +m[1]! + +m[3]! <= getWindowRect(canvas).right) {
      throw new Error(`selection does not reach viewport edge: ${position}`);
    }
    repaintWindow(canvas);
    const deadline = Date.now() + 6000 * SLOW_BUILD_FACTOR;
    while (Date.now() < deadline) {
      if (!captureWindowToPng(canvas, shot)) throw new Error("cannot capture viewport");
      const image = loadPng(shot);
      let red = 0;
      for (let y = 0; y < image.h; y++)
        for (let x = 0; x < image.w; x++) {
          if (isSelectedInk(pngPixel(image, x, y))) red++;
        }
      if (red > 10) return;
      await sleep(50);
    }
    throw new Error("viewport-clipped selection was not painted");
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

async function checkActualText(): Promise<void> {
  for (const kind of ["direct", "nested", "resource", "multiply", "softmask"]) {
    const dir = tmpPath(`selection-actual-text-${kind}`);
    mkdirSync(dir, { recursive: true });
    const effect = kind === "multiply" || kind === "softmask";
    const mark = kind === "resource" ? "/Span /P BDC" : "/Span << /ActualText (SelectedX) >> BDC";
    const opening = kind === "nested" ? `/P << /MCID 1 >> BDC ${mark}` : mark;
    const closing = kind === "nested" ? "EMC EMC" : "EMC";
    const content = effect
      ? "q /G1 gs BT /F1 18 Tf 1.4 Tc 72 700 Td (SelectedX) Tj ET Q"
      : `BT /F1 18 Tf 1.4 Tc 72 700 Td ${opening} (SelectedX) Tj ${closing} ET`;
    const resources =
      kind === "resource"
        ? "/Properties << /P << /ActualText (SelectedX) >> >>"
        : kind === "multiply"
          ? "/ExtGState << /G1 << /Type /ExtGState /BM /Multiply >> >>"
          : kind === "softmask"
            ? "/ExtGState << /G1 << /Type /ExtGState /SMask << /S /Alpha /G 6 0 R >> >> >>"
            : "";
    const pdf = join(dir, "text.pdf");
    const mask = "1 g 0 0 612 792 re f";
    const objects = [
      "<< /Type /Catalog /Pages 2 0 R >>",
      "<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
      `<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] /Resources << /Font << /F1 4 0 R >> ${resources} >> /Contents 5 0 R >>`,
      "<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>",
      `<< /Length ${content.length} >>\nstream\n${content}\nendstream`,
    ];
    if (kind === "softmask")
      objects.push(
        `<< /Type /XObject /Subtype /Form /BBox [0 0 612 792] /Group << /S /Transparency /CS /DeviceGray >> /Length ${mask.length} >>\nstream\n${mask}\nendstream`,
      );
    writeFileSync(pdf, assemblePdf(objects), "latin1");
    writeFileSync(
      join(dir, SETTINGS_FILE),
      "Theme = Selection Test\nRestoreSession = false\nCheckForUpdates = false\nSelectionToolbar = false\n" +
        "DocumentColorsFollowTheme = off\nThemes [\n [\n Name = Selection Test\n TextColor = #000000\n" +
        " BackgroundColor = #ffffff\n ControlBackgroundColor = #ffffff\n LinkColor = #000000\n" +
        " SelectionBackgroundColor = #0066cc\n SelectionTextColor = #ff0000\n TextSelectionColor = #800066cc\n ]\n]\n",
    );
    const { proc, client, frame } = await launchControlled(["-appdata", dir, pdf]);
    try {
      await client.waitForRenderIdle();
      await client.setNotificationsEnabled(false);
      const canvas = findCanvas(frame),
        shot = join(dir, "canvas.png");
      if (!captureWindowToPng(canvas, shot)) throw new Error("cannot capture canvas");
      const before = loadPng(shot);
      await client.seedTextSelection(1, 0, SELECTED.length);
      repaintWindow(canvas);
      await client.waitForRenderIdle();
      repaintWindow(canvas);
      if (!captureWindowToPng(canvas, shot)) throw new Error("cannot capture selection");
      const after = loadPng(shot);
      const position = String(
        (await client.request(ControlCommand.TestSelectionVars, ["${selectionPosition}"]))[1] ?? "",
      );
      const match = /^expanded=(-?\d+),(-?\d+),(\d+),(\d+)$/m.exec(position);
      if (!match) throw new Error(`missing selection position: ${position}`);
      const win = getWindowRect(canvas),
        x0 = +match[1]! - win.left,
        y0 = +match[2]! - win.top;
      const x1 = x0 + +match[3]!,
        y1 = y0 + +match[4]!;
      let red = 0,
        blue = 0,
        changed = 0,
        inside = 0;
      for (let y = 0; y < after.h; y++)
        for (let x = 0; x < after.w; x++) {
          const a = pngPixel(before, x, y),
            b = pngPixel(after, x, y);
          if (b[0] > 180 && b[1] < 80 && b[2] < 80) red++;
          if (b[0] < 15 && b[1] >= 90 && b[1] <= 115 && b[2] >= 195 && b[2] <= 215) blue++;
          if (a[0] !== b[0] || a[1] !== b[1] || a[2] !== b[2]) {
            changed++;
            if (x >= x0 && x < x1 && y >= y0 && y < y1) inside++;
          }
        }
      if (changed < 10 || inside < 10)
        throw new Error(`${kind}: expected overlay, red=${red} blue=${blue} changed=${changed} inside=${inside}`);
    } finally {
      client.close();
      await killAndWait(proc);
    }
  }
}

async function checkManyLines(partial: boolean, spaced = false): Promise<void> {
  const dir = tmpPath(
    spaced
      ? "selection-document-colors-partial-spaced"
      : partial
        ? "selection-document-colors-partial-many"
        : "selection-document-colors-many",
  );
  mkdirSync(dir, { recursive: true });
  const content =
    `BT /F1 18 Tf ${spaced ? "1.4 Tc " : ""}72 700 Td ` +
    Array.from({ length: 10 }, (_, i) => `(Line ${i} selected) Tj 0 -24 Td`).join(" ") +
    " (X) Tj ET";
  const objects = [
    "<< /Type /Catalog /Pages 2 0 R >>",
    "<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
    "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] /Resources << /Font << /F1 4 0 R >> >> /Contents 5 0 R >>",
    "<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>",
    `<< /Length ${content.length} >>\nstream\n${content}\nendstream`,
  ];
  const pdf = join(dir, "lines.pdf");
  writeFileSync(pdf, assemblePdf(objects), "latin1");
  writeFileSync(
    join(dir, SETTINGS_FILE),
    "Theme = Selection Test\nRestoreSession = false\nCheckForUpdates = false\nSelectionToolbar = false\n" +
      "DocumentColorsFollowTheme = off\nThemes [\n [\n Name = Selection Test\n TextColor = #000000\n" +
      " BackgroundColor = #ffffff\n ControlBackgroundColor = #ffffff\n LinkColor = #000000\n" +
      " SelectionBackgroundColor = #0066cc\n SelectionTextColor = #ff0000\n TextSelectionColor = #800066cc\n ]\n]\n",
  );
  const { proc, client, frame } = await launchControlled([
    "-appdata",
    dir,
    "-log-to-file",
    join(dir, "selection.log"),
    pdf,
  ]);
  try {
    await client.waitForRenderIdle();
    await client.setNotificationsEnabled(false);
    const canvas = findCanvas(frame),
      shot = join(dir, "canvas.png");
    if (!captureWindowToPng(canvas, shot)) throw new Error("cannot capture baseline");
    const before = loadPng(shot);
    const selected = partial ? await client.seedTextSelection(1, 5, 133) : await client.seedTextSelection(1);
    let expectedText = "";
    if (partial) {
      const raw = String((await client.request(ControlCommand.TestSelectionVars, ["${selection}"]))[1] ?? "");
      const value = raw.slice(raw.indexOf("expanded=") + 9, raw.indexOf("\nnrects="));
      const separator = process.env.SOLOKPDF_ENGINE === "mupdf" ? " " : "\n";
      expectedText = Array.from({ length: 10 }, (_, i) => `Line ${i} selected`)
        .join(separator)
        .slice(5, 133);
      if (value !== expectedText) throw new Error(`unexpected partial selection '${value}'`);
    }
    const expected = partial ? 6 : 9;
    if (selected.parts < expected)
      throw new Error(`expected at least ${expected} selection rows, got ${selected.parts}`);
    repaintWindow(canvas);
    const deadline = Date.now() + 6000 * SLOW_BUILD_FACTOR;
    let bands = 0;
    while (Date.now() < deadline) {
      if (!captureWindowToPng(canvas, shot)) throw new Error("cannot capture canvas");
      const image = loadPng(shot);
      bands = 0;
      let lastRed = -100;
      let overlay = 0;
      for (let y = 0; y < image.h; y++) {
        let rowRed = false;
        for (let x = 0; x < image.w; x++) {
          const [r, g, b] = pngPixel(image, x, y);
          if (partial && r === g && g === b && r > 100 && r < 250) {
            const prior = pngPixel(before, x, y);
            if (prior[0] !== r || prior[1] !== g || prior[2] !== b) overlay++;
          }
          if (isSelectedInk([r, g, b])) {
            rowRed = true;
            break;
          }
        }
        if (rowRed) {
          if (y - lastRed > 4) bands++;
          lastRed = y;
        }
      }
      if (bands >= expected) {
        if (partial) {
          const raw = String(
            (await client.request(ControlCommand.TestSelectionVars, ["${selectionPosition}"]))[1] ?? "",
          );
          const m = /^expanded=(-?\d+),(-?\d+),(\d+),(\d+)$/m.exec(raw);
          if (!m) throw new Error(`selection position missing: ${raw}`);
          const win = getWindowRect(canvas);
          const x = +m[1]! - win.left,
            y = +m[2]! - win.top,
            width = +m[3]!,
            height = +m[4]!;
          const rows = [
            { x0: x, x1: x + 20, y0: y, y1: y + 12 },
            { x0: x + 50, x1: x + width, y0: y + height - 12, y1: y + height },
          ];
          for (const rect of rows) {
            for (let py = Math.max(0, rect.y0); py < Math.min(image.h, rect.y1); py++) {
              for (let px = Math.max(0, rect.x0); px < Math.min(image.w, rect.x1); px++) {
                const a = pngPixel(before, px, py),
                  b = pngPixel(image, px, py);
                if (a[0] !== b[0] || a[1] !== b[1] || a[2] !== b[2])
                  throw new Error(`partial selection changed unselected text at ${px},${py}`);
              }
            }
          }
          await client.request(ControlCommand.TestClipboardText, ["enable"]);
          sendCommandSync(frame, cmdId("CmdCopySelection"));
          const copied = (await getTestClipboardText(client)).replaceAll("\r\n", "\n").trim();
          if (copied !== expectedText.trim()) throw new Error(`partial copy mismatch: '${copied}'`);
        }
        return;
      }
      await sleep(50);
    }
    throw new Error(`only ${bands} selected text bands were painted`);
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

const NOOP_THEME =
  "Theme = Selection Test\nRestoreSession = false\nCheckForUpdates = false\nSelectionToolbar = false\nDocumentColorsFollowTheme = off\nThemes [\n [\n Name = Selection Test\n TextColor = #000000\n BackgroundColor = #ffffff\n ControlBackgroundColor = #ffffff\n LinkColor = #000000\n SelectionBackgroundColor = #ffffff\n SelectionTextColor = #000000\n TextSelectionColor = #800066cc\n ]\n" +
  " [\n Name = Other Selection\n TextColor = #000000\n BackgroundColor = #ffffff\n TextSelectionColor = #80cc6600\n ]\n]\n";

// overlay opacity from TextSelectionColor's alpha, across engines, the loaded editor, rotation and a theme switch
async function checkOpacity(): Promise<void> {
  for (const { engine, loadEditor, color, alpha } of [
    { engine: "pdfium", loadEditor: false, color: "#800066cc", alpha: 128 },
    { engine: "pdfium", loadEditor: false, color: "#000066cc", alpha: 0 },
    // no alpha: some translucent default
    { engine: "pdfium", loadEditor: false, color: "#0066cc", alpha: -1 },
    { engine: "pdfium", loadEditor: true, color: "#800066cc", alpha: 128 },
    { engine: "mupdf", loadEditor: false, color: "#800066cc", alpha: 128 },
  ]) {
    const name = `${engine}${loadEditor ? "-editor" : ""}-${alpha < 0 ? "default" : alpha}`;
    const dir = tmpPath(`selection-noop-${name}`);
    mkdirSync(dir, { recursive: true });
    const pdf = join(dir, "page.pdf");
    writeFileSync(pdf, makeTextPdf("Selected X"));
    writeFileSync(join(dir, SETTINGS_FILE), NOOP_THEME.replace("#800066cc", color));
    const { proc, client, frame } = await launchControlled(
      ["-appdata", dir, "-log-to-file", join(dir, "selection.log"), "-zoom", "125", pdf],
      { env: { SOLOKPDF_ENGINE: engine } },
    );
    try {
      await client.waitForRenderIdle();
      await client.setNotificationsEnabled(false);
      const canvas = findCanvas(frame);
      if (loadEditor) {
        await client.seedTextSelection(1, 0, 8);
        const position = String(
          (await client.request(ControlCommand.TestSelectionVars, ["${selectionPosition}"]))[1] ?? "",
        );
        const match = /^expanded=(-?\d+),(-?\d+),(\d+),(\d+)$/m.exec(position);
        if (!match) throw new Error(`missing selection bounds: ${position}`);
        const win = getWindowRect(canvas),
          x = +match[1]! - win.left + 2,
          y = +match[2]! - win.top + Math.floor(+match[4]! / 2);
        pressVKey(frame, VK_ESCAPE);
        await sleep(100);
        await clickAt(canvas, x, y, 200, 0, client);
        // a click on a PDF without annotations no longer loads the editor (E68/E69); load it as an edit would
        await client.request(ControlCommand.TestCurrentPdf, ["editor-text", 1]);
        const editor = String((await client.request(ControlCommand.TestCurrentPdf, ["editor"]))[1] ?? "");
        if (editor !== "editor=loaded") throw new Error(`annotation editor did not load: ${editor}`);
        await client.waitForRenderIdle();
      }
      const shot = join(dir, "canvas.png");
      const initial = join(dir, "before.png");
      if (!captureWindowToPng(canvas, initial)) throw new Error(`${engine}: capture failed`);
      const before = loadPng(initial);
      await client.seedTextSelection(1, 0, 8);
      const selection = String((await client.request(ControlCommand.TestSelectionVars, ["${selection}"]))[1] ?? "");
      if (!selection.split("\n").includes("expanded=Selected"))
        throw new Error(`${engine}: unexpected selection ${selection}`);
      repaintWindow(canvas);
      await client.waitForRenderIdle();
      repaintWindow(canvas);
      const white = [255, 255, 255];
      // overlay over the white page at the expected alpha, or at any translucent alpha when unset
      const isOverlay = (p: number[], overlay = OVERLAY) => {
        if (alpha > 0) return matches(p, blend(white, overlay, alpha));
        const a = Math.round(((255 - p[0]!) * 255) / (255 - overlay[0]!));
        return a > 0 && a < 255 && matches(p, blend(white, overlay, a));
      };
      let stable = 0;
      let changed = 0;
      let blended = 0;
      const deadline = Date.now() + 4000 * SLOW_BUILD_FACTOR;
      while (Date.now() < deadline && stable < 3) {
        if (!captureWindowToPng(canvas, shot)) throw new Error(`${engine}: selected capture failed`);
        const after = loadPng(shot);
        if (after.w !== before.w || after.h !== before.h) throw new Error(`${engine}: canvas resized`);
        changed = 0;
        blended = 0;
        for (let y = 0; y < before.h; y++)
          for (let x = 0; x < before.w; x++) {
            const a = pngPixel(before, x, y),
              b = pngPixel(after, x, y);
            if (a[0] !== b[0] || a[1] !== b[1] || a[2] !== b[2]) changed++;
            if (matches(a, white, 0) && isOverlay(b)) blended++;
          }
        stable = (alpha === 0 ? changed === 0 : blended > 30) ? stable + 1 : 0;
        await sleep(100);
      }
      if (stable < 3)
        throw new Error(`${engine}: selection overlay changed ${changed} pixels with ${blended} blended pixels`);
      if (engine === "pdfium" && alpha === 128 && !loadEditor) {
        sendCommandSync(frame, cmdId("CmdZoomFitPage"));
        sendCommandSync(frame, cmdId("CmdRotateRight"));
        await client.waitForRenderIdle();
        await client.seedTextSelection(1, 0, 8);
        repaintWindow(canvas);
        let rotatedPixels = 0;
        const rotateEnd = Date.now() + 4000 * SLOW_BUILD_FACTOR;
        while (Date.now() < rotateEnd && rotatedPixels < 30) {
          await sleep(50);
          if (!captureWindowToPng(canvas, shot)) throw new Error("rotation capture failed");
          const image = loadPng(shot);
          rotatedPixels = 0;
          for (let y = 0; y < image.h; y++)
            for (let x = 0; x < image.w; x++) if (isOverlay(pngPixel(image, x, y))) rotatedPixels++;
        }
        if (rotatedPixels < 30) throw new Error(`rotated selection missing: ${rotatedPixels}`);
        sendCommandSync(frame, cmdId("CmdRotateLeft"));
        await client.waitForRenderIdle();
        await client.seedTextSelection(1, 0, 8);
        const [code, result] = await client.request(ControlCommand.TestInvokeCommand, ["CmdSetTheme Other Selection"]);
        if (code !== 0) throw new Error(`CmdSetTheme: ${result}`);
        const otherOverlay = [204, 102, 0];
        const end = Date.now() + 4000 * SLOW_BUILD_FACTOR;
        let otherPixels = 0;
        while (Date.now() < end && otherPixels < 30) {
          await sleep(50);
          if (!captureWindowToPng(canvas, shot)) throw new Error("theme-switch capture failed");
          const image = loadPng(shot);
          otherPixels = 0;
          for (let y = 0; y < image.h; y++)
            for (let x = 0; x < image.w; x++) if (isOverlay(pngPixel(image, x, y), otherOverlay)) otherPixels++;
        }
        if (otherPixels < 30) throw new Error(`theme switch did not update overlay: ${otherPixels}`);
      }
      console.log(`${name}: selection opacity verified at 125%`);
    } finally {
      client.close();
      await killAndWait(proc);
    }
  }
}

// selection overlay inside the selection, search highlights outside it
async function checkSearch(query: string): Promise<void> {
  const dir = tmpPath(`selection-search-${query}`);
  mkdirSync(dir, { recursive: true });
  const pdf = join(dir, "page.pdf");
  writeFileSync(pdf, makeTextPdf("Selected needle Selected"));
  const searchColors: [number[], number][] = [
    [[255, 128, 0], 128],
    [[255, 255, 0], 128],
  ];
  writeFileSync(
    join(dir, SETTINGS_FILE),
    "Theme = Selection Test\nRestoreSession = false\nCheckForUpdates = false\nSelectionToolbar = false\nSearchUIFloating = false\nDocumentColorsFollowTheme = off\nThemes [\n [\n Name = Selection Test\n TextColor = #000000\n BackgroundColor = #ffffff\n ControlBackgroundColor = #ffffff\n LinkColor = #000000\n SelectionBackgroundColor = #0066cc\n SelectionTextColor = #ff0000\n TextSelectionColor = #800066cc\n SearchMatchColor = #80ff8000\n CurrentSearchMatchColor = #80ffff00\n ]\n]\n",
  );
  const { proc, client, frame } = await launchControlled(["-appdata", dir, pdf]);
  try {
    await client.waitForRenderIdle();
    await client.setNotificationsEnabled(false);
    const canvas = findCanvas(frame),
      shot = join(dir, "canvas.png");
    if (!captureWindowToPng(canvas, shot)) throw new Error("baseline capture failed");
    const before = loadPng(shot);
    sendCommandSync(frame, cmdId("CmdFindFirst"));
    const edit = await waitForFocusClass(frame, "Edit");
    for (const ch of query) sendMessage(edit, WM_CHAR, ch.charCodeAt(0), 0);
    const want = query === "Selected" ? 2 : 1;
    let state = "";
    const until = Date.now() + 10000 * SLOW_BUILD_FACTOR;
    while (Date.now() < until) {
      state = String((await client.request(ControlCommand.TestFindUiState, ["state"]))[1] ?? "");
      if (Number(/matches=(\d+)/.exec(state)?.[1] ?? 0) >= want && /busy=0/.test(state)) break;
      await sleep(50);
    }
    if (Number(/matches=(\d+)/.exec(state)?.[1] ?? 0) < want || !/busy=0/.test(state))
      throw new Error(`find not ready: ${state}`);
    if (query === "Selected") {
      // Activate the first match before selecting the same word.
      const [code, result] = await client.request(ControlCommand.TestGoToFindMatch, [query, query]);
      if (code !== 0) throw new Error(`could not activate first match: ${result}`);
    }
    await client.seedTextSelection(1, 0, 8);
    const selection = String((await client.request(ControlCommand.TestSelectionVars, ["${selection}"]))[1] ?? "");
    if (!/^expanded=Selected$/m.test(selection)) throw new Error(`unexpected selection ${selection}`);
    const position = String(
      (await client.request(ControlCommand.TestSelectionVars, ["${selectionPosition}"]))[1] ?? "",
    );
    const match = /^expanded=(-?\d+),(-?\d+),(\d+),(\d+)$/m.exec(position);
    if (!match) throw new Error(`selection position missing: ${position}`);
    const window = getWindowRect(canvas);
    const left = Number(match[1]) - window.left - 2;
    const top = Number(match[2]) - window.top - 2;
    const right = left + Number(match[3]) + 4;
    const bottom = top + Number(match[4]) + 4;
    repaintWindow(canvas);
    let selected = 0,
      search = 0;
    const deadline = Date.now() + 8000 * SLOW_BUILD_FACTOR;
    while (Date.now() < deadline) {
      if (!captureWindowToPng(canvas, shot)) throw new Error("capture failed");
      const image = loadPng(shot);
      selected = search = 0;
      for (let y = 0; y < image.h; y++)
        for (let x = 0; x < image.w; x++) {
          const a = pngPixel(before, x, y),
            b = pngPixel(image, x, y);
          if (matches(a, b, 0)) continue;
          if (x >= left && x < right && y >= top && y < bottom) selected++;
          else if (searchColors.some(([color, alpha]) => matches(b, blend(a, color, alpha)))) search++;
        }
      if (selected > 10 && search > 10) break;
      await sleep(50);
    }
    const summary = `${query}: selected=${selected} search=${search}`;
    if (selected <= 10 || search <= 10) throw new Error(summary);
    console.log(summary);
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
