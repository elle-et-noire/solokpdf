// SolokPDF's default toolbar fits at the reference width. Custom layouts
// can wrap. The Edit PDF tools share the button row (ADR-027): toggling Edit
// PDF keeps the toolbar's height and the document's top edge, and the tools
// that don't fit go in an overflow drop-down. ng adds a row for them.
//
// Run: bun tests/toolbar-wrap.ts [--no-build]

import { join } from "node:path";
import { type ControlClient, ControlCommand } from "./control.ts";
import { APP_NAME, cmdId, pollUntil, ROOT, runStandalone, tmpPath, USE_NG, writeAppdata } from "./util.ts";
import { clickAt, killAndWait, launchControlled } from "./win-automation.ts";
import { captureWindowToPng, findChildWindow, getClientRect, getWindowRect, getWorkArea, sleep } from "./winapi.ts";

// wide enough for one row, and too narrow for it
const kWideDx = 960;
const kNarrowDx = 430;
const customLayout =
  "CmdOpenFile CmdPrint | PageInfo CmdGoToPrevPage CmdGoToNextPage | CmdNavigateBack CmdNavigateForward | " +
  "CmdZoomFitWidthAndContinuous CmdZoomFitPageAndSinglePage CmdRotateLeft CmdRotateRight CmdZoomOut CmdZoomIn | " +
  "CmdFindFirst | CmdToggleEditPDF";

// the toolbar's height and the document's top edge
async function toolbarDy(client: ControlClient): Promise<{ dy: number; top: number }> {
  const raw = String((await client.request(ControlCommand.TestLayout, []))[1] ?? "");
  const m = /item name=toolbar visible=1 rect=-?\d+,-?\d+,\d+,(\d+)/.exec(raw);
  const canvas = /item name=canvas visible=1 rect=-?\d+,(-?\d+),/.exec(raw);
  if (!m || !canvas) {
    throw new Error(`toolbar-wrap: no toolbar or canvas in the layout: ${raw}`);
  }
  return { dy: +m[1]!, top: +canvas[1]! };
}

type Measured = { dy: number; editDy: number; top: number; editTop: number; more: boolean };

// toolbar height with and without the Edit PDF row
async function checkDefaultButtons(client: ControlClient, hwnd: number): Promise<void> {
  const raw = String((await client.request(ControlCommand.TestToolbarButtons, []))[1]);
  const button = (name: string) => {
    const rect = new RegExp(
      `^idx=\\d+ cmd=${cmdId(name)} hidden=0 rect=(\\d+),(\\d+),(\\d+),(\\d+) text=\\S`,
      "m",
    ).exec(raw);
    if (!rect) throw new Error(`${name} is missing or unnamed: ${raw}`);
    const [, x, y, right, bottom] = rect.map(Number);
    if (y !== 0 || right! > getClientRect(hwnd).right) throw new Error(`${name} is outside the first row: ${raw}`);
    return { x: Math.floor((x! + right!) / 2), y: Math.floor((y! + bottom!) / 2) };
  };
  for (const cmd of ["CmdOpenFile", "CmdPrint", "CmdZoomOut", "CmdZoomIn", "CmdFindFirst"]) button(cmd);
  for (const [cmd, page] of [
    ["CmdGoToNextPage", 2],
    ["CmdGoToPrevPage", 1],
  ] as const) {
    const at = button(cmd);
    await clickAt(hwnd, at.x, at.y, 0, 0, client);
    await pollUntil(
      () => client.chapterInfo(),
      (loc) => loc.page === page,
      { error: `${cmd} did not go to page ${page}` },
    );
  }
}

async function measure(dx: number, png: string, custom = false): Promise<Measured> {
  const pdf = join(ROOT, "ext", "a-zlib", "zlib.3.pdf");
  const settings =
    "RestoreSession = false\nToolbar = show\n" + (custom ? `ToolbarCustomLayout = ${customLayout}\n` : "");
  const appdata = writeAppdata(`toolbar-wrap-${dx}`, settings);
  const { proc, client, frame } = await launchControlled([
    "-appdata",
    appdata,
    "-window-pos",
    `${dx}x700@0x0`,
    "-view",
    "single page",
    "-zoom",
    "fit page",
    pdf,
  ]);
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
    if (APP_NAME === "SolokPDF" && !custom) await checkDefaultButtons(client, hwnd);
    await client.request(ControlCommand.TestInvokeCommand, ["CmdToggleEditPDF"]);
    await client.waitForRenderIdle();
    await sleep(200);
    const { dy: editDy, top: editTop } = await toolbarDy(client);
    const raw = String((await client.request(ControlCommand.TestToolbarButtons, []))[1]);
    const moreRect = /^annotation-more visible=1 rect=(\d+),(\d+),(\d+),(\d+)/m.exec(raw);
    const more = !!moreRect;
    if (moreRect && !custom) {
      // its drop-down names the tools that didn't fit
      const [, x, y, right, bottom] = moreRect.map(Number);
      await clickAt(hwnd, Math.floor((x! + right!) / 2), Math.floor((y! + bottom!) / 2), 0, 0, client);
      const text = new RegExp(`^dropdown-item idx=\\d+ cmd=${cmdId("CmdCreateAnnotText")} .* text=Text$`, "m");
      await pollUntil(
        async () => String((await client.request(ControlCommand.TestToolbarButtons, []))[1]),
        (dump) => text.test(dump),
        { error: "toolbar-wrap: the overflow drop-down does not list the Text tool" },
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
      if (!save || +save[3]! > getClientRect(hwnd).right || +save[4]! > editDy) {
        throw new Error(`The annotation save button is clipped or lacks its destination: ${raw}`);
      }
    }
    return { dy, editDy, top, editTop, more };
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
    const custom = await measure(kNarrowDx, "toolbar-wrap-custom.png", true);
    if (custom.dy < row * 2) throw new Error(`The custom toolbar did not wrap: ${JSON.stringify(custom)}`);
    all.push(custom);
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
      throw new Error(`toolbar-wrap: Edit PDF moved the document: ${JSON.stringify(m)}`);
    }
  }
  if (wide.more || !narrow.more) {
    throw new Error(
      `toolbar-wrap: the overflow button should show only when the tools don't fit: ${JSON.stringify(all)}`,
    );
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
