import { existsSync } from "node:fs";
import { EXE, formatDuration, prepareTestEnvironment, runTest, type NamedTest } from "./util.ts";
import { setTestWindowLayout } from "./winapi.ts";
import { treeTests } from "./run-solokpdf-trees.ts";
import { testit as documentJs } from "./ad-hoc-pdfium-document-js.ts";
import { testit as aiChatConversations } from "./ai-chat-conversations.ts";
import { testit as aiChatResume } from "./ai-chat-resume.ts";
import { testit as tooltipClickThrough } from "./tooltip-click-through.ts";
import { testit as catalogLayout } from "./ad-hoc-pdfium-catalog-layout.ts";
import { testit as dates } from "./ad-hoc-pdfium-dates.ts";
import { testit as coexist } from "./ad-hoc-solok-coexist.ts";
import { testit as themeSwitch } from "./ad-hoc-pdfium-theme-switch.ts";
import { testit as thumbnailTheme } from "./ad-hoc-pdfium-thumb-theme.ts";
import { testit as stencilMaskTheme } from "./ad-hoc-theme-stencil-mask.ts";
import { testit as crashDumpHelper } from "./ad-hoc-crash-dump-helper.ts";
import { testit as lazyStartup } from "./solok-lazy-startup.ts";
import { testit as convertImagesPartial } from "./convert-images-partial.ts";
import { testit as virtListWheel } from "./virt-list-wheel.ts";
import { testit as thumbnailsHidden } from "./ad-hoc-thumbnails-hidden.ts";
import { testit as cad } from "./ad-hoc-pdfium-cad.ts";
import { testit as commands } from "./ad-hoc-pdfium-commands.ts";
import { testit as formJs } from "./ad-hoc-pdfium-form-js.ts";
import { testit as forms } from "./ad-hoc-pdfium-forms.ts";
import { testit as formHighlight } from "./ad-hoc-pdfium-form-highlight.ts";
import { testit as formHover } from "./ad-hoc-pdfium-form-hover.ts";
import { testit as hover } from "./ad-hoc-pdfium-hover.ts";
import { testit as paletteEditor } from "./ad-hoc-pdfium-palette-editor.ts";
import { testit as memory } from "./ad-hoc-pdfium-memory.ts";
import { testit as outline } from "./ad-hoc-pdfium-outline.ts";
import { testit as permissions } from "./ad-hoc-pdfium-permissions.ts";
import { testit as printPrefs } from "./ad-hoc-pdfium-print-prefs.ts";
import { testit as saveas } from "./ad-hoc-pdfium-saveas.ts";
import { testit as synctex } from "./ad-hoc-pdfium-synctex.ts";
import { testit as tools } from "./ad-hoc-pdfium-tools.ts";
import { testit as textExtraction } from "./ad-hoc-pdfium-text.ts";
import { testit as dehyphen } from "./ad-hoc-pdfium-dehyphen.ts";
import { testit as links } from "./ad-hoc-pdfium-links.ts";
import { testit as pushButtonLinks } from "./issue-1914.ts";
import { testit as images } from "./ad-hoc-pdfium-images.ts";
import { testit as fitContent } from "./ad-hoc-pdfium-fit-content.ts";
import { testit as pageBoxes } from "./ad-hoc-pdfium-page-boxes.ts";
import { testit as scroll } from "./ad-hoc-pdfium-scroll.ts";
import { testit as bookmarks } from "./ad-hoc-pdfium-bookmarks.ts";
import { testit as xmp } from "./ad-hoc-pdfium-xmp.ts";
import { testit as commentAuthors } from "./ad-hoc-pdfium-comment-authors.ts";
import { testit as annotations } from "./ad-hoc-pdfium-annotations.ts";
import { testit as review } from "./ad-hoc-pdfium-review.ts";
import { testit as redactionUndo } from "./ad-hoc-pdfium-redaction-undo.ts";
import { testit as tryReads } from "./ad-hoc-pdfium-try-reads.ts";
import { testit as sourceLifetime } from "./ad-hoc-pdfium-source-lifetime.ts";
import { testit as unsupported } from "./ad-hoc-pdfium-unsupported.ts";
import { testit as windowBg } from "./ad-hoc-pdfium-window-bg.ts";
import { testit as vimKeys } from "./ad-hoc-vim-keys.ts";
import { testit as autoScrollVimLine } from "./ad-hoc-auto-scroll-vim-line.ts";
import { testit as keyboardInputTargets } from "./keyboard-input-targets.ts";
import { testit as countPrefix } from "./ad-hoc-count-prefix.ts";
import { testit as noUpdateCheck } from "./ad-hoc-no-update-check.ts";
import { testit as trimMargins } from "./issue-trim-margins.ts";
import { testit as sigStatus } from "./ad-hoc-pdfium-sig-status.ts";
import { testCtrlTShortcut, testStartupHomeTab, testTabLayout } from "./issue-6464.ts";
import { testit as selectionOutlines } from "./ad-hoc-selection-outlines.ts";
import { testit as f12ThumbHover } from "./ad-hoc-f12-thumb-hover.ts";
import { testit as sidebarTreeBars } from "./ad-hoc-sidebar-tree-bars.ts";
import { testit as testCursor } from "./ad-hoc-b59-cursor.ts";
import { testit as issue6269 } from "./issue-6269.ts";
import { testit as lastTabState } from "./ad-hoc-b65-last-tab.ts";
import { testit as menuOwner } from "./ad-hoc-b65-menu-owner.ts";
import { testit as menuLayout } from "./solok-menu-layout.ts";
import { testit as lintManual } from "./lint-manual.ts";
import { testit as manualHelp } from "./solok-manual.ts";
import { testit as rtlToast } from "./issue-6113.ts";
import { testit as homeFocusB71 } from "./ad-hoc-b71-home-focus.ts";
import { testit as homeFocusHover } from "./ad-hoc-e88-home-focus-hover.ts";
import { testit as windowBehind } from "./ad-hoc-b68-window.ts";
import { testit as lintDesktopInput } from "./lint-desktop-input.ts";
import { testit as lintAppInput } from "./lint-app-input.ts";
import { testit as lintFzCatch } from "./lint-fz-catch.ts";
import { testit as lintSingleWindow } from "./lint-single-window.ts";
import { testit as lintHoverLookups } from "./lint-hover-lookups.ts";
import { testit as lintSingleLookups } from "./lint-single-lookups.ts";
import { testit as hiddenDesktop } from "./ad-hoc-b69-hidden-desktop.ts";
import { testit as shellLaunch } from "./ad-hoc-b69-shell-launch.ts";
import { testit as localClipboard } from "./ad-hoc-b67-clipboard.ts";
import { testit as settingsB70 } from "./ad-hoc-b70-settings.ts";
import { testit as settingsObsidian } from "./ad-hoc-settings-obsidian.ts";
import { testit as aiChatRows } from "./ad-hoc-aichat-rows.ts";
import { testit as tabViewB70 } from "./ad-hoc-b70-tab-view.ts";
import { testit as lintSystemClipboard } from "./lint-system-clipboard.ts";
import { testit as hoverB71 } from "./ad-hoc-b71-hover.ts";
import { testit as physicalMovesE101 } from "./ad-hoc-e101-physical-moves.ts";
import { testit as installerTheme } from "./installer-theme.ts";
import { testit as tabLeaveE103 } from "./ad-hoc-e103-tab-leave.ts";
import { testit as leaveAfterCaptureE105 } from "./ad-hoc-e105-leave-after-capture.ts";
import { testit as anchoredPopupsE98 } from "./ad-hoc-e98-anchored-popups.ts";
import { testit as focusRestoresE144 } from "./ad-hoc-e144-focus-restores.ts";
import { testit as busyHoverE120 } from "./ad-hoc-e120-busy-hover.ts";
import { testit as busyActionsE123 } from "./ad-hoc-e123-busy-actions.ts";
import { testit as busyRenderE128 } from "./ad-hoc-e128-busy-render.ts";
import { testit as measurementHoverE130 } from "./ad-hoc-e130-measurement-hover.ts";
import { testit as linkHintsE131 } from "./ad-hoc-e131-link-hints.ts";
import { testit as controlColorRoles } from "./control-color-roles.ts";
import { testit as themeOpenWindows } from "./theme-open-windows.ts";
import { testit as positionB71 } from "./ad-hoc-b71-window-position.ts";
import { testit as activationTraceB71 } from "./ad-hoc-b71-activation-trace.ts";

import { testit as controlStartB71 } from "./ad-hoc-b71-control-start.ts";
import { testit as autoReloadUnsaved } from "./auto-reload-unsaved.ts";
import { testit as missingSourceUnsaved } from "./missing-source-unsaved.ts";
import { testit as signRollback } from "./sign-rollback.ts";
import { testit as signUndo } from "./sign-undo.ts";
import { testit as redactPartial } from "./redact-partial.ts";
import { testit as redactNoJournal } from "./redact-no-journal.ts";
import { testit as formTextCache } from "./form-text-cache.ts";
import { testit as cbrNetworkUnrar } from "./cbr-network-unrar.ts";
import { testit as controllerDeleteHandles } from "./controller-delete-handles.ts";
import { testit as renderCacheShutdown } from "./render-cache-shutdown.ts";
import { testit as dialogTargetReentry } from "./dialog-target-reentry.ts";
import { testit as pendingDocumentInput } from "./pending-document-input.ts";
import { testit as quitPendingInput } from "./ad-hoc-quit-pending-input.ts";
import { testit as findTabSwitch } from "./ad-hoc-find-tab-switch.ts";
import { testit as captionGlyphs } from "./ad-hoc-caption-glyphs.ts";
import { testit as menuButtonHover } from "./ad-hoc-menu-button-hover.ts";
import { testit as captionCloseEdge } from "./ad-hoc-caption-close-edge.ts";
import { testit as treeChevrons } from "./ad-hoc-tree-chevrons.ts";
import { testit as tocWrapFit } from "./ad-hoc-toc-wrap-fit.ts";
import { testQuick as fieldVisibility } from "./ad-hoc-field-visibility.ts";
import { testit as atomicPdfSave } from "./atomic-pdf-save.ts";
import { testQuick as fullPdfSave } from "./ad-hoc-pdfium-full-save.ts";
import { testit as printCloseReentry } from "./print-close-reentry.ts";
import { testit as sidebarLegacyPanels } from "./sidebar-legacy-panels.ts";
import { testit as sidePanelsNarrow } from "./side-panels-narrow.ts";
import { testit as sidebarHomeFavorites } from "./sidebar-home-favorites.ts";
import { testit as sidebarOutlineSearch } from "./sidebar-outline-search.ts";
import { testit as annotSidebar } from "./annot-sidebar.ts";
import { testit as settingsLiveApply } from "./settings-live-apply.ts";
import { testit as aiChatNarrowWrap } from "./ai-chat-narrow-wrap.ts";
import { testit as uiaNames } from "./uia-names.ts";
import { testit as aiChatTabFocus } from "./ai-chat-tab-focus.ts";
import { testit as aiChatCodexAccess } from "./ai-chat-codex-access.ts";
import { testit as aiChatPageText } from "./ai-chat-page-text.ts";
import { testit as chatInputScrollMark } from "./chat-input-scroll-mark.ts";
import { testit as chatTranscriptFirstPaint } from "./chat-transcript-first-paint.ts";
import { testit as labelDrawnWidth } from "./label-drawn-width.ts";
import { testit as dialogDpiRestyle } from "./dialog-dpi-restyle.ts";
import { testit as pdfScriptHscrollMark } from "./pdf-script-hscroll-mark.ts";

import { testit as upstreamD14 } from "./ad-hoc-pdfium-d14.ts";

const tests: NamedTest[] = [
  ["uia-names", uiaNames],
  ["ad-hoc-caption-glyphs", captionGlyphs],
  ["ad-hoc-e144-focus-restores", focusRestoresE144],
  ["ad-hoc-vim-keys", vimKeys],
  ["solok-menu-layout", menuLayout],
  ["lint-manual", lintManual],
  ["solok-manual", manualHelp],
  ["ad-hoc-pdfium-source-lifetime", sourceLifetime],
  ["lint-app-input", lintAppInput],
  ["ai-chat-conversations", aiChatConversations],
  ["ai-chat-resume", aiChatResume],
  ["tooltip-click-through", tooltipClickThrough],
  ["issue-6464-startup-home", testStartupHomeTab],
  ["ad-hoc-sidebar-tree-bars", sidebarTreeBars],
  ["sidebar-legacy-panels", sidebarLegacyPanels],
  ["side-panels-narrow", sidePanelsNarrow],
  ["sidebar-home-favorites", sidebarHomeFavorites],
  ["sidebar-outline-search", sidebarOutlineSearch],
  ["annot-sidebar", annotSidebar],
  ["settings-live-apply", settingsLiveApply],
  ["ai-chat-narrow-wrap", aiChatNarrowWrap],
  ["ai-chat-tab-focus", aiChatTabFocus],
  ["ai-chat-codex-access", aiChatCodexAccess],
  ["ai-chat-page-text", aiChatPageText],
  ["chat-input-scroll-mark", chatInputScrollMark],
  ["chat-transcript-first-paint", chatTranscriptFirstPaint],
  ["label-drawn-width", labelDrawnWidth],
  ["dialog-dpi-restyle", dialogDpiRestyle],
  ["pdf-script-hscroll-mark", pdfScriptHscrollMark],
  ["ad-hoc-e98-anchored-popups", anchoredPopupsE98],
  ["ad-hoc-e128-busy-render", busyRenderE128],
  ["ad-hoc-pdfium-d14", upstreamD14],
  ["pending-document-input", pendingDocumentInput],
  ["ad-hoc-quit-pending-input", quitPendingInput],
  ["ad-hoc-find-tab-switch", findTabSwitch],
  ["ad-hoc-menu-button-hover", menuButtonHover],
  ["ad-hoc-caption-close-edge", captionCloseEdge],
  ["ad-hoc-tree-chevrons", treeChevrons],
  ["ad-hoc-toc-wrap-fit", tocWrapFit],
  ["ad-hoc-field-visibility", fieldVisibility],
  ["dialog-target-reentry", dialogTargetReentry],
  ["ad-hoc-pdfium-form-hover", formHover],
  ["atomic-pdf-save", atomicPdfSave],
  ["ad-hoc-pdfium-full-save", fullPdfSave],
  ["print-close-reentry", printCloseReentry],
  ["render-cache-shutdown", renderCacheShutdown],
  ["controller-delete-handles", controllerDeleteHandles],
  ["cbr-network-unrar", cbrNetworkUnrar],
  ["form-text-cache", formTextCache],
  ["sign-rollback", signRollback],
  ["sign-undo", signUndo],
  ["redact-partial", redactPartial],
  ["redact-no-journal", redactNoJournal],
  ["auto-reload-unsaved", autoReloadUnsaved],
  ["missing-source-unsaved", missingSourceUnsaved],
  ["ad-hoc-pdfium-try-reads", tryReads],
  ...treeTests,
  ["ad-hoc-pdfium-bookmarks", bookmarks],
  ["ad-hoc-b71-control-start", controlStartB71],
  ["ad-hoc-b71-activation-trace", activationTraceB71],
  ["ad-hoc-b71-window-position", positionB71],
  ["ad-hoc-b71-hover", hoverB71],
  ["ad-hoc-e101-physical-moves", physicalMovesE101],
  ["ad-hoc-e103-tab-leave", tabLeaveE103],
  ["ad-hoc-e105-leave-after-capture", leaveAfterCaptureE105],
  ["ad-hoc-e120-busy-hover", busyHoverE120],
  ["ad-hoc-e123-busy-actions", busyActionsE123],
  ["ad-hoc-e130-measurement-hover", measurementHoverE130],
  ["ad-hoc-e131-link-hints", linkHintsE131],
  ["control-color-roles", controlColorRoles],
  ["installer-theme", installerTheme],
  ["theme-open-windows", themeOpenWindows],
  ["ad-hoc-b70-tab-view", tabViewB70],
  ["ad-hoc-b70-settings", settingsB70],
  ["ad-hoc-settings-obsidian", settingsObsidian],
  ["ad-hoc-aichat-rows", aiChatRows],
  ["ad-hoc-b67-clipboard", localClipboard],
  ["lint-system-clipboard", lintSystemClipboard],
  ["ad-hoc-b69-hidden-desktop", hiddenDesktop],
  ["ad-hoc-b69-shell-launch", shellLaunch],
  ["lint-desktop-input", lintDesktopInput],
  ["lint-fz-catch", lintFzCatch],
  ["lint-single-window", lintSingleWindow],
  ["lint-hover-lookups", lintHoverLookups],
  ["lint-single-lookups", lintSingleLookups],
  ["ad-hoc-b68-window", windowBehind],
  ["ad-hoc-b71-home-focus", homeFocusB71],
  ["ad-hoc-e88-home-focus-hover", homeFocusHover],
  ["issue-6113", rtlToast],
  ["ad-hoc-b59-cursor", testCursor],
  ["issue-6269", issue6269],
  ["ad-hoc-b65-last-tab", lastTabState],
  ["ad-hoc-b65-menu-owner", menuOwner],
  ["issue-6464-tab-layout", testTabLayout],
  ["issue-6464-ctrl-t", testCtrlTShortcut],
  ["ad-hoc-selection-outlines", selectionOutlines],
  ["ad-hoc-f12-thumb-hover", f12ThumbHover],
  ["ad-hoc-pdfium-sig-status", sigStatus],
  ["ad-hoc-pdfium-memory", memory],
  ["ad-hoc-pdfium-catalog-layout", catalogLayout],
  ["ad-hoc-pdfium-saveas", saveas],
  ["ad-hoc-pdfium-forms", forms],
  ["ad-hoc-pdfium-form-highlight", formHighlight],
  ["ad-hoc-pdfium-hover", hover],
  ["ad-hoc-pdfium-palette-editor", paletteEditor],
  ["ad-hoc-pdfium-synctex", synctex],
  ["ad-hoc-pdfium-tools", tools],
  ["ad-hoc-pdfium-text", textExtraction],
  ["ad-hoc-pdfium-dehyphen", dehyphen],
  ["ad-hoc-pdfium-links", links],
  ["issue-1914", pushButtonLinks],
  ["ad-hoc-pdfium-images", images],
  ["ad-hoc-pdfium-fit-content", fitContent],
  ["ad-hoc-pdfium-page-boxes", pageBoxes],
  ["ad-hoc-pdfium-trim-margins", trimMargins],
  ["ad-hoc-pdfium-scroll", scroll],
  ["ad-hoc-pdfium-xmp", xmp],
  ["ad-hoc-pdfium-comment-authors", commentAuthors],
  ["ad-hoc-pdfium-annotations", annotations],
  ["ad-hoc-pdfium-review", review],
  ["ad-hoc-pdfium-redaction-undo", redactionUndo],
  ["ad-hoc-pdfium-outline", outline],
  ["ad-hoc-pdfium-unsupported", unsupported],
  ["ad-hoc-pdfium-permissions", permissions],
  ["ad-hoc-pdfium-print-prefs", printPrefs],
  ["ad-hoc-pdfium-dates", dates],
  ["ad-hoc-solok-coexist", coexist],
  ["ad-hoc-pdfium-theme-switch", themeSwitch],
  ["ad-hoc-pdfium-thumb-theme", thumbnailTheme],
  ["ad-hoc-theme-stencil-mask", stencilMaskTheme],
  ["ad-hoc-thumbnails-hidden", thumbnailsHidden],
  ["ad-hoc-pdfium-cad", cad],
  ["ad-hoc-pdfium-commands", commands],
  ["ad-hoc-pdfium-window-bg", windowBg],
  ["ad-hoc-pdfium-form-js", formJs],
  ["ad-hoc-pdfium-document-js", documentJs],
  ["ad-hoc-auto-scroll-vim-line", autoScrollVimLine],
  ["keyboard-input-targets", keyboardInputTargets],
  ["ad-hoc-count-prefix", countPrefix],
  ["ad-hoc-no-update-check", noUpdateCheck],
  ["ad-hoc-crash-dump-helper", crashDumpHelper],
  ["solok-lazy-startup", lazyStartup],
  ["convert-images-partial", convertImagesPartial],
  ["virt-list-wheel", virtListWheel],
];

// Hosted runners have no dependable cursor, certificate store, or PDF corpus.
export const excludedTests: Record<string, string> = {
  "ad-hoc-pdfium": "mouse messages and pixel checks",
  "ad-hoc-pdfium-annots": "mouse messages and screenshots",
  "ad-hoc-pdfium-fuzz": "large external corpus",
  "ad-hoc-monkey": "random operation sequences; outcomes depend on render timing",
  "ad-hoc-pdfium-password": "password dialog input",
  "ad-hoc-pdfium-redactions": "GUI annotation selection",
  "ad-hoc-pdfium-session": "mouse messages",
  "ad-hoc-pdfium-signatures": "certificate verification environment",
  "ad-hoc-pdfium-signing": "certificate generation and verification",
  "ad-hoc-pdfium-theme": "pixel-sensitive screenshots",
  "ad-hoc-pdfium-tiles": "pixel-sensitive screenshots",
  "ad-hoc-pdfium-view-state": "window geometry and session state",
};

export async function testit(): Promise<void> {
  setTestWindowLayout("workArea");
  const failures: string[] = [];
  const start = performance.now();

  for (const [name, fn] of tests) {
    console.log(`\n========== ${name} ==========`);
    try {
      await runTest(name, fn);
    } catch (e) {
      failures.push(name);
      console.error(`❌ ${name}: ${(e as Error)?.message ?? e}`);
    }
  }

  const elapsed = formatDuration(performance.now() - start);
  console.log(`\n${tests.length - failures.length}/${tests.length} SolokPDF tests passed in ${elapsed}`);
  if (failures.length) throw new Error(`Failed: ${failures.join(", ")}`);
}

if (import.meta.main) {
  if (!process.env.SUMATRA_TEST_EXE || !existsSync(EXE)) {
    throw new Error("Set SUMATRA_TEST_EXE to the packaged SolokPDF.exe before running CI tests");
  }
  prepareTestEnvironment();
  console.log(`exe: ${EXE}`);
  await testit();
}
