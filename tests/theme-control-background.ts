import { mkdirSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { ControlCommand } from "./control";
import { assemblePdf, cmdId, loadPng, pollUntil, ROOT, runStandalone, SETTINGS_FILE, tmpPath, USE_NG } from "./util";
import {
  activateTestFrame,
  clickAt,
  findCanvas,
  killAndWait,
  launchControlled,
  moveTestCursor,
  sendCommand,
  sendCommandSync,
  waitToolWindow,
} from "./win-automation";
import {
  captureWindowDCRegionToPng,
  captureWindowToPng,
  getRootWindow,
  clientToScreen,
  enableWindow,
  enumChildWindows,
  enumWindows,
  findChildWindow,
  getClassName,
  getClientRect,
  getFocusedHwnd,
  getParentWindow,
  getWindowPid,
  getWindowRect,
  getWindowLong,
  getWindowText,
  GWL_STYLE,
  isWindowVisible,
  MK_LBUTTON,
  packCoords,
  postMessage,
  repaintTreeWithFrames,
  sendMessage,
  sendText,
  sleep,
  VK_DOWN,
  VK_HOME,
  VK_RETURN,
  WM_GETTEXTLENGTH,
  WM_KEYDOWN,
  WM_CLOSE,
  WM_KEYUP,
  WM_LBUTTONDOWN,
  WM_LBUTTONUP,
  WM_MOUSEMOVE,
} from "./winapi";

function makePdf(): string {
  return assemblePdf([
    "<< /Type /Catalog /Pages 2 0 R /Outlines 4 0 R >>",
    "<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
    "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 300 400] >>",
    "<< /Type /Outlines /First 5 0 R /Last 5 0 R /Count 1 >>",
    "<< /Title (Chapter one) /Parent 4 0 R /Dest [3 0 R /Fit] >>",
  ]);
}

// PrintWindow may paint dialogs in the OS theme: read their client area from the window DC
function captureDialog(hwnd: number, path: string): boolean {
  const win = getWindowRect(hwnd);
  const origin = clientToScreen(hwnd, 0, 0);
  const rc = getClientRect(hwnd);
  return captureWindowDCRegionToPng(hwnd, origin.x - win.left, origin.y - win.top, rc.right, rc.bottom, path);
}

function pixel(hwnd: number, path: string, kind: "dialog" | "list" | "edit" = "edit"): string {
  const capture = kind === "edit" ? captureWindowToPng : captureDialog;
  if (!capture(hwnd, path)) throw new Error(`capture failed: ${path}`);
  const img = loadPng(path);
  const x = kind === "dialog" ? 10 : kind === "list" ? 20 : img.w - 5;
  const y = kind === "dialog" ? img.h - 10 : Math.floor(img.h / 2);
  const p = (y * img.w + x) * img.nComp;
  return Array.from(img.data.subarray(p, p + 3))
    .map((v) => v.toString(16).padStart(2, "0"))
    .join("");
}

function maxCueContrast(hwnd: number, path: string, bg: string, startX = 5): number {
  if (!captureWindowToPng(hwnd, path)) throw new Error(`capture failed: ${path}`);
  const img = loadPng(path);
  const luminance = (r: number, g: number, b: number): number => {
    const channel = (v: number) => {
      v /= 255;
      return v <= 0.04045 ? v / 12.92 : ((v + 0.055) / 1.055) ** 2.4;
    };
    return 0.2126 * channel(r) + 0.7152 * channel(g) + 0.0722 * channel(b);
  };
  const bgLum = luminance(...([0, 2, 4].map((i) => parseInt(bg.slice(i, i + 2), 16)) as [number, number, number]));
  let max = 1;
  for (let y = 4; y < img.h - 4; y++) {
    for (let x = startX; x < img.w - 5; x++) {
      const p = (y * img.w + x) * img.nComp;
      const lum = luminance(img.data[p]!, img.data[p + 1]!, img.data[p + 2]!);
      max = Math.max(max, (Math.max(lum, bgLum) + 0.05) / (Math.min(lum, bgLum) + 0.05));
    }
  }
  return max;
}

type Rgb = [number, number, number];

function contrast(a: Rgb, b: Rgb): number {
  const channel = (v: number) => ((v /= 255), v <= 0.04045 ? v / 12.92 : ((v + 0.055) / 1.055) ** 2.4);
  const lum = (c: Rgb) => 0.2126 * channel(c[0]) + 0.7152 * channel(c[1]) + 0.0722 * channel(c[2]);
  const [hi, lo] = [lum(a), lum(b)].sort((x, y) => y - x) as [number, number];
  return (hi + 0.05) / (lo + 0.05);
}

// Background of an edit, its strongest text contrast, and with a selection the text contrast on the highlight.
// Only the client area counts: the frame shows focus in the accent color.
function editColors(hwnd: number, path: string): { bg: string; text: number; selection: number } {
  if (!captureWindowToPng(hwnd, path)) throw new Error(`capture failed: ${path}`);
  const full = loadPng(path);
  const win = getWindowRect(hwnd);
  const origin = clientToScreen(hwnd, 0, 0);
  const rc = getClientRect(hwnd);
  const [ox, oy] = [origin.x - win.left, origin.y - win.top];
  const img = { w: rc.right, h: rc.bottom, nComp: full.nComp, data: full.data };
  const fullAt = (x: number, y: number) => ((y + oy) * full.w + x + ox) * full.nComp;
  const at = (x: number, y: number): Rgb => {
    const p = fullAt(x, y);
    return [img.data[p]!, img.data[p + 1]!, img.data[p + 2]!];
  };
  const key = (c: Rgb) => c.map((v) => v.toString(16).padStart(2, "0")).join("");
  const rgb = (k: string) => k.match(/../g)!.map((h) => parseInt(h, 16)) as Rgb;
  const counts = new Map<string, number>();
  for (let y = 2; y < img.h - 2; y++) {
    for (let x = 2; x < img.w - 2; x++) counts.set(key(at(x, y)), (counts.get(key(at(x, y))) ?? 0) + 1);
  }
  const [bg, highlight] = [...counts].sort((a, b) => b[1] - a[1]).map(([k, n]) => ({ k, n }));
  const minSelectionPixels = 50;
  const sel = highlight && highlight.n >= minSelectionPixels ? highlight.k : "";
  let [left, right] = [img.w, -1];
  for (let y = 2; y < img.h - 2 && sel; y++) {
    for (let x = 2; x < img.w - 2; x++) {
      if (key(at(x, y)) === sel) [left, right] = [Math.min(left, x), Math.max(right, x)];
    }
  }
  const bgRgb = rgb(bg!.k);
  const selRgb = sel ? rgb(sel) : bgRgb;
  // the caret is drawn by inverting what is under it
  const caret = new Set([bgRgb, selRgb].map((c) => key(c.map((v) => 255 - v) as Rgb)));
  let [text, selection] = [1, 1];
  for (let y = 2; y < img.h - 2; y++) {
    for (let x = 2; x < img.w - 2; x++) {
      if (caret.has(key(at(x, y)))) continue;
      const inside = x >= left && x <= right;
      if (inside) selection = Math.max(selection, contrast(at(x, y), selRgb));
      else text = Math.max(text, contrast(at(x, y), bgRgb));
    }
  }
  return { bg: bg!.k, text, selection: sel ? selection : 0 };
}

// The chapter box keeps the control background while focused, selected or disabled.
async function checkChapterEdit(): Promise<void> {
  const dir = tmpPath("theme-control-background-chapter");
  mkdirSync(dir, { recursive: true });
  writeFileSync(
    join(dir, SETTINGS_FILE),
    `UiLanguage = en
Theme = Light
ShowChaptersInEbooks = true
RestoreSession = false
ShowStartPage = false
` +
      `CheckForUpdates = false
Themes [
 [
 Name = Custom Test
 TextColor = #ffffff
 BackgroundColor = #193247
` +
      ` ControlBackgroundColor = #52739b
 LinkColor = #ffffff
 ColorizeControls = true
 ]
]
`,
  );
  const { proc, client, frame } = await launchControlled(["-appdata", dir, join(ROOT, "tests", "issue-6095.epub")]);
  try {
    await client.waitForRenderIdle();
    for (const theme of ["Light", "Dracula", "Solarized Dark", "Custom Test"]) {
      const res = await client.request(ControlCommand.TestInvokeCommand, [`CmdSetTheme ${theme}`]);
      if (res[0] !== 0) throw new Error(`chapter theme change failed: ${theme}: ${res[1]}`);
      await sleep(300);
      const boxes: number[] = [];
      enumChildWindows(frame, (hwnd) => {
        const toolbar = getClassName(getParentWindow(hwnd)) === "SUMATRA_VIRT_TOOLBAR";
        if (getClassName(hwnd) === "Edit" && isWindowVisible(hwnd) && toolbar) boxes.push(hwnd);
        return true;
      });
      if (boxes.length !== 2) throw new Error(`${theme}: expected chapter and page boxes, got ${boxes.length}`);
      const [chapter, page] = boxes.sort((a, b) => getWindowRect(a).left - getWindowRect(b).left) as [number, number];
      const want = theme === "Custom Test" ? "52739b" : editColors(page, join(dir, "page.png")).bg;
      const expect = (state: string, minText: number, minSelection = 0) => {
        const c = editColors(chapter, join(dir, `chapter-${state}.png`));
        const failed = c.bg !== want || c.text < minText || c.selection < minSelection;
        const got = `bg=${c.bg} text=${c.text.toFixed(2)} selection=${c.selection.toFixed(2)}`;
        if (failed) throw new Error(`${theme} chapter ${state}: ${got}, expected bg=${want}`);
        console.log(`${theme} chapter ${state}: ${got}`);
      };
      const minContrast = 3;
      expect("normal", minContrast);
      await activateTestFrame(client);
      await clickAt(chapter, 4, Math.floor(getClientRect(chapter).bottom / 2));
      if (getFocusedHwnd(frame) !== chapter) throw new Error(`${theme}: chapter box did not receive focus`);
      const EM_SETSEL = 0xb1;
      sendMessage(chapter, EM_SETSEL, 9, 9);
      await sleep(100);
      expect("focused", minContrast);
      sendMessage(chapter, EM_SETSEL, 0, -1);
      await sleep(100);
      expect("selected", 0, minContrast);
      // the app disables only an empty box; the native edit grays disabled text
      sendMessage(chapter, EM_SETSEL, 9, 9);
      enableWindow(chapter, false);
      await sleep(100);
      expect("disabled", 0);
      enableWindow(chapter, true);
      await activateTestFrame(client);
    }
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

// ADR-024: the AI Chat panel's drop-downs sit on the chrome like the page box,
// not in the canvas or the OS's white; the find bar's field on the raised
// flyout it is in (ADR-029)
async function checkChromeControls(dir: string, pdf: string): Promise<void> {
  const { proc, client, frame } = await launchControlled(["-appdata", dir, pdf]);
  try {
    await client.waitForRenderIdle();
    for (const theme of ["Light", "Dark"]) {
      const res = await client.request(ControlCommand.TestInvokeCommand, [`CmdSetTheme ${theme}`]);
      if (res[0] !== 0) throw new Error(`theme change failed: ${theme}: ${res[1]}`);
      await sleep(300);
      const canvas = pixel(findCanvas(frame), join(dir, "chrome-canvas.png"));
      const chrome = pixel(findChildWindow(frame, "SUMATRA_VIRT_TOOLBAR"), join(dir, "chrome-toolbar.png"));

      sendCommandSync(frame, cmdId("CmdFindFirst"));
      const findEdit = await pollUntil(
        () => {
          let edit = 0;
          enumWindows((hwnd) => {
            if (hwnd === frame || getWindowPid(hwnd) !== proc.pid || !isWindowVisible(hwnd)) return true;
            const combo = findChildWindow(hwnd, "ComboBox");
            edit = combo ? findChildWindow(combo, "Edit") : 0;
            return !edit;
          });
          return edit;
        },
        Boolean,
        { error: `${theme}: find bar did not open` },
      );
      await sleep(200);
      const find = editColors(findEdit, join(dir, "chrome-find.png")).bg;
      const barPng = join(dir, "chrome-find-bar.png");
      if (!captureWindowToPng(getRootWindow(findEdit), barPng)) throw new Error(`capture failed: ${barPng}`);
      const bar = loadPng(barPng);
      const at = (4 * bar.w + 4) * bar.nComp;
      const raised = Array.from(bar.data.subarray(at, at + 3))
        .map((v) => v.toString(16).padStart(2, "0"))
        .join("");
      if (find !== raised) throw new Error(`${theme}: find field=${find}, expected the flyout's ${raised}`);

      sendCommandSync(frame, cmdId("CmdAIChatWithCustomAPI"));
      const combos = await pollUntil(
        () => {
          const found: number[] = [];
          enumChildWindows(frame, (hwnd) => {
            const inPanel = getClassName(getParentWindow(hwnd)) === "Static";
            if (getClassName(hwnd) === "ComboBox" && inPanel && isWindowVisible(hwnd)) found.push(hwnd);
            return true;
          });
          return found;
        },
        (found) => found.length >= 2,
        { error: `${theme}: AI Chat drop-downs missing` },
      );
      await sleep(300);
      for (const [i, combo] of combos.entries()) {
        const bg = editColors(combo, join(dir, `chrome-chat-${i}.png`)).bg;
        if (bg !== chrome) {
          throw new Error(`${theme}: AI Chat drop-down ${i}=${bg}, expected chrome=${chrome} (canvas=${canvas})`);
        }
      }
      // a repaint that shows the same reuses the frames painted before
      const framePaints = async () =>
        Number((await client.request(ControlCommand.TestThemeWindows, ["frame-paints"]))[1]);
      repaintTreeWithFrames(frame);
      await sleep(100);
      const before = await framePaints();
      for (let i = 0; i < 3; i++) repaintTreeWithFrames(frame);
      await sleep(100);
      const repainted = (await framePaints()) - before;
      if (repainted !== 0) throw new Error(`${theme}: an unchanged repaint painted ${repainted} chrome frames again`);

      // the transcript shows the chrome until its page paints
      const transcript = await pollUntil(
        async () => String((await client.request(ControlCommand.TestAIChat, ["background"]))[1] ?? ""),
        (bg) => bg !== "no chat WebView",
        { error: `${theme}: AI Chat WebView missing` },
      );
      if (transcript !== chrome) {
        throw new Error(`${theme}: AI Chat transcript before its page=${transcript}, expected chrome=${chrome}`);
      }
      console.log(`${theme}: find=${find} chat drop-downs=${combos.length} chrome=${chrome} canvas=${canvas}`);
      sendCommandSync(frame, cmdId("CmdAIChatWithCustomAPI"));
      sendCommandSync(frame, cmdId("CmdFindFirst"));
    }
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

// dialogs whose fields, drop-downs, check boxes and radio buttons, or read-only
// text field and multi-line panes take the chrome look on the dialog's surface
const kDialogFields: [string, string[]][] = [
  ["CmdChangeTheme", ["ComboBox"]],
  ["CmdConfigurePageGrid", ["ComboBox", "Button", "Edit"]],
  ["CmdConvertPdfToImages", ["ComboBox", "Button"]],
  ["CmdSetInverseSearch", ["ComboBox"]],
  ["CmdPdfShowInfo", ["Edit"]],
  ["CmdProperties", ["Edit"]],
  ["CmdRunPDFScript", ["Edit"]],
];
const BM_GETCHECK = 0xf0;

// A dialog's drop-downs and text viewer's field are chrome ones on its
// surface: rounded, so the corner shows the dialog's color, with an outline
// and the dialog's fill inside (native: a square border in the corner). An
// editable drop-down's edit sits padX inside the frame, past the focus ring.
// An unchecked box or radio button has the dialog's fill inside its outline
// (native in Light: white). A field is as tall as the drop-downs beside it (a
// bare field over a hairline: no outline, and shorter). The first drop-down's
// list opens in the same colors (checkOpenList).
async function checkDialogFields(dir: string, pdf: string): Promise<void> {
  const { proc, client, frame } = await launchControlled(["-appdata", dir, pdf]);
  try {
    await client.waitForRenderIdle();
    for (const theme of ["Light", "Dark"]) {
      const res = await client.request(ControlCommand.TestInvokeCommand, [`CmdSetTheme ${theme}`]);
      if (res[0] !== 0) throw new Error(`theme change failed: ${theme}: ${res[1]}`);
      await sleep(300);
      for (const [cmd, classes] of kDialogFields) {
        const before = new Set<number>();
        enumWindows((hwnd) => (before.add(hwnd), true));
        // posted: a modal dialog runs its own loop
        sendCommand(frame, cmdId(cmd));
        const dialog = await waitToolWindow(client, proc.pid!, cmd, { before });
        if (!dialog) throw new Error(`${theme}: ${cmd} did not open`);
        const ctrls = (cls: string): number[] => {
          const found: number[] = [];
          enumChildWindows(
            dialog,
            (hwnd) => (getClassName(hwnd) === cls && isWindowVisible(hwnd) && found.push(hwnd), true),
          );
          return found;
        };
        await pollUntil(() => classes.every((cls) => ctrls(cls).length > 0), Boolean, {
          error: `${theme}: ${cmd} lacks one of ${classes.join(", ")}`,
        });
        await sleep(300);
        const path = join(dir, `dialog-${cmd}.png`);
        if (!captureDialog(dialog, path)) throw new Error(`capture failed: ${path}`);
        const img = loadPng(path);
        const origin = clientToScreen(dialog, 0, 0);
        const at = (x: number, y: number): string => {
          const p = (y * img.w + x) * img.nComp;
          return Array.from(img.data.subarray(p, p + 3))
            .map((v) => v.toString(16).padStart(2, "0"))
            .join("");
        };
        const counts: string[] = [];
        for (const cls of classes) {
          const found = ctrls(cls);
          for (const [i, ctrl] of found.entries()) {
            const r = getWindowRect(ctrl);
            const [x, y, midY] = [r.left - origin.x, r.top - origin.y, Math.floor((r.top + r.bottom) / 2) - origin.y];
            const bg = at(x - 2, midY);
            if (cls === "Button") {
              if (sendMessage(ctrl, BM_GETCHECK, 0, 0) !== 0n) continue;
              const inside = at(x + 6, midY);
              if (inside !== bg)
                throw new Error(`${theme}: ${cmd} check ${i} is not the chrome one: bg=${bg} inside=${inside}`);
              continue;
            }
            const [corner, edge, fill] = [at(x, y), at(x, midY), at(x + 3, midY)];
            if (corner !== bg || fill !== bg || edge === bg) {
              throw new Error(
                `${theme}: ${cmd} ${cls} ${i} is not the chrome one: bg=${bg} corner=${corner} edge=${edge} fill=${fill}`,
              );
            }
            // a focused one's outline is the focus ring
            const focus = getFocusedHwnd(dialog);
            const focused = focus === ctrl || getParentWindow(focus) === ctrl;
            if (cls === "ComboBox" && i === 0 && !focused) {
              await checkOpenList(ctrl, proc.pid!, dir, bg, edge, `${theme}: ${cmd}`);
            }
            const edit = findChildWindow(ctrl, "Edit");
            const editX = edit ? getWindowRect(edit).left - r.left : 0;
            const minEditX = 5;
            if (edit && editX < minEditX) throw new Error(`${theme}: ${cmd} drop-down ${i}'s edit at x=${editX}`);
          }
          counts.push(`${found.length} ${cls}`);
        }
        const [combos, fields] = [ctrls("ComboBox").map(rectDy), ctrls("Edit").filter(notInCombo).map(rectDy)];
        if (classes.includes("Edit") && new Set([...combos, ...fields]).size > 1) {
          throw new Error(`${theme}: ${cmd} heights differ: drop-downs ${combos}, fields ${fields}`);
        }
        // the buttons are the chrome's: outlined, the quiet ones too, and as tall as
        // Page Grid's fields and drop-downs
        const buttons = (await client.virtTree(getClassName(dialog))).filter(
          (c) => c.hwnd === dialog && c.kind === "virtCtrlButton" && c.rect.dx > 0,
        );
        for (const b of buttons) {
          const midY = b.rect.y + (b.rect.dy >> 1);
          const [bg, edge] = [at(b.rect.x - 2, midY), at(b.rect.x, midY)];
          if (edge === bg) throw new Error(`${theme}: ${cmd} button '${b.text}' has no outline: bg=${bg}`);
          if (classes.includes("Edit") && combos.length > 0 && b.rect.dy !== combos[0]) {
            throw new Error(`${theme}: ${cmd} button '${b.text}' dy=${b.rect.dy}, drop-downs ${combos[0]}`);
          }
        }
        console.log(`${theme}: ${cmd}: chrome ${counts.join(", ")}, ${buttons.length} buttons`);
        postMessage(dialog, WM_CLOSE, 0, 0);
        await pollUntil(
          () => isWindowVisible(dialog),
          (v) => !v,
          { error: `${cmd} did not close` },
        );
      }
    }
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

const CB_SHOWDROPDOWN = 0x14f;

// A chrome drop-down's open list has the dialog's fill inside a border in the
// drop-down's outline color (native: white in Light, a black or gray border)
async function checkOpenList(combo: number, pid: number, dir: string, fill: string, edge: string, what: string) {
  postMessage(combo, CB_SHOWDROPDOWN, 1, 0);
  const list = await pollUntil(
    () => {
      let found = 0;
      enumWindows((h) => {
        if (getWindowPid(h) === pid && isWindowVisible(h) && getClassName(h) === "ComboLBox") found = h;
        return !found;
      });
      return found;
    },
    Boolean,
    { error: `${what}: the drop-down's list did not open` },
  );
  await sleep(200);
  const r = getWindowRect(list);
  const path = join(dir, "open-list.png");
  const captured = captureWindowDCRegionToPng(list, 0, 0, r.right - r.left, r.bottom - r.top, path);
  sendMessage(combo, CB_SHOWDROPDOWN, 0, 0);
  if (!captured) throw new Error(`capture failed: ${path}`);
  const img = loadPng(path);
  const at = (x: number, y: number): string => {
    const p = (y * img.w + x) * img.nComp;
    return Array.from(img.data.subarray(p, p + 3))
      .map((v) => v.toString(16).padStart(2, "0"))
      .join("");
  };
  const midY = Math.floor(img.h / 2);
  const [border, inside] = [at(0, midY), at(1, midY)];
  if (border !== edge || inside !== fill) {
    throw new Error(`${what}: the open list is native: border=${border} (edge ${edge}), fill=${inside} (${fill})`);
  }
}

const LB_GETCOUNT = 0x18b;
const LB_GETTOPINDEX = 0x18e;
const LB_GETITEMHEIGHT = 0x1a1;
const CB_GETCURSEL = 0x147;
const WS_VSCROLL = 0x200000;
const ES_MULTILINE = 0x4;
const WM_MOUSEWHEEL = 0x20a;

// A chrome drop-down's open list scrolls with a bar of its own over the rows'
// far edge, as an overlay bar (native: a classic scroll bar whose arrows did
// nothing once only its thumb was painted): a press above or below the thumb
// pages and keeps the list open, dragging the thumb scrolls to the end, the
// wheel scrolls. eBook Settings' font list is long enough to scroll.
// Throws unless ctrl has a chrome field's frame: the dialog's color in its
// rounded corner and inside the outline, unlike a bare field
function expectChromeFrame(dialog: number, ctrl: number, path: string, what: string): void {
  if (!captureDialog(dialog, path)) throw new Error(`capture failed: ${path}`);
  const img = loadPng(path);
  const at = (x: number, y: number): string => {
    const p = (y * img.w + x) * img.nComp;
    return Array.from(img.data.subarray(p, p + 3))
      .map((v) => v.toString(16).padStart(2, "0"))
      .join("");
  };
  const origin = clientToScreen(dialog, 0, 0);
  const r = getWindowRect(ctrl);
  const [x, y, midY] = [r.left - origin.x, r.top - origin.y, Math.floor((r.top + r.bottom) / 2) - origin.y];
  const [bg, corner, edge, fill] = [at(x - 2, midY), at(x, y), at(x, midY), at(x + 3, midY)];
  if (corner !== bg || fill !== bg || edge === bg) {
    throw new Error(`${what} is not a chrome field: bg=${bg} corner=${corner} edge=${edge} fill=${fill}`);
  }
}

async function checkOpenListScroll(dir: string): Promise<void> {
  const { proc, client, frame } = await launchControlled(["-appdata", dir, join(ROOT, "tests", "issue-6095.epub")]);
  try {
    await client.waitForRenderIdle();
    const before = new Set<number>();
    enumWindows((hwnd) => (before.add(hwnd), true));
    sendCommand(frame, cmdId("CmdChangeEbookSettings"));
    const dialog = await waitToolWindow(client, proc.pid!, "ebook-settings", { before });
    if (!dialog) throw new Error("eBook Settings did not open");
    const combo = await pollUntil(() => findChildWindow(dialog, "ComboBox"), Boolean, {
      error: "eBook Settings' font list missing",
    });
    await sleep(300);
    // the custom CSS pane, the dialog's one multi-line field
    let css = 0;
    enumChildWindows(dialog, (h) => {
      if (getClassName(h) === "Edit" && getWindowLong(h, GWL_STYLE) & ES_MULTILINE) css = h;
      return !css;
    });
    if (!css) throw new Error("eBook Settings' CSS pane missing");
    expectChromeFrame(dialog, css, join(dir, "ebook-css.png"), "eBook Settings' CSS pane");
    postMessage(combo, CB_SHOWDROPDOWN, 1, 0);
    const list = await pollUntil(
      () => {
        let found = 0;
        enumWindows((h) => {
          if (getWindowPid(h) === proc.pid && isWindowVisible(h) && getClassName(h) === "ComboLBox") found = h;
          return !found;
        });
        return found;
      },
      Boolean,
      { error: "the font list did not open" },
    );
    await sleep(200);
    if (getWindowLong(list, GWL_STYLE) & WS_VSCROLL) throw new Error("the open list has a native scroll bar");
    const rc = getClientRect(list);
    const shown = Math.floor(rc.bottom / Number(sendMessage(list, LB_GETITEMHEIGHT, 0, 0)));
    const range = Number(sendMessage(list, LB_GETCOUNT, 0, 0)) - shown;
    if (range <= shown) throw new Error(`the font list does not scroll: ${shown} shown, range ${range}`);
    const top = () => Number(sendMessage(list, LB_GETTOPINDEX, 0, 0));
    const selected = sendMessage(combo, CB_GETCURSEL, 0, 0);
    const barX = rc.right - 3;
    const press = async (y: number, upY = y) => {
      const at = clientToScreen(list, barX, y);
      await moveTestCursor(at.x, at.y);
      sendMessage(list, WM_LBUTTONDOWN, MK_LBUTTON, packCoords(barX, y));
      if (upY !== y) sendMessage(list, WM_MOUSEMOVE, MK_LBUTTON, packCoords(barX, upY));
      sendMessage(list, WM_LBUTTONUP, 0, packCoords(barX, upY));
      await sleep(100);
    };
    const expectTop = (want: number, what: string) => {
      if (top() !== want) throw new Error(`open list ${what}: top=${top()}, expected ${want}`);
      if (!isWindowVisible(list)) throw new Error(`open list closed on ${what}`);
      if (sendMessage(combo, CB_GETCURSEL, 0, 0) !== selected) throw new Error(`open list ${what} picked a row`);
    };
    // the old arrow areas: the ends of the bar
    await press(rc.bottom - 2);
    expectTop(shown, "page down");
    await press(1);
    expectTop(0, "page up");
    // the thumb is at the top: drag it to the bottom
    const thumbY = 8;
    await press(thumbY, rc.bottom * 4);
    expectTop(range, "thumb drag");
    const at = clientToScreen(list, Math.floor(rc.right / 2), Math.floor(rc.bottom / 2));
    sendMessage(list, WM_MOUSEWHEEL, (120 & 0xffff) << 16, packCoords(at.x, at.y));
    await sleep(100);
    if (top() >= range) throw new Error(`open list wheel: top=${top()}`);
    console.log(`open list scrolls: ${shown} of ${range + shown} rows`);
    sendMessage(combo, CB_SHOWDROPDOWN, 0, 0);
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

// an editable drop-down's own edit is not one of the dialog's fields
const notInCombo = (hwnd: number): boolean => getClassName(getParentWindow(hwnd)) !== "ComboBox";

function rectDy(hwnd: number): number {
  const r = getWindowRect(hwnd);
  return r.bottom - r.top;
}

function edits(frame: number): number[] {
  const toolbar: number[] = [];
  const sidebar: number[] = [];
  enumChildWindows(frame, (hwnd) => {
    if (getClassName(hwnd) !== "Edit" || !isWindowVisible(hwnd)) return true;
    const parent = getClassName(getParentWindow(hwnd));
    if (parent === "SUMATRA_VIRT_TOOLBAR") toolbar.push(hwnd);
    if (parent === "Static") sidebar.push(hwnd);
    return true;
  });
  sidebar.sort((a, b) => getWindowRect(a).top - getWindowRect(b).top);
  // the sidebar's one panel shows the bookmarks' search (ADR-027)
  if (toolbar.length !== 1 || sidebar.length !== 1) {
    throw new Error(`expected page and one sidebar edit, got ${toolbar.length} and ${sidebar.length}`);
  }
  return [...toolbar, ...sidebar];
}

export async function testit(): Promise<void> {
  if (USE_NG) {
    console.log("SKIP theme-control-background: ng draws its own controls");
    return;
  }
  const dir = tmpPath("theme-control-background");
  mkdirSync(dir, { recursive: true });
  const pdf = join(dir, "outline.pdf");
  writeFileSync(pdf, makePdf(), "latin1");
  writeFileSync(
    join(dir, SETTINGS_FILE),
    `UiLanguage = en\nTheme = Dracula\nShowToc = true\nShowFavorites = true\nRestoreSession = false\n` +
      `CheckForUpdates = false\nDocumentColorsFollowTheme = smart\nThemes [\n [\n Name = Custom Test\n` +
      ` TextColor = #ffffff\n BackgroundColor = #193247\n ControlBackgroundColor = #52739b\n` +
      ` LinkColor = #ffffff\n ColorizeControls = true\n ]\n]\n`,
  );

  if (process.argv.includes("--dialogs-only")) {
    await checkDialogFields(dir, pdf);
    await checkOpenListScroll(dir);
    return;
  }

  const { proc, client, frame } = await launchControlled(["-appdata", dir, pdf]);
  try {
    await client.waitForRenderIdle();
    // the fields' color, which the search cues are measured against
    let field = "";
    const check = (theme: string, expected?: string): string => {
      const canvas = pixel(findCanvas(frame), join(dir, "canvas.png"));
      // ADR-028: the toolbar takes the canvas color; the fields sit on it
      const chrome = pixel(findChildWindow(frame, "SUMATRA_VIRT_TOOLBAR"), join(dir, "toolbar.png"));
      if (chrome !== canvas) throw new Error(`${theme}: toolbar=${chrome}, expected canvas=${canvas}`);
      const want = expected ?? chrome;
      const boxes = edits(frame);
      const colors = boxes.map((h, i) => pixel(h, join(dir, `edit-${i}.png`)));
      if (colors.some((c) => c !== want)) {
        throw new Error(`${theme}: canvas=${canvas}, chrome=${chrome}, edits=${colors.join(",")}, expected=${want}`);
      }
      // ADR-024: the page box and the bookmarks' search box are one field
      const heights = boxes.map((h) => getWindowRect(h).bottom - getWindowRect(h).top);
      if (heights[0] !== heights[1]) throw new Error(`${theme}: page box dy=${heights[0]}, search dy=${heights[1]}`);
      console.log(`${theme}: canvas=${canvas}, chrome=${chrome}, edits=${colors.join(",")}`);
      field = want;
      return canvas;
    };
    const setMode = async (key: number): Promise<void> => {
      const res = await client.request(ControlCommand.TestInvokeCommand, ["CmdSetDocumentColorsFollowTheme"]);
      if (res[0] !== 0) throw new Error(`color mode dialog failed: ${res[1]}`);
      // the titled window exists before its drop-down is created
      let dialog = 0;
      let combo = 0;
      for (let i = 0; i < 40 && !combo; i++) {
        dialog = 0;
        enumWindows((hwnd) => {
          if (getWindowPid(hwnd) === proc.pid && getWindowText(hwnd) === "Make Document Colors Follow Theme") {
            dialog = hwnd;
          }
          return !dialog;
        });
        combo = dialog ? findChildWindow(dialog, "ComboBox") : 0;
        if (!combo) await sleep(50);
      }
      if (!combo) throw new Error("color mode combo missing");
      sendMessage(combo, WM_KEYDOWN, key, 0);
      sendMessage(combo, WM_KEYUP, key, 0);
      // the preview repaints the dialog after the key is handled
      const canvas = pixel(findCanvas(frame), join(dir, "mode-canvas.png"));
      await pollUntil(
        () => pixel(dialog, join(dir, `mode-${key}.png`), "dialog"),
        (bg) => bg === canvas,
        { timeoutMs: 2000, error: (bg) => `mode preview dialog=${bg}, canvas=${canvas}` },
      );
      postMessage(dialog, WM_KEYDOWN, VK_RETURN, 0);
      await sleep(300);
    };
    for (const theme of [
      "Dracula",
      "Greeny",
      "Solarized Dark",
      "Light Warm",
      "Dark",
      "Light",
      "Light Gray",
      "Dark from 3.5",
      "Charcoal",
      "Solarized Light",
      "Nebula",
      "Choco",
      "Choco Navy",
      "Purpy",
      "Purpy Slate",
      "One Dark",
      "Monokai",
      "Nord",
      "GitHub Dark",
      "Catppuccin Mocha",
      "Tokyo Night",
      "Gruvbox",
      "Night Owl",
      "Ayu",
      "Palenight",
      "Catppuccin Latte",
      "Catppuccin Frappe",
      "Catppuccin Macchiato",
      "Gruvbox Light",
      "Everforest Light",
      "Rose Pine Dawn",
      "Sepia",
      "Custom Test",
    ]) {
      const res = await client.request(ControlCommand.TestInvokeCommand, [`CmdSetTheme ${theme}`]);
      if (res[0] !== 0) throw new Error(`theme change failed: ${theme}: ${res[1]}`);
      await sleep(300);
      const canvas = check(theme, theme === "Custom Test" ? "52739b" : undefined);
      if (theme === "Greeny" || theme === "Solarized Dark") {
        const sidebar = edits(frame).slice(1);
        for (const [i, hwnd] of sidebar.entries()) {
          const contrast = maxCueContrast(hwnd, join(dir, `cue-${i}.png`), field);
          if (contrast < 3) throw new Error(`${theme}: search cue contrast ${contrast.toFixed(2)} is too low`);
        }
      }
      if (theme === "Greeny") {
        const edit = edits(frame)[1]!;
        await activateTestFrame(client);
        const rc = getClientRect(edit);
        await clickAt(edit, 10, Math.floor(rc.bottom / 2));
        if (getFocusedHwnd(frame) !== edit) throw new Error("bookmark search did not receive focus");
        const focused = maxCueContrast(edit, join(dir, "cue-focused.png"), field, 25);
        if (focused >= 3) throw new Error(`focused search still shows its cue: ${focused.toFixed(2)}`);
        sendText(edit, "x");
        if (sendMessage(edit, WM_GETTEXTLENGTH, 0, 0) !== 1n) throw new Error("bookmark search did not accept text");
        sendText(edit, "");
        if (sendMessage(edit, WM_GETTEXTLENGTH, 0, 0) !== 0n) throw new Error("bookmark search did not clear");
        await activateTestFrame(client);
        await sleep(100);
        const contrast = maxCueContrast(edit, join(dir, "cue-cleared.png"), field);
        if (contrast < 3) throw new Error(`cleared search cue contrast ${contrast.toFixed(2)} is too low`);
      }
      if (theme === "Light Warm" || theme === "Light") {
        await setMode(VK_HOME); // smart -> off
        const off = check(`${theme} off`);
        if (off !== canvas) throw new Error(`${theme}: canvas changed in off mode`);
        await setMode(VK_DOWN); // off -> smart
        const restored = check(`${theme} smart`);
        if (restored !== canvas) throw new Error(`${theme}: canvas did not return to smart mode`);
      }
      if (theme === "Light") {
        const res = await client.request(ControlCommand.TestInvokeCommand, ["CmdAdvancedSettings"]);
        if (res[0] !== 0) throw new Error(`advanced settings failed: ${res[1]}`);
        const dialog = await waitToolWindow(client, proc.pid!, "advanced-settings", { title: "Advanced Settings" });
        const filter = await pollUntil(() => findChildWindow(dialog, "Edit"), Boolean, {
          error: "advanced settings filter missing",
        });
        sendText(filter, "DocumentColorsFollowTheme");
        postMessage(filter, WM_KEYDOWN, VK_DOWN, 0);
        await sleep(100);
        postMessage(dialog, WM_KEYDOWN, VK_RETURN, 0);
        await sleep(200);
        const combo = await pollUntil(() => findChildWindow(dialog, "ComboBox"), Boolean, {
          error: "advanced settings color mode missing",
        });
        sendMessage(combo, WM_KEYDOWN, VK_HOME, 0);
        sendMessage(combo, WM_KEYUP, VK_HOME, 0);
        await sleep(100);
        const preview = pixel(findCanvas(frame), join(dir, "advanced-canvas.png"));
        const dialogBg = pixel(dialog, join(dir, "advanced-dialog.png"), "dialog");
        const listBg = pixel(dialog, join(dir, "advanced-list.png"), "list");
        if (preview !== canvas || dialogBg !== preview || listBg !== preview) {
          throw new Error(`advanced preview: canvas=${preview}, dialog=${dialogBg}, list=${listBg}`);
        }
        const cancel = await client.request(ControlCommand.TestAdvSettingsRows, ["cancel"]);
        if (cancel[0] !== 0) throw new Error(`advanced settings cancel failed: ${cancel[1]}`);
        await sleep(200);
        if (check("Light preview canceled") !== canvas) throw new Error("cancel did not restore canvas color");
      }
    }
  } finally {
    client.close();
    await killAndWait(proc);
  }
  await checkChapterEdit();
  await checkChromeControls(dir, pdf);
  await checkDialogFields(dir, pdf);
  await checkOpenListScroll(dir);
}

if (import.meta.main) {
  await runStandalone(testit);
}
