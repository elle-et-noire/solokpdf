// SolokPDF's default toolbar is one row of three groups (ADR-029); custom layouts
// can wrap. Annotation tools share the row (ADR-027, ADR-031): those that don't
// fit go in an overflow drop-down, and Save takes room from main buttons first.
//
// Run: bun tests/toolbar-wrap.ts [--no-build]

import { copyFileSync, readFileSync } from "node:fs";
import { join } from "node:path";
import { type ControlClient, ControlCommand } from "./control.ts";
import { APP_NAME, cmdId, pollUntil, ROOT, runStandalone, tmpPath, USE_NG, writeAppdata } from "./util.ts";
import {
  clickAt,
  findCanvas,
  killAndWait,
  launchControlled,
  paletteState,
  waitForContextMenu,
  waitForPalette,
} from "./win-automation.ts";
import {
  captureWindowToPng,
  enumWindows,
  findChildWindow,
  getClientRect,
  getMenuItemChecked,
  getMenuItemCount,
  getMenuItemDisabled,
  getMenuItemId,
  getMenuItemText,
  getPopupMenuHandle,
  getSubMenu,
  getWindowRect,
  getWindowPid,
  getWindowText,
  getWorkArea,
  packCoords,
  postMessage,
  sendMessage,
  sleep,
  VK_ESCAPE,
  WM_COMMAND,
  WM_CLOSE,
  WM_KEYDOWN,
} from "./winapi.ts";

// Wide and compact reader layouts at 125%.
const kWideDx = 1560;
const kNarrowDx = 430;
const kScalePercent = 125;
const kMinWidthScale = 200;
const wideButtons = ["CmdNavigateBack", "CmdNavigateForward", "CmdToggleTrimEmptyMargins", "CmdCommandPalette"];
const customLayout =
  "CmdOpenFile CmdPrint | PageInfo CmdGoToPrevPage CmdGoToNextPage | CmdNavigateBack CmdNavigateForward | " +
  "CmdZoomFitWidthAndContinuous CmdZoomFitPageAndSinglePage CmdRotateLeft CmdRotateRight CmdZoomOut CmdZoomIn | " +
  "CmdFindFirst";

async function toolbarDy(client: ControlClient): Promise<{ dy: number; top: number }> {
  const raw = String((await client.request(ControlCommand.TestLayout, []))[1] ?? "");
  const m = /item name=toolbar visible=1 rect=-?\d+,-?\d+,\d+,(\d+)/.exec(raw);
  const canvas = /item name=canvas visible=1 rect=-?\d+,(-?\d+),/.exec(raw);
  if (!m || !canvas) {
    throw new Error(`toolbar-wrap: no toolbar or canvas in the layout: ${raw}`);
  }
  return { dy: +m[1]!, top: +canvas[1]! };
}

type Measured = { dy: number; editDy: number; top: number; editTop: number; more: boolean; readingMore: boolean };

type Rect = { x: number; y: number; right: number; bottom: number };

function buttonRect(raw: string, name: string): Rect | null {
  const m = new RegExp(`^idx=\\d+ cmd=${cmdId(name)} hidden=0 rect=(\\d+),(\\d+),(\\d+),(\\d+) text=\\S`, "m").exec(
    raw,
  );
  if (!m) return null;
  const [x, y, right, bottom] = m.slice(1).map(Number) as [number, number, number, number];
  return { x, y, right, bottom };
}

// ADR-029: one group at each edge, the annotation tools centered between them
function checkGroupedLayout(raw: string, hwnd: number): void {
  const m = /^metrics grouped=(\d) row=(\d+) fill=(\d+) icon=(\d+) dpi=(\d+)$/m.exec(raw);
  if (!m) throw new Error(`no toolbar metrics: ${raw}`);
  const [grouped, row, fill, icon, dpi] = m.slice(1).map(Number) as [number, number, number, number, number];
  const scale = (dip: number) => Math.trunc((dip * dpi + 48) / 96);
  const wantIcon = scale(20);
  const wantFill = Math.max(scale(32), wantIcon + 2 * scale(6));
  const got = JSON.stringify({ grouped, row, fill, icon });
  const want = JSON.stringify({ grouped: 1, row: wantFill + scale(4), fill: wantFill, icon: wantIcon });
  if (got !== want) throw new Error(`toolbar metrics at ${dpi} dpi: ${got}, want ${want}`);

  const names = ["CmdToggleSidebar", "CmdZoomOut", "CmdZoomIn", "CmdZoomFitPage", "CmdZoomFitWidth", "CmdGoToPrevPage"];
  names.push("CmdGoToNextPage", "CmdOpenFile", "CmdFindFirst");
  const rects = new Map<string, Rect>();
  for (const name of names) {
    const r = buttonRect(raw, name);
    if (!r) throw new Error(`${name} is missing from the wide toolbar: ${raw}`);
    if (r.y !== 0 || r.bottom !== row || r.right - r.x !== row) {
      throw new Error(`${name}'s cell is not ${row} px square in the first row: ${JSON.stringify(r)}`);
    }
    rects.set(name, r);
  }
  const gaps = [...raw.matchAll(/^group-gap idx=\d+ hidden=0 rect=(\d+),(\d+),(\d+),(\d+)$/gm)].map((g) =>
    g.slice(1).map(Number),
  );
  if (gaps.length !== 2) throw new Error(`want 2 group gaps: ${raw}`);
  const [[g1x, , g1r], [g2x, , g2r]] = gaps as [number[], number[]];
  const tools = [...raw.matchAll(/^annotation-idx=\d+ cmd=\d+ hidden=0 enabled=\d rect=(\d+),\d+,(\d+),/gm)];
  if (tools.length === 0) throw new Error(`no annotation tools on the wide toolbar: ${raw}`);
  const edit = { x: Number(tools[0]![1]), right: Number(tools[tools.length - 1]![2]) };
  // the More actions button ends the row when buttons overflow
  const rights = [...raw.matchAll(/^(?:idx=\d+ cmd=\d+ hidden=0|toolbar-more visible=1) rect=\d+,0,(\d+),/gm)].map(
    (r) => Number(r[1]),
  );
  const rowEnd = Math.max(...rights);
  if (rects.get("CmdToggleSidebar")!.x >= row / 2 || rowEnd <= getClientRect(hwnd).right - row / 2) {
    throw new Error(`the left and right groups are not at the edges: ${raw}`);
  }
  if (rects.get("CmdGoToNextPage")!.right > g1x! || rects.get("CmdOpenFile")!.x < g2r!) {
    throw new Error(`the left or right group crosses a group gap: ${raw}`);
  }
  if (edit.x < g1r! || edit.right > g2x! || Math.abs(g1r! - g1x! - (g2r! - g2x!)) > 1) {
    throw new Error(`the tools are not centered between the groups: ${JSON.stringify({ g1x, g1r, edit, g2x, g2r })}`);
  }
}

async function checkTabCloseTarget(client: ControlClient): Promise<void> {
  const cls = "SumatraTabsCtrlClass";
  const items = await client.virtTree(cls);
  const close = items.find((item) => item.kind === "virtCtrlCloseButton")?.rect;
  const tab = items.find(
    (item) =>
      item.kind === "tabCtrl" && close && close.x >= item.rect.x && close.x + close.dx <= item.rect.x + item.rect.dx,
  )?.rect;
  if (!tab || !close || close.y <= tab.y || close.y + close.dy >= tab.y + tab.dy)
    throw new Error(`The tab's close target must sit inside the tab: ${JSON.stringify(items)}`);
  const x = close.x + Math.floor(close.dx / 2);
  const top = await client.virtHit(cls, x, tab.y);
  const center = await client.virtHit(cls, x, close.y + Math.floor(close.dy / 2));
  if (top?.kind !== "tabCtrl" || center?.kind !== "virtCtrlCloseButton")
    throw new Error(`Unexpected tab hits above and on the close button: ${top?.kind}, ${center?.kind}`);
}

// the page arrows yield last (ADR-013)
async function checkReaderButtons(
  client: ControlClient,
  frame: number,
  hwnd: number,
  width: number,
  pid: number,
  layout: "default" | "custom",
): Promise<void> {
  const wide = width > kNarrowDx;
  const optional = layout === "custom";
  const readButtons = async () => String((await client.request(ControlCommand.TestToolbarButtons, []))[1]);
  const raw = await readButtons();
  const button = (name: string, layout = raw) => {
    const r = buttonRect(layout, name);
    if (!r) throw new Error(`${name} is missing or unnamed: ${layout}`);
    if (r.y !== 0 || r.right > getClientRect(hwnd).right)
      throw new Error(`${name} is outside the first row: ${layout}`);
    return { x: Math.floor((r.x + r.right) / 2), y: Math.floor((r.y + r.bottom) / 2) };
  };
  if (!optional) {
    for (const cmd of ["CmdFindFirst", "CmdToggleSidebar"]) button(cmd);
  }
  for (const cmd of ["Highlight", "Underline", "Squiggly", "StrikeOut"]) {
    if (new RegExp(`^annotation-idx=\\d+ cmd=${cmdId(`CmdCreateAnnot${cmd}`)} `, "m").test(raw)) {
      throw new Error(`${cmd} is still in the annotation tools or overflow: ${raw}`);
    }
  }
  if (!optional && wideButtons.some((cmd) => buttonRect(raw, cmd))) {
    throw new Error(`An optional button is visible in the default toolbar: ${raw}`);
  }
  if (!wide) {
    const more = /^toolbar-more visible=1 rect=(\d+),0,(\d+),(\d+)/m.exec(raw);
    if (!more) throw new Error(`The narrow toolbar has no More actions button in its first row: ${raw}`);
    await clickAt(hwnd, Math.floor((+more[1]! + +more[2]!) / 2), Math.floor(+more[3]! / 2), 0, 0, client);
    const popup = await waitForContextMenu(3000, frame);
    if (!popup) throw new Error("More actions did not open its menu");
    const menu = getPopupMenuHandle(popup);
    try {
      const commands = Array.from({ length: getMenuItemCount(menu) }, (_, i) => getMenuItemId(menu, i));
      for (const hidden of ["CmdProperties", "CmdCommandPalette"]) {
        if (!commands.includes(cmdId(hidden))) throw new Error(`${hidden} is missing from More actions`);
      }
    } finally {
      postMessage(popup, WM_KEYDOWN, VK_ESCAPE, 0);
    }
  }
  if (optional) {
    for (const [cmd, title] of [
      ["CmdShowInFolder", "Navigate Files in Folder"],
      ["CmdProperties", "Document Properties"],
    ] as const) {
      const at = button(cmd);
      await clickAt(hwnd, at.x, at.y, 0, 0, client);
      const opened = await pollUntil(
        () => {
          let match = 0;
          enumWindows((window) => {
            if (getWindowPid(window) === pid && getWindowText(window) === title) match = window;
            return !match;
          });
          return match;
        },
        Boolean,
        { error: `${cmd} did not open ${title}` },
      );
      postMessage(opened, WM_CLOSE, 0, 0);
    }
  } else {
    if (wide) checkGroupedLayout(raw, hwnd);
    if (!/^annotation-more visible=1 rect=\d+,0,/m.test(raw)) {
      throw new Error(`The reading toolbar has no annotation menu: ${raw}`);
    }
  }
  for (const [cmd, page] of [
    ["CmdGoToNextPage", 2],
    ["CmdGoToPrevPage", 1],
  ] as const) {
    if (!wide && !buttonRect(raw, cmd)) continue;
    const at = button(cmd, await readButtons());
    await clickAt(hwnd, at.x, at.y, 0, 0, client);
    await pollUntil(
      () => client.chapterInfo(),
      (loc) => loc.page === page,
      { error: `${cmd} did not go to page ${page}` },
    );
  }
  if (width !== kWideDx) return;
  if (!new RegExp(`^annotation-idx=\\d+ cmd=${cmdId("CmdAnnotationHighlightBrush")} hidden=0 `, "m").test(raw)) {
    throw new Error(`Highlighter is missing from the wide toolbar: ${raw}`);
  }

  if (!optional) return;
  for (const cmd of wideButtons) button(cmd);
  await client.goToLocation(0, 2);
  for (const [cmd, page] of [
    ["CmdNavigateBack", 1],
    ["CmdNavigateForward", 2],
  ] as const) {
    const at = button(cmd);
    await clickAt(hwnd, at.x, at.y, 0, 0, client);
    await pollUntil(
      () => client.chapterInfo(),
      (loc) => loc.page === page,
      { error: `${cmd} did not return to page ${page}` },
    );
  }
  await client.goToLocation(0, 1);

  const selected = new RegExp(`^button-selected cmd=${cmdId("CmdToggleTrimEmptyMargins")}$`, "m");
  for (const enabled of [true, false]) {
    const trim = button("CmdToggleTrimEmptyMargins", await readButtons());
    await clickAt(hwnd, trim.x, trim.y, 0, 0, client);
    await pollUntil(readButtons, (dump) => selected.test(dump) === enabled, {
      error: (dump) => `Trim Empty Margins button selected state did not become ${enabled}:\n${dump}`,
    });
  }

  const palette = button("CmdCommandPalette", await readButtons());
  await clickAt(hwnd, palette.x, palette.y, 0, 0, client);
  const opened = await waitForPalette(client, frame);
  if (!opened.palette) throw new Error("The toolbar button did not open the command palette");
  postMessage(opened.palette, WM_CLOSE, 0, 0);
  await pollUntil(
    () => paletteState(client),
    (state) => !state.open,
  );
}

async function checkAnnotationOverflow(client: ControlClient, frame: number, hwnd: number, raw: string): Promise<void> {
  const more = /^toolbar-more visible=1 rect=(\d+),0,(\d+),(\d+) selected=1$/m.exec(raw);
  if (!more || !/^annotation-more visible=0 /m.test(raw)) {
    throw new Error(`The minimum-size toolbar needs one marked overflow button:\n${raw}`);
  }
  await clickAt(hwnd, Math.floor((+more[1]! + +more[2]!) / 2), Math.floor(+more[3]! / 2), 0, 0, client);
  const popup = await waitForContextMenu(3000, frame);
  if (!popup) throw new Error("More actions did not open at minimum width");
  try {
    const menu = getPopupMenuHandle(popup);
    const rows = Array.from({ length: getMenuItemCount(menu) }, (_, i) => i);
    const submenu = rows.find((i) => getMenuItemText(menu, i) === "Annotations");
    if (submenu === undefined) throw new Error("More actions did not include the Annotations submenu");
    const tools = getSubMenu(menu, submenu);
    const actions = Array.from({ length: getMenuItemCount(tools) }, (_, i) => getMenuItemId(tools, i));
    const save = actions.indexOf(cmdId("CmdSaveAnnotations"));
    const brush = actions.indexOf(cmdId("CmdAnnotationHighlightBrush"));
    if (save < 0 || getMenuItemDisabled(tools, save) || brush < 0 || !getMenuItemChecked(tools, brush)) {
      throw new Error("Annotation overflow did not offer Save and the checked highlighter");
    }
  } finally {
    postMessage(popup, WM_KEYDOWN, VK_ESCAPE, 0);
  }
}

async function measure(dx: number, png: string, custom = false, scale = kScalePercent): Promise<Measured> {
  const input = join(ROOT, "ext", "a-zlib", "zlib.3.pdf");
  const optional = custom && dx > kNarrowDx;
  const layout = optional
    ? `${customLayout} CmdShowInFolder CmdProperties CmdToggleTrimEmptyMargins CmdCommandPalette`
    : customLayout;
  const settings =
    "RestoreSession = false\nToolbar = show\nFilePicker = sumatrapdf\n" +
    (custom ? `ToolbarCustomLayout = ${layout}\n` : "");
  const appdata = writeAppdata(`toolbar-wrap-${dx}-${scale}`, settings);
  const pdf = join(appdata, "zlib.3.pdf");
  copyFileSync(input, pdf);
  const { proc, client, frame } = await launchControlled(
    ["-appdata", appdata, "-window-pos", `${dx}x700@0x0`, "-view", "single page", "-zoom", "fit page", pdf],
    APP_NAME === "SolokPDF" ? { env: { SUMATRA_DPI_OVERRIDE: String(scale) } } : undefined,
  );
  try {
    await client.waitForRenderIdle();
    await sleep(200);
    const { dy, top } = await toolbarDy(client);
    const bounds = getClientRect(frame);
    const outer = getWindowRect(frame);
    if (APP_NAME === "SolokPDF" && outer.right - outer.left !== dx) {
      throw new Error(`SolokPDF did not open at ${dx}px: width=${outer.right - outer.left}`);
    }
    console.log(
      `toolbar-wrap: requested=${dx} actual=${bounds.right - bounds.left} dpi=${(await client.request(ControlCommand.TestDpi, ["state"]))[1]}`,
    );
    const hwnd = findChildWindow(frame, "SUMATRA_VIRT_TOOLBAR");
    if (hwnd) {
      captureWindowToPng(hwnd, tmpPath(png));
    }
    const atMinimum = scale === kMinWidthScale;
    if (APP_NAME === "SolokPDF" && (!custom || optional) && !atMinimum) {
      await checkReaderButtons(client, frame, hwnd, dx, proc.pid!, optional ? "custom" : "default");
      await checkTabCloseTarget(client);
    }
    const readingMore = /^annotation-more visible=1 /m.test(
      String((await client.request(ControlCommand.TestToolbarButtons, []))[1]),
    );
    const canvas = findCanvas(frame);
    const cr = getClientRect(canvas);
    sendMessage(frame, WM_COMMAND, cmdId("CmdCreateAnnotText"), packCoords(cr.right >> 1, cr.bottom >> 1));
    await client.waitForRenderIdle();
    await sleep(200);
    const { dy: editDy, top: editTop } = await toolbarDy(client);
    const raw = String((await client.request(ControlCommand.TestToolbarButtons, []))[1]);
    const moreRect = /^annotation-more visible=1 rect=(\d+),(\d+),(\d+),(\d+)/m.exec(raw);
    const more = !!moreRect;
    if (moreRect && !custom && !atMinimum && (APP_NAME !== "SolokPDF" || dx === kNarrowDx)) {
      const hidden = /^annotation-idx=\d+ cmd=([1-9]\d*) hidden=1 .* text=(.*?) tip=/m.exec(raw);
      if (!hidden) throw new Error(`toolbar-wrap: the overflow button shows with every tool on the row: ${raw}`);
      const [, x, y, right, bottom] = moreRect.map(Number);
      await clickAt(hwnd, Math.floor((x! + right!) / 2), Math.floor((y! + bottom!) / 2), 0, 0, client);
      const item = new RegExp(`^dropdown-item idx=\\d+ cmd=${hidden[1]} `, "m");
      await pollUntil(
        async () => String((await client.request(ControlCommand.TestToolbarButtons, []))[1]),
        (dump) => item.test(dump),
        { error: `toolbar-wrap: the overflow drop-down does not list ${hidden[2]}` },
      );
    }
    if (hwnd) {
      captureWindowToPng(hwnd, tmpPath(png.replace(".png", "-edit.png")));
    }
    if (APP_NAME === "SolokPDF") {
      const save = new RegExp(
        `^annotation-idx=\\d+ cmd=${cmdId("CmdSaveAnnotations")} hidden=0 enabled=\\d rect=(\\d+),(\\d+),(\\d+),(\\d+).* tip=.*zlib\\.3\\.pdf`,
        "m",
      ).exec(raw);
      if (!atMinimum && (!save || +save[3]! > getClientRect(hwnd).right || +save[4]! > editDy)) {
        throw new Error(`The annotation save button is clipped or lacks its destination: ${raw}`);
      }
      if (dx === kNarrowDx && !custom) {
        const highlighter = cmdId("CmdAnnotationHighlightBrush");
        sendMessage(frame, WM_COMMAND, highlighter, 0);
        const readButtons = async () => String((await client.request(ControlCommand.TestToolbarButtons, []))[1]);
        const placed = await pollUntil(readButtons, (dump) =>
          dump.includes(`annotation-selected cmd=${highlighter}\n`),
        );
        if (atMinimum) {
          await checkAnnotationOverflow(client, frame, hwnd, placed);
          return { dy, editDy, top, editTop, more, readingMore };
        }
        const saveId = cmdId("CmdSaveAnnotations");
        const target = new RegExp(
          `^annotation-idx=\\d+ cmd=${saveId} hidden=0 enabled=1 rect=(\\d+),(\\d+),(\\d+),(\\d+)`,
          "m",
        ).exec(placed);
        if (!target) throw new Error(`Cannot save an annotation while the highlighter is active:\n${placed}`);
        const [, x, y, right, bottom] = target.map(Number);
        await clickAt(hwnd, Math.floor((x! + right!) / 2), Math.floor((y! + bottom!) / 2), 0, 0, client);
        await pollUntil(
          () => readFileSync(pdf).equals(readFileSync(input)),
          (unchanged) => !unchanged,
          { error: "Clicking Save during placement did not write the annotation" },
        );
      }
    }
    return { dy, editDy, top, editTop, more, readingMore };
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

export async function testit(): Promise<void> {
  const work = getWorkArea();
  const wideDx = Math.min(kWideDx, work.right - work.left);
  const wide = await measure(wideDx, "toolbar-wrap-wide.png");
  const narrow = await measure(kNarrowDx, "toolbar-wrap-narrow.png");
  console.log(`  toolbar height: ${JSON.stringify(wide)} at ${wideDx}px, ${JSON.stringify(narrow)} at ${kNarrowDx}px`);
  const row = wide.dy;
  const all = [wide, narrow];
  if (APP_NAME === "SolokPDF") {
    if (narrow.dy !== row) throw new Error(`SolokPDF's default toolbar wraps (${row} -> ${narrow.dy})`);
    if (wideDx === kWideDx) await measure(wideDx, "toolbar-wrap-optional.png", true);
    const custom = await measure(kNarrowDx, "toolbar-wrap-custom.png", true);
    if (custom.dy <= row) throw new Error(`The custom toolbar did not wrap: ${JSON.stringify(custom)}`);
    all.push(custom);
    all.push(await measure(kNarrowDx, "toolbar-wrap-minimum.png", false, kMinWidthScale));
  } else if (narrow.dy < row * 2) {
    throw new Error(`toolbar-wrap: a narrow window should wrap the toolbar onto more rows (${row} -> ${narrow.dy})`);
  }
  if (USE_NG) {
    if (wide.editDy !== row * 2 || narrow.editDy !== narrow.dy + row) {
      throw new Error(`toolbar-wrap: the Edit PDF row should add one row: ${JSON.stringify(all)}`);
    }
    return;
  }
  for (const m of all) {
    if (m.editDy !== m.dy || m.editTop !== m.top) {
      throw new Error(`toolbar-wrap: an unsaved edit moved the document: ${JSON.stringify(m)}`);
    }
  }
  const wideHasRoom = APP_NAME !== "SolokPDF" || wideDx === kWideDx;
  if ((wideHasRoom && wide.readingMore !== (APP_NAME === "SolokPDF")) || !narrow.readingMore || !narrow.more) {
    throw new Error(`toolbar-wrap: unexpected annotation menu visibility: ${JSON.stringify(all)}`);
  }
  if (wideHasRoom && wide.more !== wide.readingMore) {
    throw new Error(`toolbar-wrap: Save pushed tools into the overflow drop-down: ${JSON.stringify(wide)}`);
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
