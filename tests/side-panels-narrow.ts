// A frame too narrow for the sidebar and AI Chat at their minimum width next
// to the document shows only the panel opened last; the other stays open and
// comes back when its command is used again or the frame widens (ADR-027).
//
// Run: bun tests/side-panels-narrow.ts [--no-build]

import { writeFileSync } from "node:fs";
import { join } from "node:path";
import { type ControlClient } from "./control.ts";
import { cmdId, makePdf, pollUntil, runStandalone, USE_NG, writeAppdata } from "./util.ts";
import { killAndWait, launchControlled, sendCommandSync } from "./win-automation.ts";
import { getWorkArea, moveWindow } from "./winapi.ts";

const kDpi = 150;
// kSidebarMinDx, in DIP
const kMinPanelDip = 150;
const kNarrowDx = 900;
// the document keeps min(480 DIP, 3/5 of the frame); both panels need their minimum
const kWideDx = 1200;

type Panels = { sidebar: boolean; aiChat: boolean; raw: string; narrow: string[] };

async function panels(client: ControlClient): Promise<Panels> {
  const layout = await client.layout();
  const minDx = Math.floor((kMinPanelDip * kDpi) / 100);
  const narrow: string[] = [];
  const vis = (name: string) => {
    const it = layout.items[name];
    if (it?.visible && it.rect.dx < minDx) narrow.push(`${name} ${it.rect.dx}px < ${minDx}px`);
    return !!it?.visible;
  };
  return { sidebar: vis("sidebar"), aiChat: vis("aiChat"), raw: layout.raw, narrow };
}

async function want(client: ControlClient, what: string, sidebar: boolean, aiChat: boolean): Promise<void> {
  await pollUntil(
    () => panels(client),
    (p) => p.sidebar === sidebar && p.aiChat === aiChat && p.narrow.length === 0,
    {
      error: (p) =>
        `side-panels-narrow: ${what}: want sidebar=${sidebar} aiChat=${aiChat}, ` +
        `got sidebar=${p.sidebar} aiChat=${p.aiChat} ${p.narrow.join(", ")}\n${p.raw}`,
    },
  );
}

export async function testit(): Promise<void> {
  if (USE_NG) {
    console.log("SKIP side-panels-narrow: Win32 layout");
    return;
  }
  const appdata = writeAppdata("side-panels-narrow", "ShowToc = true\nSidebarDx = 260\nRestoreSession = false\n");
  const pdf = join(appdata, "toc.pdf");
  writeFileSync(pdf, makePdf(3, 601, 2, 0), "latin1");
  const { proc, client, frame } = await launchControlled(
    ["-appdata", appdata, "-window-pos", `${kNarrowDx}x700@0x0`, pdf],
    { env: { SUMATRA_DPI_OVERRIDE: String(kDpi) } },
  );
  try {
    await client.waitForRenderIdle();
    await client.setNotificationsEnabled(false);
    await want(client, "the sidebar alone", true, false);

    sendCommandSync(frame, cmdId("CmdAIChatWithCustomAPI"));
    await want(client, "AI Chat opened last", false, true);

    sendCommandSync(frame, cmdId("CmdToggleBookmarks"));
    await want(client, "Bookmarks opened last", true, false);

    const work = getWorkArea();
    if (work.right - work.left < kWideDx) {
      console.log(`side-panels-narrow: work area under ${kWideDx}px, wide frame not checked`);
    } else {
      moveWindow(frame, work.left, work.top, kWideDx, 700);
      await want(client, "a frame wide enough for both", true, true);
    }
    console.log("side-panels-narrow: OK");
  } finally {
    await client.quit().catch(() => {});
    client.close();
    await killAndWait(proc);
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
