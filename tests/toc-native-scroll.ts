import { writeFileSync } from "node:fs";
import { APP_NAME, assemblePdf, pollUntil, runStandalone, tmpPath, USE_NG, writeAppdata } from "./util.ts";
import {
  choosePopupCommand,
  clickAt,
  killAndWait,
  launchControlled,
  openContextMenu,
  popupForItem,
  pressKey,
  waitForContextMenu,
} from "./win-automation.ts";
import {
  captureWindowPixels,
  clientToScreen,
  getMenuItemChecked,
  getMenuItemCount,
  getMenuItemId,
  getMenuItemText,
  getPopupMenuHandle,
  getScrollInfo,
  isWindowVisible,
  sendMessage,
  sleep,
  VK_UP,
} from "./winapi.ts";
import { findSidebarTree, sidebarItemHeight, sidebarRowLabel } from "./sidebar-tree.ts";

const title =
  "A very long bookmark title that extends beyond the sidebar and should scroll horizontally to show its ending 11111111";

async function capture(showPageNumbers: boolean, wrap: boolean, text = title): Promise<Uint8Array> {
  const pdf = tmpPath("toc-native-scroll.pdf");
  const extra = APP_NAME === "SolokPDF" && wrap ? 50 : 0;
  const bookmarks = Array.from({ length: extra }, (_, i) => {
    const next = i + 1 < extra ? `/Next ${9 + i} 0 R ` : "";
    return `<< /Title (Sibling ${i + 1}) /Parent 6 0 R /Prev ${7 + i} 0 R ${next}/Dest [3 0 R /Fit] >>`;
  });
  writeFileSync(
    pdf,
    assemblePdf([
      "<< /Type /Catalog /Pages 2 0 R /Outlines 5 0 R /PageLabels << /Nums [0 << /S /r >> 1 << /P (Appendix-) /S /D /St 7 >>] >> >>",
      "<< /Type /Pages /Kids [3 0 R 4 0 R] /Count 2 >>",
      "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 300 400] >>",
      "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 300 400] >>",
      `<< /Type /Outlines /First 6 0 R /Last 6 0 R /Count ${2 + extra} >>`,
      `<< /Title (Selected) /Parent 5 0 R /First 7 0 R /Last ${7 + extra} 0 R /Count ${1 + extra} /Dest [3 0 R /Fit] >>`,
      `<< /Title (${text}) /Parent 6 0 R ${extra ? "/Next 8 0 R " : ""}/F 2 /Dest [4 0 R /Fit] >>`,
      ...bookmarks,
    ]),
    "latin1",
  );
  const dir = writeAppdata(
    `toc-native-scroll-${showPageNumbers}-${wrap}`,
    `RestoreSession = false\nShowToc = true\nSidebarDx = 220\nScrollbars = windows\nShowTocPageNumbers = ${showPageNumbers}\nTocWrapText = ${wrap}\n`,
  );
  const { proc, client, frame } = await launchControlled(["-appdata", dir, pdf]);
  try {
    await client.waitForRenderIdle();
    await sleep(300);
    const tree = findSidebarTree(frame, true);
    if (!tree) throw new Error("TOC tree missing");
    sendMessage(tree.hwnd, 0x114, 7, 0); // WM_HSCROLL, SB_RIGHT
    await sleep(200);
    const scroll = getScrollInfo(tree.hwnd, 0);
    if (APP_NAME === "SolokPDF" && wrap) {
      if (scroll && scroll.pos > 0) throw new Error("wrapped TOC still scrolls horizontally");
    } else if (!scroll || scroll.pos <= 0) {
      throw new Error("TOC did not scroll horizontally");
    }
    if (APP_NAME === "SolokPDF" && showPageNumbers) {
      if (sidebarRowLabel(tree, 0) !== "i" || sidebarRowLabel(tree, 1) !== "Appendix-7") {
        throw new Error("TOC did not display the PDF's page labels");
      }
    }
    const img = captureWindowPixels(tree.hwnd);
    if (!img) throw new Error("TOC capture failed");
    const row = sidebarItemHeight(tree);
    if (APP_NAME === "SolokPDF" && wrap) {
      sendMessage(tree.hwnd, 0x115, 7, 0); // WM_VSCROLL, SB_BOTTOM
      const vertical = getScrollInfo(tree.hwnd, 1);
      if (!vertical || vertical.pos <= 0) throw new Error("wrapped tree did not scroll vertically");
      sendMessage(tree.hwnd, 0x115, 6, 0); // WM_VSCROLL, SB_TOP
      await clickAt(tree.hwnd, 80, 2 * row + 4);
      await pollUntil(
        () => client.chapterInfo(),
        ({ page }) => page === 2,
        {
          error: "clicking the wrapped line did not go to its bookmark",
        },
      );
      await pressKey(tree.hwnd, VK_UP);
      await pollUntil(
        () => client.chapterInfo(),
        ({ page }) => page === 1,
        {
          error: "Up from the wrapped line did not select the parent bookmark",
        },
      );

      async function toggle(label: string, checked: boolean) {
        const at = clientToScreen(tree!.hwnd, 80, 2 * row + 4);
        openContextMenu(tree!.hwnd, at.x, at.y);
        const root = await waitForContextMenu(2000, frame);
        if (!root) throw new Error("bookmark menu did not open");
        const popup = await popupForItem(root, label);
        const menu = getPopupMenuHandle(popup);
        for (let i = 0; i < getMenuItemCount(menu); i++) {
          if (getMenuItemText(menu, i) !== label) continue;
          if (getMenuItemChecked(menu, i) !== checked) throw new Error(`${label} has the wrong checked state`);
          if (!choosePopupCommand(popup, getMenuItemId(menu, i))) throw new Error(`could not choose ${label}`);
          await pollUntil(() => !isWindowVisible(popup), Boolean);
          return;
        }
        throw new Error(`bookmark menu is missing ${label}`);
      }
      await toggle("Show Page Numbers", false);
      await pollUntil(
        () => sidebarRowLabel(tree, 1),
        (text) => text === "Appendix-7",
      );
      await toggle("Wrap Outline Titles", true);
      sendMessage(tree.hwnd, 0x114, 7, 0);
      if ((getScrollInfo(tree.hwnd, 0)?.pos ?? 0) <= 0) throw new Error("unwrapped title did not scroll horizontally");
    }
    return img.data.slice(img.w * row * 4, img.w * row * 2 * 4);
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

export async function testit(): Promise<void> {
  if (USE_NG) return;
  const expected = await capture(false, false);
  const changedEnding = await capture(false, false, title.slice(0, -1) + "8");
  if (changedEnding.length !== expected.length || changedEnding.every((v, i) => v === expected[i])) {
    throw new Error("TOC title ending is not visible at the right edge");
  }
  for (const [page, wrap] of [
    [true, false],
    [false, true],
  ] as const) {
    const actual = await capture(page, wrap);
    const changed = actual.length !== expected.length || actual.some((v, i) => v !== expected[i]);
    if (changed !== (APP_NAME === "SolokPDF")) {
      throw new Error(`unexpected TOC drawing with ShowTocPageNumbers=${page} TocWrapText=${wrap}`);
    }
  }
}

if (import.meta.main) await runStandalone(testit);
