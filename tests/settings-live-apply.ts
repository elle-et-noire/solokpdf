// Settings changed in the Settings window apply to every open tab at once
// (ADR-033): FullPathInTitle renames the frame and every tab, the one in the
// background too; ReloadModifiedDocuments stops and starts watching open files;
// TabWidth resizes the tabs; SearchUIFloating swaps an open find bar for the window;
// NoHomeTab adds and closes Home; CustomScreenDPI rescales a page; HelpTheme
// re-themes an open manual; Fullscreen.ShowMenubar shows the menu bar in full screen;
// UIFontName, UIFontSize and TreeFontName re-font the tabs, the Outline and the rows;
// a color swatch opens the palette, whose pick applies and keeps an #aarrggbb alpha.
// On PDFium and MuPDF tabs: AutoGenerateTOC builds an outline, ShowAnnotationAuthorInTooltip
// rebuilds comment tips, DisableJavaScript stops form scripts; on MuPDF,
// EngineeringDrawingEnhance = auto runs the CAD detection.
//
// Run: bun tests/settings-live-apply.ts [--no-build]

import { writeFileSync } from "node:fs";
import { join } from "node:path";
import { type ControlClient, ControlCommand } from "./control.ts";
import { makePdf as makeHeadingsPdf } from "./issue-5724.ts";
import {
  assemblePdf,
  cmdId,
  makeOnePagePdf,
  makeTopBottomPdf,
  pollUntil,
  runStandalone,
  USE_NG,
  writeAppdata,
} from "./util.ts";
import {
  clickAt,
  killAndWait,
  launchControlled,
  sendCommand,
  sendCommandSync,
  waitToolWindow,
} from "./win-automation.ts";
import { findTopWindow, findVisibleChildWindow, getWindowText } from "./winapi.ts";

const kTag = "settings-live-apply";
// a reload takes two 500 ms auto-reload ticks after the change notification
const kNoReloadWaitMs = 2500;

async function adv(client: ControlClient, action: string): Promise<string> {
  const res = await pollUntil(
    () => client.request(ControlCommand.TestAdvSettingsRows, [action, 0]),
    (r) => r[0] !== 2,
    { error: (r) => `${kTag}: ${action}: ${r[1]}` },
  );
  if (res[0] !== 0) throw new Error(`${kTag}: ${action}: ${res[1]}`);
  return String(res[1]);
}

async function tabTexts(client: ControlClient): Promise<string[]> {
  const res = await client.request(ControlCommand.TestTabWidths, []);
  return [...String(res[1]).matchAll(/^dx=\d+ text=(.*)$/gm)].map((m) => m[1]!);
}

async function widestTab(client: ControlClient): Promise<number> {
  const res = await client.request(ControlCommand.TestTabWidths, []);
  return Math.max(...[...String(res[1]).matchAll(/^dx=(\d+) /gm)].map((m) => Number(m[1])));
}

async function findUi(client: ControlClient, action = "state"): Promise<string> {
  return String((await client.request(ControlCommand.TestFindUiState, [action]))[1]);
}

async function currentPdf(client: ControlClient, args: (string | number)[]): Promise<string> {
  const res = await client.request(ControlCommand.TestCurrentPdf, args);
  return res[0] === 0 ? String(res[1]) : "";
}

async function zoomReal(client: ControlClient): Promise<number> {
  return Number(/zoom=([\d.]+)/.exec(await currentPdf(client, ["zoom-real"]))?.[1] ?? 0);
}

async function manualTheme(client: ControlClient): Promise<string> {
  const res = await client.request(ControlCommand.TestManual, ["eval", "window.SumatraManualTheme"]);
  return res[0] === 0 ? String(res[1]) : "";
}

async function selectTab(client: ControlClient, idx: number): Promise<void> {
  await client.request(ControlCommand.TestSelectTab, [idx]);
  await client.waitForRenderIdle();
}

async function hasToc(client: ControlClient): Promise<boolean> {
  return (await client.request(ControlCommand.TestTocNavigate, [1]))[0] === 0;
}

async function formValue(client: ControlClient, value: string): Promise<string> {
  const res = await client.setFormField(1, 0, value);
  return /after='([^']*)'/.exec(String(res[1]))?.[1] ?? String(res[1]);
}

// a comment with an author, a text field whose keystroke script marks what it commits,
// and for MuPDF a raster drawing the CAD detection takes for one
function documentFiles(dir: string, engine: string): string[] {
  const files = [join(dir, "headings.pdf"), join(dir, "comment.pdf"), join(dir, "form.pdf")];
  writeFileSync(files[0]!, makeHeadingsPdf({ outlines: false }));
  writeFileSync(
    files[1]!,
    makeOnePagePdf({
      annots: ["<< /Type /Annot /Subtype /Text /Rect [100 600 120 620] /Contents (Note) /T (Tester) >>"],
    }),
    "latin1",
  );
  writeFileSync(
    files[2]!,
    assemblePdf([
      "<< /Type /Catalog /Pages 2 0 R /AcroForm << /Fields [4 0 R] /DR << /Font << /Helv 5 0 R >> >> >> >>",
      "<< /Type /Pages /Count 1 /Kids [3 0 R] >>",
      "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 600 700] /Annots [4 0 R] >>",
      "<< /Type /Annot /Subtype /Widget /FT /Tx /T (name) /Rect [100 300 500 350] /P 3 0 R /F 4 /DA (/Helv 18 Tf 0 g) /AA << /K 6 0 R >> >>",
      "<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>",
      '<< /S /JavaScript /JS (if \\(event.willCommit\\) event.value = "js:" + event.value;) >>',
    ]),
    "latin1",
  );
  if (engine !== "mupdf") return files;

  const img = 64;
  let hex = "";
  for (let y = 0; y < img; y++) {
    for (let x = 0; x < img; x++) hex += x % 16 === 0 || y % 16 === 0 ? "000000" : "ffffff";
  }
  const content = "q 800 0 0 800 0 0 cm /Im0 Do Q";
  files.push(join(dir, "drawing.pdf"));
  writeFileSync(
    files[3]!,
    assemblePdf([
      "<< /Type /Catalog /Pages 2 0 R >>",
      "<< /Type /Pages /Count 1 /Kids [3 0 R] >>",
      "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 800 800] /Resources << /XObject << /Im0 5 0 R >> >> /Contents 4 0 R >>",
      `<< /Length ${content.length} >>\nstream\n${content}\nendstream`,
      `<< /Type /XObject /Subtype /Image /Width ${img} /Height ${img} /ColorSpace /DeviceRGB /BitsPerComponent 8 /Filter /ASCIIHexDecode /Length ${hex.length + 1} >>\nstream\n${hex}>\nendstream`,
    ]),
    "latin1",
  );
  return files;
}

// settings read by a document's engine, changed while it is open
async function documentSettings(engine: string): Promise<void> {
  const tag = `${kTag} (${engine})`;
  const dir = writeAppdata(`${kTag}-${engine}`, "UiLanguage = en\nUseTabs = true\nRestoreSession = false\n");
  const { proc, client, frame } = await launchControlled(["-appdata", dir, ...documentFiles(dir, engine)], {
    env: { SOLOKPDF_ENGINE: engine },
  });
  try {
    await client.waitForRenderIdle();
    sendCommand(frame, cmdId("CmdAdvancedSettings"));
    await waitToolWindow(client, proc.pid!, "advanced-settings", { title: "Settings" });

    await selectTab(client, 0);
    if (await hasToc(client)) throw new Error(`${tag}: an outline without AutoGenerateTOC`);
    await adv(client, "activate=AutoGenerateTOC");
    await pollUntil(
      () => hasToc(client),
      (ok) => ok,
      { error: `${tag}: AutoGenerateTOC built no outline for the open document` },
    );

    await selectTab(client, 1);
    const tips = await pollUntil(
      () => currentPdf(client, ["comments", 1]),
      (t) => t.includes("Note"),
      { error: (t) => `${tag}: comment tips: ${t}` },
    );
    if (tips.includes("Tester")) throw new Error(`${tag}: author shown by default: ${tips}`);
    await adv(client, "activate=ShowAnnotationAuthorInTooltip");
    await pollUntil(
      () => currentPdf(client, ["comments", 1]),
      (t) => t.includes("Tester"),
      { error: (t) => `${tag}: ShowAnnotationAuthorInTooltip left the tips as ${t}` },
    );

    await selectTab(client, 2);
    const scripted = await formValue(client, "one");
    if (scripted !== "js:one") throw new Error(`${tag}: the keystroke script did not run: ${scripted}`);
    await adv(client, "activate=DisableJavaScript");
    const plain = await formValue(client, "two");
    if (plain !== "two") throw new Error(`${tag}: a script ran after DisableJavaScript: ${plain}`);

    if (engine === "mupdf") {
      await selectTab(client, 3);
      if ((await currentPdf(client, ["cad"])) !== "active=0") throw new Error(`${tag}: CAD enhanced while off`);
      await adv(client, "choose=EngineeringDrawingEnhance=auto");
      await pollUntil(
        () => currentPdf(client, ["cad"]),
        (s) => s === "active=1",
        { error: (s) => `${tag}: EngineeringDrawingEnhance = auto left CAD ${s}` },
      );
    }
    console.log(`${tag}: OK`);
  } finally {
    await client.quit().catch(() => {});
    client.close();
    await killAndWait(proc);
  }
}

export async function testit(): Promise<void> {
  if (USE_NG) {
    console.log(`SKIP ${kTag}: ng has no settings window`);
    return;
  }
  await windowSettings();
  for (const engine of ["pdfium", "mupdf"]) await documentSettings(engine);
}

// "tabs=Segoe UI/12" from the fonts report
function fontOf(report: string, what: string): string {
  return new RegExp(`^${what}=(.*)$`, "m").exec(report)?.[1] ?? "";
}

// The font settings pick from the installed fonts, typing filters the list, and
// the tabs, the Outline and the Settings rows take a change at once
async function checkFonts(client: ControlClient): Promise<void> {
  const kFace = "Courier New";
  const filtered = await adv(client, "filter=UIFontName=courier n");
  const shown = /shown=(\d+) of=(\d+) first=(.*)$/m.exec(filtered);
  if (!shown || +shown[1]! >= +shown[2]! || shown[3] !== kFace || !filtered.includes(`UIFontName=${kFace} `))
    throw new Error(`${kTag}: typing into UIFontName: ${filtered}`);
  for (const what of ["tabs", "tree", "rows"]) {
    await pollUntil(
      () => adv(client, "fonts"),
      (r) => fontOf(r, what).startsWith(`${kFace}/`),
      { error: (r) => `${kTag}: UIFontName left the ${what} in ${fontOf(r, what)}` },
    );
  }

  await adv(client, "set=UIFontSize=24");
  await pollUntil(
    () => adv(client, "fonts"),
    (r) => fontOf(r, "tabs") === `${kFace}/24`,
    { error: (r) => `${kTag}: UIFontSize left the tabs in ${fontOf(r, "tabs")}` },
  );
  const tree = await adv(client, "filter=TreeFontName=Arial");
  if (!tree.includes("TreeFontName=Arial ")) throw new Error(`${kTag}: TreeFontName: ${tree}`);
  await pollUntil(
    () => adv(client, "fonts"),
    (r) => fontOf(r, "tree") === "Arial/24",
    { error: (r) => `${kTag}: TreeFontName left the Outline in ${fontOf(r, "tree")}` },
  );
  const bad = await adv(client, "filter=UIFontName=no such font");
  if (!/error=\S/.test(bad) || !bad.includes(`UIFontName=${kFace} `))
    throw new Error(`${kTag}: an unknown font was taken: ${bad}`);

  await adv(client, "choose=TreeFontName=automatic");
  await adv(client, "choose=UIFontName=");
  await adv(client, "set=UIFontSize=0");
  const back = await adv(client, "fonts");
  if (fontOf(back, "tabs").startsWith(`${kFace}/`)) throw new Error(`${kTag}: Default kept ${fontOf(back, "tabs")}`);
}

// a setting's value in the row dump: "... value=#6581ff ..."
async function rowValue(client: ControlClient, name: string): Promise<string> {
  return /value=(\S*)/.exec(await adv(client, `row=${name}`))?.[1] ?? "";
}

// Clicking a color's swatch opens the palette; a swatch applies at once, and
// an #aarrggbb setting keeps its alpha
async function checkColorPicker(client: ControlClient, pid: number): Promise<void> {
  for (const [name, alpha] of [
    ["ForwardSearch.HighlightColor", ""],
    ["ReadingBar.Background", "66"],
  ] as const) {
    const before = await rowValue(client, name);
    const popup = await adv(client, `color=${name}`);
    const placed = /placed=(-?\d+),(-?\d+)/.exec(popup);
    const host = findTopWindow(pid, "SumatraAnnotColorPopup");
    const swatches = [...popup.matchAll(/#([0-9a-f]{6,8}):(-?\d+),(-?\d+),(\d+),(\d+):0/g)];
    const sw = swatches.find((m) => m[1]!.slice(-6) !== before.slice(-6));
    if (!placed || !host || !sw) throw new Error(`${kTag}: ${name} palette: ${popup}`);
    const [x, y, dx, dy] = [+sw[2]! - +placed[1]!, +sw[3]! - +placed[2]!, +sw[4]!, +sw[5]!];
    await clickAt(host, x + (dx >> 1), y + (dy >> 1), 0);
    const want = `#${alpha}${sw[1]!.slice(-6)}`;
    await pollUntil(
      () => rowValue(client, name),
      (v) => v === want,
      { error: (v) => `${kTag}: ${name} is ${v} after picking ${want} (was ${before})` },
    );
  }
}

async function windowSettings(): Promise<void> {
  const dir = writeAppdata(kTag, "UiLanguage = en\nUseTabs = true\nFullPathInTitle = false\nRestoreSession = false\n");
  const a = join(dir, "alpha.pdf");
  const b = join(dir, "beta.pdf");
  writeFileSync(a, makeTopBottomPdf(1));
  writeFileSync(b, makeTopBottomPdf(1));
  const { proc, client, frame } = await launchControlled(["-appdata", dir, a, b]);
  try {
    await client.waitForRenderIdle();
    const before = await tabTexts(client);
    if (!before.includes("alpha.pdf") || !before.includes("beta.pdf")) {
      throw new Error(`${kTag}: tabs at start: ${before.join(", ")}`);
    }
    sendCommand(frame, cmdId("CmdAdvancedSettings"));
    await waitToolWindow(client, proc.pid!, "advanced-settings", { title: "Settings" });
    await adv(client, "activate=FullPathInTitle");
    const after = await pollUntil(
      () => tabTexts(client),
      (t) => t.includes(a) && t.includes(b),
      { error: (t) => `${kTag}: FullPathInTitle left the tabs as ${t.join(", ")}` },
    );
    if (!getWindowText(frame).startsWith(b)) {
      throw new Error(`${kTag}: frame title is "${getWindowText(frame)}" (tabs: ${after.join(", ")})`);
    }

    // ReloadModifiedDocuments off: a change on disk leaves the open document alone
    await adv(client, "activate=ReloadModifiedDocuments");
    writeFileSync(b, makeTopBottomPdf(2));
    await Bun.sleep(kNoReloadWaitMs);
    const off = await client.chapterInfo();
    if (off.pageCount !== 1) throw new Error(`${kTag}: reloaded with ReloadModifiedDocuments off`);
    // on again: the open document is watched
    await adv(client, "activate=ReloadModifiedDocuments");
    writeFileSync(b, makeTopBottomPdf(3));
    await pollUntil(
      () => client.chapterInfo(),
      (i) => i.pageCount === 3,
      { error: (i) => `${kTag}: not reloaded after ReloadModifiedDocuments on (pages: ${i.pageCount})` },
    );

    const wide = await widestTab(client);
    await adv(client, "set=TabWidth=80");
    await pollUntil(
      () => widestTab(client),
      (dx) => dx < wide,
      { error: (dx) => `${kTag}: TabWidth left the tabs at ${dx}px (was ${wide}px)` },
    );

    await checkFonts(client);
    await checkColorPicker(client, proc.pid!);

    await findUi(client, "show-all");
    if (!/ compact=1 floating=0 /.test(await findUi(client))) throw new Error(`${kTag}: find bar did not open`);
    await adv(client, "activate=SearchUIFloating");
    await pollUntil(
      () => findUi(client),
      (state) => / compact=0 floating=1 /.test(state),
      { error: (state) => `${kTag}: SearchUIFloating left the find UI as ${state}` },
    );

    const nTabs = (await tabTexts(client)).length;
    await adv(client, "activate=NoHomeTab");
    await pollUntil(
      () => tabTexts(client),
      (t) => t.length === nTabs + 1,
      { error: (t) => `${kTag}: NoHomeTab off left ${t.length} tabs` },
    );
    await adv(client, "activate=NoHomeTab");
    await pollUntil(
      () => tabTexts(client),
      (t) => t.length === nTabs,
      { error: (t) => `${kTag}: NoHomeTab on left ${t.length} tabs` },
    );

    // more dots per inch at the same zoom draw the page larger; a fit zoom would not
    sendCommandSync(frame, cmdId("CmdZoomActualSize"));
    await client.waitForRenderIdle();
    const zoom = await zoomReal(client);
    await adv(client, "set=CustomScreenDPI=300");
    await pollUntil(
      () => zoomReal(client),
      (z) => z > zoom * 1.5,
      { error: (z) => `${kTag}: CustomScreenDPI left the page at ${z} (was ${zoom})` },
    );

    if ((await client.request(ControlCommand.TestManual, ["open"]))[0] !== 0) {
      console.log(`SKIP ${kTag} HelpTheme: no WebView2`);
    } else {
      await pollUntil(
        () => manualTheme(client),
        (t) => t === '"system"',
        { error: (t) => `${kTag}: the manual's theme is ${t}` },
      );
      await adv(client, "choose=HelpTheme=dark");
      await pollUntil(
        () => manualTheme(client),
        (t) => t === '"dark"',
        { error: (t) => `${kTag}: HelpTheme left the open manual ${t}` },
      );
    }

    // full screen keeps its menu bar in a rebar
    sendCommand(frame, cmdId("CmdToggleFullscreen"));
    await pollUntil(
      async () => String((await client.request(ControlCommand.TestDisplayMode, ["get"]))[1]),
      (mode) => / fullscreen=1 /.test(mode),
      { error: (mode) => `${kTag}: not in full screen: ${mode}` },
    );
    if (findVisibleChildWindow(frame, "ReBarWindow32")) throw new Error(`${kTag}: a menu bar in full screen`);
    await adv(client, "activate=Fullscreen.ShowMenubar");
    await pollUntil(
      async () => findVisibleChildWindow(frame, "ReBarWindow32"),
      (hwnd) => hwnd !== 0,
      { error: `${kTag}: Fullscreen.ShowMenubar showed no menu bar in full screen` },
    );
    console.log(`${kTag}: OK`);
  } finally {
    await client.quit().catch(() => {});
    client.close();
    await killAndWait(proc);
  }
}

if (import.meta.main) await runStandalone(testit);
