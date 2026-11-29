// SolokPDF's default toolbar fits at the reference width. Custom layouts
// can wrap, and the Edit PDF row goes below the wrapped rows.
//
// Run: bun tests/toolbar-wrap.ts [--no-build]

import { join } from "node:path";
import { type ControlClient, ControlCommand } from "./control.ts";
import { APP_NAME, cmdId, pollUntil, ROOT, runStandalone, tmpPath, writeAppdata } from "./util.ts";
import { clickAt, killAndWait, launchControlled } from "./win-automation.ts";
import { captureWindowToPng, findChildWindow, getClientRect, getWindowRect, getWorkArea, sleep } from "./winapi.ts";

// wide enough for one row, and too narrow for it
const kWideDx = 960;
const kNarrowDx = 430;
const customLayout =
  "CmdOpenFile CmdPrint | PageInfo CmdGoToPrevPage CmdGoToNextPage | CmdNavigateBack CmdNavigateForward | " +
  "CmdZoomFitWidthAndContinuous CmdZoomFitPageAndSinglePage CmdRotateLeft CmdRotateRight CmdZoomOut CmdZoomIn | " +
  "CmdFindFirst | CmdToggleEditPDF";

async function toolbarDy(client: ControlClient): Promise<number> {
  const raw = String((await client.request(ControlCommand.TestLayout, []))[1] ?? "");
  const m = /item name=toolbar visible=1 rect=-?\d+,-?\d+,\d+,(\d+)/.exec(raw);
  if (!m) {
    throw new Error(`toolbar-wrap: no toolbar in the layout: ${raw}`);
  }
  return +m[1]!;
}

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

async function measure(dx: number, png: string, custom = false): Promise<{ dy: number; editDy: number }> {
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
    const dy = await toolbarDy(client);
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
    const editDy = await toolbarDy(client);
    if (APP_NAME === "SolokPDF") {
      const raw = String((await client.request(ControlCommand.TestToolbarButtons, []))[1]);
      const save = new RegExp(
        `^annotation-idx=\\d+ cmd=${cmdId("CmdSaveAnnotations")} hidden=0 enabled=\\d rect=(\\d+),(\\d+),(\\d+),(\\d+).* tip=.*zlib\\.3\\.pdf`,
        "m",
      ).exec(raw);
      if (!save || +save[3]! > getClientRect(hwnd).right || +save[4]! > editDy) {
        throw new Error(`The annotation save button is clipped or lacks its destination: ${raw}`);
      }
    }
    return { dy, editDy };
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
  if (APP_NAME === "SolokPDF") {
    if (narrow.dy !== row) throw new Error(`SolokPDF's default toolbar wraps (${row} -> ${narrow.dy})`);
    const custom = await measure(kNarrowDx, "toolbar-wrap-custom.png", true);
    if (custom.dy < row * 2 || custom.editDy !== custom.dy + row) {
      throw new Error(`The custom toolbar or Edit PDF row did not wrap: ${JSON.stringify(custom)}`);
    }
  } else if (narrow.dy < row * 2) {
    throw new Error(`toolbar-wrap: a narrow window should wrap the toolbar onto more rows (${row} -> ${narrow.dy})`);
  }
  if (wide.editDy !== row * 2 || narrow.editDy !== narrow.dy + row) {
    throw new Error(
      `toolbar-wrap: the Edit PDF row should add one row: wide ${JSON.stringify(wide)}, narrow ${JSON.stringify(narrow)}`,
    );
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
