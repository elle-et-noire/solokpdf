import assert from "node:assert/strict";
import { existsSync, mkdtempSync, readFileSync, writeFileSync } from "node:fs";
import { basename, join } from "node:path";
import { ControlCommand } from "./control";
import { pdfPageCount } from "./print-util";
import {
  assemblePdf,
  cmdId,
  extractPageText,
  loadPng,
  pngPixel,
  pollUntil,
  ROOT,
  runStandalone,
  SETTINGS_FILE,
  tmpPath,
  USE_NG,
} from "./util";
import {
  activateTestFrame,
  choosePopupCommand,
  killAndWait,
  launchControlled,
  moveTestCursor,
  pressEnter,
  sendCommand,
  waitForContextMenu,
  waitForPalette,
  waitToolWindow,
} from "./win-automation";
import {
  clientToScreen,
  enumChildWindows,
  findChildWindow,
  getClassName,
  getClientRect,
  getControlText,
  getFocusedHwnd,
  getMenuItemCount,
  getMenuItemId,
  getMenuItemText,
  getPopupMenuHandle,
  isWindowVisible,
  packCoords,
  postMessage,
  sendMessage,
  sendText,
  VK_ESCAPE,
  VK_HOME,
  VK_RIGHT,
  VK_UP,
  WM_KEYDOWN,
  WM_KEYUP,
  WM_RBUTTONDOWN,
  WM_RBUTTONUP,
} from "./winapi";

const go = "Go to Page";
const save = "Save Page As Image";
const extract = "Extract Pages";
const add = (page: number) => `Add page ${page} to favorites`;
const remove = (page: number) => `Remove page ${page} from favorites`;
const menuKey = 0x5d;
const f10 = 0x79;
const sysKeyDown = 0x104;
const sysKeyUp = 0x105;
const keyRelease = 0xc0000001;
type Session = Awaited<ReturnType<typeof launchControlled>>;

function makePages(path: string, count = 3) {
  const pages = [
    { w: 144, h: 216, color: "1 0 0", marker: "PAGE ALPHA" },
    { w: 216, h: 144, color: "0 1 0", marker: "PAGE BETA" },
    { w: 288, h: 216, color: "0 0 1", marker: "PAGE GAMMA" },
  ].slice(0, count);
  const objects = [
    "<< /Type /Catalog /Pages 2 0 R >>",
    `<< /Type /Pages /Count ${count} /Kids [${pages.map((_, i) => `${4 + 2 * i} 0 R`).join(" ")}] >>`,
    "<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>",
  ];
  for (const { w, h, color, marker } of pages) {
    const content = `${color} rg 0 0 ${w} ${h} re f 0 0 0 rg BT /F 16 Tf 10 20 Td (${marker}) Tj ET`;
    objects.push(
      `<< /Type /Page /Parent 2 0 R /MediaBox [0 0 ${w} ${h}] /Resources << /Font << /F 3 0 R >> >> /Contents ${objects.length + 2} 0 R >>`,
      `<< /Length ${content.length} >>\nstream\n${content}\nendstream`,
    );
  }
  writeFileSync(path, assemblePdf(objects), "latin1");
}

async function readPopup(hwnd: number) {
  const popup = await waitForContextMenu(3000, hwnd);
  assert.ok(popup, "thumbnail menu did not open");
  const menu = getPopupMenuHandle(popup);
  const labels = new Map<string, number>();
  for (let i = 0; i < getMenuItemCount(menu); i++) {
    labels.set(getMenuItemText(menu, i), getMenuItemId(menu, i));
  }
  return {
    popup,
    labels: [...labels.keys()],
    async choose(title: string) {
      const id = labels.get(title);
      assert.ok(id && choosePopupCommand(popup, id), `missing ${title} in ${[...labels.keys()]}`);
      await pollUntil(() => !isWindowVisible(popup), Boolean, { error: `popup stayed open after choosing ${title}` });
    },
    async dismiss() {
      postMessage(popup, WM_KEYDOWN, VK_ESCAPE, 1);
      await pollUntil(() => !isWindowVisible(popup), Boolean, { error: "popup stayed open after Escape" });
    },
  };
}

async function rightClick(app: Session, hwnd: number, x: number, y: number) {
  const pt = clientToScreen(hwnd, x, y);
  await moveTestCursor(pt.x, pt.y, app.client);
  const lp = packCoords(x, y);
  sendMessage(hwnd, WM_RBUTTONDOWN, 0, lp);
  postMessage(hwnd, WM_RBUTTONUP, 0, lp);
  return readPopup(hwnd);
}

function center(coords: string) {
  const [x, y, w, h] = coords.split(",").map(Number) as [number, number, number, number];
  assert.ok(w > 0 && h > 0, `thumbnail must be visible: ${coords}`);
  return [x + Math.floor(w / 2), y + Math.floor(h / 2)] as const;
}

async function sidebar(app: Session, page: number) {
  sendCommand(app.frame, cmdId("CmdToggleThumbnails"));
  const raw = await pollUntil(
    async () => String((await app.client.request(ControlCommand.TestSidebarThumbnails))[1]),
    (state) => state.includes("thumbnails=1") && /rendered=[1-9]/.test(state),
    { error: (state) => `sidebar thumbnails did not open: ${state}` },
  );
  const hwnd = Number(/hwnd=(\d+)/.exec(raw)?.[1]);
  const rects = / rects=(\S+)/.exec(raw)?.[1] ?? "";
  const coords =
    rects
      .split(";")
      .find((r) => r.startsWith(`${page}:`))
      ?.split(":")[1] ?? "";
  return { hwnd, focus: hwnd, point: center(coords) };
}

async function palette(app: Session) {
  sendCommand(app.frame, cmdId("CmdNavigateThumbnail"));
  const handles = await waitForPalette(app.client, app.frame);
  assert.ok(handles.palette && handles.edit, "thumbnail navigation did not open");
  const state = async () => String((await app.client.request(ControlCommand.TestCommandPalette))[1]);
  postMessage(handles.edit, WM_KEYDOWN, VK_HOME, 1);
  postMessage(handles.edit, WM_KEYDOWN, VK_RIGHT, 1);
  const raw = await pollUntil(state, (s) => /thumb=1 page=2 rendered=[1-9]/.test(s), {
    error: (s) => `thumbnail navigation did not select page 2: ${s}`,
  });
  const coords = /thumbRect=(\S+)/.exec(raw)?.[1] ?? "";
  postMessage(handles.edit, WM_KEYDOWN, VK_HOME, 1);
  await pollUntil(state, (s) => /thumb=1 page=1\b/.test(s), {
    error: (s) => `thumbnail navigation did not select page 1: ${s}`,
  });
  return { hwnd: handles.palette, focus: handles.edit, point: center(coords) };
}

async function expectTab(app: Session, file: string, page: number) {
  const suffix = `${basename(file)} page=${page}`;
  await pollUntil(
    async () => String((await app.client.request(ControlCommand.TestCurrentTab))[1]),
    (state) => state.endsWith(suffix),
    { error: (state) => `expected ${suffix}, got ${state}` },
  );
}

async function saveFromDialog(app: Session, title: string, path: string, range?: string) {
  const dlg = await waitToolWindow(app.client, app.proc.pid, "pdftool", { title });
  assert.ok(dlg, `missing ${title} dialog`);
  let dest = 0;
  const editValues: string[] = [];
  enumChildWindows(dlg, (hwnd) => {
    if (getClassName(hwnd) === "Edit") {
      const value = getControlText(hwnd);
      editValues.push(value);
      if (value.endsWith(title === extract ? ".pdf" : ".png")) dest = hwnd;
    }
    return true;
  });
  if (range) assert.ok(editValues.includes(range), `expected range ${range} in ${editValues}`);
  assert.ok(dest, `missing destination in ${editValues}`);
  sendText(dest, path);
  await pressEnter(dest);
  await pollUntil(() => existsSync(path) && !isWindowVisible(dlg), Boolean, {
    error: `${title} did not save ${path} and close`,
  });
  await expectTab(app, path, 1);
}

async function checkTarget(engine: string, host: "sidebar" | "palette") {
  const dir = mkdtempSync(tmpPath(`thumbnail-menu-${engine}-${host}-`));
  const pdf = join(dir, "pages.pdf");
  makePages(pdf);
  const original = readFileSync(pdf);
  const other = join(dir, "other.pdf");
  writeFileSync(other, original);
  writeFileSync(
    join(dir, SETTINGS_FILE),
    `UiLanguage = en\nShowToc = false\nSmoothScroll = false
FileStates [
 [
  FilePath = ${pdf}
  Favorites [
   [
    Name = Alpha
    PageNo = 1
   ]
  ]
 ]
]
`,
  );
  const app = await launchControlled(
    ["-appdata", dir, "-view", "single page", "-window-pos", "900x720@20x0", other, pdf],
    { env: { SOLOKPDF_ENGINE: engine } },
  );
  try {
    await app.client.waitForRenderIdle();
    await activateTestFrame(app.client);
    const [status, info] = await app.client.request(ControlCommand.TestCurrentPdf);
    assert.equal(status, 0, String(info));
    assert.ok(String(info).startsWith(`engine=${engine === "pdfium" ? "enginePdfium" : "enginePdf"} `), String(info));
    let panel = host === "sidebar" ? await sidebar(app, 2) : await palette(app);
    const mouseMenu = () => rightClick(app, panel.hwnd, ...panel.point);
    const keysMenu = async (shift: boolean) => {
      if (shift) await app.client.request(ControlCommand.TestFocusState, ["shift-down"]);
      try {
        postMessage(panel.focus, shift ? sysKeyDown : WM_KEYDOWN, shift ? f10 : menuKey, 1);
        postMessage(panel.focus, shift ? sysKeyUp : WM_KEYUP, shift ? f10 : menuKey, keyRelease);
        return await readPopup(panel.hwnd);
      } finally {
        if (shift) await app.client.request(ControlCommand.TestFocusState, ["shift-up"]);
      }
    };
    const reopenAfterExport = async () => {
      if (host === "palette" && isWindowVisible(panel.hwnd)) {
        postMessage(panel.focus, WM_KEYDOWN, VK_ESCAPE, 1);
        await pollUntil(() => !isWindowVisible(panel.hwnd), Boolean);
      }
      sendCommand(app.frame, cmdId("CmdClose"));
      await expectTab(app, pdf, 1);
      if (host === "palette") panel = await palette(app);
    };

    const blankMenu = () => rightClick(app, panel.hwnd, 4, panel.point[1]);
    const blank = await blankMenu();
    assert.deepEqual(blank.labels, ["Close"]);
    await blank.dismiss();
    await expectTab(app, pdf, 1);

    const first = await mouseMenu();
    assert.deepEqual(first.labels, [go, add(2), `${save}...`, extract]);
    await expectTab(app, pdf, 1);
    await first.dismiss();
    assert.equal(getFocusedHwnd(panel.hwnd), panel.focus);
    for (const shift of [false, true]) {
      const key = await keysMenu(shift);
      assert.ok(key.labels.includes(remove(1)), `key did not use thumbnail 1: ${key.labels}`);
      await key.dismiss();
    }

    await (await mouseMenu()).choose(add(2));
    const dlg = await waitToolWindow(app.client, app.proc.pid, "favorite", { title: "Add Favorite" });
    assert.ok(dlg);
    const name = findChildWindow(dlg, "Edit");
    assert.ok(name);
    sendText(name, "Beta");
    await pressEnter(name);
    const favorites = async () => String((await app.client.request(ControlCommand.TestFavoriteNav, ["list"]))[1]);
    await pollUntil(favorites, (list) => list.includes("Beta@2"), {
      error: (list) => `thumbnail 2 favorite was not added: ${list}`,
    });
    await expectTab(app, pdf, 1);
    await (await mouseMenu()).choose(remove(2));
    const remaining = await pollUntil(favorites, (list) => !list.includes("Beta@2"), {
      error: (list) => `thumbnail 2 favorite was not removed: ${list}`,
    });
    assert.match(remaining, /Alpha@1/);

    const png = join(dir, "picked.png");
    await (await mouseMenu()).choose(`${save}...`);
    await saveFromDialog(app, save, png);
    const image = loadPng(png);
    assert.deepEqual([image.w, image.h], [900, 600]);
    assert.deepEqual(pngPixel(image, 450, 300), [0, 255, 0]);
    await reopenAfterExport();

    const picked = join(dir, "picked.pdf");
    await (await mouseMenu()).choose(extract);
    await saveFromDialog(app, extract, picked, "2");
    assert.equal(pdfPageCount(picked), 1);
    assert.equal(extractPageText(picked, 1).trim(), "PAGE BETA");
    await reopenAfterExport();

    const target = await mouseMenu();
    await app.client.request(ControlCommand.TestFavoriteNav, ["goto", 3]);
    await expectTab(app, pdf, 3);
    await target.choose(go);
    await expectTab(app, pdf, 2);
    assert.deepEqual(readFileSync(pdf), original);
    if (host === "palette") {
      await pollUntil(() => !isWindowVisible(panel.hwnd), Boolean);
      panel = await palette(app);
    } else {
      postMessage(panel.focus, WM_KEYDOWN, VK_UP, 1);
      await expectTab(app, pdf, 1);
    }

    const stale = await mouseMenu();
    await app.client.selectTab(0);
    await expectTab(app, other, 1);
    if (isWindowVisible(stale.popup)) await stale.choose(go);
    await expectTab(app, other, 1);
    await app.client.selectTab(1);
    await expectTab(app, pdf, host === "palette" ? 2 : 1);
    if (host === "palette" && !isWindowVisible(panel.hwnd)) panel = await palette(app);
    await (await blankMenu()).choose("Close");
    await pollUntil(() => !isWindowVisible(panel.hwnd), Boolean, { error: `Close did not hide the ${host}` });
    console.log(`thumbnail menu ${engine}/${host}: targets, favorites, PNG, extracted PDF and context keys passed`);
  } finally {
    app.client.close();
    await killAndWait(app.proc);
  }
}

async function checkAvailability() {
  const dir = mkdtempSync(tmpPath("thumbnail-menu-availability-"));
  const pdf = join(dir, "single.pdf");
  makePages(pdf, 1);
  const restrictedPdf = join(dir, "restricted.pdf");
  makePages(restrictedPdf);
  writeFileSync(join(dir, SETTINGS_FILE), "UiLanguage = en\nShowToc = false\n");
  for (const [file, expected, restrict] of [
    [pdf, [go, add(1), `${save}...`], false],
    [join(ROOT, "tests", "issue-1201.cbz"), [go, add(1), `${save}...`], false],
    [join(ROOT, "tests", "issue-6095.epub"), [go, add(1), `${save}...`, extract], false],
    [restrictedPdf, [go], true],
  ] as const) {
    const app = await launchControlled(["-appdata", dir, ...(restrict ? ["-restrict"] : []), file]);
    try {
      await app.client.waitForRenderIdle();
      await activateTestFrame(app.client);
      const panel = await sidebar(app, 1);
      const menu = await rightClick(app, panel.hwnd, ...panel.point);
      assert.deepEqual(menu.labels, expected, basename(file));
      await menu.dismiss();
    } finally {
      app.client.close();
      await killAndWait(app.proc);
    }
  }
  console.log("thumbnail menu availability: single-page PDF, CBZ, EPUB and restricted PDF passed");
}

export async function testit() {
  if (USE_NG) return;
  for (const engine of ["pdfium", "mupdf"]) {
    await checkTarget(engine, "sidebar");
    await checkTarget(engine, "palette");
  }
  await checkAvailability();
}

if (import.meta.main) await runStandalone(testit);
