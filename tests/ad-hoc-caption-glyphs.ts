// The title bar's menu and window buttons and the tab bar's "+" are toolbar icons (ADR-024):
// 24-unit SVGs at the toolbar's icon size, stroke 1 unit (SolokPDF: Fluent's 1.2, ADR-029), drawn
// the way the toolbar draws its icons. Each glyph's ink, summed over its button, must match what the toolbar's next-page
// arrow shows per unit of stroke, at 100/150/200%. Upstream's hamburger was rect.dy / 8 px
// thick, and the earlier crisp minimize line and "+" were solid 1-2 px bars.
import { ControlCommand } from "./control.ts";
import { APP_NAME, cmdId, makeBlankPdf, runStandalone, tmpPath, writeAppdata } from "./util.ts";
import { writeFileSync } from "node:fs";
import { killAndWait, launchControlled } from "./win-automation.ts";
import { captureWindowPixels, findChildWindow, sendMessage, sleep } from "./winapi.ts";

const kScales = [100, 150, 200];
const kToolbarSize = 18;
const WM_NCACTIVATE = 0x0086;
// a glyph whose ink is this far off the toolbar's weight fails
const kTolerance = 0.3;

type Cap = { w: number; h: number; data: Uint8Array };
type Box = { x: number; y: number; dx: number; dy: number };

function gray(c: Cap, x: number, y: number): number {
  const i = (y * c.w + x) * 4;
  return (c.data[i]! + c.data[i + 1]! + c.data[i + 2]!) / 3;
}

// ChromeIconPx: the toolbar size scaled like MulDiv, rounded up to 4
function iconPx(pct: number): number {
  const scaled = Math.round((kToolbarSize * pct) / 100);
  return Math.ceil(scaled / 4) * 4;
}

// SolokPDF draws the glyphs at Fluent's stroke weight (ADR-029)
const kGlyphStroke = APP_NAME === "SolokPDF" ? 1.2 : 1;

// area of round-capped lines of these lengths (24-unit box) at this stroke, in pixels
function strokeArea(px: number, lengths: number[], overlaps = 0, stroke = kGlyphStroke): number {
  const k = px / 24;
  const w = stroke * k;
  const caps = (Math.PI * w * w) / 4;
  return lengths.reduce((a, l) => a + l * k * w + caps, 0) - overlaps * w * w;
}

// coverage summed over a button: 0 at its background, 1 at black (Light's text)
function measuredInk(c: Cap, b: Box): number {
  const bg = gray(c, b.x + 1, b.y + 1);
  let sum = 0;
  for (let y = b.y; y < b.y + b.dy; y++) {
    for (let x = b.x; x < b.x + b.dx; x++) {
      sum += Math.max(0, Math.min(1, (bg - gray(c, x, y)) / bg));
    }
  }
  return sum;
}

// SolokPDF's next-page icon is Fluent's chevron_down_20_regular (ADR-029): its
// filled area in the icon's 20-unit box
const kFluentChevronArea = 16.3;

// ink per pixel of stroke area of the toolbar's next-page icon (gIconPageNext)
async function toolbarWeight(s: Awaited<ReturnType<typeof launchControlled>>, px: number): Promise<number> {
  const raw = String((await s.client.request(ControlCommand.TestToolbarButtons, []))[1]);
  const re = new RegExp(`^idx=\\d+ cmd=${cmdId("CmdGoToNextPage")} hidden=0 rect=(\\d+),(\\d+),(\\d+),(\\d+)`, "m");
  const m = re.exec(raw);
  const toolbar = findChildWindow(s.frame, "SUMATRA_VIRT_TOOLBAR");
  const cap = toolbar ? captureWindowPixels(toolbar, "client") : null;
  if (!m || !cap) throw new Error(`no next-page button: ${raw}`);
  const [x0, y0, x1, y1] = m.slice(1).map(Number) as [number, number, number, number];
  const diagonal = 6 * Math.SQRT2;
  const area =
    APP_NAME === "SolokPDF" ? kFluentChevronArea * (px / 20) ** 2 : strokeArea(px, [14, diagonal, diagonal], 1, 1);
  return measuredInk(cap, { x: x0, y: y0, dx: x1 - x0, dy: y1 - y0 }) / area;
}

async function checkScale(pct: number, pdf: string): Promise<void> {
  const dir = writeAppdata(`caption-glyphs-${pct}`, "Theme = Light\nToolbar = show\n");
  const s = await launchControlled(["-appdata", dir, pdf], { env: { SUMATRA_DPI_OVERRIDE: String(pct) } });
  try {
    await s.client.request(ControlCommand.SetNotificationsEnabled, [0]);
    await s.client.waitForRenderIdle();
    // the hidden desktop leaves the window inactive: active glyphs take the text color
    sendMessage(s.frame, WM_NCACTIVATE, 1, 0);
    await sleep(200);
    const layout = await s.client.layout("get");
    const node = (path: string) => {
      const n = layout.nodes.find((n) => n.path === path);
      if (!n || !n.visible || n.rect.dx <= 0) throw new Error(`no ${path} in the caption`);
      return n.rect;
    };
    const plus = (await s.client.virtTree()).find((c) => c.kind === "tabsPlus");
    if (!plus) throw new Error("no + button");
    const frame = captureWindowPixels(s.frame, "client");
    const tabs = captureWindowPixels(plus.hwnd, "client");
    if (!frame || !tabs) throw new Error("capture failed");

    const px = iconPx(pct);
    const weight = await toolbarWeight(s, px);
    const glyphs: [string, Cap, Box, number][] = [
      ["menu", frame, node("caption/0/1"), strokeArea(px, [16, 16, 16])],
      ["minimize", frame, node("caption/0/6"), strokeArea(px, [12])],
      ["plus", tabs, plus.rect, strokeArea(px, [14, 14], 1)],
    ];
    const out: string[] = [];
    const errors: string[] = [];
    for (const [name, cap, box, area] of glyphs) {
      const got = measuredInk(cap, box) / area;
      out.push(`${name} ${got.toFixed(2)}`);
      if (Math.abs(got - weight) > weight * kTolerance) {
        errors.push(`${name}: ${got.toFixed(2)} ink per stroke pixel, the toolbar's icons ${weight.toFixed(2)}`);
      }
    }
    console.log(`${pct}% (icon ${px}px): toolbar ${weight.toFixed(2)}, ${out.join(", ")}`);
    if (errors.length > 0) throw new Error(errors.join("\n"));
  } finally {
    await s.client.request(ControlCommand.Quit, []).catch(() => {});
    s.client.close();
    await killAndWait(s.proc);
  }
}

export async function testit(): Promise<void> {
  // two pages: on page 1 the next-page arrow is enabled, in the text color like the glyphs
  const pdf = tmpPath("caption-glyphs.pdf");
  writeFileSync(pdf, makeBlankPdf(2), "latin1");
  const errors: string[] = [];
  for (const pct of kScales) {
    await checkScale(pct, pdf).catch((e) => errors.push(`${pct}%: ${e instanceof Error ? e.message : e}`));
  }
  if (errors.length > 0) throw new Error(errors.join("\n"));
}

if (import.meta.main) await runStandalone(testit);
