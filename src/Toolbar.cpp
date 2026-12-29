/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

#include "base/Base.h"
#include "gui/Dpi.h"
#include "base/File.h"
#include "base/Pixmap.h"
#include "base/UITask.h"
#include "base/Win.h"

#include "gui/UIModels.h"

#include "Accelerators.h"
#include "Settings.h"
#include "AppSettings.h"
#include "DocController.h"
#include "EngineBase.h"
#include "base/GuessFileType.h"
#include "EngineAll.h"
#include "DisplayMode.h"
#include "DisplayModel.h"
#include "ProgressUpdateUI.h"
#include "TextSelection.h"
#include "TextSearch.h"
#include "SumatraPDF.h"
#include "MainWindow.h"
#include "HomePage.h"
#include "AnnotPlacement.h"
#include "Notifications.h"
#include "Canvas.h"
#include "AIChatTypes.h"
#include "WindowTab.h"
#include "resource.h"
#include "Commands.h"
#include "CommandPalette.h"
#include "AppTools.h"
#include "CommandAvailability.h"
#include "Menu.h"
#include "SearchAndDDE.h"
#include "AnnotEditToolbar.h"
#include "AnnotFilterToolbar.h"
#include "Tabs.h"
#include "PagePosition.h"
#include "gui/Layout.h"
#include "gui/win/WinGui.h"
#include "gui/PlatformFont.h"
#include "gui/Gfx.h"
#include "gui/GuiColors.h"
#include "gui/VirtCtrl.h"
#include "gui/VirtHost.h"
#include "gui/win/TabsCtrl.h"
#include "gui/win/ChromeCtrl.h"
#include "FindBar.h"
#include "SumatraDialogs.h"
#include "Translations.h"
#include "SvgIcons.h"
#include "Theme.h"
#include "DarkMode.h"
#include "ReadAloud.h"
#include "Toolbar.h"
#include "ToolbarCommon.h"

// https://docs.microsoft.com/en-us/windows/win32/controls/toolbar-control-reference

// unicode chars: https://www.compart.com/en/unicode/U+25BC

static VirtHost* ToolbarHost(MainWindow* win) {
    ToolbarVirt* tb = win ? win->toolbarVirt : nullptr;
    return tb ? tb->host : nullptr;
}

// the annotation tools' overflow button: no command, only a drop-down
constexpr int kAnnotMoreId = (int)CmdLast + 18;
constexpr int kToolbarMoreId = (int)CmdLast + 23;

static VirtCtrl* ToolbarItemAt(MainWindow* win, int idx) {
    ToolbarVirt* tb = win ? win->toolbarVirt : nullptr;
    if (!tb || idx < 0 || idx >= len(tb->items)) {
        return nullptr;
    }
    return tb->items[idx];
}

static VirtCtrl* PdfAnnotationToolbarItemAt(MainWindow* win, int idx) {
    ToolbarVirt* tb = win ? win->toolbarVirt : nullptr;
    if (!tb || idx < 0 || idx >= len(tb->annotationItems)) {
        return nullptr;
    }
    return tb->annotationItems[idx];
}

// Includes disabled items (those are not hit-testable), so a click on a gray
// button is not treated as empty toolbar and does not start a window drag.
VirtCtrl* ToolbarItemFromPoint(MainWindow* win, Point pt) {
    ToolbarVirt* tb = win ? win->toolbarVirt : nullptr;
    if (!tb) {
        return nullptr;
    }
    for (VirtCtrl* w : tb->items) {
        if (!w || w->GetVisibility() != Visibility::Visible) {
            continue;
        }
        if (w->BoundsInWindow().Contains(pt)) {
            return w;
        }
    }
    for (VirtCtrl* w : tb->annotationItems) {
        if (!w || w->GetVisibility() != Visibility::Visible) {
            continue;
        }
        if (w->BoundsInWindow().Contains(pt)) {
            return w;
        }
    }
    for (VirtCtrl* more : {tb->annotationMore, tb->mainMore}) {
        if (more && more->GetVisibility() == Visibility::Visible && more->BoundsInWindow().Contains(pt)) {
            return more;
        }
    }
    if (tb->pageTotal && tb->pageTotal->GetVisibility() == Visibility::Visible &&
        tb->pageTotal->BoundsInWindow().Contains(pt)) {
        return tb->pageTotal;
    }
    if (tb->chapterTotal && tb->chapterTotal->GetVisibility() == Visibility::Visible &&
        tb->chapterTotal->BoundsInWindow().Contains(pt)) {
        return tb->chapterTotal;
    }
    return nullptr;
}

static void SetToolbarButtonEnabledByIdx(MainWindow* win, int idx, bool isEnabled) {
    VirtCtrl* w = ToolbarItemAt(win, idx);
    if (!w || w->IsEnabled() == isEnabled) {
        return;
    }
    w->SetIsEnabled(isEnabled);
    w->Invalidate();
}

static void SetPdfAnnotationButtonToolTipByIdx(MainWindow* win, int idx, Str tip) {
    VirtCtrl* w = PdfAnnotationToolbarItemAt(win, idx);
    if (w) {
        w->SetTooltip(tip);
    }
}

static void SetPdfAnnotationButtonEnabledByIdx(MainWindow* win, int idx, bool isEnabled) {
    VirtCtrl* w = PdfAnnotationToolbarItemAt(win, idx);
    if (!w || w->IsEnabled() == isEnabled) {
        return;
    }
    w->SetIsEnabled(isEnabled);
    w->Invalidate();
}

static void SetPdfAnnotationButtonSelectedByIdx(MainWindow* win, int idx, bool isSelected) {
    auto* ib = AsVirtIconButton(PdfAnnotationToolbarItemAt(win, idx));
    if (!ib) {
        return;
    }
    ib->SetSelected(isSelected);
}

// true if the tools have to be fitted again; FitAnnotationTools() shows them
static bool SetPdfAnnotationButtonHiddenByIdx(MainWindow* win, int idx, bool isHidden) {
    ToolbarVirt* tb = win ? win->toolbarVirt : nullptr;
    if (!tb || idx < 0 || idx >= len(tb->annotationAvailable)) {
        return false;
    }
    u8 available = isHidden ? 0 : 1;
    if (tb->annotationAvailable[idx] == available) {
        return false;
    }
    tb->annotationAvailable[idx] = available;
    return true;
}

static bool IsHomeToolbar(MainWindow* win);

// hiding the page box hides the whole group (label + edit + " / N")
static bool SetToolbarButtonHiddenByIdx(MainWindow* win, int idx, bool isHidden) {
    VirtCtrl* w = ToolbarItemAt(win, idx);
    if (!w) {
        return false;
    }
    // Home's buttons that keep their place stay so (KeepToolbarButtonPlaceByIdx)
    if (isHidden && w->GetVisibility() == Visibility::Hidden && IsHomeToolbar(win)) {
        return false;
    }
    Visibility want = isHidden ? Visibility::Collapse : Visibility::Visible;
    if (w->GetVisibility() == want) {
        return false;
    }
    w->SetVisibility(want);
    ToolbarVirt* tb = win->toolbarVirt;
    if (w->id == PageInfoId && tb) {
        if (tb->pageLabel) {
            tb->pageLabel->SetVisibility(want);
        }
        if (win->pageEdit) {
            win->pageEdit->SetVisibility(want);
        }
        if (tb->pageTotal) {
            tb->pageTotal->SetVisibility(want);
        }
        // chapter widgets stay collapsed unless the doc has chapters;
        // UpdateToolbarPageText() narrows this further right after
        if (win->chapterEdit) {
            win->chapterEdit->SetVisibility(want);
        }
        if (tb->chapterTotal) {
            tb->chapterTotal->SetVisibility(want);
        }
    }
    return true;
}

// Home in the grouped layout: the button is invisible but keeps its place, so
// switching to a document moves nothing (ADR-027, ADR-029)
static bool KeepToolbarButtonPlaceByIdx(MainWindow* win, int idx) {
    VirtCtrl* w = ToolbarItemAt(win, idx);
    if (!w || w->GetVisibility() == Visibility::Hidden) {
        return false;
    }
    w->SetVisibility(Visibility::Hidden);
    ToolbarVirt* tb = win->toolbarVirt;
    if (w->id == PageInfoId && tb) {
        if (win->pageEdit) {
            win->pageEdit->SetVisibility(Visibility::Hidden);
        }
        if (tb->pageTotal) {
            tb->pageTotal->SetVisibility(Visibility::Hidden);
        }
    }
    return true;
}

static void SetToolbarButtonCheckedByIdx(MainWindow* win, int idx, bool isChecked) {
    // a custom button with ToolbarText is a VirtButton, which has no
    // checked state (and is not a VirtIconButton)
    auto* ib = AsVirtIconButton(ToolbarItemAt(win, idx));
    if (!ib) {
        return;
    }
    ib->isToggle = true;
    ib->SetSelected(isChecked);
}

void SetToolbarButtonCheckedState(MainWindow* win, int cmdId, bool isChecked) {
    int originalCmdId = OriginalCommandId(cmdId);
    int n = TotalButtonsCount();
    for (int i = 0; i < n; i++) {
        const ToolbarButtonInfo& tbi = GetToolbarButtonInfoByIdx(i);
        if (OriginalCommandId(tbi.cmdId) == originalCmdId) {
            SetToolbarButtonCheckedByIdx(win, i, isChecked);
        }
    }
}

void UpdateToolbarButtonsToolTipsForWindow(MainWindow* win) {
    ToolbarVirt* tb = win ? win->toolbarVirt : nullptr;
    if (!tb) {
        return;
    }
    for (int i = 0; i < TotalButtonsCount(); i++) {
        const ToolbarButtonInfo& bi = GetToolbarButtonInfoByIdx(i);
        if (len(bi.toolTip) == 0 || bi.isText || bi.isCustom) {
            continue;
        }
        VirtCtrl* w = ToolbarItemAt(win, i);
        if (w) {
            if (bi.cmdId == ZoomFieldId && gUsesDefaultToolbarLayout) {
                w->SetTooltip(Tr("Zoom levels"));
                continue;
            }
            w->SetTooltip(ToolbarTipTemp(bi.cmdId, bi.toolTip, true));
        }
    }
    for (int i = 0; i < kPdfAnnotationButtonsCount; i++) {
        const ToolbarButtonInfo& bi = gPdfAnnotationButtons[i];
        if (len(bi.toolTip) == 0) {
            continue;
        }
        VirtCtrl* w = PdfAnnotationToolbarItemAt(win, i);
        if (w) {
            w->SetTooltip(ToolbarTipTemp(bi.cmdId, bi.toolTip, true));
        }
    }
}

// Caption, tab and panel glyphs are toolbar icons (ADR-024): the same 24-unit
// SVGs at the toolbar's size, from the same renderer, so their strokes match.
int ChromeIconPx(int dpi) {
    if (dpi <= 0) {
        dpi = DpiGet();
    }
#if defined(SOLOKPDF_PDFIUM)
    // Round the configured size in DIP so the default stays 20 at every DPI.
    return DpiScaleByDpi(dpi, RoundUp(gSettings->toolbarSize, 4));
#else
    return RoundUp(DpiScaleByDpi(dpi, gSettings->toolbarSize), 4);
#endif
}

int ToolbarIconSize() {
    return ChromeIconPx(DpiGet());
}

static int ToolbarRowDy(int iconSize) {
    // Preserve the Win32 toolbar's vertical padding in ungrouped layouts.
    int pad = 6 + DpiScale(2);
    int dy = iconSize + 2 * pad;
#if defined(SOLOKPDF_PDFIUM)
    dy = std::max(dy, DpiScale(kReaderTargetDip));
#endif
    return dy;
}

Pixmap* ChromeIconPixmap(ChromeIcon icon, int px, Color fg) {
    const char* svg = gIconClose;
    if (icon == ChromeIcon::Plus) {
        svg = gIconPlus;
    } else if (icon == ChromeIcon::ChevronDown) {
        svg = gIconChevronDown;
    } else if (icon == ChromeIcon::Pin) {
        svg = gIconPin;
    }
    return GetCachedPixmapForSvg(Str(svg), px, px, fg);
}

static void SetToolbarIconPixmaps(VirtIconButton* ib, Str svg, int sz);

static void SetToolbarButtonImageByIdx(MainWindow* win, int idx, const char* icon) {
    VirtCtrl* w = ToolbarItemAt(win, idx);
    if (!w) {
        return;
    }
    auto* ib = AsVirtIconButton(w);
    if (!ib) {
        return;
    }
    ToolbarVirt* tb = win->toolbarVirt;
    int sz = tb ? tb->iconSize : DpiScale(gSettings->toolbarSize);
    Pixmap* before = ib->pixmap;
    SetToolbarIconPixmaps(ib, Str(icon), sz);
    if (ib->pixmap != before) {
        ib->Invalidate();
    }
}

static void SetToolbarButtonToolTipByIdx(MainWindow* win, int idx, int cmdId, Str s) {
    VirtCtrl* w = ToolbarItemAt(win, idx);
    if (!w) {
        return;
    }
    w->SetTooltip(ToolbarTipTemp(cmdId, s, false));
}

static bool FitAnnotationTools(MainWindow*, int rowDx);
static int ToolbarRowDx(int dx);
static bool IsAnnotColorCmd(int cmdId);

static void SetPdfAnnotationsToolbarVisible(MainWindow* win, bool visible) {
    ToolbarVirt* tb = win ? win->toolbarVirt : nullptr;
    if (!tb || !tb->buttonRow || tb->annotationsShown == visible) {
        return;
    }
    tb->annotationsShown = visible;
    ToolbarSetHeight(win, ToolbarDyForWidth(win, HwndClientRect(win->hwndToolbar).dx));
    tb->host->Relayout();
    tb->host->Invalidate(true);
    ScheduleUiUpdate(win, kUiForceRelayout | kUiToolbarDirty);
}

static bool IsHomeToolbar(MainWindow* win) {
    return !win->IsDocLoaded() && (!win->CurrentTab() || win->IsCurrentTabAbout());
}

static TempStr SaveAnnotationsLabel(WindowTab* tab) {
    TempStr base = tab ? path::GetBaseNameTemp(tab->filePath) : TempStr{};
    Str label = SharedCommandLabel(CmdSaveAnnotations);
    if (label) {
        return base ? fmt("%s · %s", label, base) : TempStr(label);
    }
    return base ? fmt(Tr("Save changes to %s").s, base) : Tr("Save changes to existing PDF");
}

static void RestoreYielded(ToolbarVirt* tb, int idx);

// TODO: this is called too often
// TODO: also set checked state instead of calling SetToolbarButtonCheckedState() all over
void ToolbarUpdateStateForWindow(MainWindow* win, bool setButtonsVisibility) {
    int n = TotalButtonsCount();
    bool visibilityChanged = false;
    // Home needs the window's command state even before it has a tab.
    auto ctx = NewAppCommandCtx(win);
    // sets every button's visibility from where they'd be with room;
    // FitAnnotationTools() yields them again
    if (setButtonsVisibility && win->toolbarVirt) {
        RestoreYielded(win->toolbarVirt, 0);
    }
    bool home = IsHomeToolbar(win);
    // what a document would show, so Home keeps its rows
    Vec<u8> docShown;
    for (int i = 0; i < n; i++) {
        auto& tb = GetToolbarButtonInfoByIdx(i);
        int cmdId = tb.cmdId;
        VirtCtrl* item = ToolbarItemAt(win, i);
        Str shared = item ? SharedCommandLabel(OriginalCommandId(cmdId)) : Str{};
        CommandBlock block = CommandBlock::None;
        if (shared) {
            block = GetCommandState(cmdId, ctx, CommandSurface::Toolbar).block;
        }
        VecAppend(docShown, (u8)(item && item->GetVisibility() == Visibility::Visible));
        // cmdId 0 is a separator; GetCommandVisibility treats 0 as Hide, but
        // separators are always drawn. Which ones to drop is decided below,
        // by position, not by command availability.
        if (setButtonsVisibility && cmdId != WarningMsgId && cmdId != 0) {
            bool hide = !IsCmdAvailable(win, cmdId, &ctx) && block == CommandBlock::None;
            docShown[i] = !hide;
            if (home && (cmdId == PageInfoId || !IsCmdEnabled(win, cmdId, &ctx))) {
                hide = true;
            }
#if defined(SOLOKPDF_PDFIUM)
            if (gUsesDefaultToolbarLayout && cmdId == CmdOpenFile &&
                (win->IsDocLoaded() || (home && HomePageShouldShow(win)))) {
                hide = true;
                docShown[i] = false;
            }
#endif
            visibilityChanged |= SetToolbarButtonHiddenByIdx(win, i, hide);
        }
        if (!HasToolbarButtonContent(tb)) {
            continue;
        }
        bool isEnabled = IsCmdEnabled(win, cmdId, &ctx);
        SetToolbarButtonEnabledByIdx(win, i, isEnabled);
        if (shared) {
            TempStr tip = WithCommandBlock(ToolbarTipTemp(cmdId, tb.isCustom ? tb.toolTip : shared, false), block);
            if (!str::Eq(item->tooltip, tip)) {
                item->SetTooltip(tip);
            }
        }

        if (cmdId == CmdToggleReadAloud || cmdId == CmdPauseReadAloud) {
            bool speaking = TtsIsSpeaking();
            SetToolbarButtonImageByIdx(win, i, speaking ? gIconPauseSpeaking : gIconSpeak);
            // tooltip reflects what clicking the button will do
            Str tip = Tr("Read Aloud");
            if (speaking) {
                tip = Tr("Pause Reading");
            } else if (CanContinueReadAloud(win->CurrentTab())) {
                tip = Tr("Continue Reading");
            }
            SetToolbarButtonToolTipByIdx(win, i, cmdId, tip);
        }
    }

    bool showPdfAnnotationsToolbar = ctx.supportsAnnots && !home;
    // Keep the active tool, its color and Save available during placement.
    int placingCmdId = IsPlacingAnnotation(win) ? OriginalCommandId(win->annotPlacement.cmdId) : 0;
    bool annotVisibilityChanged = false;
    for (int i = 0; i < kPdfAnnotationButtonsCount; i++) {
        const ToolbarButtonInfo& bi = gPdfAnnotationButtons[i];
        if (!HasToolbarButtonContent(bi)) {
            continue;
        }
        bool saveButton = bi.cmdId == CmdSaveAnnotations;
        CommandState state = GetCommandState(bi.cmdId, ctx, CommandSurface::Toolbar);
        bool remove = CommandShouldRemove(state.visibility);
        // ADR-031
        if (saveButton && !ctx.hasUnsavedAnnotations) {
            remove = true;
        }
        annotVisibilityChanged |= SetPdfAnnotationButtonHiddenByIdx(win, i, remove);
        bool placing = placingCmdId != 0 && OriginalCommandId(bi.cmdId) == placingCmdId;
        bool modeAllows = placingCmdId == 0 || placing || saveButton;
        bool enabled = showPdfAnnotationsToolbar && modeAllows && !CommandShouldDisable(state.visibility) && !remove;
        SetPdfAnnotationButtonEnabledByIdx(win, i, enabled);
        SetPdfAnnotationButtonSelectedByIdx(win, i, placing);
        if (saveButton) {
            TempStr tip = SaveAnnotationsLabel(win->CurrentTab());
            SetPdfAnnotationButtonToolTipByIdx(win, i, CommandTipTemp(tip, bi.cmdId));
        }
    }

    if (setButtonsVisibility) {
        // drop a separator that would sit next to another, or at either end
        // (Read Aloud is hidden by default, which would otherwise leave ||)
        bool prevVisibleNonSep = false;
        int lastSep = -1;
        bool prevDocNonSep = false;
        int lastDocSep = -1;
        for (int i = 0; i < n; i++) {
            const ToolbarButtonInfo& bi = GetToolbarButtonInfoByIdx(i);
            VirtCtrl* w = ToolbarItemAt(win, i);
            if (!w) {
                continue;
            }
            // a group starts afresh: no separator at either end of one
            if (bi.cmdId == ToolbarGroupId) {
                if (lastSep >= 0) {
                    visibilityChanged |= SetToolbarButtonHiddenByIdx(win, lastSep, true);
                }
                if (lastDocSep >= 0) {
                    docShown[lastDocSep] = 0;
                }
                lastSep = -1;
                lastDocSep = -1;
                prevVisibleNonSep = false;
                prevDocNonSep = false;
                continue;
            }
            if (bi.cmdId == 0) {
                bool hide = !prevVisibleNonSep;
                visibilityChanged |= SetToolbarButtonHiddenByIdx(win, i, hide);
                prevVisibleNonSep = false;
                if (!hide) {
                    lastSep = i;
                }
                docShown[i] = prevDocNonSep;
                if (prevDocNonSep) {
                    lastDocSep = i;
                }
                prevDocNonSep = false;
                continue;
            }
            // the page box counts as visible content: a separator right after
            // it is not a leading one (ToolbarCustomLayout = PageInfo | ...)
            if (w->GetVisibility() == Visibility::Visible) {
                prevVisibleNonSep = true;
                lastSep = -1;
            }
            if (docShown[i]) {
                prevDocNonSep = true;
                lastDocSep = -1;
            }
        }
        if (lastSep >= 0) {
            visibilityChanged |= SetToolbarButtonHiddenByIdx(win, lastSep, true);
        }
        if (lastDocSep >= 0) {
            docShown[lastDocSep] = 0;
        }
        if (ToolbarVirt* tbv = win->toolbarVirt) {
            VecReset(tbv->homeHidden);
            for (int i = 0; home && i < n; i++) {
                VirtCtrl* w = ToolbarItemAt(win, i);
                if (w && docShown[i] && w->GetVisibility() != Visibility::Visible) {
                    VecAppend(tbv->homeHidden, i);
                }
            }
            for (int i : tbv->homeHidden) {
                if (tbv->grouped) {
                    visibilityChanged |= KeepToolbarButtonPlaceByIdx(win, i);
                }
            }
        }
    }

    // lays the row out, so only once the main buttons have their visibility
    SetPdfAnnotationsToolbarVisible(win, showPdfAnnotationsToolbar);
    UpdateSidePanelButtons(win);
    SetToolbarButtonCheckedState(win, CmdFindFirst, IsFindBarVisible(win));
    DisplayModel* dm = win->AsFixed();
    SetToolbarButtonCheckedState(win, CmdToggleTrimEmptyMargins, dm && dm->GetTrimEmptyMargins());

    if (win->hwndToolbar && FitAnnotationTools(win, ToolbarRowDx(HwndClientRect(win->hwndToolbar).dx))) {
        annotVisibilityChanged = true;
    }

    if (visibilityChanged || annotVisibilityChanged) {
        VirtHost* host = ToolbarHost(win);
        if (host) {
            if (host->vroot) {
                host->vroot->RequestLayout();
            }
            host->Relayout();
            host->Invalidate(true);
        }
    }

    // reposition the floating find bar over the search icon (and hide it if the
    // current document doesn't support find) when toolbar buttons change
    if (setButtonsVisibility) {
        UpdateToolbarFindText(win);
    }

    // update dirty (unsaved annotations) flag and tooltip on each tab
    if (win->tabsCtrl) {
        int nTabs = win->TabCount();
        for (int i = 0; i < nTabs; i++) {
            WindowTab* tab = win->GetTab(i);
            bool dirty = false;
            if (tab && tab->AsFixed()) {
                dirty = EngineHasUnsavedAnnotations(tab->AsFixed()->GetEngine());
            }
            // update tooltip before SetTabDirty (which rebuilds tooltips via LayoutTabs).
            // Must use MakeTabTooltipTemp (path+size); path-only overwrote size here.
            // Only when the dirty flag changes: the tooltip stats the file, and
            // this runs on every page change
            TabInfo* ti = win->tabsCtrl->GetTab(i);
            if (ti && tab && tab->filePath && (dirty != ti->isDirty || len(ti->tooltip) == 0)) {
                TempStr tooltip = MakeTabTooltipTemp(tab->filePath, dirty);
                str::ReplaceWithCopy(&ti->tooltip, tooltip);
            }
            win->tabsCtrl->SetTabDirty(i, dirty);
        }
    }
}

void SetToolbarButtonEnableState(MainWindow* win, int cmdId, bool isEnabled) {
    int originalCmdId = OriginalCommandId(cmdId);
    int n = TotalButtonsCount();
    for (int i = 0; i < n; i++) {
        const ToolbarButtonInfo& tbi = GetToolbarButtonInfoByIdx(i);
        if (OriginalCommandId(tbi.cmdId) == originalCmdId) {
            SetToolbarButtonEnabledByIdx(win, i, isEnabled);
        }
    }
    for (int i = 0; i < kPdfAnnotationButtonsCount; i++) {
        if (gPdfAnnotationButtons[i].cmdId == originalCmdId) {
            SetPdfAnnotationButtonEnabledByIdx(win, i, isEnabled);
        }
    }
}

// space left and right of the toolbar's button rows
constexpr int kToolbarRowPadX = 4;

// natural width of the toolbar content (buttons + page box); the find bar
// floats separately so the page-total label is the rightmost element
static int ToolbarNaturalWidth(MainWindow* win) {
    ToolbarVirt* tb = win->toolbarVirt;
    VirtHost* host = ToolbarHost(win);
    if (!host || !host->layout) {
        return 0;
    }
    int dx = 0;
    Wrap* row = tb->buttonRow;
    int n = row ? row->LayoutChildCount() : 0;
    for (int i = 0; i < n; i++) {
        ILayout* child = row->LayoutChildAt(i);
        if (child && child->GetVisibility() != Visibility::Collapse) {
            dx += child->MinIntrinsicWidth(tb->rowDy);
        }
    }
    if (dx <= 0) {
        dx = tb->rowDy * 8;
    }
    return dx + 2 * DpiScale(kToolbarRowPadX);
}

// when the overlay toolbar sits at the bottom, lift it above the horizontal
// scrollbar so it doesn't cover it. The height is reserved even when the
// scrollbar isn't currently visible, so the toolbar's position is stable.
static int OverlayToolbarBottomScrollbarOffset() {
    if (ScrollbarsAreHidden()) {
        return 0;
    }
    if (ScrollbarsUseOverlay()) {
        // smart/overlay: the thick overlay scrollbar height (see OverlayScrollbarCreate)
        return DpiScale(16);
    }
    return UiHScrollbarDy();
}

// rectangle (frame-client coords) the overlay toolbar occupies when shown
static Rect OverlayToolbarRect(MainWindow* win) {
    Rect canvas = ToolbarCanvasRectInFrame(win);
    int natW = ToolbarNaturalWidth(win);
    if (natW <= 0 || natW > canvas.dx) {
        natW = canvas.dx;
    }
    int h = ToolbarHost(win)->ScreenRect().dy;
    int x = canvas.x + ((canvas.dx - natW) / 2);
    int y = canvas.y;
    if (ToolbarAtBottom()) {
        y = canvas.y + canvas.dy - h - OverlayToolbarBottomScrollbarOffset();
    }
    return {x, y, natW, h};
}

// position/show the floating overlay toolbar; called on relayout and mouse move
void PositionOverlayToolbar(MainWindow* win) {
    VirtHost* host = ToolbarHost(win);
    if (!win->isToolbarOverlay || !host) {
        return;
    }
    Rect r = OverlayToolbarRect(win);
    host->SetPos(r, win->toolbarOverlayShown);
    if (!win->toolbarOverlayShown) {
        ToolbarRepaintUncovered(win, r);
    }
}

// whether the cursor is currently in the reveal band or over the toolbar
static bool OverlayToolbarShouldShowForCursor(MainWindow* win) {
    Point pt = UiCursorScreenPos();
    Point ptFrame = ToolbarScreenToFrame(win, pt);

    Rect tb = OverlayToolbarRect(win);
    // reveal band: spans the full canvas width so the toolbar also appears when
    // the mouse is to the left or right of it, and extends a bit past the
    // toolbar (toward the page) so it shows before the cursor reaches it
    Rect canvas = ToolbarCanvasRectInFrame(win);
    int my = DpiScale(16);
    int bandY = ToolbarAtBottom() ? (tb.y - my) : tb.y;
    Rect band(canvas.x, bandY, canvas.dx, tb.dy + my);
    bool inBand = band.Contains(Point(ptFrame.x, ptFrame.y));

    // its drop-down goes when the toolbar hides
    return inBand || ToolbarHost(win)->ContainsScreenPoint(pt) || ToolbarHoverDropdownContainsScreenPoint(win, pt);
}

// the overlay toolbar must not vanish while it owns the keyboard focus (e.g.
// the user is typing a page number into the page box after Ctrl+G)
static bool OverlayToolbarHasFocus(MainWindow* win) {
    VirtHost* host = ToolbarHost(win);
    return host && host->HasFocus();
}

static void CancelOverlayHide(MainWindow* win) {
    if (win->toolbarOverlayHidePending) {
        ToolbarHost(win)->KillTimer(kHideOverlayToolbarTimerId);
        win->toolbarOverlayHidePending = false;
    }
}

static void ScheduleOverlayHide(MainWindow* win) {
    if (win->toolbarOverlayHidePending) {
        return; // already scheduled; don't keep pushing it out on every move
    }
    win->toolbarOverlayHidePending = true;
    ToolbarHost(win)->SetTimer(kHideOverlayToolbarTimerId, kDelayToolbarHide);
}

static void SetOverlayShown(MainWindow* win, bool shown) {
    if (shown == win->toolbarOverlayShown) {
        return;
    }
    win->toolbarOverlayShown = shown;
    PositionOverlayToolbar(win);
}

// re-evaluate overlay toolbar visibility based on the cursor's screen position
void UpdateOverlayToolbarForMouse(MainWindow* win) {
    if (!win->isToolbarOverlay || !ToolbarHost(win)) {
        return;
    }
    bool show = OverlayToolbarShouldShowForCursor(win) || OverlayToolbarHasFocus(win);
    if (show) {
        CancelOverlayHide(win);
        SetOverlayShown(win, true);
    } else if (win->toolbarOverlayShown) {
        // don't hide immediately; give the user kDelayToolbarHide to come back
        ScheduleOverlayHide(win);
    }
}

// reveal the overlay toolbar right now, without waiting for the cursor to enter
// the reveal band. Used by commands that drive the toolbar from the keyboard
// (Ctrl+G): the toolbar stays up while it has the focus and auto-hides once the
// focus and the cursor are away from it.
void RevealOverlayToolbar(MainWindow* win) {
    if (!win->isToolbarOverlay || !ToolbarHost(win)) {
        return;
    }
    CancelOverlayHide(win);
    SetOverlayShown(win, true);
}

// the delayed-hide timer fired on the toolbar's own host
static void OnHoverDropdownTimer(MainWindow* win, int timerId);

static void OnToolbarTimer(MainWindow* win, int timerId) {
    if (timerId == kOpenHoverDropdownTimerId || timerId == kCloseHoverDropdownTimerId) {
        OnHoverDropdownTimer(win, timerId);
        return;
    }
    if (timerId != kHideOverlayToolbarTimerId) {
        return;
    }
    win->toolbarOverlayHidePending = false;
    ToolbarHost(win)->KillTimer(kHideOverlayToolbarTimerId);
    if (!win->isToolbarOverlay) {
        return;
    }
    // if the cursor came back near the top while the timer was pending, keep
    // the toolbar shown; otherwise hide it now
    if (OverlayToolbarShouldShowForCursor(win) || OverlayToolbarHasFocus(win)) {
        SetOverlayShown(win, true);
    } else {
        SetOverlayShown(win, false);
    }
}

void ShowOrHideToolbar(MainWindow* win) {
    bool show = ShouldShowToolbar(win);
    bool overlay = ShouldOverlayToolbar(win);
    if (show == win->isToolbarVisible && overlay == win->isToolbarOverlay) {
        return;
    }
    bool enteredOverlay = overlay && !win->isToolbarOverlay;
    win->isToolbarVisible = show;
    win->isToolbarOverlay = overlay;
    if (!overlay) {
        CancelOverlayHide(win);
        win->toolbarOverlayShown = false;
    }
    if (enteredOverlay) {
        // reveal immediately on entering overlay mode (e.g. via F8) so the
        // change is visible; it auto-hides after kDelayToolbarHide
        win->toolbarOverlayShown = true;
    }
    if (!show && !overlay) {
        // Move the focus out of the toolbar
        if (IsChild(win->hwndToolbar, GetFocus()) || (win->findEdit && win->findEdit->IsFocused()) ||
            (win->pageEdit && win->pageEdit->IsFocused()) || (win->chapterEdit && win->chapterEdit->IsFocused())) {
            ToolbarFocusFrame(win);
        }
        if (win->hwndToolbar) {
            ShowWindow(win->hwndToolbar, SW_HIDE);
        }
    }
    // overlay <-> hide does not flip isToolbarVisible, so RelayoutFrame would
    // skip without this (sidebar stays at the overlay y, toolbar HWND stays)
    ScheduleUiUpdate(win, kUiForceRelayout | kUiRelayout);
    if (enteredOverlay) {
        ScheduleOverlayHide(win);
    }
}

void UpdateFindbox(MainWindow* win) {
    VirtHost* host = ToolbarHost(win);
    if (host) {
        host->Invalidate(true);
        if (ToolbarFrameIsVisible(win)) {
            host->Repaint();
        }
    }
    ToolbarUpdateFindEditCursor(win);
}

static void UpdateZoomHoverDropdown(MainWindow* win);

bool ToolbarShowsZoom(MainWindow* win) {
    if (!win->toolbarVirt) return false;
    for (auto* edit : win->toolbarVirt->zoomEdits) {
        if (edit->hwnd && IsWindowVisible(edit->hwnd)) return true;
    }
    return false;
}

void UpdateToolbarZoomText(MainWindow* win) {
    auto* tb = win->toolbarVirt;
    if (!tb || len(tb->zoomEdits) == 0) return;
    Str text;
    if (win->IsDocLoaded()) {
        float zoom = win->ctrl->GetZoomVirtual();
        text = zoom > 0 ? ZoomLevelStrExact(zoom) : ZoomLevelStr(win->ctrl->GetZoomVirtual(true));
    }
    for (auto* edit : tb->zoomEdits) {
        if (edit->IsEnabled() != win->IsDocLoaded()) edit->SetIsEnabled(win->IsDocLoaded());
        if (!edit->IsFocused() && !str::Eq(edit->GetTextTemp(), text)) edit->SetText(text);
    }
}

void UpdateToolbarState(MainWindow* win) {
    UpdateToolbarZoomText(win);
    if (!win->IsDocLoaded()) {
        return;
    }
    // the zoom buttons' strip may be up: the zoom just moved under it
    UpdateZoomHoverDropdown(win);
    DisplayMode dm = win->ctrl->GetDisplayMode();
    float zoomVirtual = win->ctrl->GetZoomVirtual();
    SetToolbarButtonCheckedState(win, CmdZoomFitPage, zoomVirtual == kZoomFitPage);
    SetToolbarButtonCheckedState(win, CmdZoomFitWidth, zoomVirtual == kZoomFitWidth);
    {
        bool isChecked = dm == DisplayMode::Continuous && zoomVirtual == kZoomFitWidth;
        SetToolbarButtonCheckedState(win, CmdZoomFitWidthAndContinuous, isChecked);
    }
    {
        bool isChecked = dm == DisplayMode::SinglePage && zoomVirtual == kZoomFitPage;
        SetToolbarButtonCheckedState(win, CmdZoomFitPageAndSinglePage, isChecked);
        if (!isChecked) {
            win->CurrentTab()->prevZoomVirtual = kInvalidZoom;
        }
    }
}

void UpdateToolbarPageText(MainWindow* win, int pageCount, bool updateOnly) {
    UpdateToolbarZoomText(win);
    VirtHost* host = ToolbarHost(win);
    if (!host) {
        return;
    }
    ToolbarVirt* tb = win->toolbarVirt;
    if (!tb->pageTotal) {
        return;
    }

    bool hasChapters = ShowChapterUi(win->ctrl);
    if (tb->pageLabel) {
        Str label = hasChapters ? Tr("Chapter:") : Tr("Page:");
        if (tb->grouped && !hasChapters) {
            label = StrL("");
        }
        tb->pageLabel->SetText(label);
    }
    Visibility chapterVis = hasChapters ? Visibility::Visible : Visibility::Collapse;
    bool chapterVisChanged = false;
    if (win->chapterEdit && win->chapterEdit->GetVisibility() != chapterVis) {
        win->chapterEdit->SetVisibility(chapterVis);
        chapterVisChanged = true;
    }
    if (tb->chapterTotal && tb->chapterTotal->GetVisibility() != chapterVis) {
        tb->chapterTotal->SetVisibility(chapterVis);
        chapterVisChanged = true;
    }
    if (tb->pageLabel2 && tb->pageLabel2->GetVisibility() != chapterVis) {
        tb->pageLabel2->SetVisibility(chapterVis);
        chapterVisChanged = true;
    }
    if (chapterVisChanged) {
        host->Relayout();
    }

    TempStr txt;
    if (-1 == pageCount || !pageCount) {
        txt = StrL(" ");
    } else if (hasChapters) {
        int chapter = win->ctrl->CurrentLocation().chapter;
        txt = fmt(" / %d", win->ctrl->ChapterPageCount(chapter));
        if (tb->chapterTotal) {
            tb->chapterTotal->SetText(fmt(" / %d", win->ctrl->ChapterCount()));
        }
    } else if (!win->ctrl || !win->ctrl->HasPageLabels()) {
        txt = fmt(" / %d", pageCount);
    } else {
        int logical = pageCount;
        DisplayModel* dm = win->ctrl->AsFixed();
        if (dm) {
            logical = dm->LogicalPageCount();
        }
        if (logical > 0 && logical != pageCount) {
            txt = fmt(" / %d (%d / %d)", logical, win->ctrl->CurrentPageNo(), pageCount);
        } else {
            int page = win->ctrl->CurrentPageNo();
            Str number = fmt("%d", page);
            Str label = win->ctrl->GetPageLabeTemp(page);
            txt = str::Eq(label, number) ? fmt(" / %d", pageCount) : fmt(" (%d / %d)", page, pageCount);
        }
    }
    if (updateOnly && tb->pageTotal->s && txt && str::Eq(tb->pageTotal->s, txt)) {
        return;
    }
    tb->pageTotal->SetText(txt);
    host->Relayout();
    host->Invalidate(true);
}

static void ApplyToolbarItemColors(VirtCtrl* w) {
    if (auto* ib = AsVirtIconButton(w)) {
        ib->SetColor(kColIconBtnChevron, TbTextColor());
        ib->SetColor(kColIconBtnChevronDisabled, TbDisabledColor());
        return;
    }
    if (auto* b = AsVirtButton(w)) {
        // a toolbar button is a label that highlights on hover, not a box
        b->SetColor(kColBtnBg, kColorTransparent);
        b->SetColor(kColBtnBorder, kColorTransparent);
        b->SetColor(kColBtnBgHover, TbHoverColor());
        b->SetColor(kColBtnText, TbTextColor());
        b->SetColor(kColBtnTextDisabled, TbDisabledColor());
        return;
    }
    if (auto* t = AsVirtText(w)) {
        t->SetColor(kColText, TbTextColor());
        return;
    }
    if (auto* line = AsVirtLine(w)) {
        line->SetColor(kColLineFg, TbEdgeColor());
    }
}

static void SetToolbarIconPixmaps(VirtIconButton* ib, Str svg, int sz) {
    Color bg = TbBgColor();
    Color selBg = ApplyIconToggleColors(ib, bg);
    Color hover = ThemeUsesHighContrastColors() ? SysHighlightTextColor() : TbTextColor();
    ib->pixmap = GetCachedPixmapForSvg(svg, sz, sz, TbIconColor());
    ib->pixmapHover = GetCachedPixmapForSvg(svg, sz, sz, hover);
    ib->pixmapDisabled = GetCachedPixmapForSvg(svg, sz, sz, TbDisabledColor());
    ib->pixmapSelected = GetCachedPixmapForSvg(svg, sz, sz, ThemeSelectionText(selBg, TbTextColor()));
}

// insets (DIP) of a button's hover / toggled fill
constexpr int kTbHighlightInsetX = 2;
constexpr int kTbHighlightInsetY = 4;

static void ApplyToolbarItemShape(ToolbarVirt* tb, VirtCtrl* w) {
    int dx = DpiScale(kTbHighlightInsetX);
    int dy = DpiScale(kTbHighlightInsetY);
    if (tb->grouped) {
        dx = (tb->rowDy - tb->fillDx) / 2;
        dy = dx;
    }
    Insets in{dy, dx, dy, dx};
    if (tb->grouped) {
        in.right = in.bottom = tb->rowDy - tb->fillDx - dx;
    }
    if (auto* ib = AsVirtIconButton(w)) {
        ib->highlightInsets = in;
        ib->highlightRadius = 2 * DpiScale(kCtrlRadiusDip);
        return;
    }
    if (auto* b = AsVirtButton(w)) {
        b->bgInsets = in;
        b->cornerRadius = 2 * DpiScale(kCtrlRadiusDip);
    }
}

static void SetAnnotMenuIcon(ToolbarVirt* tb) {
    auto* more = AsVirtIconButton(tb->annotationMore);
    if (!more) return;
    bool split = false;
    if (tb->grouped && gUsesDefaultToolbarLayout) {
        for (auto* w : tb->annotationItems) {
            if (w->id && w->id != CmdSaveAnnotations && w->GetVisibility() == Visibility::Visible) {
                split = true;
                break;
            }
        }
    }
    SetToolbarIconPixmaps(more, Str(split ? gIconChevronDown : gIconAnnotMore), tb->iconSize);
}

static void RefreshToolbarIcons(MainWindow* win) {
    ToolbarVirt* tb = win->toolbarVirt;
    if (!tb) {
        return;
    }
    int sz = tb->iconSize;
    for (int i = 0; i < len(tb->items); i++) {
        VirtCtrl* w = tb->items[i];
        ApplyToolbarItemColors(w);
        auto* ib = AsVirtIconButton(w);
        if (!ib) {
            continue;
        }
        const ToolbarButtonInfo& bi = GetToolbarButtonInfoByIdx(i);
        if (bi.cmdId == ZoomFieldId && gUsesDefaultToolbarLayout) {
            SetToolbarIconPixmaps(ib, Str(gIconChevronDown), sz);
            continue;
        }
        if (!HasToolbarButtonContent(bi)) {
            continue;
        }
        SetToolbarIconPixmaps(ib, bi.svgIcon ? bi.svgIcon : Str(bi.icon), sz);
    }
    for (int i = 0; i < len(tb->annotationItems); i++) {
        VirtCtrl* w = tb->annotationItems[i];
        ApplyToolbarItemColors(w);
        auto* ib = AsVirtIconButton(w);
        if (!ib) {
            continue;
        }
        const ToolbarButtonInfo& bi = gPdfAnnotationButtons[i];
        if (!HasToolbarButtonContent(bi)) {
            continue;
        }
        SetToolbarIconPixmaps(ib, Str(bi.icon), sz);
    }
    if (tb->annotationSep) {
        ApplyToolbarItemColors(tb->annotationSep);
    }
    if (auto* more = AsVirtIconButton(tb->annotationMore)) {
        ApplyToolbarItemColors(more);
        SetAnnotMenuIcon(tb);
    }
    if (auto* more = AsVirtIconButton(tb->mainMore)) {
        ApplyToolbarItemColors(more);
        SetToolbarIconPixmaps(more, Str(gIconToolbarMore), sz);
    }
    if (tb->pageLabel) {
        tb->pageLabel->SetColor(kColText, TbTextColor());
    }
    if (tb->pageLabel2) {
        tb->pageLabel2->SetColor(kColText, TbTextColor());
    }
    if (tb->pageTotal) {
        tb->pageTotal->SetColor(kColText, TbTextColor());
    }
    ApplyCtrlColors(win->pageEdit);
    if (tb->chapterTotal) {
        tb->chapterTotal->SetColor(kColText, TbTextColor());
    }
    ApplyCtrlColors(win->chapterEdit);
    for (auto* edit : tb->zoomEdits) ApplyCtrlColors(edit);
}

void UpdateToolbarAfterThemeChange(MainWindow* win) {
    RefreshToolbarIcons(win);
    VirtHost* host = ToolbarHost(win);
    if (host) {
        host->bgColor = TbBgColor();
        host->Invalidate(true);
    }
    UpdateAnnotFilterToolbar(win);
}

// bounds of a button in the toolbar's client coords, empty if it has none
static VirtCtrl* ToolbarItemForCmd(MainWindow* win, int cmdId) {
    ToolbarVirt* tb = win ? win->toolbarVirt : nullptr;
    if (!tb) {
        return nullptr;
    }
    for (VirtCtrl* w : tb->items) {
        if (w && w->id == cmdId && w->GetVisibility() == Visibility::Visible) {
            return w;
        }
    }
    for (VirtCtrl* w : tb->annotationItems) {
        if (w && w->id == cmdId && w->GetVisibility() == Visibility::Visible) {
            return w;
        }
    }
    VirtCtrl* more = tb->annotationMore;
    if (more && more->id == cmdId && more->GetVisibility() == Visibility::Visible) {
        return more;
    }
    return nullptr;
}

static Rect ToolbarButtonRect(MainWindow* win, int cmdId) {
    ToolbarVirt* tb = win ? win->toolbarVirt : nullptr;
    if (!tb) {
        return {};
    }
    for (VirtCtrl* w : tb->items) {
        if (w && w->id == cmdId && w->GetVisibility() == Visibility::Visible) {
            return w->BoundsInWindow();
        }
    }
    for (VirtCtrl* w : tb->annotationItems) {
        if (w && w->id == cmdId && w->GetVisibility() == Visibility::Visible) {
            return w->BoundsInWindow();
        }
    }
    VirtCtrl* more = tb->annotationMore;
    if (more && more->id == cmdId && more->GetVisibility() == Visibility::Visible) {
        return more->BoundsInWindow();
    }
    return {};
}

// screen-coordinates rect of a toolbar button, used to position the FindBar.
// returns an empty rect when the toolbar isn't visible (e.g. fullscreen /
// presentation) so the caller can fall back to a different anchor.
Rect GetToolbarButtonScreenRect(MainWindow* win, int cmdId) {
    VirtHost* host = ToolbarHost(win);
    if (!host || !host->IsVisible()) {
        return {};
    }
    Rect r = ToolbarButtonRect(win, cmdId);
    if (r.IsEmpty()) {
        return {};
    }
    return host->ToScreen(r);
}

// Dump of the toolbar's buttons for -dbg-control tests (tests/issue-5869.ts).
// One line per button: its command id, its rect and the string the toolbar
// shows as its tooltip. Also reports how many tools the toolbar's tooltip
// control ended up with: the toolbar registers one tool per button keyed by
// command id, so duplicate command ids silently collapse into one tooltip.
static TempStr HoverDropdownStateTemp(MainWindow* win);

TempStr ToolbarButtonsResultTemp(int* exitCodeOut) {
    str::Builder out;
    MainWindow* win = len(gWindows) == 0 ? nullptr : gWindows[0];
    if (!win || !ToolbarHost(win)) {
        *exitCodeOut = 1;
        out.Append(StrL("ERROR no-toolbar\n"));
        return ToStrTemp(out);
    }
    ToolbarVirt* tb = win->toolbarVirt;
    int n = tb ? len(tb->items) : 0;
    int nTools = 0;
    for (int i = 0; i < n; i++) {
        if (tb->items[i] && tb->items[i]->tooltip) {
            nTools++;
        }
    }
    out.Append(fmt("buttons=%d tooltipTools=%d\n", n, nTools));
    out.Append(fmt("metrics grouped=%d row=%d fill=%d icon=%d dpi=%d\n", tb->grouped ? 1 : 0, tb->rowDy, tb->fillDx,
                   tb->iconSize, DpiGetForHwnd(win->hwndToolbar)));
    int toolIdx = 0;
    for (int i = 0; i < n; i++) {
        VirtCtrl* w = tb->items[i];
        Rect r = w ? w->BoundsInWindow() : Rect{};
        bool hidden = !w || w->GetVisibility() != Visibility::Visible;
        // Match the old Win32 dump: TBIF_TEXT. Built-in buttons store the
        // tooltip (with accelerator); custom ones stored the raw name.
        Str text{};
        if (auto* b = AsVirtButton(w)) {
            text = b->s;
        } else if (i < TotalButtonsCount() && GetToolbarButtonInfoByIdx(i).isCustom) {
            text = GetToolbarButtonInfoByIdx(i).toolTip;
        } else if (w && w->tooltip) {
            text = w->tooltip;
        }
        out.Append(fmt("idx=%d cmd=%d hidden=%d rect=%d,%d,%d,%d text=%s\n", i, w ? w->id : 0, hidden ? 1 : 0, r.x, r.y,
                       r.x + r.dx, r.y + r.dy, text));
        out.Append(fmt("button-enabled idx=%d enabled=%d text=%s\n", i, w && w->IsEnabled() ? 1 : 0, text));
        if (auto* ib = AsVirtIconButton(w); ib && ib->isSelected) {
            out.Append(fmt("button-selected cmd=%d\n", w->id));
        }
        if (w && w->id == ToolbarGroupId) {
            out.Append(fmt("group-gap idx=%d hidden=%d rect=%d,%d,%d,%d\n", i, hidden ? 1 : 0, r.x, r.y, r.x + r.dx,
                           r.y + r.dy));
        }
        if (w && w->tooltip) {
            out.Append(fmt("tool=%d uid=%d rect=%d,%d,%d,%d\n", toolIdx, w->id, r.x, r.y, r.x + r.dx, r.y + r.dy));
            toolIdx++;
        }
    }
    int nAnnotations = len(tb->annotationItems);
    bool annotationsVisible = tb->annotationsShown;
    out.Append(fmt("annotationButtons=%d visible=%d\n", nAnnotations, annotationsVisible ? 1 : 0));
    if (VirtCtrl* more = tb->mainMore) {
        Rect r = more->BoundsInWindow();
        bool shown = more->GetVisibility() == Visibility::Visible;
        out.Append(fmt("toolbar-more visible=%d rect=%d,%d,%d,%d selected=%d\n", shown ? 1 : 0, r.x, r.y, r.x + r.dx,
                       r.y + r.dy, more->UiaIsOn() ? 1 : 0));
    }
    if (VirtCtrl* more = tb->annotationMore) {
        Rect r = more->BoundsInWindow();
        bool shown = more->GetVisibility() == Visibility::Visible;
        out.Append(
            fmt("annotation-more visible=%d rect=%d,%d,%d,%d\n", shown ? 1 : 0, r.x, r.y, r.x + r.dx, r.y + r.dy));
    }
    for (int i = 0; i < nAnnotations; i++) {
        VirtCtrl* w = tb->annotationItems[i];
        Rect r = w ? w->BoundsInWindow() : Rect{};
        bool hidden = !annotationsVisible || !w || w->GetVisibility() != Visibility::Visible;
        const ToolbarButtonInfo& bi = gPdfAnnotationButtons[i];
        Str tip = w ? w->tooltip : Str{};
        out.Append(fmt("annotation-idx=%d cmd=%d hidden=%d enabled=%d rect=%d,%d,%d,%d text=%s tip=%s\n", i,
                       w ? w->id : 0, hidden ? 1 : 0, w && w->IsEnabled() ? 1 : 0, r.x, r.y, r.x + r.dx, r.y + r.dy,
                       bi.toolTip, tip));
        auto* ib = AsVirtIconButton(w);
        if (ib && ib->isSelected) {
            out.Append(fmt("annotation-selected cmd=%d\n", w->id));
        }
    }
    out.Append(AnnotFilterToolbarStateTemp(win));
    out.Append(HoverDropdownStateTemp(win));
    *exitCodeOut = 0;
    return ToStrTemp(out);
}

// A drop-down menu is modal: the click that dismisses it is delivered to the
// toolbar after the menu closes, and when it lands on the split button that
// opened the menu it would open it right back up. So the button ignores a click
// that arrives on the heels of its menu closing.
static u64 gToolbarDropdownClosedAt = 0;

static bool ToolbarDropdownJustClosed() {
    return GetTickCount64() - gToolbarDropdownClosedAt < 200;
}

// called when a toolbar drop-down menu was dismissed
void ToolbarNoteDropdownClosed() {
    gToolbarDropdownClosedAt = GetTickCount64();
}

static bool ShowToolbarButtonDropdown(MainWindow*, int cmdId);
static bool IsAnnotColorCmd(int cmdId);

static bool IsAnnotTool(int cmdId) {
    for (int i = 0; i < kPdfAnnotationButtonsCount; i++) {
        int id = gPdfAnnotationButtons[i].cmdId;
        if (id != 0 && id == cmdId && id != CmdSaveAnnotations) {
            return true;
        }
    }
    return false;
}

static void PickAnnotTool(MainWindow* win, int cmdId) {
    if (!IsAnnotTool(cmdId)) {
        return;
    }
    StartLoadingAnnotationsForUi(win->CurrentTab());
}

static void OnToolbarButtonClicked(MainWindow* win, VirtMouseEvent* ev) {
    VirtCtrl* w = ev->target;
    if (!w || !win) {
        return;
    }
    int cmdId = w->id;
    if (cmdId == PageInfoId || cmdId == 0) {
        return;
    }
    if (ToolbarDropdownJustClosed() && (cmdId == CmdToggleReadAloud || cmdId == CmdPauseReadAloud)) {
        ev->didHandle = true;
        return;
    }
    if (cmdId == kAnnotMoreId || cmdId == PageViewMenuId || cmdId == ZoomFieldId) {
        ev->didHandle = w->IsEnabled() && ShowToolbarButtonDropdown(win, cmdId);
        return;
    }
    // clicking the tool being placed ends the placement, as Esc does
    ToolbarVirt* tbv = win->toolbarVirt;
    if (cmdId != CmdSaveAnnotations && tbv && IsPlacingAnnotation(win) && VecContains(tbv->annotationItems, w)) {
        if (w->IsEnabled()) {
            if (ev->button == 1) {
                ev->didHandle = ShowToolbarButtonDropdown(win, cmdId);
            } else {
                CancelAnnotationPlacement(win);
                ev->didHandle = true;
            }
        }
        return;
    }
    // right-click: the drop-down, not the button's command
    if (ev->button == 1) {
        ev->didHandle = ShowToolbarButtonDropdown(win, cmdId);
        return;
    }
    if (!w->IsEnabled()) {
        return;
    }
    if (auto* ib = AsVirtIconButton(w)) {
        if (ib->hasDropdown) {
            int dropDx = ib->DropdownDx();
            if (dropDx > 0 && ev->pt.x >= w->bounds.dx - dropDx) {
                ShowTtsVoiceMenu(win, GetToolbarButtonScreenRect(win, cmdId));
                ev->didHandle = true;
                return;
            }
        }
    }
    // save: the hover menu's rows end the session; they no longer apply.
    // an annotation button: picking the tool is done, its colors are in the way
    if (cmdId == CmdSaveAnnotations || IsAnnotColorCmd(cmdId)) {
        HideToolbarHoverDropdown(win);
        // not again for as long as the mouse stays on the button
        if (ToolbarVirt* tb = win->toolbarVirt) {
            tb->hoverPendingCmdId = cmdId;
        }
    }
    PickAnnotTool(win, cmdId);
    ToolbarPostCommand(win, cmdId);
    ev->didHandle = true;
}

//--- hover drop-down

constexpr int kHoverMenuBorder = 1;
struct ToolbarHoverRow : VirtCtrl {
    Pixmap* pixmap = nullptr; // not owned, from GetCachedPixmapForSvg()
    Str text;                 // owned
    Str shortcut;             // owned; empty when the command has no key
    PlatformFont* font = nullptr;
    int iconSize = 0;
    // the one in use, e.g. the page layout
    bool isCurrent = false;

    ToolbarHoverRow() = default;
    ~ToolbarHoverRow() override {
        str::Free(text);
        str::Free(shortcut);
    }

    int ShortcutDx() {
        if (len(shortcut) == 0) {
            return 0;
        }
        return MeasureLabel(font, shortcut).dx + DpiScale(kHoverRowShortcutGapX);
    }

    Size GetIdealSize() override {
        Size ts = MeasureLabel(font, text);
        int dx = (2 * DpiScale(kHoverRowPadX)) + iconSize + DpiScale(kHoverRowIconGapX) + ts.dx + ShortcutDx();
        int dy = std::max(ts.dy, iconSize) + (2 * DpiScale(kHoverRowPadY));
        return {dx, dy};
    }

    void Paint(VirtPaintCtx& ctx) override {
        bool enabled = IsEnabled();
        Rect r = ctx.bounds;
        if (isCurrent) {
            ctx.gfx->FillRect(r, ThemeSelectionBg(TbBgColor()));
        } else if (enabled && HasFlag(vwfHovered)) {
            ctx.gfx->FillRect(r, TbHoverColor());
        }
        int x = r.x + DpiScale(kHoverRowPadX);
        if (pixmap) {
            int y = r.y + ((r.dy - pixmap->height) / 2);
            ctx.gfx->DrawPixmap(pixmap, {x, y, pixmap->width, pixmap->height});
        }
        x += iconSize + DpiScale(kHoverRowIconGapX);
        int right = r.Right() - DpiScale(kHoverRowPadX);
        Color col = enabled ? TbTextColor() : TbDisabledColor();
        if (shortcut) {
            // right-aligned and dimmer, the way a menu shows its accelerator
            Rect sr{x, r.y, right - x, r.dy};
            ctx.gfx->DrawText(shortcut, sr, gfxTextRight | gfxTextVCenter, font, TbDisabledColor());
            right -= ShortcutDx();
        }
        Rect tr{x, r.y, right - x, r.dy};
        ctx.gfx->DrawText(text, tr, gfxTextVCenter | gfxTextEllipsis, font, col);
    }

    void OnMouseEnter() { Invalidate(); }
    void OnMouseLeave() { Invalidate(); }
};

// A cell of NewToolbarHoverStrip(): a label in a row of them, no icon. The one
// in use is boxed rather than ticked; a tick per cell would double the width of
// a strip whose whole point is to be compact.
struct ToolbarHoverCell : VirtCtrl {
    Str text; // owned
    PlatformFont* font = nullptr;
    bool isCurrent = false;

    ToolbarHoverCell() = default;
    ~ToolbarHoverCell() override { str::Free(text); }

    Size GetIdealSize() override {
        Size ts = MeasureLabel(font, text);
        return {ts.dx + (2 * DpiScale(kHoverCellPadX)), ts.dy + (2 * DpiScale(kHoverRowPadY))};
    }

    void Paint(VirtPaintCtx& ctx) override {
        bool enabled = IsEnabled();
        Rect r = ctx.bounds;
        if (enabled && HasFlag(vwfHovered)) {
            ctx.gfx->FillRect(r, TbHoverColor());
        }
        if (isCurrent) {
            ctx.gfx->DrawRect(r, TbTextColor(), DpiScale(1));
        }
        Color col = enabled ? TbTextColor() : TbDisabledColor();
        ctx.gfx->DrawText(text, r, gfxTextCenter | gfxTextVCenter, font, col);
    }

    void OnMouseEnter() { Invalidate(); }
    void OnMouseLeave() { Invalidate(); }
};

static void PostedHideHoverDropdown(MainWindow* win) {
    if (IsMainWindowValidAndNotClosing(win)) {
        HideToolbarHoverDropdown(win);
    }
}

static void PostedCancelPlacement(MainWindow* win) {
    CancelAnnotationPlacement(win);
}

static void OnHoverRowClicked(MainWindow* win, VirtMouseEvent* ev) {
    VirtCtrl* w = ev ? ev->target : nullptr;
    if (!w || !w->IsEnabled()) {
        return;
    }
    int cmdId = w->id;
    // the click is being handled by the drop-down's own window, so it can only
    // be torn down once that returns
    PostForWindow(win, PostedHideHoverDropdown, "HideToolbarHoverDropdown");
    if (IsPlacingAnnotation(win) && OriginalCommandId(win->annotPlacement.cmdId) == cmdId) {
        PostForWindow(win, PostedCancelPlacement, "CancelAnnotationPlacement");
        return;
    }
    PickAnnotTool(win, cmdId);
    ToolbarPostCommand(win, cmdId);
}

// Remember a row/cell for HoverDropdownStateTemp(). `text` has to be the ctrl's
// own copy: what the caller built the item from is often temp-allocated and
// gone by the time the dump is asked for.
static void RecordHoverItem(ToolbarVirt* tb, VirtCtrl* w, Str text, const ToolbarHoverMenuItem& it) {
    ToolbarHoverItemState st;
    st.ctrl = w;
    st.text = text;
    st.cmdId = it.cmdId;
    st.isCurrent = it.isCurrent;
    VecAppend(tb->hoverItems, st);
}

ILayout* NewToolbarHoverMenu(MainWindow* win, const Vec<ToolbarHoverMenuItem>& items) {
    ToolbarVirt* tb = win ? win->toolbarVirt : nullptr;
    if (!tb) {
        return nullptr;
    }
    int iconSize = tb->iconSize;
    Color fg = TbTextColor();
    Color dis = TbDisabledColor();
    auto* vbox = new VBox();
    vbox->alignCross = CrossAxisAlign::Stretch;
    for (const ToolbarHoverMenuItem& it : items) {
        auto* row = new ToolbarHoverRow();
        row->id = it.cmdId;
        row->font = tb->platformFont;
        row->iconSize = iconSize;
        str::ReplaceWithCopy(&row->text, it.text);
        str::ReplaceWithCopy(&row->shortcut, ShortcutsForCmdTemp(it.cmdId, 1));
        if (it.svgIcon) {
            row->pixmap = GetCachedPixmapForSvg(it.svgIcon, iconSize, iconSize, it.enabled ? fg : dis);
        }
        row->SetIsEnabled(it.enabled);
        row->isCurrent = it.isCurrent;
        row->onClick = MkFunc1(OnHoverRowClicked, win);
        vbox->AddChild(row);
        RecordHoverItem(tb, row, row->text, it);
    }
    int b = DpiScale(kHoverMenuBorder);
    return new Padding(vbox, Insets{b, b, b, b});
}

// one row of the pyramid: items [a0, a1) from below the middle and [b0, b1)
// from above it, so the row still runs smallest to largest
static void AddHoverPyramidRow(VBox* vbox, const Vec<VirtCtrl*>& cells, int a0, int a1, int b0, int b1) {
    auto* hbox = new HBox();
    hbox->alignCross = CrossAxisAlign::Stretch;
    for (int i = a0; i < a1; i++) {
        hbox->AddChild(cells[i]);
    }
    for (int i = b0; i < b1; i++) {
        hbox->AddChild(cells[i]);
    }
    vbox->AddChild(hbox);
}

ILayout* NewToolbarHoverStrip(MainWindow* win, const Vec<ToolbarHoverMenuItem>& items) {
    ToolbarVirt* tb = win ? win->toolbarVirt : nullptr;
    if (!tb) {
        return nullptr;
    }
    // a cell per item, made in the order they came in so that hoverItems (and
    // the -dbg-control dump built from it) stays in that order whatever row a
    // cell ends up in
    Vec<VirtCtrl*> cells;
    for (const ToolbarHoverMenuItem& it : items) {
        auto* cell = new ToolbarHoverCell();
        cell->id = it.cmdId;
        cell->font = tb->platformFont;
        cell->isCurrent = it.isCurrent;
        str::ReplaceWithCopy(&cell->text, it.text);
        cell->SetIsEnabled(it.enabled);
        cell->onClick = MkFunc1(OnHoverRowClicked, win);
        VecAppend(cells, (VirtCtrl*)cell);
        RecordHoverItem(tb, cell, cell->text, it);
        tb->hoverItems[len(tb->hoverItems) - 1].isStripCell = true;
    }

    // A pyramid rather than one long row: the middle of the list goes in the
    // top row, next to the button, and each row below it holds what surrounds
    // the middle, down to the two extremes. Every value is then a short move
    // down and across instead of a run along a row as wide as the screen.
    int base = len(tb->hoverItems) - len(cells);
    auto* vbox = new VBox();
    vbox->alignCross = CrossAxisAlign::CrossCenter;
    int b = DpiScale(kHoverMenuBorder);
    int n = len(cells);
    if (n == 0) {
        return new Padding(vbox, Insets{b, b, b, b});
    }
    int top = HoverPyramidTopRow(n);
    // items [lo, hi) are the ones already placed
    int lo = (n - top) / 2;
    int hi = lo + top;
    // the top row splits at its own middle, and everything past that point is
    // on the larger side in every row: the rows below it take from the two
    // sides of the middle in order
    for (int i = lo + (top / 2); i < n; i++) {
        tb->hoverItems[base + i].isRightHalf = true;
    }
    AddHoverPyramidRow(vbox, cells, lo, hi, 0, 0);
    int rowLen = top - 1;
    while (lo > 0 || hi < n) {
        // as evenly as the two sides allow: the shorter side runs out first
        // and the other takes what is left of the row
        int nLeft = std::min(lo, (rowLen + 1) / 2);
        int nRight = std::min(n - hi, rowLen - nLeft);
        nLeft = std::min(lo, rowLen - nRight);
        AddHoverPyramidRow(vbox, cells, lo - nLeft, lo, hi, hi + nRight);
        lo -= nLeft;
        hi += nRight;
        rowLen = std::max(rowLen - 1, 1);
    }
    return new Padding(vbox, Insets{b, b, b, b});
}

// The rows/cells of the drop-down that is up, in screen coordinates, for
// -dbg-control tests (tests/toolbar-hover-dropdown.ts).
static TempStr HoverDropdownStateTemp(MainWindow* win) {
    ToolbarVirt* tb = win ? win->toolbarVirt : nullptr;
    VirtHost* host = tb ? tb->hoverHost : nullptr;
    if (!host) {
        return StrL("dropdown cmd=0 items=0\n");
    }
    str::Builder out;
    int n = len(tb->hoverItems);
    out.Append(fmt("dropdown cmd=%d items=%d\n", tb->hoverCmdId, n));
    for (int i = 0; i < n; i++) {
        ToolbarHoverItemState& st = tb->hoverItems[i];
        Rect r = st.ctrl ? host->ToScreen(st.ctrl->BoundsInWindow()) : Rect{};
        out.Append(fmt("dropdown-item idx=%d cmd=%d current=%d rect=%d,%d,%d,%d text=%s\n", i, st.cmdId,
                       st.isCurrent ? 1 : 0, r.x, r.y, r.x + r.dx, r.y + r.dy, st.text));
    }
    return ToStrTemp(out);
}

// The toolbar sees no mouse moves once the cursor is inside the drop-down, so
// the drop-down has to say when the cursor leaves it.
static void OnHoverDropdownMouseLeave(MainWindow* win) {
    ToolbarVirt* tb = win ? win->toolbarVirt : nullptr;
    if (tb && tb->host && tb->hoverCmdId != 0 && !tb->hoverSticky) {
        tb->host->SetTimer(kCloseHoverDropdownTimerId, kCloseHoverDropdownDelayMs);
    }
}

static void OnHoverDropdownMouseMove(MainWindow* win) {
    ToolbarVirt* tb = win ? win->toolbarVirt : nullptr;
    if (tb && tb->host && tb->hoverCmdId != 0) {
        tb->host->KillTimer(kCloseHoverDropdownTimerId);
    }
}

// The pyramid's right half - the values above the middle - gets its own
// ground, so which way is bigger can be seen rather than read. The rows are
// staggered, so the two halves meet along a staircase, and each band runs to
// the right edge, covering the empty space beside a short row as well.
static void PaintHoverDropdownRightHalf(MainWindow* win, VirtHostPaintEvent* ev) {
    ToolbarVirt* tb = win ? win->toolbarVirt : nullptr;
    if (!tb) {
        return;
    }
    Vec<ToolbarHoverItemState>& items = tb->hoverItems;
    int n = len(items);
    constexpr int kMaxRows = 32;
    int rowTop[kMaxRows];
    int rowBottom[kMaxRows];
    int rowSplit[kMaxRows];
    int nRows = 0;
    int prevTop = INT_MIN;
    while (nRows < kMaxRows) {
        // the topmost row below the last one found
        int y = INT_MAX;
        for (int i = 0; i < n; i++) {
            // only a strip has halves; a menu's rows are all one ground
            VirtCtrl* c = items[i].isStripCell ? items[i].ctrl : nullptr;
            if (c) {
                int cy = c->BoundsInWindow().y;
                if (cy > prevTop && cy < y) {
                    y = cy;
                }
            }
        }
        if (y == INT_MAX) {
            break;
        }
        int bottom = y;
        int right = INT_MIN;
        int split = INT_MAX;
        for (int i = 0; i < n; i++) {
            VirtCtrl* c = items[i].ctrl;
            if (!c) {
                continue;
            }
            Rect r = c->BoundsInWindow();
            if (r.y != y) {
                continue;
            }
            bottom = std::max(bottom, r.y + r.dy);
            right = std::max(right, r.x + r.dx);
            if (items[i].isRightHalf) {
                split = std::min(split, r.x);
            }
        }
        if (split == INT_MAX) {
            // nothing of the larger side in this row: only the space past its
            // end is on that side
            split = right;
        }
        rowTop[nRows] = y;
        rowBottom[nRows] = bottom;
        rowSplit[nRows] = split;
        nRows++;
        prevTop = y;
    }
    Rect cr = ev->clientRect;
    Color col = TbSubtleBgColor();
    for (int i = 0; i < nRows; i++) {
        // the first and last bands take in the border, so no strip of the
        // other ground is left above or below them
        int y = (i == 0) ? cr.y : rowTop[i];
        int bottom = (i == nRows - 1) ? cr.y + cr.dy : rowBottom[i];
        int x = rowSplit[i];
        ev->gfx->FillRect(Rect{x, y, (cr.x + cr.dx) - x, bottom - y}, col);
    }
}

static void PaintHoverDropdownBg(MainWindow* win, VirtHostPaintEvent* ev) {
    ev->gfx->FillRect(ev->clientRect, TbBgColor());
    PaintHoverDropdownRightHalf(win, ev);
    ev->gfx->DrawRect(ev->clientRect, ThemeEdgeColor(), DpiScale(kHoverMenuBorder));
}

// The button a drop-down is up for goes without its tooltip: the bubble would
// sit on top of the drop-down, and WM_SETCURSOR would keep bringing it back.
static void TakeHoverButtonTooltip(MainWindow* win, int cmdId) {
    ToolbarVirt* tb = win->toolbarVirt;
    if (VirtCtrl* btn = ToolbarItemForCmd(win, cmdId)) {
        str::ReplaceWithCopy(&tb->hoverSavedTip, btn->tooltip);
        btn->SetTooltip({});
    }
}

static void GiveHoverButtonTooltipBack(MainWindow* win) {
    ToolbarVirt* tb = win->toolbarVirt;
    if (tb->hoverCmdId == 0) {
        return;
    }
    if (VirtCtrl* btn = ToolbarItemForCmd(win, tb->hoverCmdId)) {
        btn->SetTooltip(tb->hoverSavedTip);
    }
    str::Free(tb->hoverSavedTip);
    tb->hoverSavedTip = {};
}

// SetWindowPos / DestroyWindow of the drop-down can deliver a mouse move
// back into this code. That move must not open a second window.
static bool gInOpenHover = false;

struct HoverOpenScope {
    HoverOpenScope() { gInOpenHover = true; }
    ~HoverOpenScope() { gInOpenHover = false; }
};

void HideToolbarHoverDropdown(MainWindow* win) {
    if (gInOpenHover) {
        return;
    }
    ToolbarVirt* tb = win ? win->toolbarVirt : nullptr;
    if (!tb) {
        return;
    }
    HoverOpenScope openScope;
    VecReset(tb->hoverItems);
    GiveHoverButtonTooltipBack(win);
    tb->hoverPendingCmdId = 0;
    tb->hoverCmdId = 0;
    tb->hoverSticky = false;
    tb->hoverMoveTick = 0;
    if (tb->host) {
        tb->host->KillTimer(kOpenHoverDropdownTimerId);
        tb->host->KillTimer(kCloseHoverDropdownTimerId);
    }
    if (tb->hoverHost) {
        VirtHost* h = tb->hoverHost;
        tb->hoverHost = nullptr;
        delete h;
    }
}

// Geometry, not WindowFromPoint(): the toolbar only gets a mouse move while
// the cursor is over it, so who is on top does not come into it.
static bool HostHasPoint(VirtHost* host, Point pt) {
    return host && host->IsVisible() && host->ScreenRect().Contains(pt);
}

bool ToolbarHoverDropdownContainsScreenPoint(MainWindow* win, Point pt) {
    ToolbarVirt* tb = win ? win->toolbarVirt : nullptr;
    return HostHasPoint(tb ? tb->hoverHost : nullptr, pt);
}

static ToolbarHoverReg* FindHoverReg(ToolbarVirt* tb, int cmdId) {
    if (!tb || cmdId == 0) {
        return nullptr;
    }
    for (ToolbarHoverReg& reg : tb->hoverRegs) {
        if (reg.cmdId == cmdId) {
            return &reg;
        }
    }
    return nullptr;
}

void SetToolbarHoverDropdown(MainWindow* win, int cmdId, const Func1<ToolbarHoverBuildEvent*>& build, int groupId) {
    ToolbarVirt* tb = win ? win->toolbarVirt : nullptr;
    if (!tb) {
        return;
    }
    if (ToolbarHoverReg* reg = FindHoverReg(tb, cmdId)) {
        reg->build = build;
        reg->groupId = groupId;
        return;
    }
    ToolbarHoverReg reg;
    reg.cmdId = cmdId;
    reg.groupId = groupId;
    reg.build = build;
    VecAppend(tb->hoverRegs, reg);
}

static void NoteHoverButtonMove(ToolbarVirt* tb) {
    tb->hoverMoveTick = GetTickCount64();
}

static void OpenHoverDropdown(MainWindow* win, int cmdId) {
    if (gInOpenHover) {
        return;
    }
    HoverOpenScope openScope;
    ToolbarVirt* tb = win ? win->toolbarVirt : nullptr;
    ToolbarHoverReg* reg = FindHoverReg(tb, cmdId);
    if (!reg || !reg->build.IsValid() || !tb->host) {
        return;
    }
    Rect anchor = GetToolbarButtonScreenRect(win, cmdId);
    if (anchor.IsEmpty()) {
        return;
    }
    ToolbarHoverBuildEvent ev;
    ev.win = win;
    ev.cmdId = cmdId;
    VecReset(tb->hoverItems);
    reg->build.Call(&ev);
    if (!ev.layout) {
        return;
    }

    VirtHost::CreateArgs args;
    args.parent = win->hwndFrame;
    args.className = WStrL(L"SumatraToolbarHoverMenu");
    args.isPopup = true;
    args.floating = true;
    args.visible = false;
    args.noActivate = true;
    args.userData = win;
    args.bgColor = TbBgColor();
    args.isRtl = IsUIRtl();
    args.initialSize = {100, 100};
    VirtHost* host = VirtHost::Create(args);
    if (!host) {
        delete ev.layout;
        return;
    }
    host->onPaintBackground = MkFunc1(PaintHoverDropdownBg, win);
    host->onMouseMove = MkFunc0(OnHoverDropdownMouseMove, win);
    host->onMouseLeave = MkFunc0(OnHoverDropdownMouseLeave, win);
    Size sz = host->SetLayoutSizedToContent(ev.layout);

    // under the button, left edges aligned, kept on the monitor. A build that
    // asked for it instead hangs off the middle of the button, so it opens
    // around where the mouse already is
    int x = anchor.x;
    if (ev.centerOnButton) {
        x = anchor.x + ((anchor.dx - sz.dx) / 2);
    }
    Rect r{x, anchor.Bottom(), sz.dx, sz.dy};
    r = ShiftRectToWorkArea(r, win->hwndFrame, true);

    // Live before the show. SetWindowPos can deliver a mouse move; gInOpenHover
    // makes that move a no-op so it cannot open a second window.
    tb->hoverHost = host;
    tb->hoverCmdId = cmdId;
    tb->hoverPendingCmdId = 0;
    NoteHoverButtonMove(tb);
    host->SetPos(r, true);
    AnchorArgs anchorArgs;
    anchorArgs.anchor = tb->host->native;
    anchorArgs.dismiss = MkFunc0(HideToolbarHoverDropdown, win);
    anchorArgs.minimize = AnchorMinimize::Dismiss;
    AnchorPopup(host->native, anchorArgs);

    tb->host->KillTimer(kOpenHoverDropdownTimerId);
    tb->host->KillTimer(kCloseHoverDropdownTimerId);

    TakeHoverButtonTooltip(win, cmdId);
    if (tb->host->vroot) {
        tb->host->vroot->HideTooltip();
    }
}

// Open the drop-down this button has, if any. One already up is left as it is.
static bool ShowToolbarButtonDropdown(MainWindow* win, int cmdId) {
    ToolbarVirt* tb = win ? win->toolbarVirt : nullptr;
    if (!tb) {
        return false;
    }

    if (auto* ib = AsVirtIconButton(ToolbarItemForCmd(win, cmdId))) {
        if (ib->hasDropdown) {
            ShowTtsVoiceMenu(win, GetToolbarButtonScreenRect(win, cmdId));
            return true;
        }
    }

    ToolbarHoverReg* to = FindHoverReg(tb, cmdId);
    if (!to) {
        return false;
    }
    if (tb->hoverCmdId == cmdId) {
        if (tb->host) {
            tb->host->KillTimer(kCloseHoverDropdownTimerId);
        }
        tb->hoverSticky = true;
        return true;
    }
    if (tb->hoverCmdId != 0) {
        ToolbarHoverReg* from = FindHoverReg(tb, tb->hoverCmdId);
        int group = from ? from->groupId : 0;
        if (group != 0 && to->groupId == group) {
            if (tb->host) {
                tb->host->KillTimer(kCloseHoverDropdownTimerId);
            }
            GiveHoverButtonTooltipBack(win);
            tb->hoverCmdId = cmdId;
            TakeHoverButtonTooltip(win, cmdId);
            tb->hoverSticky = true;
            return true;
        }
        HideToolbarHoverDropdown(win);
    }
    OpenHoverDropdown(win, cmdId);
    tb->hoverSticky = true;
    return true;
}

static bool IsZoomControl(int id) {
    return id == CmdZoomIn || id == CmdZoomOut || id == ZoomFieldId;
}

// The mouse moved over the toolbar (or left it): open, keep or close the
// drop-down of whatever button it is resting on. clientPt is the move; null
// on leave, which uses the real cursor so the drop-down stays up in it.
static void ToolbarHoverDropdownOnMouseMove(MainWindow* win, const Point* clientPt) {
    ToolbarVirt* tb = win ? win->toolbarVirt : nullptr;
    if (gInOpenHover || !tb || !tb->host || len(tb->hoverRegs) == 0) {
        return;
    }
    Point ptScreen = UiCursorScreenPos();
    bool overMenu = ToolbarHoverDropdownContainsScreenPoint(win, ptScreen);
    int cmdId = 0;
    VirtCtrl* w = nullptr;
    if (clientPt) {
        w = ToolbarItemFromPoint(win, *clientPt);
    } else if (HostHasPoint(tb->host, ptScreen)) {
        // a disabled button still gets its drop-down, the way it still gets its
        // tooltip: the rows say what could be done and why they are greyed
        w = ToolbarItemFromPoint(win, tb->host->FromScreen(ptScreen));
    }
    if (w && FindHoverReg(tb, w->id)) {
        cmdId = w->id;
    }
#if defined(SOLOKPDF_PDFIUM)
    // Open zoom choices on demand and keep them open across the zoom group.
    if (IsZoomControl(cmdId) && !IsZoomControl(tb->hoverCmdId)) {
        cmdId = 0;
    }
#endif
    // except annotation buttons disabled by a placement mode
    if (w && w->id != CmdSaveAnnotations && IsPlacingAnnotation(win) && VecContains(tb->annotationItems, w)) {
        cmdId = 0;
    }

    if (tb->hoverCmdId != 0) {
        // one is open: keep it while the mouse is on its button or in it
        if (overMenu || cmdId == tb->hoverCmdId) {
            tb->host->KillTimer(kCloseHoverDropdownTimerId);
            if (cmdId == tb->hoverCmdId) {
                NoteHoverButtonMove(tb);
            }
            return;
        }
        if (cmdId != 0) {
            ToolbarHoverReg* from = FindHoverReg(tb, tb->hoverCmdId);
            ToolbarHoverReg* to = FindHoverReg(tb, cmdId);
            int group = from ? from->groupId : 0;
            if (group != 0 && to && to->groupId == group) {
                // both buttons share this drop-down, so it stays put: the two
                // sit side by side and sliding it between them would be a
                // twitch, not a new drop-down
                tb->host->KillTimer(kCloseHoverDropdownTimerId);
                GiveHoverButtonTooltipBack(win);
                tb->hoverCmdId = cmdId;
                TakeHoverButtonTooltip(win, cmdId);
                NoteHoverButtonMove(tb);
                return;
            }
            // moved straight onto another button that has one: swap to it
            // without the delay, the way a menu bar follows the mouse
            HideToolbarHoverDropdown(win);
            OpenHoverDropdown(win, cmdId);
            return;
        }
        if (tb->hoverSticky) {
            return;
        }
        tb->host->SetTimer(kCloseHoverDropdownTimerId, kCloseHoverDropdownDelayMs);
        return;
    }
    if (cmdId == tb->hoverPendingCmdId) {
        return;
    }
    tb->hoverPendingCmdId = cmdId;
    tb->host->KillTimer(kOpenHoverDropdownTimerId);
    if (cmdId != 0) {
        tb->host->SetTimer(kOpenHoverDropdownTimerId, UiTooltipDelayMs());
    }
}

// Cursor is on this drop-down, or on a button that shares it.
static bool CursorKeepsHoverMenu(MainWindow* win, Point pt) {
    ToolbarVirt* tb = win ? win->toolbarVirt : nullptr;
    if (!tb || tb->hoverCmdId == 0) {
        return false;
    }
    if (ToolbarHoverDropdownContainsScreenPoint(win, pt)) {
        return true;
    }
    if (GetToolbarButtonScreenRect(win, tb->hoverCmdId).Contains(pt)) {
        return true;
    }
    ToolbarHoverReg* from = FindHoverReg(tb, tb->hoverCmdId);
    int group = from ? from->groupId : 0;
    if (group == 0) {
        return false;
    }
    for (ToolbarHoverReg& reg : tb->hoverRegs) {
        if (reg.groupId != group) {
            continue;
        }
        if (GetToolbarButtonScreenRect(win, reg.cmdId).Contains(pt)) {
            return true;
        }
    }
    return false;
}

static void OnHoverDropdownTimer(MainWindow* win, int timerId) {
    ToolbarVirt* tb = win ? win->toolbarVirt : nullptr;
    if (!tb || !tb->host) {
        return;
    }
    if (timerId == kOpenHoverDropdownTimerId) {
        tb->host->KillTimer(kOpenHoverDropdownTimerId);
        int cmdId = tb->hoverPendingCmdId;
        tb->hoverPendingCmdId = 0;
        // one is already up: the show can re-enter here, and a second window
        // leaves tests looking at whichever EnumWindows returns first
        if (cmdId != 0 && !tb->hoverHost) {
            OpenHoverDropdown(win, cmdId);
        }
        return;
    }
    tb->host->KillTimer(kCloseHoverDropdownTimerId);
    if (tb->hoverSticky) {
        return;
    }
    if (CursorKeepsHoverMenu(win, UiCursorScreenPos())) {
        return;
    }
    // Posted moves are not the real cursor. A fresh one on the button keeps
    // the menu across a cursor yank between them.
    if (tb->hoverMoveTick != 0 && GetTickCount64() - tb->hoverMoveTick < (u64)kCloseHoverDropdownDelayMs) {
        tb->host->SetTimer(kCloseHoverDropdownTimerId, kCloseHoverDropdownDelayMs);
        return;
    }
    HideToolbarHoverDropdown(win);
}

// The zoom buttons' drop-down: the zoom levels as a compact pyramid centred on
// the button, the one in use boxed, so it is a short trip from the button to
// any of the levels.
static void BuildZoomHoverMenu(MainWindow* win, ToolbarHoverBuildEvent* ev) {
    DocController* ctrl = win ? win->ctrl : nullptr;
    if (!ctrl) {
        return;
    }
    Vec<ZoomHoverLevel> levels;
    ZoomHoverLevels(levels);
    int currentIdx = ZoomHoverCurrentIdx(win, levels);

    Vec<ToolbarHoverMenuItem> items;
    for (int i = 0; i < len(levels); i++) {
        ToolbarHoverMenuItem it;
        it.text = ZoomLevelStrExact(levels[i].zoom);
        it.cmdId = levels[i].cmdId;
        it.isCurrent = i == currentIdx;
        VecAppend(items, it);
    }

    ev->layout = NewToolbarHoverStrip(win, items);
    ev->centerOnButton = true;
}

// The zoom moved (the buttons step it, and their strip stays up while they are
// clicked): box the level it landed on, if it landed on one. The strip stays
// where it is; sliding it out from under the mouse mid-click would be worse
// than the mark being off-centre.
static void UpdateZoomHoverDropdown(MainWindow* win) {
    ToolbarVirt* tb = win ? win->toolbarVirt : nullptr;
    if (!tb || !tb->hoverHost) {
        return;
    }
    if (!IsZoomControl(tb->hoverCmdId)) {
        return;
    }
    Vec<ZoomHoverLevel> levels;
    ZoomHoverLevels(levels);
    int currentIdx = ZoomHoverCurrentIdx(win, levels);
    for (int i = 0; i < len(tb->hoverItems); i++) {
        ToolbarHoverItemState& st = tb->hoverItems[i];
        if (!st.isStripCell || !st.ctrl) {
            continue;
        }
        bool isCurrent = i == currentIdx;
        auto* cell = (ToolbarHoverCell*)st.ctrl;
        if (cell->isCurrent == isCurrent) {
            continue;
        }
        cell->isCurrent = isCurrent;
        st.isCurrent = isCurrent;
        cell->Invalidate();
    }
}

// The Save button's drop-down: the three ways to end an editing session.
static void BuildSaveHoverMenu(MainWindow* win, ToolbarHoverBuildEvent* ev) {
    WindowTab* tab = win ? win->CurrentTab() : nullptr;
    auto* ctx = NewBuildMenuCtx(tab);
    AutoCall delCtx(DeleteBuildMenuCtx, ctx);
    bool dirty = ctx->hasUnsavedAnnotations;

    Str saveText = SaveAnnotationsLabel(tab);
    Str saveNew = SharedCommandLabel(CmdSaveAnnotationsNewFile);
    Str discard = SharedCommandLabel(CmdDiscardChanges);
    Vec<ToolbarHoverMenuItem> items;
    VecAppend(items, {Str(gIconSave), saveText, CmdSaveAnnotations, dirty});
    VecAppend(items, {Str(gIconSaveToNewFile), saveNew ? saveNew : Tr("Save changes to a new PDF"),
                      CmdSaveAnnotationsNewFile, dirty});
    VecAppend(items, {Str(gIconTrash), discard ? discard : Tr("Discard changes"), CmdDiscardChanges, dirty});
    ev->layout = NewToolbarHoverMenu(win, items);
}

#if defined(SOLOKPDF_PDFIUM)
static void CollectPageViewItems(MainWindow* win, Vec<ToolbarHoverMenuItem>& items) {
    DocController* ctrl = win ? win->ctrl : nullptr;
    if (!ctrl) {
        return;
    }
    DisplayMode mode = ctrl->GetDisplayMode();
    auto* ctx = NewBuildMenuCtx(win->CurrentTab());
    AutoCall delCtx(DeleteBuildMenuCtx, ctx);
    struct Row {
        const char* icon;
        Str text;
        int cmdId;
        bool isCurrent;
    };
    Row rows[] = {
        {gIconLayoutSinglePage, Tr("Single Page"), CmdSinglePageView, IsSingle(mode)},
        {gIconBookView, Tr("Facing"), CmdFacingView, IsFacing(mode)},
        {gIconBookView, Tr("Book View"), CmdBookView, IsBookView(mode)},
        {gIconLayoutContinuous, Tr("Show Pages Continuously"), CmdToggleContinuousView, IsContinuous(mode)},
        {gIconRotateLeft, Tr("Rotate Left"), CmdRotateLeft, false},
        {gIconRotateRight, Tr("Rotate Right"), CmdRotateRight, false},
    };
    for (const Row& r : rows) {
        bool enabled = IsCmdAvailable(win, r.cmdId, ctx) && IsCmdEnabled(win, r.cmdId, ctx);
        VecAppend(items, {Str(r.icon), r.text, r.cmdId, enabled, r.isCurrent});
    }
}

static void BuildPageViewHoverMenu(MainWindow* win, ToolbarHoverBuildEvent* ev) {
    Vec<ToolbarHoverMenuItem> items;
    CollectPageViewItems(win, items);
    ev->layout = NewToolbarHoverMenu(win, items);
}
#endif

//--- the annotation buttons' color drop-down

// Every annotation button that creates something with a color offers the colors
// in Annotations.PresetColors: picking one becomes the color of new annotations
// of that type, and the pencil opens the color dialog on the whole set.
constexpr int kAnnotSwatchDx = 22;
constexpr int kAnnotColorsPad = 10;

// the buttons that offer the preset colors
// Redact is left out: its color is the box that covers the text, not a choice
static const int kAnnotColorCmds[] = {
    CmdAnnotationHighlightBrush, CmdCreateAnnotHighlight, CmdCreateAnnotUnderline, CmdCreateAnnotSquiggly,
    CmdCreateAnnotStrikeOut,     CmdCreateAnnotText,      CmdCreateAnnotFreeText,  CmdCreateAnnotLine,
    CmdCreateAnnotPolyLine,      CmdCreateAnnotSquare,    CmdCreateAnnotCircle,    CmdCreateAnnotPolygon,
    CmdCreateAnnotInk,           CmdCreateAnnotStamp,     CmdCreateAnnotCaret,     CmdCreateAnnotFileAttachment,
};

static bool IsAnnotColorCmd(int cmdId) {
    for (int id : kAnnotColorCmds) {
        if (id == cmdId) {
            return true;
        }
    }
    return false;
}

void AnnotPresetColors(int cmdId, Vec<Color>& out) {
    if (Str* list = AnnotPresetColorList(cmdId)) {
        ParseColorList(*list, out, 0);
    }
}

// A color as a filled circle, the way a highlighter's colors are shown. The one
// in use is ringed, and so is the one under the mouse.
struct ToolbarColorSwatch : VirtCtrl {
    Color col = kColorUnset;
    Str text; // owned; the color as text, for the -dbg-control dump
    bool isCurrent = false;
    bool isNone = false; // no color at all, drawn as an empty circle with a slash

    ToolbarColorSwatch() { cursor = CursorId::Hand; }
    ~ToolbarColorSwatch() override { str::Free(text); }

    Size GetIdealSize() override {
        int dx = DpiScale(kAnnotSwatchDx) + (2 * DpiScale(kAnnotSwatchPad));
        return {dx, dx};
    }

    void Paint(VirtPaintCtx& ctx) override {
        Rect r = ctx.bounds;
        int d = std::min(r.dx, r.dy);
        Rect ring{r.x + ((r.dx - d) / 2), r.y + ((r.dy - d) / 2), d, d};
        int t = DpiScale(1);
        if (isCurrent || HasFlag(vwfHovered)) {
            // a filled disc with a smaller one of the background punched out of
            // it: Gfx fills ellipses but doesn't outline them
            ctx.gfx->FillEllipse(ring, TbTextColor());
            Rect hole = ring;
            hole.Inflate(-t, -t);
            ctx.gfx->FillEllipse(hole, TbBgColor());
        }
        Rect circle = ring;
        int p = DpiScale(kAnnotSwatchPad);
        circle.Inflate(-p, -p);
        ctx.gfx->FillEllipse(circle, TbEdgeColor());
        circle.Inflate(-t, -t);
        if (isNone) {
            ctx.gfx->FillEllipse(circle, TbBgColor());
            // a slash from the lower left to the upper right, inset so it
            // stays inside the circle
            int inset = (int)((float)circle.dx * 0.15f);
            Point p1{circle.x + inset, circle.Bottom() - inset};
            Point p2{circle.Right() - inset, circle.y + inset};
            ctx.gfx->DrawLineAA(p1, p2, TbTextColor(), (float)t + 0.5f);
            return;
        }
        u8 a = GetAlpha(col);
        ctx.gfx->FillEllipse(circle, col & 0xffffff, a == 0 ? 255 : a);
    }
};

#if defined(SOLOKPDF_PDFIUM)
struct ToolbarPenButton : VirtIconButton {
    void Paint(VirtPaintCtx& ctx) override {
        VirtIconButton::Paint(ctx);
        if (!IsEnabled() || !pixmap || ThemeUsesHighContrastColors()) return;
        Rect r = ctx.content;
        int h = DpiScale(2) + 2;
        int w = pixmap->width;
        Rect line{r.x + (r.dx - w) / 2, r.y + (r.dy + w) / 2 + DpiScale(1), w, h};
        ctx.gfx->FillRect(line, TbEdgeColor());
        line.Inflate(-1, -1);
        ctx.gfx->FillRect(line, AnnotColorForCmd(id) & 0xffffff);
    }
};
#endif

static void OnAnnotColorClicked(MainWindow* win, VirtMouseEvent* ev) {
    auto* sw = ev ? (ToolbarColorSwatch*)ev->target : nullptr;
    if (!sw) {
        return;
    }
    SetAnnotPresetColor(sw->id, sw->col);
    if (ToolbarVirt* tb = win->toolbarVirt) {
        tb->host->Invalidate(true);
    }
    if (CanCreateAnnotFromSelection(win, sw->id)) {
        // with text selected, picking a color is also a request to mark it up
        PickAnnotTool(win, sw->id);
        ToolbarPostCommand(win, sw->id);
    }
    PostForWindow(win, PostedHideHoverDropdown, "HideToolbarHoverDropdown");
}

static void OnAnnotColorsEditClicked(MainWindow* win, VirtMouseEvent* ev) {
    VirtCtrl* w = ev ? ev->target : nullptr;
    if (!w) {
        return;
    }
    int cmdId = w->id;
    PostForWindow(win, PostedHideHoverDropdown, "HideToolbarHoverDropdown");

    auto* target = new AnnotColorsTarget();
    target->cmdId = cmdId;

    auto* args = new ChangeColorsArgs();
    args->win = win;
    args->title = Tr("Annotation Colors");
    args->color = AnnotColorForCmd(cmdId);
    args->withOpacity = true;
    AnnotPresetColors(cmdId, args->colors);
    args->onClose = MkFunc1(AnnotColorsPicked, target);
    ShowChangeColorsDialog(args);
}

// The drop-down's content: the preset colors as swatches with the one in use
// ringed, and a button that opens the color dialog on the whole set. cmdId is 0
// when this is not a toolbar button's drop-down, and nothing is recorded then.
// swatchesOut, when given, collects the swatches in the order they are laid
// out, for the -dbg-control dump. customLabel, when given, replaces the pencil
// with a text button under the swatches
static ILayout* MakeAnnotColorsPanel(MainWindow* win, Str label, Color current, int cmdId, bool withNone,
                                     Vec<ToolbarColorSwatch*>* swatchesOut, const Func1<VirtMouseEvent*>& onSwatch,
                                     const Func1<VirtMouseEvent*>& onEdit, ILayout* extra = nullptr, Str title = {},
                                     Str customLabel = {}) {
    ToolbarVirt* tb = win->toolbarVirt;
    Vec<Color> colors;
    AnnotPresetColors(cmdId, colors);

    auto* row = new HBox();
    row->alignCross = CrossAxisAlign::CrossCenter;
    if (withNone) {
        // for a color that can be left out, like a shape's interior
        auto* sw = new ToolbarColorSwatch();
        sw->id = cmdId;
        sw->col = kColorUnset;
        sw->isNone = true;
        sw->isCurrent = (current == kColorUnset);
        str::ReplaceWithCopy(&sw->text, StrL("none"));
        // the named-color menu calls it that, untranslated like the other color names
        sw->SetTooltip(StrL("Transparent"));
        sw->onClick = onSwatch;
        row->AddChild(sw);
        if (swatchesOut) {
            VecAppend(*swatchesOut, sw);
        }
    }
    for (Color col : colors) {
        auto* sw = new ToolbarColorSwatch();
        sw->id = cmdId;
        sw->col = col;
        sw->isCurrent = SameColorAndAlpha(col, current);
        str::ReplaceWithCopy(&sw->text, SerializeColorTemp(col));
        sw->onClick = onSwatch;
        row->AddChild(sw);
        if (swatchesOut) {
            VecAppend(*swatchesOut, sw);
        }
        if (cmdId != 0) {
            RecordHoverItem(tb, sw, sw->text, {{}, sw->text, cmdId, true, sw->isCurrent});
        }
    }

    int pad = DpiScale(kAnnotSwatchPad);
    VirtButton* custom = nullptr;
    if (len(customLabel) > 0) {
        custom = new VirtButton(customLabel, tb->platformFont);
        ApplyCtrlStyle(custom, CtrlSurface::Chrome, tb->platformFont, DpiGetForHwnd(win->hwndFrame));
        custom->onClick = onEdit;
    } else {
        auto* edit = new VirtIconButton();
        int iconSize = tb->iconSize;
        edit->id = cmdId;
        edit->padding = {pad, pad, pad, pad};
        edit->pixmap = GetCachedPixmapForSvg(Str(gIconEditAnnotations), iconSize, iconSize, TbTextColor());
        edit->SetTooltip(Tr("Edit colors"));
        edit->onClick = onEdit;
        row->AddChild(edit);
    }

    auto* labelText = NewVirtText({
        .s = label,
        .font = tb->platformFont,
        .textColor = TbTextColor(),
        .isRtl = IsUIRtl(),
    });
    // indented by the swatch's padding so the text lines up with the first
    // color, and 0.25rem above the swatches
    Insets labelInsets{.bottom = DpiScale(4)};
    if (IsUIRtl()) {
        labelInsets.right = pad;
    } else {
        labelInsets.left = pad;
    }

    ILayout* labelRow = labelText;
    if (len(title) > 0) {
        // what the button is, as its tooltip says, since the drop-down takes
        // the tooltip's place; on the far end of the label's row
        auto* hbox = new HBox();
        hbox->alignMain = MainAxisAlign::SpaceBetween;
        hbox->alignCross = CrossAxisAlign::CrossCenter;
        hbox->AddChild(labelText);
        Insets gap{};
        if (IsUIRtl()) {
            gap.right = DpiScale(16);
        } else {
            gap.left = DpiScale(16);
        }
        hbox->AddChild(new Padding(NewVirtText({
                                       .s = title,
                                       .font = tb->platformFont,
                                       .textColor = TbTextColor(),
                                       .isRtl = IsUIRtl(),
                                   }),
                                   gap));
        labelRow = hbox;
    }

    auto* vbox = new VBox();
    vbox->alignCross = CrossAxisAlign::Stretch;
    vbox->AddChild(new Padding(labelRow, labelInsets));
    vbox->AddChild(row);
    if (custom) {
        vbox->AddChild(new Padding(custom, Insets{.top = DpiScale(4)}));
    }
    if (extra) {
        vbox->AddChild(extra);
    }
    int b = DpiScale(kHoverMenuBorder);
    int p = DpiScale(kAnnotColorsPad);
    return new Padding(vbox, Insets{b + p, b + p, b + p, b + p});
}

//--- the ink button's drop-down also sets how thick the stroke is

constexpr int kInkPreviewDy = 44;
constexpr int kInkSliderDx = 190;
// how far the preview's wave swings, as a part of the room left by the stroke
constexpr float kInkPreviewWave = 0.42f;

static int InkThickness() {
    int v = gSettings ? gSettings->annotations.inkBorderWidth : kInkThicknessMin;
    return limitValue(v, kInkThicknessMin, kInkThicknessMax);
}

// What the ink button will lay down: the color in use, drawn as thick as the
// slider is set to. It follows the slider while it's being dragged.
struct InkStrokePreview : VirtCtrl {
    Color col = kColRed;
    int thickness = kInkThicknessMin;

    Size GetIdealSize() override { return {DpiScale(kInkSliderDx), DpiScale(kInkPreviewDy)}; }

    void Paint(VirtPaintCtx& ctx) override {
        Rect r = ctx.bounds;
        float w = (float)DpiScale(thickness);
        // the stroke has to fit the preview whatever the thickness
        w = std::min(w, (float)r.dy / 2.f);
        w = std::max(w, 1.f);
        int inset = (int)(w / 2.f) + DpiScale(2);
        int x0 = r.x + inset;
        int x1 = r.Right() - inset;
        if (x1 <= x0) {
            return;
        }
        float midY = (float)r.y + ((float)r.dy / 2.f);
        float amp = (((float)r.dy / 2.f) - (float)inset) * kInkPreviewWave;
        u8 a = GetAlpha(col);
        Color c = col & 0xffffff;
        // one period of a sine, as a run of short anti-aliased segments, with a
        // disc at every joint: the segments are butt-capped and a thick curve
        // would be notched without them
        constexpr int kSegs = 48;
        int d = (int)w;
        u8 alpha = (a == 0) ? 255 : a;
        Point prev{};
        for (int i = 0; i <= kSegs; i++) {
            float u = (float)i / (float)kSegs;
            int x = x0 + (int)(u * (float)(x1 - x0));
            int y = (int)(midY + (amp * sinf(u * 2.f * 3.14159265f)));
            Point pt{x, y};
            if (i > 0) {
                ctx.gfx->DrawLineAA(prev, pt, c, w, alpha);
            }
            if (d > 2) {
                ctx.gfx->FillEllipse(Rect{pt.x - (d / 2), pt.y - (d / 2), d, d}, c, alpha);
            }
            prev = pt;
        }
    }
};

// Dragging it is the width of the next ink annotation, and of the stroke the
// preview shows. The preview is a sibling in the same drop-down, so it lives
// exactly as long as the slider does.
struct InkThicknessSlider : VirtSlider {
    InkStrokePreview* preview = nullptr;
    // the width as a number, under the slider; a sibling like the preview
    VirtText* valueText = nullptr;
    Str text; // owned; what the -dbg-control dump shows for the slider
    // where the width goes as it changes. Without one it's the setting the ink
    // button makes its strokes with
    Func1<int> onThickness;
    // committed by letting go of a drag, so the mouse capture is about to be
    // released; the color popup that holds the mouse takes it back
    bool releasingMouse = false;

    ~InkThicknessSlider() override { str::Free(text); }

    void OnChanged() {
        if (preview) {
            preview->thickness = value;
            preview->Invalidate();
        }
        if (valueText) {
            valueText->SetText(fmt("%d", value));
            valueText->Invalidate();
        }
        // the annotation follows the drag; its handler skips unchanged values
        if (onThickness.IsValid()) {
            onThickness.Call(value);
        } else if (gSettings) {
            gSettings->annotations.inkBorderWidth = value;
        }
    }
    void OnCommitted() {
        // a mouse-up commits while still adjusting, a wheel step doesn't
        releasingMouse = IsAdjusting();
        OnChanged();
        if (!onThickness.IsValid()) {
            ScheduleSaveSettings();
        }
    }
};

// sliderOut gets the slider, for the caller to record once the colors are in.
// thickness < 0 starts the slider at Annotations.InkBorderWidth and leaves the
// width there; otherwise it starts there and onThickness gets it
static ILayout* MakeInkThicknessPanel(MainWindow* win, Color current, int thickness, const Func1<int>& onThickness,
                                      Str label, int minThickness, InkThicknessSlider** sliderOut) {
    ToolbarVirt* tb = win->toolbarVirt;
    if (thickness < 0) {
        thickness = InkThickness();
    }
    thickness = limitValue(thickness, minThickness, kInkThicknessMax);

    auto* preview = new InkStrokePreview();
    preview->col = (current == kColorUnset) ? kColRed : current;
    preview->thickness = thickness;

    auto* slider = new InkThicknessSlider();
    slider->minVal = minThickness;
    slider->maxVal = kInkThicknessMax;
    slider->value = thickness;
    slider->idealDx = DpiScale(kInkSliderDx);
    slider->preview = preview;
    slider->onThickness = onThickness;
    slider->onValueChanged = MkMethod0<InkThicknessSlider, &InkThicknessSlider::OnChanged>(slider);
    slider->onValueCommitted = MkMethod0<InkThicknessSlider, &InkThicknessSlider::OnCommitted>(slider);
    str::ReplaceWithCopy(&slider->text, fmt("thickness=%d", thickness));

    auto* ends = new HBox();
    ends->alignMain = MainAxisAlign::SpaceBetween;
    ends->alignCross = CrossAxisAlign::CrossCenter;
    auto mkLabel = [tb](Str s) {
        return NewVirtText({
            .s = s,
            .font = tb->platformFont,
            .textColor = TbDisabledColor(),
            .isRtl = IsUIRtl(),
        });
    };
    // the width as a number, centered between the ends. Padded out to the
    // widest value so it keeps its place when a drag adds a digit.
    TempStr valueStr = fmt("%d", thickness);
    int widestDx = MeasureLabel(tb->platformFont, fmt("%d", kInkThicknessMax)).dx;
    int extraDx = std::max(widestDx - MeasureLabel(tb->platformFont, valueStr).dx, 0);
    auto* valueText = NewVirtText({
        .s = valueStr,
        .font = tb->platformFont,
        .textColor = TbTextColor(),
        .align = VirtTextAlign::Center,
        .isRtl = IsUIRtl(),
        .padding = {.right = extraDx - (extraDx / 2), .left = extraDx / 2},
    });
    slider->valueText = valueText;

    ends->AddChild(mkLabel(Tr("Thin")));
    ends->AddChild(valueText);
    ends->AddChild(mkLabel(Tr("Thick")));

    auto* vbox = new VBox();
    vbox->alignCross = CrossAxisAlign::Stretch;
    int gap = DpiScale(6);
    vbox->AddChild(new Padding(preview, Insets{gap, 0, gap, 0}));
    vbox->AddChild(NewVirtText({
        .s = label,
        .font = tb->platformFont,
        .textColor = TbTextColor(),
        .isRtl = IsUIRtl(),
    }));
    vbox->AddChild(slider);
    vbox->AddChild(ends);
    *sliderOut = slider;
    return vbox;
}

static void BuildAnnotColorsHoverMenu(MainWindow* win, ToolbarHoverBuildEvent* ev) {
    ToolbarVirt* tb = win ? win->toolbarVirt : nullptr;
    if (!tb) {
        return;
    }
    int cmdId = ev->cmdId;
    if (!AnnotPresetColorSetting(cmdId)) {
        return;
    }
    Color current = AnnotColorForCmd(cmdId);
    EnsureAnnotPresetColor(cmdId, current);
    // ink is the one annotation whose width is a choice too
    InkThicknessSlider* slider = nullptr;
    ILayout* extra = (cmdId == CmdCreateAnnotInk)
                         ? MakeInkThicknessPanel(win, current, -1, {}, Tr("Thickness"), kInkThicknessMin, &slider)
                         : nullptr;
    // a note's color fills its icon, behind the note
    Str label = (cmdId == CmdCreateAnnotText) ? Tr("Background Color") : Tr("Color");
    // the button still has its tooltip; it's taken once the drop-down is up
    VirtCtrl* btn = ToolbarItemForCmd(win, cmdId);
    Str title = btn ? btn->tooltip : Str{};
    ev->layout = MakeAnnotColorsPanel(win, label, current, cmdId, false, nullptr, MkFunc1(OnAnnotColorClicked, win),
                                      MkFunc1(OnAnnotColorsEditClicked, win), extra, title);
    if (slider) {
        RecordHoverItem(tb, slider, slider->text, {{}, slider->text, cmdId, true, false});
    }
    ev->centerOnButton = true;
}

//--- the same drop-down, opened from a chip of the annotation edit toolbar

// There is no toolbar button to hover here, so the popup keeps the mouse and
// the first click outside it dismisses it, the way a menu does.
struct AnnotColorPopup {
    VirtHost* host = nullptr;
    MainWindow* win = nullptr;
    Color current = kColorUnset;
    Func1<Color> onPick;
    Color picked = kColorUnset;
    bool hasPick = false;
    bool openDialog = false;
    // the window it stays above; the main window when null
    HWND owner = nullptr;
    // the color dialog offers opacity
    bool withOpacity = true;
    // a swatch takes the current color's alpha instead of its own
    bool swatchKeepsAlpha = false;
    // non-owning, for tests; the layout tree owns them
    Vec<ToolbarColorSwatch*> swatches;
    InkThicknessSlider* slider = nullptr;
};

static AnnotColorPopup* gAnnotColorPopup = nullptr;

static void ShowAnnotColorsDialog(MainWindow* win, Color current, const Func1<Color>& onPick, bool withOpacity);
static void ShowAnnotPopupHost(AnnotColorPopup* p, ILayout* layout, Rect anchor);

static void PostedCloseAnnotColorPopup(MainWindow* win) {
    AnnotColorPopup* p = gAnnotColorPopup;
    if (!p) {
        return;
    }
    gAnnotColorPopup = nullptr;
    Func1<Color> onPick = p->onPick;
    bool hasPick = p->hasPick;
    bool openDialog = p->openDialog;
    Color col = p->picked;
    Color current = p->current;
    bool withOpacity = p->withOpacity;
    delete p->host;
    delete p;
    if (hasPick) {
        onPick.Call(col);
    }
    if (openDialog) {
        // only now: destroying the popup activates its owner, which would put
        // the dialog behind the main window if it were already up
        ShowAnnotColorsDialog(win, current, onPick, withOpacity);
    }
}

// the click is handled by the popup's own window, so the window can only be
// torn down once that returns
static void CloseAnnotColorPopup(AnnotColorPopup* p) {
    if (::GetCapture() == p->host->native) {
        ::ReleaseCapture();
    }
    uitask::Post(MkFunc0(PostedCloseAnnotColorPopup, p->win), "CloseAnnotColorPopup");
}

static void OnAnnotColorPopupSwatch(AnnotColorPopup* p, VirtMouseEvent* ev) {
    auto* sw = ev ? (ToolbarColorSwatch*)ev->target : nullptr;
    if (!sw || p != gAnnotColorPopup) {
        return;
    }
    p->picked = sw->col;
    u8 a = GetAlpha(p->current);
    if (p->swatchKeepsAlpha && p->current != kColorUnset && a != 0) {
        p->picked = MkRgba(GetRed(sw->col), GetGreen(sw->col), GetBlue(sw->col), a);
    }
    p->hasPick = true;
    CloseAnnotColorPopup(p);
}

static void ShowAnnotColorsDialog(MainWindow* win, Color current, const Func1<Color>& onPick, bool withOpacity) {
    auto* target = new AnnotColorsTarget();
    target->onPick = onPick;

    auto* args = new ChangeColorsArgs();
    args->win = win;
    args->title = Tr("Annotation Colors");
    args->color = current;
    args->withOpacity = withOpacity;
    AnnotPresetColors(0, args->colors);
    args->onClose = MkFunc1(AnnotColorsPicked, target);
    ShowChangeColorsDialog(args);
}

static void OnAnnotColorPopupEdit(AnnotColorPopup* p, VirtMouseEvent*) {
    if (p != gAnnotColorPopup) {
        return;
    }
    p->openDialog = true;
    CloseAnnotColorPopup(p);
}

static void PaintAnnotColorPopupBg(MainWindow*, VirtHostPaintEvent* ev) {
    ev->gfx->FillRect(ev->clientRect, TbBgColor());
    ev->gfx->DrawRect(ev->clientRect, ThemeEdgeColor(), DpiScale(kHoverMenuBorder));
}

static void PostedReclaimAnnotColorPopupCapture(MainWindow*) {
    AnnotColorPopup* p = gAnnotColorPopup;
    if (p && p->host) {
        ::SetCapture(p->host->native);
    }
}

static void AnnotColorPopupNativeMsg(AnnotColorPopup* p, VirtHostNativeMsg* ev) {
    if (p != gAnnotColorPopup) {
        return;
    }
    switch (ev->msg) {
        case WM_LBUTTONDOWN:
        case WM_RBUTTONDOWN:
        case WM_MBUTTONDOWN: {
            // the mouse is captured, so clicks meant for another window come
            // here too: they dismiss the popup and go no further
            Point pt{GET_X_LPARAM(ev->lp), GET_Y_LPARAM(ev->lp)};
            if (p->host->ClientRect().Contains(pt)) {
                return;
            }
            CloseAnnotColorPopup(p);
            ev->didHandle = true;
            ev->res = 0;
            break;
        }
        case WM_CAPTURECHANGED:
            if ((HWND)ev->lp == p->host->native) {
                break;
            }
            // the slider lets go of the mouse when its drag ends; the popup
            // takes it back instead of treating that as a click elsewhere
            if (!ev->lp && p->slider && p->slider->releasingMouse) {
                p->slider->releasingMouse = false;
                uitask::Post(MkFunc0(PostedReclaimAnnotColorPopupCapture, p->win), "ReclaimAnnotColorPopupCapture");
                break;
            }
            CloseAnnotColorPopup(p);
            break;
    }
}

void ShowAnnotColorPopup(MainWindow* win, Rect anchor, Color current, bool withNone, Str label,
                         const Func1<Color>& onPick, int thickness, const Func1<int>& onThickness, Str thicknessLabel,
                         int minThickness) {
    ToolbarVirt* tb = win ? win->toolbarVirt : nullptr;
    if (!tb || gAnnotColorPopup) {
        return;
    }
    auto* p = new AnnotColorPopup();
    p->win = win;
    p->current = current;
    p->onPick = onPick;
    // an ink annotation's stroke is as much a choice as its color, so its
    // popup has the same Thickness slider the ink button's drop-down has
    InkThicknessSlider* slider = nullptr;
    ILayout* extra =
        (thickness >= 0)
            ? MakeInkThicknessPanel(win, current, thickness, onThickness,
                                    len(thicknessLabel) > 0 ? thicknessLabel : Tr("Thickness"), minThickness, &slider)
            : nullptr;
    ILayout* layout =
        MakeAnnotColorsPanel(win, label, current, 0, withNone, &p->swatches, MkFunc1(OnAnnotColorPopupSwatch, p),
                             MkFunc1(OnAnnotColorPopupEdit, p), extra);
    p->slider = slider;
    ShowAnnotPopupHost(p, layout, anchor);
}

// A color setting's picker: the preset colors and Custom..., which opens the
// color dialog. owner is the window it stays above. keepAlpha: an #aarrggbb
// setting keeps its alpha on a swatch, and the dialog offers opacity
void ShowColorSettingPopup(MainWindow* win, HWND owner, Rect anchor, Color current, Str label, bool keepAlpha,
                           const Func1<Color>& onPick) {
    ToolbarVirt* tb = win ? win->toolbarVirt : nullptr;
    if (!tb || gAnnotColorPopup) {
        return;
    }
    auto* p = new AnnotColorPopup();
    p->win = win;
    p->owner = owner;
    p->current = current;
    p->onPick = onPick;
    p->withOpacity = keepAlpha;
    p->swatchKeepsAlpha = keepAlpha;
    ILayout* layout =
        MakeAnnotColorsPanel(win, label, current, 0, false, &p->swatches, MkFunc1(OnAnnotColorPopupSwatch, p),
                             MkFunc1(OnAnnotColorPopupEdit, p), nullptr, {}, Tr("Custom..."));
    ShowAnnotPopupHost(p, layout, anchor);
}

// A number picked with a slider: a label, the slider, and the value under it.
// onValue gets the value on every step of a drag.
void ShowAnnotSliderPopup(MainWindow* win, Rect anchor, Str label, int value, int minVal, int maxVal,
                          const Func1<int>& onValue) {
    ToolbarVirt* tb = win ? win->toolbarVirt : nullptr;
    if (!tb || gAnnotColorPopup) {
        return;
    }
    auto* p = new AnnotColorPopup();
    p->win = win;
    value = limitValue(value, minVal, maxVal);

    auto* slider = new InkThicknessSlider();
    slider->minVal = minVal;
    slider->maxVal = maxVal;
    slider->value = value;
    slider->idealDx = DpiScale(kInkSliderDx);
    slider->onThickness = onValue;
    slider->onValueChanged = MkMethod0<InkThicknessSlider, &InkThicknessSlider::OnChanged>(slider);
    slider->onValueCommitted = MkMethod0<InkThicknessSlider, &InkThicknessSlider::OnCommitted>(slider);
    str::ReplaceWithCopy(&slider->text, fmt("thickness=%d", value));

    auto mkEnd = [tb](int v) {
        return NewVirtText({
            .s = fmt("%d", v),
            .font = tb->platformFont,
            .textColor = TbDisabledColor(),
            .isRtl = IsUIRtl(),
        });
    };
    // centered between the ends, padded out to the widest value so it keeps
    // its place when a drag adds a digit
    TempStr valueStr = fmt("%d", value);
    int widestDx = MeasureLabel(tb->platformFont, fmt("%d", maxVal)).dx;
    int extraDx = std::max(widestDx - MeasureLabel(tb->platformFont, valueStr).dx, 0);
    auto* valueText = NewVirtText({
        .s = valueStr,
        .font = tb->platformFont,
        .textColor = TbTextColor(),
        .align = VirtTextAlign::Center,
        .isRtl = IsUIRtl(),
        .padding = {.right = extraDx - (extraDx / 2), .left = extraDx / 2},
    });
    slider->valueText = valueText;

    auto* ends = new HBox();
    ends->alignMain = MainAxisAlign::SpaceBetween;
    ends->alignCross = CrossAxisAlign::CrossCenter;
    ends->AddChild(mkEnd(minVal));
    ends->AddChild(valueText);
    ends->AddChild(mkEnd(maxVal));

    auto* vbox = new VBox();
    vbox->alignCross = CrossAxisAlign::Stretch;
    vbox->AddChild(new Padding(NewVirtText({
                                   .s = label,
                                   .font = tb->platformFont,
                                   .textColor = TbTextColor(),
                                   .isRtl = IsUIRtl(),
                               }),
                               Insets{.bottom = DpiScale(4)}));
    vbox->AddChild(slider);
    vbox->AddChild(ends);
    int b = DpiScale(kHoverMenuBorder);
    int pad = DpiScale(kAnnotColorsPad);
    ILayout* layout = new Padding(vbox, Insets{b + pad, b + pad, b + pad, b + pad});
    p->slider = slider;
    ShowAnnotPopupHost(p, layout, anchor);
}

static void ShowAnnotPopupHost(AnnotColorPopup* p, ILayout* layout, Rect anchor) {
    MainWindow* win = p->win;
    HWND owner = p->owner ? p->owner : win->hwndFrame;
    VirtHost::CreateArgs args;
    args.parent = owner;
    args.className = WStrL(L"SumatraAnnotColorPopup");
    args.isPopup = true;
    args.floating = true;
    args.visible = false;
    args.noActivate = true;
    args.userData = win;
    args.bgColor = TbBgColor();
    args.isRtl = IsUIRtl();
    args.initialSize = {100, 100};
    VirtHost* host = VirtHost::Create(args);
    if (!host) {
        delete layout;
        delete p;
        return;
    }
    p->host = host;
    host->onPaintBackground = MkFunc1(PaintAnnotColorPopupBg, win);
    host->onNativeMsg = MkFunc1(AnnotColorPopupNativeMsg, p);
    Size sz = host->SetLayoutSizedToContent(layout);

    // under the chip, centered on it, kept on the monitor
    Rect r{anchor.x + ((anchor.dx - sz.dx) / 2), anchor.Bottom(), sz.dx, sz.dy};
    r = ShiftRectToWorkArea(r, owner, true);
    host->SetPos(r, true);
    gAnnotColorPopup = p;
    ::SetCapture(host->native);
}

// for tests: the swatches of the drop-down that is up, if any
TempStr AnnotColorPopupStateTemp() {
    AnnotColorPopup* p = gAnnotColorPopup;
    if (!p || !p->host) {
        return fmt("annotColorPopup visible=0 n=0 thickness= swatches=\n");
    }
    Rect r = p->host->ScreenRect();
    str::Builder swatches;
    for (int i = 0; i < len(p->swatches); i++) {
        if (i > 0) {
            swatches.AppendChar(';');
        }
        ToolbarColorSwatch* sw = p->swatches[i];
        Rect sr = sw->BoundsInWindow();
        swatches.Append(
            fmt("%s:%d,%d,%d,%d:%d", sw->text, r.x + sr.x, r.y + sr.y, sr.dx, sr.dy, sw->isCurrent ? 1 : 0));
    }
    Str thickness = StrL("");
    if (p->slider) {
        Rect sr = p->slider->BoundsInWindow();
        thickness = fmt("%d:%d,%d,%d,%d", p->slider->value, r.x + sr.x, r.y + sr.y, sr.dx, sr.dy);
    }
    return fmt("annotColorPopup visible=1 n=%d placed=%d,%d,%d,%d thickness=%s swatches=%s\n", len(p->swatches), r.x,
               r.y, r.dx, r.dy, thickness, ToStrTemp(swatches));
}

static void OnToolbarMouseMove(MainWindow* win, Point pt) {
    UpdateOverlayToolbarForMouse(win);
    ToolbarHoverDropdownOnMouseMove(win, &pt);
}

static void OnToolbarMouseLeave(MainWindow* win) {
    UpdateOverlayToolbarForMouse(win);
    ToolbarHoverDropdownOnMouseMove(win, nullptr);
}

// The grouped layout (ADR-029): the icon in a square fill at least
// kTbFillDip wide, centered in a cell that includes the control gap.
// A gap kTbSepDxDip wide between groups of buttons.
constexpr int kTbFillDip = 32;
constexpr int kTbFillPadDip = 6;
constexpr int kTbSepDxDip = 15;
constexpr int kTbSepLineDyDip = 20;

static void PaintToolbarSeparator(VirtCustom* sep, VirtPaintCtx* ctx) {
    Rect r = ctx->bounds;
    int lineDx = DpiScale(1);
    int lineDy = std::min(r.dy, DpiScale(kTbSepLineDyDip));
    Rect line{r.x + ((r.dx - lineDx) / 2), r.y + ((r.dy - lineDy) / 2), lineDx, lineDy};
    ctx->gfx->FillRect(line, TbEdgeColor());
}

static VirtCtrl* MakeToolbarSeparator(ToolbarVirt* tb) {
    auto* sep = new VirtCustom();
    sep->idealSize = {DpiScale(12), tb->rowDy};
    if (tb->grouped) {
        sep->idealSize.dx = DpiScale(kTbSepDxDip);
        if (!gUsesDefaultToolbarLayout) sep->onPaint = MkFunc1(PaintToolbarSeparator, sep);
    }
    sep->SetFlag(vwfNoHitTest, true);
    return sep;
}

// the free width between two groups: flex in the row
static VirtCtrl* MakeToolbarGroupGap(ToolbarVirt* tb) {
    auto* gap = new VirtCustom();
    int minGap = gUsesDefaultToolbarLayout ? kCtrlGapDip : kCtrlGroupGapDip;
    gap->idealSize = {DpiScale(minGap), tb->rowDy};
    gap->SetFlag(vwfNoHitTest, true);
    return gap;
}

static Edit* ToolbarCreateLocationEdit(MainWindow* win, PlatformFont* font);

struct ToolbarZoomField : VirtIconButton {
    MainWindow* win = nullptr;
    Edit edit;

    void Create(MainWindow*, PlatformFont*);
    void OnChar(Edit::CharEvent*);
    int ArrowDx() const {
        return onClick.IsValid() ? std::max(DpiScale(kReaderTargetDip), win->toolbarVirt->iconSize) : 0;
    }
    Size GetIdealSize() override {
        Size sz = edit.GetIdealSize();
        if (int dx = ArrowDx()) {
            sz.dx += dx;
            sz.dy = std::max(sz.dy, win->toolbarVirt->rowDy);
        }
        return sz;
    }
    void SetBounds(Rect r) override {
        VirtCtrl::SetBounds(r);
        // Layout replays lastBounds. Only the arrow belongs to the virtual button.
        if (int dx = ArrowDx()) {
            r.dx = std::max(0, r.dx - dx);
            bounds.x += r.dx;
            bounds.dx -= r.dx;
            int dy = edit.GetIdealSize().dy;
            r.y += (r.dy - dy) / 2;
            r.dy = dy;
        }
        if (edit.hwnd) edit.SetBounds(r);
    }
    void SetVisibility(Visibility v) override {
        VirtCtrl::SetVisibility(v);
        if (edit.hwnd) edit.SetVisibility(v);
    }
    void ScaleForDpi(int fromDpi, int toDpi) override {
        VirtCtrl::ScaleForDpi(fromDpi, toDpi);
        if (edit.hwnd) edit.ScaleForDpi(fromDpi, toDpi);
    }
};

//--- the annotation tools in the button row (ADR-027)

// By how soon they're needed (ADR-013): Save ends the session (ADR-002), then
// the markup used most. The last ones go in the overflow drop-down first.
static const int kAnnotToolPriority[] = {
    CmdSaveAnnotations,
    CmdAnnotationHighlightBrush,
    CmdUndo,
    CmdRedo,
    CmdCreateAnnotText,
    CmdCreateAnnotFreeText,
    CmdCreateAnnotHighlight,
    CmdCreateAnnotInk,
    CmdCreateAnnotUnderline,
    CmdCreateAnnotStrikeOut,
    CmdCreateAnnotSquiggly,
    CmdCreateAnnotSquare,
    CmdCreateAnnotCircle,
    CmdCreateAnnotLine,
    CmdCreateAnnotPolyLine,
    CmdCreateAnnotPolygon,
    CmdCreateAnnotRedact,
    CmdApplyRedactions,
    CmdCreateAnnotStamp,
    CmdCreateAnnotCaret,
    CmdCreateAnnotFileAttachment,
    CmdFindAnnotation,
};

// lower is shown first; the tool being placed comes before all
static int AnnotToolRank(MainWindow* win, int cmdId) {
    if (IsPlacingAnnotation(win) && OriginalCommandId(win->annotPlacement.cmdId) == OriginalCommandId(cmdId)) {
        return -1;
    }
    int n = dimofi(kAnnotToolPriority);
    for (int i = 0; i < n; i++) {
        if (kAnnotToolPriority[i] == cmdId) {
            return i;
        }
    }
    return n;
}

static bool IsShown(ILayout* w) {
    return w && w->GetVisibility() == Visibility::Visible;
}

static void SetShown(ILayout* w, bool shown) {
    if (w) {
        w->SetVisibility(shown ? Visibility::Visible : Visibility::Collapse);
    }
}

// a separator only between two shown tools
static void ShowAnnotSeparators(ToolbarVirt* tb) {
    int pending = -1;
    bool seenTool = false;
    for (int i = 0; i < len(tb->annotationItems); i++) {
        VirtCtrl* w = tb->annotationItems[i];
        if (!HasToolbarButtonContent(gPdfAnnotationButtons[i])) {
            SetShown(w, false);
            if (seenTool && pending < 0) {
                pending = i;
            }
            continue;
        }
        if (!IsShown(w) || (w->id == CmdSaveAnnotations && tb->grouped && gUsesDefaultToolbarLayout)) {
            continue;
        }
        if (pending >= 0) {
            SetShown(tb->annotationItems[pending], true);
            pending = -1;
        }
        seenTool = true;
    }
}

// the tools' separator: only after a shown button of their group
static bool ContentBeforeTools(ToolbarVirt* tb) {
    for (int i = std::min(tb->annotationToolsAt, len(tb->items)) - 1; i >= 0; i--) {
        VirtCtrl* w = tb->items[i];
        if (w->id == ToolbarGroupId) {
            return false;
        }
        if (w->id != 0 && IsShown(w)) {
            return true;
        }
    }
    return false;
}

// Main buttons that make room for the tools in a narrow window, first to last,
// a pair at a time. The main menu has them (ADR-013).
struct YieldPair {
    int cmdId;
    int cmdId2;
};
static const YieldPair kYieldToAnnotTools[] = {
    {CmdPrint, 0},
    {CmdRotateLeft, CmdRotateRight},
    {CmdNavigateBack, CmdNavigateForward},
    {CmdZoomFitWidthAndContinuous, CmdZoomFitPageAndSinglePage},
    {CmdZoomOut, CmdZoomIn},
};

// The grouped layout's buttons that make room, in a narrow window for the main
// row too; the page box and search stay. The sidebar toggle closes an open
// sidebar, so it goes last, after the page arrows (ADR-029)
static const YieldPair kYieldGrouped[] = {
    {CmdZoomFitPage, CmdZoomFitWidth},
    {ZoomFieldId, 0},
    {CmdShowInFolder, CmdProperties},
    {CmdPrint, 0},
    {CmdOpenFile, 0},
    {CmdToggleReadAloud, CmdPauseReadAloud},
    {PageViewMenuId, 0},
    {CmdToggleZoom, 0},
    {CmdToggleAIChat, 0},
    {CmdZoomOut, CmdZoomIn},
    {CmdGoToPrevPage, CmdGoToNextPage},
    {CmdToggleSidebar, 0},
};

// shown, or kept invisible in its place (Home, grouped layout)
static bool TakesSpace(ILayout* w) {
    return w && w->GetVisibility() != Visibility::Collapse;
}

static bool IsOverflowAction(const ToolbarYielded& item) {
    return !item.keptPlace && item.w->id != 0;
}

static void UpdateMainMore(ToolbarVirt* tb) {
    if (!tb->mainMore) {
        return;
    }
    if (tb->grouped && gUsesDefaultToolbarLayout) {
        SetShown(tb->mainMore, true);
        return;
    }
    Visibility visibility = Visibility::Collapse;
    for (const ToolbarYielded& item : tb->yieldedItems) {
        if (IsOverflowAction(item)) {
            visibility = Visibility::Visible;
            break;
        }
        if (item.w->id != 0) visibility = Visibility::Hidden;
    }
    // Keep the overflow slot when Home reserves space for the document's buttons.
    tb->mainMore->SetVisibility(visibility);
}

static void YieldToAnnotTools(ToolbarVirt* tb, VirtCtrl* w) {
    VecAppend(tb->yieldedItems, ToolbarYielded{w, w->GetVisibility() == Visibility::Hidden});
    SetShown(w, false);
}

static void RestoreYielded(ToolbarVirt* tb, int idx) {
    for (int i = idx; i < len(tb->yieldedItems); i++) {
        const ToolbarYielded& y = tb->yieldedItems[i];
        y.w->SetVisibility(y.keptPlace ? Visibility::Hidden : Visibility::Visible);
    }
    VecRemoveAtN(tb->yieldedItems, idx, len(tb->yieldedItems) - idx);
    UpdateMainMore(tb);
}

// a main separator with no button before it, or at the end of the row or of
// its group, goes too
static void TidyYieldedSeparators(ToolbarVirt* tb) {
    bool contentBefore = false;
    VirtCtrl* lastSep = nullptr;
    for (int i = 0; i < len(tb->items); i++) {
        VirtCtrl* w = tb->items[i];
        if (!TakesSpace(w)) {
            continue;
        }
        int cmdId = GetToolbarButtonInfoByIdx(i).cmdId;
        if (cmdId == ToolbarGroupId) {
            if (lastSep) {
                YieldToAnnotTools(tb, lastSep);
            }
            contentBefore = false;
            lastSep = nullptr;
            continue;
        }
        if (cmdId != 0) {
            contentBefore = true;
            lastSep = nullptr;
            continue;
        }
        if (!contentBefore) {
            YieldToAnnotTools(tb, w);
            continue;
        }
        contentBefore = false;
        lastSep = w;
    }
    if (lastSep) {
        YieldToAnnotTools(tb, lastSep);
    }
}

static bool YieldButtons(ToolbarVirt* tb, YieldPair pair) {
    bool yielded = false;
    for (int i = 0; i < len(tb->items); i++) {
        VirtCtrl* w = tb->items[i];
        int cmdId = OriginalCommandId(GetToolbarButtonInfoByIdx(i).cmdId);
        if (TakesSpace(w) && cmdId != 0 && (cmdId == pair.cmdId || cmdId == pair.cmdId2)) {
            YieldToAnnotTools(tb, w);
            yielded = true;
        }
    }
    if (yielded) {
        TidyYieldedSeparators(tb);
        UpdateMainMore(tb);
    }
    return yielded;
}

// false when none are left
static bool YieldNextMainButtons(ToolbarVirt* tb, int& next) {
    const YieldPair* pairs = tb->grouped ? kYieldGrouped : kYieldToAnnotTools;
    int n = tb->grouped ? dimofi(kYieldGrouped) : dimofi(kYieldToAnnotTools);
    while (next < n) {
        if (YieldButtons(tb, pairs[next++])) {
            return true;
        }
    }
    return false;
}

static void SetOverflowStatus(VirtCtrl* w, Str status) {
    auto* button = AsVirtIconButton(w);
    if (!button) {
        return;
    }
    button->SetSelected(len(status) > 0);
    Str label = button->id == kToolbarMoreId ? Tr("More actions") : button->tooltip;
    Str name = len(status) > 0 ? fmt("%s (%s)", label, status) : Str{};
    if (!str::Eq(name, button->UiaName())) {
        button->SetUiaName(name);
        if (button->id == kToolbarMoreId) button->SetTooltip(name ? name : label);
    }
}

static void MarkAnnotationMore(MainWindow* win, const Vec<int>& order) {
    ToolbarVirt* tb = win->toolbarVirt;
    int active = IsPlacingAnnotation(win) ? OriginalCommandId(win->annotPlacement.cmdId) : 0;
    bool unsaved = false;
    bool activeTool = false;
    for (int i : order) {
        VirtCtrl* w = tb->annotationItems[i];
        if (!IsShown(w) && w->IsEnabled()) {
            unsaved |= w->id == CmdSaveAnnotations;
            activeTool |= w->id == active;
        }
    }
    Str status;
    if (unsaved && activeTool) {
        status = Tr("active tool and unsaved changes");
    } else if (unsaved) {
        status = Tr("unsaved changes");
    } else if (activeTool) {
        status = Tr("active tool");
    }
    bool separate = IsShown(tb->annotationMore);
    if (unsaved && !separate && tb->mainMore) {
        status = fmt("%s · %s", status, SaveAnnotationsLabel(win->CurrentTab()));
    }
    SetOverflowStatus(tb->annotationMore, separate ? status : Str{});
    SetOverflowStatus(tb->mainMore, separate ? Str{} : status);
}

#if defined(SOLOKPDF_PDFIUM)
// Keep secondary actions in their menus even when the window grows.
static void FitReaderRow(ToolbarVirt* tb, int rowDx) {
    auto fits = [&]() { return tb->buttonRow->MinIntrinsicHeight(rowDx) <= tb->rowDy; };
    VirtCtrl* save = nullptr;
    VirtCtrl* brush = nullptr;
    if (tb->annotationsShown) {
        for (int i = 0; i < len(tb->annotationItems); i++) {
            auto* w = tb->annotationItems[i];
            if (w->id == CmdSaveAnnotations) {
                save = w;
                // Reserve the same slot before and after the first edit.
                w->SetVisibility(tb->annotationAvailable[i] ? Visibility::Visible : Visibility::Hidden);
            } else if (w->id && tb->annotationAvailable[i]) {
                if (w->UiaIsOn()) {
                    SetShown(w, true);
                } else if (w->id == CmdAnnotationHighlightBrush && w->IsEnabled()) {
                    brush = w;
                    SetShown(w, true);
                } else {
                    SetShown(tb->annotationMore, true);
                }
            }
        }
    }
    YieldButtons(tb, {CmdProperties, CmdCommandPalette});
    YieldButtons(tb, {PageViewMenuId, 0});
    YieldButtons(tb, {CmdZoomFitPage, CmdZoomFitWidth});
    static const YieldPair compact[] = {
        {CmdToggleReadAloud, CmdPauseReadAloud},
        {CmdOpenFile, 0},
        {ZoomFieldId, 0},
        {CmdZoomOut, CmdZoomIn},
    };
    for (auto pair : compact) {
        if (fits()) return;
        YieldButtons(tb, pair);
    }
    if (fits()) return;

    // Drop the remaining left spacer before folding the highlighter or page arrows.
    for (VirtCtrl* w : tb->items) {
        if (w->id == ToolbarGroupId) break;
        if (w->id == 0 && TakesSpace(w)) YieldToAnnotTools(tb, w);
    }
    if (fits()) return;
    if (brush) {
        SetShown(brush, false);
        SetShown(tb->annotationMore, true);
    }
    if (fits()) return;
    YieldButtons(tb, {CmdGoToPrevPage, CmdGoToNextPage});
    if (fits()) return;
    YieldButtons(tb, {CmdToggleAIChat, 0});
    if (fits()) return;
    YieldButtons(tb, {CmdToggleSidebar, 0});
    if (fits()) return;
    SetShown(tb->annotationMore, false);
    if (fits()) return;

    // Keep the Save slot stable when only one annotation button fits.
    for (auto* w : tb->annotationItems) {
        if (w != save) SetShown(w, false);
    }
    if (!fits()) SetShown(save, false);
}
#endif

static bool FitAnnotationTools(MainWindow* win, int rowDx) {
    ToolbarVirt* tb = win ? win->toolbarVirt : nullptr;
    if (!tb || !tb->buttonRow || !tb->annotationSep || !tb->annotationMore) {
        return false;
    }
    Vec<VirtCtrl*> ctrls;
    for (VirtCtrl* w : tb->items) {
        VecAppend(ctrls, w);
    }
    VecAppend(ctrls, tb->annotationSep);
    VecAppend(ctrls, tb->annotationMore);
    if (tb->mainMore) {
        VecAppend(ctrls, tb->mainMore);
    }
    for (VirtCtrl* w : tb->annotationItems) {
        VecAppend(ctrls, w);
    }
    Vec<u8> before;
    for (VirtCtrl* w : ctrls) {
        VecAppend(before, (u8)w->GetVisibility());
    }
    RestoreYielded(tb, 0);
    SetShown(tb->annotationSep, false);
    SetShown(tb->annotationMore, false);
    for (VirtCtrl* w : tb->annotationItems) {
        SetShown(w, false);
    }

    Wrap* row = tb->buttonRow;
    int nextYield = 0;
    Vec<int> order;
    for (int i = 0; i < len(tb->annotationItems); i++) {
        if (!HasToolbarButtonContent(gPdfAnnotationButtons[i]) || !tb->annotationAvailable[i]) {
            continue;
        }
        int rank = AnnotToolRank(win, gPdfAnnotationButtons[i].cmdId);
        int at = len(order);
        while (at > 0 && AnnotToolRank(win, gPdfAnnotationButtons[order[at - 1]].cmdId) > rank) {
            at--;
        }
        VecInsertAt(order, at, i);
    }

    auto showTools = [&](int from, bool shown) {
        for (int i = from; i < len(order); i++) {
            SetShown(tb->annotationItems[order[i]], shown);
        }
    };
#if defined(SOLOKPDF_PDFIUM)
    bool reader = tb->grouped && gUsesDefaultToolbarLayout;
    if (reader) FitReaderRow(tb, rowDx);
#else
    constexpr bool reader = false;
#endif
    if (!reader && tb->annotationsShown && len(order) > 0) {
        int dy = row->MinIntrinsicHeight(rowDx);
        auto fits = [&]() {
            ShowAnnotSeparators(tb);
            return row->MinIntrinsicHeight(rowDx) <= dy;
        };
        // if yielding can't make the row fit, nothing yields
        auto yieldUntilFits = [&]() {
            int from = len(tb->yieldedItems);
            int fromYield = nextYield;
            while (!fits() && YieldNextMainButtons(tb, nextYield)) {
            }
            if (fits()) {
                return true;
            }
            RestoreYielded(tb, from);
            nextYield = fromYield;
            return false;
        };
        auto addWhileFits = [&](int from) {
            for (int i = from; i < len(order); i++) {
                SetShown(tb->annotationItems[order[i]], true);
                if (!fits()) {
                    SetShown(tb->annotationItems[order[i]], false);
                }
            }
        };
        // the overflow button always stays reachable, taking a main button's
        // place if need be (ADR-013)
        auto showMore = [&]() {
            SetShown(tb->annotationMore, true);
            if (fits() || yieldUntilFits()) {
                return true;
            }
            // too narrow for even it: the menus have them (ADR-013)
            SetShown(tb->annotationSep, false);
            SetShown(tb->annotationMore, false);
            return false;
        };
        auto fillByRank = [&](int from) {
            SetShown(tb->annotationSep, ContentBeforeTools(tb));
            showTools(from, true);
            if (fits()) {
                return;
            }
            showTools(from, false);
            if (showMore()) {
                addWhileFits(from);
            }
        };

        // Reserve space for both the active tool and Save before the optional tools.
        int firstCmdId = OriginalCommandId(gPdfAnnotationButtons[order[0]].cmdId);
        bool placing = IsPlacingAnnotation(win) && OriginalCommandId(win->annotPlacement.cmdId) == firstCmdId;
        int priorityCount = placing ? 1 : 0;
        if (priorityCount < len(order) && gPdfAnnotationButtons[order[priorityCount]].cmdId == CmdSaveAnnotations) {
            priorityCount++;
        }
        fillByRank(priorityCount);
        for (int i = 0; i < priorityCount; i++) {
            SetShown(tb->annotationItems[order[i]], true);
        }
        if (priorityCount > 0 && !fits() && !yieldUntilFits()) {
            showTools(0, false);
            SetShown(tb->annotationSep, ContentBeforeTools(tb));
            if (showMore()) {
                for (int i = 0; i < priorityCount; i++) {
                    VirtCtrl* w = tb->annotationItems[order[i]];
                    SetShown(w, true);
                    if (!fits() && !yieldUntilFits()) {
                        SetShown(w, false);
                    }
                }
                addWhileFits(priorityCount);
            }
        }
        ShowAnnotSeparators(tb);
    }
    MarkAnnotationMore(win, order);

    bool changed = false;
    for (int i = 0; i < len(ctrls); i++) {
        changed |= before[i] != (u8)ctrls[i]->GetVisibility();
    }
    if (reader && changed && IsShown(tb->annotationMore)) SetAnnotMenuIcon(tb);
    return changed;
}

static void CollectAnnotActions(MainWindow* win, Vec<ToolbarHoverMenuItem>& items) {
    ToolbarVirt* tb = win->toolbarVirt;
    for (int i = 0; i < len(tb->annotationItems); i++) {
        const ToolbarButtonInfo& bi = gPdfAnnotationButtons[i];
        VirtCtrl* w = tb->annotationItems[i];
        if (!HasToolbarButtonContent(bi) || !tb->annotationAvailable[i] || IsShown(w)) {
            continue;
        }
        Str label = bi.cmdId == CmdSaveAnnotations ? SaveAnnotationsLabel(win->CurrentTab())
                                                   : trans::GetTranslation(bi.toolTip);
        VecAppend(items, {Str(bi.icon), label, bi.cmdId, w->IsEnabled(), w->UiaIsOn()});
    }
}

static void BuildAnnotMoreHoverMenu(MainWindow* win, ToolbarHoverBuildEvent* ev) {
    if (win && win->toolbarVirt) {
        Vec<ToolbarHoverMenuItem> items;
        CollectAnnotActions(win, items);
        ev->layout = NewToolbarHoverMenu(win, items);
    }
}

#if defined(SOLOKPDF_PDFIUM)
static void AddOverflowAction(HMENU menu, int cmd, Str label, bool enabled, bool checked) {
    UINT flags = (enabled ? MF_ENABLED : MF_GRAYED) | (checked ? MF_CHECKED : MF_UNCHECKED);
    AppendMenuW(menu, flags, cmd, ToWStrTemp(AppendAccelKeyToMenuStringTemp(label, cmd)).s);
}

// The narrowest row can fit just one overflow button.
static void AddAnnotationOverflow(MainWindow* win, HMENU menu) {
    ToolbarVirt* tb = win->toolbarVirt;
    if (!tb->annotationsShown || IsShown(tb->annotationMore)) {
        return;
    }
    Vec<ToolbarHoverMenuItem> items;
    CollectAnnotActions(win, items);
    if (len(items) == 0) {
        return;
    }
    HMENU tools = CreatePopupMenu();
    if (!tools) {
        return;
    }
    for (const auto& item : items) {
        if (item.cmdId == CmdSaveAnnotations && tb->grouped && gUsesDefaultToolbarLayout) {
            AddOverflowAction(menu, item.cmdId, MenuToSafeStringTemp(item.text), item.enabled, false);
            continue;
        }
        AddOverflowAction(tools, item.cmdId, item.text, item.enabled, item.isCurrent);
    }
    if (GetMenuItemCount(tools) == 0 ||
        !AppendMenuW(menu, MF_POPUP, (UINT_PTR)tools, ToWStrTemp(Tr("Annotations")).s)) {
        DestroyMenu(tools);
    }
}

static void ShowToolbarMore(MainWindow* win) {
    ToolbarVirt* tb = win->toolbarVirt;
    if (!tb || !IsShown(tb->mainMore)) {
        return;
    }
    HMENU menu = CreatePopupMenu();
    if (!menu) {
        return;
    }
    AppCommandCtx ctx = NewAppCommandCtx(win);
    for (int i = 0; i < len(tb->items); i++) {
        VirtCtrl* w = tb->items[i];
        bool yielded = false;
        for (const ToolbarYielded& item : tb->yieldedItems) {
            yielded |= item.w == w && IsOverflowAction(item);
        }
        if (!yielded) {
            continue;
        }
        if ((w->id == CmdZoomFitPage || w->id == CmdZoomFitWidth) && ToolbarShowsZoom(win) &&
            gUsesDefaultToolbarLayout) {
            continue;
        }
        const ToolbarButtonInfo& button = GetToolbarButtonInfoByIdx(i);
        Str text = button.isCustom ? button.toolTip : trans::GetTranslation(button.toolTip);
        if (w->id == ZoomFieldId) {
            AddOverflowAction(menu, CmdZoomCustom, Tr("Custom Zoom..."), win->IsDocLoaded(), false);
        } else if (w->id == PageViewMenuId) {
            Vec<ToolbarHoverMenuItem> items;
            CollectPageViewItems(win, items);
            HMENU view = CreatePopupMenu();
            if (view) {
                for (const auto& item : items) {
                    AddOverflowAction(view, item.cmdId, item.text, item.enabled, item.isCurrent);
                }
                AppendMenuW(menu, MF_POPUP | (w->IsEnabled() ? MF_ENABLED : MF_GRAYED), (UINT_PTR)view,
                            ToWStrTemp(text).s);
            }
        } else {
            Str shared = SharedCommandLabel(OriginalCommandId(w->id));
            if (shared) {
                text = WithCommandBlock(button.isCustom ? text : shared,
                                        GetCommandState(w->id, ctx, CommandSurface::Toolbar).block);
            }
            auto* b = AsVirtIconButton(w);
            AddOverflowAction(menu, w->id, text, w->IsEnabled(), b && b->isSelected);
        }
    }
    AddAnnotationOverflow(win, menu);
    if (tb->grouped && gUsesDefaultToolbarLayout && IsCmdEnabled(win, CmdOptions, &ctx)) {
        if (GetMenuItemCount(menu)) AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AddOverflowAction(menu, CmdOptions, Tr("Settings..."), true, false);
    }
    Rect button = HwndMapLtrClientRectToScreen(win->hwndToolbar, tb->mainMore->BoundsInWindow());
    TPMPARAMS placement{sizeof(placement)};
    placement.rcExclude = ToRECT(button);
    HWND frame = win->hwndFrame;
    int cmd = TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_RIGHTALIGN | TPM_VERTICAL, button.Right(), button.Bottom(),
                               frame, &placement);
    DestroyMenu(menu);
    if (cmd && IsMainWindowValidAndNotClosing(win)) {
        if (IsPlacingAnnotation(win) && OriginalCommandId(win->annotPlacement.cmdId) == cmd) {
            CancelAnnotationPlacement(win);
            return;
        }
        ToolbarPostCommand(win, cmd);
    }
}

static void OpenToolbarMore(MainWindow* win, VirtMouseEvent* ev) {
    ev->didHandle = true;
    PostForWindow(win, ShowToolbarMore, "ShowToolbarMore");
}
#endif

// (re)build the tree of virtual controls the toolbar is made of, one per button
static void BuildToolbarLayout(MainWindow* win) {
    PopulateToolbarLayout();

    ToolbarVirt* tb = win->toolbarVirt;
    VecReset(tb->items);
    VecReset(tb->annotationItems);
    VecReset(tb->annotationAvailable);
    tb->annotationsShown = false;
    tb->annotationSep = nullptr;
    tb->annotationMore = nullptr;
    tb->mainMore = nullptr;
    RestoreYielded(tb, 0);
    tb->buttonRow = nullptr;
    tb->pageLabel = nullptr;
    tb->pageLabel2 = nullptr;
    tb->pageTotal = nullptr;
    tb->chapterTotal = nullptr;
    VecReset(tb->zoomEdits);
    win->pageEdit = nullptr;
    win->chapterEdit = nullptr;

    int iconPad = DpiScale(6);
    int pageGap = DpiScale(kTextPaddingRight) + DpiScale(kButtonSpacingX);
    int labelGap = DpiScale(kCtrlLabelGapDip);
    tb->rowDy = ToolbarRowDy(tb->iconSize);
    tb->grouped = false;
    for (int i = 0; i < TotalButtonsCount(); i++) {
        tb->grouped |= GetToolbarButtonInfoByIdx(i).cmdId == ToolbarGroupId;
    }
    if (tb->grouped) {
        tb->fillDx = std::max(DpiScale(kTbFillDip), tb->iconSize + (2 * DpiScale(kTbFillPadDip)));
        tb->rowDy = tb->fillDx + DpiScale(kCtrlGapDip);
        iconPad = (tb->rowDy - tb->iconSize) / 2;
        pageGap = 0;
    }
    int cyPad = (tb->rowDy - tb->iconSize) / 2;
    auto iconPadding = [&](int pad) {
        int spaceX = tb->grouped ? tb->rowDy - tb->iconSize : 2 * pad;
#if defined(SOLOKPDF_PDFIUM)
        spaceX = std::max(spaceX, DpiScale(kReaderTargetDip) - tb->iconSize);
#endif
        int left = spaceX / 2;
        return Insets{cyPad, spaceX - left, tb->rowDy - tb->iconSize - cyPad, left};
    };
    Color fg = TbTextColor();

    auto* box = new Wrap();
    box->alignCross = CrossAxisAlign::CrossCenter;
    box->rtl = IsUIRtl();
    tb->buttonRow = box;

    // FitAnnotationTools() shows the ones that fit
    auto addAnnotationTools = [&]() {
        tb->annotationToolsAt = len(tb->items);
        tb->annotationSep = MakeToolbarSeparator(tb);
        ApplyToolbarItemColors(tb->annotationSep);
        ApplyToolbarItemShape(tb, tb->annotationSep);
        tb->annotationSep->SetVisibility(Visibility::Collapse);
        box->AddChild(tb->annotationSep);
        int annotIconPad = iconPad;
#if defined(SOLOKPDF_PDFIUM)
        if (!tb->grouped) {
            annotIconPad = DpiScale(kCtrlGapDip) / 2;
        }
#endif
        VirtCtrl* save = nullptr;
        for (int pi = 0; pi < kPdfAnnotationButtonsCount; pi++) {
            const ToolbarButtonInfo& bi = gPdfAnnotationButtons[pi];
            VirtCtrl* w = nullptr;
            if (!HasToolbarButtonContent(bi)) {
                w = MakeToolbarSeparator(tb);
            } else {
                VirtIconButton* ib = nullptr;
#if defined(SOLOKPDF_PDFIUM)
                if (IsAnnotColorCmd(bi.cmdId)) {
                    ib = new ToolbarPenButton();
                } else {
#endif
                    ib = new VirtIconButton();
#if defined(SOLOKPDF_PDFIUM)
                }
#endif
                ib->isToggle = CommandUsesPlacementMode(bi.cmdId);
                ib->padding = iconPadding(annotIconPad);
                SetToolbarIconPixmaps(ib, Str(bi.icon), tb->iconSize);
                w = ib;
            }
            ApplyToolbarItemColors(w);
            ApplyToolbarItemShape(tb, w);
            w->id = bi.cmdId;
            if (bi.toolTip) {
                w->SetTooltip(ToolbarTipTemp(bi.cmdId, bi.toolTip, true));
            }
            if (bi.cmdId != 0) {
                w->onClick = MkFunc1(OnToolbarButtonClicked, win);
                w->onRightClick = w->onClick;
            }
            w->SetVisibility(Visibility::Collapse);
            VecAppend(tb->annotationItems, w);
            VecAppend(tb->annotationAvailable, (u8)1);
            if (bi.cmdId == CmdSaveAnnotations && tb->grouped && gUsesDefaultToolbarLayout) {
                save = w;
            } else {
                box->AddChild(w);
            }
        }

        auto* more = new VirtIconButton();
        more->padding = iconPadding(annotIconPad);
        if (tb->grouped && gUsesDefaultToolbarLayout) {
            int gap = std::max(0, DpiScale(kReaderTargetDip) - tb->iconSize);
            more->padding.left = gap / 2;
            more->padding.right = gap - more->padding.left;
        }
        SetToolbarIconPixmaps(more, Str(gIconAnnotMore), tb->iconSize);
        ApplyToolbarItemColors(more);
        ApplyToolbarItemShape(tb, more);
        more->id = kAnnotMoreId;
        more->SetTooltip(Tr("Annotation Tools"));
        more->onClick = MkFunc1(OnToolbarButtonClicked, win);
        more->onRightClick = more->onClick;
        more->SetVisibility(Visibility::Collapse);
        tb->annotationMore = more;
        box->AddChild(more);
        if (save) box->AddChild(save);
    };
#if defined(SOLOKPDF_PDFIUM)
    auto addMainMore = [&]() {
        auto* more = new VirtIconButton();
        more->padding = iconPadding(iconPad);
        SetToolbarIconPixmaps(more, Str(gIconToolbarMore), tb->iconSize);
        ApplyToolbarItemColors(more);
        ApplyToolbarItemShape(tb, more);
        more->id = kToolbarMoreId;
        more->SetTooltip(Tr("More actions"));
        more->onClick = MkFunc1(OpenToolbarMore, win);
        more->onRightClick = more->onClick;
        SetShown(more, false);
        tb->mainMore = more;
        box->AddChild(more);
    };
#endif
    int groupsSeen = 0;

    int n = TotalButtonsCount();
    for (int i = 0; i < n; i++) {
        const ToolbarButtonInfo& bi = GetToolbarButtonInfoByIdx(i);
#if defined(SOLOKPDF_PDFIUM)
        if (gUsesDefaultToolbarLayout && bi.cmdId == CmdToggleAIChat && !tb->mainMore) {
            addMainMore();
        }
#endif
        VirtCtrl* w = nullptr;
        bool noTranslate = bi.isCustom;
        if (bi.cmdId == ZoomFieldId) {
            auto* field = new ToolbarZoomField();
            field->Create(win, tb->platformFont);
            field->uiaRole = VirtUiaRole::None;
#if defined(SOLOKPDF_PDFIUM)
            if (gUsesDefaultToolbarLayout) {
                field->uiaRole = VirtUiaRole::Button;
                SetToolbarIconPixmaps(field, Str(gIconChevronDown), tb->iconSize);
                ApplyToolbarItemShape(tb, field);
                field->SetTooltip(Tr("Zoom levels"));
                field->onClick = MkFunc1(OnToolbarButtonClicked, win);
                field->onRightClick = field->onClick;
            }
#endif
            if (field->edit.hwnd) VecAppend(tb->zoomEdits, &field->edit);
            VecAppend(tb->items, (VirtCtrl*)field);
            box->AddChild(field);
            continue;
        }
        if (bi.cmdId == PageInfoId) {
            auto* label = new VirtText(Tr("Page:"), tb->platformFont);
            label->isRtl = box->rtl;
            label->SetColor(kColText, fg);
            label->padding = {0, pageGap, 0, labelGap};
            label->id = PageInfoId;
            tb->pageLabel = label;
            box->AddChild(label);

            // chapter box: [chapterEdit] / N, hidden unless HasChapters()
            Edit* chapterEdit = ToolbarCreateLocationEdit(win, tb->platformFont);
            chapterEdit->SetVisibility(Visibility::Collapse);
            win->chapterEdit = chapterEdit;
            HwndSetUiaName(chapterEdit->hwnd, Tr("Chapter"));
            box->AddChild(chapterEdit);

            auto* chapterTotal = new VirtText(StrL(" "), tb->platformFont);
            chapterTotal->isRtl = box->rtl;
            chapterTotal->SetColor(kColText, fg);
            chapterTotal->padding = {0, labelGap, 0, pageGap};
            chapterTotal->id = PageInfoId;
            chapterTotal->SetVisibility(Visibility::Collapse);
            tb->chapterTotal = chapterTotal;
            box->AddChild(chapterTotal);

            // second "Page:" label, shown before pageEdit only for HasChapters() docs
            auto* label2 = new VirtText(Tr("Page:"), tb->platformFont);
            label2->isRtl = box->rtl;
            label2->SetColor(kColText, fg);
            label2->padding = {0, pageGap, 0, labelGap};
            label2->id = PageInfoId;
            label2->SetVisibility(Visibility::Collapse);
            tb->pageLabel2 = label2;
            box->AddChild(label2);

            Edit* pageEdit = ToolbarCreateLocationEdit(win, tb->platformFont);
            win->pageEdit = pageEdit;
            HwndSetUiaName(pageEdit->hwnd, Tr("Page"));
            box->AddChild(pageEdit);

            auto* total = new VirtText(StrL(" "), tb->platformFont);
            total->isRtl = box->rtl;
            total->SetColor(kColText, fg);
            total->padding = {0, labelGap, 0, pageGap};
            total->id = PageInfoId;
            tb->pageTotal = total;
            box->AddChild(total);
            VecAppend(tb->items, label);
            continue;
        }
        if (bi.cmdId == ToolbarGroupId) {
            // the annotation tools end the center group
            if (++groupsSeen == 2) {
                addAnnotationTools();
            }
            w = MakeToolbarGroupGap(tb);
            w->id = ToolbarGroupId;
            VecAppend(tb->items, w);
            box->AddChild(w, 1);
            continue;
        }
        if (bi.cmdId == 0 || !HasToolbarButtonContent(bi)) {
            w = MakeToolbarSeparator(tb);
        } else if (bi.isText) {
            auto* b = new VirtButton(noTranslate ? bi.toolTip : trans::GetTranslation(bi.toolTip), tb->platformFont);
            b->isRtl = box->rtl;
            b->textPadding = {cyPad, iconPad, cyPad, iconPad};
            w = b;
        } else {
            auto* ib = new VirtIconButton();
            ib->padding = iconPadding(iconPad);
            ib->hasDropdown = (bi.cmdId == CmdToggleReadAloud);
            SetToolbarIconPixmaps(ib, bi.svgIcon ? bi.svgIcon : Str(bi.icon), tb->iconSize);
            w = ib;
        }
        ApplyToolbarItemColors(w);
        ApplyToolbarItemShape(tb, w);
        w->id = bi.cmdId;
        if (bi.toolTip) {
            bool translate = !noTranslate && !bi.isText;
            w->SetTooltip(ToolbarTipTemp(bi.cmdId, bi.toolTip, translate));
        }
        if (bi.cmdId != 0 && bi.cmdId != PageInfoId) {
            w->onClick = MkFunc1(OnToolbarButtonClicked, win);
            w->onRightClick = w->onClick;
        }
        VecAppend(tb->items, w);
        box->AddChild(w);
    }

    if (groupsSeen < 2) {
        addAnnotationTools();
    }
#if defined(SOLOKPDF_PDFIUM)
    if (!tb->mainMore) addMainMore();
#endif
    SetToolbarHoverDropdown(win, kAnnotMoreId, MkFunc1(BuildAnnotMoreHoverMenu, win));

    SetToolbarHoverDropdown(win, CmdSaveAnnotations, MkFunc1(BuildSaveHoverMenu, win));
#if defined(SOLOKPDF_PDFIUM)
    SetToolbarHoverDropdown(win, PageViewMenuId, MkFunc1(BuildPageViewHoverMenu, win));
    if (gUsesDefaultToolbarLayout) {
        SetToolbarHoverDropdown(win, ZoomFieldId, MkFunc1(BuildZoomHoverMenu, win), CmdZoomIn);
    }
#endif
    // one strip for the two of them, so it doesn't jump when the mouse crosses
    // from one to the other
    SetToolbarHoverDropdown(win, CmdZoomIn, MkFunc1(BuildZoomHoverMenu, win), CmdZoomIn);
    SetToolbarHoverDropdown(win, CmdZoomOut, MkFunc1(BuildZoomHoverMenu, win), CmdZoomIn);
    // no shared group: each of them shows the color it is set to
    for (int cmdId : kAnnotColorCmds) {
        SetToolbarHoverDropdown(win, cmdId, MkFunc1(BuildAnnotColorsHoverMenu, win));
    }

    auto* root = new VBox();
    root->alignCross = CrossAxisAlign::Stretch;
    int padX = DpiScale(kToolbarRowPadX);
    root->AddChild(new Padding(box, Insets{0, padX, 0, padX}));
    tb->host->SetLayout(root);
}

static void PaintToolbarBackground(MainWindow*, VirtHostPaintEvent* ev) {
    Color bg = TbBgColor();
    ev->gfx->FillRect(ev->clientRect, bg);
#if defined(SOLOKPDF_PDFIUM)
    Rect edge = ev->clientRect;
    if (!str::EqI(gSettings->toolbarPosition, StrL("bottom"))) {
        edge.y = edge.Bottom() - 1;
    }
    edge.dy = 1;
    Color divider = ThemeUsesHighContrastColors() ? ThemeEdgeColor() : ThemeHoverColorOn(bg);
    ev->gfx->FillRect(edge, divider);
#endif
}

static const WStr kToolbarHostClass = WStrL(L"SUMATRA_VIRT_TOOLBAR");

void CreateToolbar(MainWindow* win) {
    if (win->frameDpi > 0) {
        DpiSet(win->frameDpi, win->frameDpi);
    }
    int iconSize = ToolbarIconSize();
    int yPad = DpiScale(2);

    VirtHost::CreateArgs args;
    args.parent = win->hwndFrame;
    args.className = kToolbarHostClass;
    args.initialSize = {100, ToolbarRowDy(iconSize)};
    args.bgColor = TbBgColor();
    args.isRtl = IsUIRtl();
    args.visible = true;
    // the old Win32 toolbar did not take the keyboard focus; a generic child
    // would, and then accelerators (Ctrl+W, …) never reached the frame
    args.noActivate = true;
    // in overlay mode the canvas is a lower-Z sibling and would otherwise
    // paint over the floating toolbar
    args.clipSiblings = true;
    args.userData = win;

    VirtHost* host = VirtHost::Create(args);
    if (!host) {
        return;
    }
    host->onPaintBackground = MkFunc1(PaintToolbarBackground, win);
    host->onTimer = MkFunc1(OnToolbarTimer, win);
    host->onMouseMove = MkFunc1(OnToolbarMouseMove, win);
    host->onMouseLeave = MkFunc0(OnToolbarMouseLeave, win);
    ToolbarSetNativeHooks(win, host);

    auto* tb = new ToolbarVirt();
    tb->host = host;
    tb->iconSize = iconSize;
    int newSize = GetAppFontSize();
    int maxFontSize = iconSize - (yPad * 2) - 2;
    if (newSize > maxFontSize) {
        newSize = maxFontSize;
    }
    tb->platformFont = GetUserGuiFont(UiFontName({}), newSize);
    win->toolbarVirt = tb;
    win->hwndToolbar = host->native;
    WatchWindowTheme(host->native, MkFunc0(UpdateToolbarAfterThemeChange, win));
    host->SetFont(tb->platformFont);

    BuildToolbarLayout(win);

    DocController* ctrl = win->ctrl;
    UpdateToolbarPageText(win, ctrl ? ctrl->PageCount() : -1);
    if (ctrl && win->pageEdit) {
        if (ShowChapterUi(ctrl)) {
            Location cur = ctrl->CurrentLocation();
            win->pageEdit->SetText(fmt("%d", cur.page));
            if (win->chapterEdit) {
                win->chapterEdit->SetText(fmt("%d", cur.chapter));
            }
        } else {
            TempStr label = ctrl->GetPageLabeTemp(ctrl->CurrentPageNo());
            win->pageEdit->SetText(label);
        }
        EditSetNumbersOnly(win->pageEdit, !ctrl->HasPageLabels());
    }
    UpdateToolbarFindText(win);
    ToolbarUpdateStateForWindow(win, true);
    UpdateToolbarState(win);
}

void DestroyToolbar(MainWindow* win) {
    ToolbarVirt* tb = win->toolbarVirt;
    if (!tb) {
        win->hwndToolbar = nullptr;
        return;
    }
    HideToolbarHoverDropdown(win);
    win->pageEdit = nullptr;
    win->chapterEdit = nullptr;
    win->toolbarVirt = nullptr;
    win->hwndToolbar = nullptr;
    delete tb->host;
    delete tb;
}

void ReCreateToolbar(MainWindow* win) {
    DestroyToolbar(win);
    CreateToolbar(win);
}

// What the toolbar still needs Win32 for, now that VirtHost owns its window:
// the colors of the native page-number edit, dragging the frame by an empty
// part of the toolbar, eating the click that dismissed a drop-down menu, and
// reaching the frame and canvas windows (which are not VirtHosts yet).

//--- the frame and the canvas are still plain HWNDs

// canvas rectangle in frame-client coordinates
Rect ToolbarCanvasRectInFrame(MainWindow* win) {
    Rect rc = HwndWindowRect(win->hwndCanvas);
    Point tl = HwndScreenToClient(win->hwndFrame, rc.TL());
    return {tl, rc.Size()};
}

// a screen point in frame-client coordinates
Point ToolbarScreenToFrame(MainWindow* win, Point pt) {
    return HwndScreenToClient(win->hwndFrame, pt);
}

// repaint what the overlay toolbar was covering after it hides
void ToolbarRepaintUncovered(MainWindow* win, Rect rInFrame) {
    HwndInvalidate(win->hwndCanvas);
    HwndInvalidateRect(win->hwndFrame, rInFrame, false);
}

void ToolbarFocusFrame(MainWindow* win) {
    HwndSetFocus(win->hwndFrame);
}

bool ToolbarFrameIsVisible(MainWindow* win) {
    return HwndIsVisible(win->hwndFrame);
}

void ToolbarPostCommand(MainWindow* win, int cmdId) {
    LPARAM commandPoint = 0;
    if (cmdId >= CmdCreateAnnotFirst && cmdId <= CmdCreateAnnotLast && !CommandUsesPlacementMode(cmdId)) {
        Rect canvas = HwndClientRect(win->hwndCanvas);
        Point pt{canvas.dx / 2, canvas.dy / 2};
        commandPoint = MAKELPARAM(pt.x, pt.y);
    }
    HwndPostCommand(win->hwndFrame, cmdId, commandPoint);
}

static int ToolbarRowDx(int dx) {
    return std::max(dx - 2 * DpiScale(kToolbarRowPadX), 1);
}

// Fits the annotation tools too: they never add a row.
int ToolbarDyForWidth(MainWindow* win, int dx) {
    ToolbarVirt* tb = win ? win->toolbarVirt : nullptr;
    if (!tb || !tb->buttonRow || dx <= 0) {
        return tb ? tb->rowDy : 0;
    }
    int rowDx = ToolbarRowDx(dx);
    // A tab switch can restore buttons without a WM_SIZE to position them.
    if (FitAnnotationTools(win, rowDx) && tb->host->ClientRect().dx == dx) {
        tb->host->Relayout();
    }
    if (tb->grouped) {
        // one row: Home and a document make room the same way
        return std::max(tb->buttonRow->MinIntrinsicHeight(rowDx), tb->rowDy);
    }

    // Home hides the document's buttons but keeps their rows, so switching
    // between Home and a document doesn't move anything (ADR-027)
    Vec<ILayout*> shown;
    for (int idx : tb->homeHidden) {
        VirtCtrl* w = ToolbarItemAt(win, idx);
        if (w && w->id == PageInfoId) {
            VecAppend(shown, (ILayout*)tb->pageLabel);
            VecAppend(shown, (ILayout*)win->pageEdit);
            VecAppend(shown, (ILayout*)tb->pageTotal);
        } else if (w) {
            VecAppend(shown, (ILayout*)w);
        }
    }
    for (ILayout* w : shown) {
        SetShown(w, true);
    }
    int dy = tb->buttonRow->MinIntrinsicHeight(rowDx);
    for (ILayout* w : shown) {
        SetShown(w, false);
    }
    return std::max(dy, tb->rowDy);
}

void ToolbarSetHeight(MainWindow* win, int dy) {
    HWND hwnd = win ? win->hwndToolbar : nullptr;
    if (!hwnd || dy <= 0) {
        return;
    }
    Rect r = ChildPosWithinParent(hwnd);
    if (r.dy == dy) {
        return;
    }
    SetWindowPos(hwnd, nullptr, 0, 0, r.dx, dy, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

//--- the native page-number edit

// Enter in either the page or chapter edit navigates; chaptered docs read
// both boxes and go by Location, single-chapter docs keep the page-label path
static void OnLocationEditChar(MainWindow* win, Edit::CharEvent* ev) {
    if (!win || !win->IsDocLoaded()) {
        return;
    }
    switch ((Key)ev->c) {
        case Key::Enter: {
            DocController* ctrl = win->ctrl;
            if (ShowChapterUi(ctrl)) {
                int chapter = win->chapterEdit ? ParseInt(win->chapterEdit->GetTextTemp()) : 1;
                int page = win->pageEdit ? ParseInt(win->pageEdit->GetTextTemp()) : 1;
                Location loc = ctrl->ClampLocation({chapter, page});
                ctrl->GoToLocation(loc, true);
            } else if (win->pageEdit) {
                TempStr s = win->pageEdit->GetTextTemp();
                int newPageNo = ctrl->GetPageByLabel(s);
                if (!ctrl->ValidPageNo(newPageNo)) {
                    ev->didHandle = true;
                    return;
                }
                ctrl->GoToPage(newPageNo, true);
            }
            HwndSetFocus(win->hwndFrame);
            // the overlay toolbar was kept up by the focus; now that
            // it's gone, let it hide again
            UpdateOverlayToolbarForMouse(win);
            ev->didHandle = true;
            return;
        }
        case Key::Escape:
            HwndSetFocus(win->hwndFrame);
            UpdateOverlayToolbarForMouse(win);
            ev->didHandle = true;
            return;
        case Key::Tab:
            AdvanceFocus(win);
            ev->didHandle = true;
            return;
        default:
            return;
    }
}

static Edit* ToolbarCreateLocationEdit(MainWindow* win, PlatformFont* font) {
    Edit::CreateArgs args;
    args.parent = win->hwndToolbar;
    args.font = font;
    args.isRtl = IsUIRtl();
    args.ctrlSurface = CtrlSurface::Chrome;
    args.numbersOnly = true;
    args.alignRight = true;
    args.selectAllOnFocus = true;
    // keeps the digits on the same line as "Page:" and "/ N"
    args.centerTextVert = true;
    auto* e = new Edit();
    e->Create(args);
    // the toolbar tree arranges itself right-to-left (HBox.rtl), so its bounds
    // are offsets from the physical left; don't let the RTL host mirror them
    e->mapRtlX = true;
    // #5949: fixed width, or the box would resize to every page label while
    // scrolling a document with named pages, shifting the icons next to it.
    // ideal == max pins GetIdealSize() to this width
    e->SetIdealWidthChars(6);
    e->SetMaxWidthChars(6);
    e->onChar = MkFunc1(OnLocationEditChar, win);
    return e;
}

void ToolbarZoomField::Create(MainWindow* window, PlatformFont* font) {
    win = window;
    id = ZoomFieldId;
    Edit::CreateArgs args;
    args.parent = win->hwndToolbar;
    args.font = font;
    args.ctrlSurface = CtrlSurface::Chrome;
    args.alignRight = true;
    args.selectAllOnFocus = true;
    args.centerTextVert = true;
    if (!edit.Create(args)) return;
    edit.mapRtlX = true;
    edit.SetIdealWidthChars(7);
    edit.SetMaxWidthChars(7);
    edit.onChar = MkMethod1<ToolbarZoomField, Edit::CharEvent*, &ToolbarZoomField::OnChar>(this);
    edit.onKillFocus = MkFunc0(UpdateToolbarZoomText, win);
    HwndSetUiaName(edit.hwnd, Tr("Zoom"));
}

void ToolbarZoomField::OnChar(Edit::CharEvent* ev) {
    Key key = (Key)ev->c;
    if (key != Key::Enter && key != Key::Escape && key != Key::Tab) return;
    ev->didHandle = true;
    if (key == Key::Tab) {
        AdvanceFocus(win);
        return;
    }
    if (key == Key::Enter && win->IsDocLoaded()) {
        Str text = edit.GetTextTemp();
        str::TrimWsBoth(text);
        str::TrimSuffix(text, StrL("%"));
        str::TrimWsBoth(text);
        float zoom = 0;
        if (str::IsNull(str::Parse(text, "%f%$", &zoom)) || !isfinite(zoom) || zoom <= 0) {
            EditSelectAll(&edit);
            return;
        }
        SmartZoom(win, limitValue(zoom, kZoomMin, kZoomMax), nullptr, true);
    }
    ToolbarFocusFrame(win);
    UpdateToolbarZoomText(win);
    UpdateOverlayToolbarForMouse(win);
}

// no document: the find edit does nothing, so don't offer a text cursor
void ToolbarUpdateFindEditCursor(MainWindow* win) {
    LPWSTR cursorId = win->IsDocLoaded() ? nullptr : IDC_ARROW;
    if (win->findEdit) {
        win->findEdit->SetCursorId(cursorId);
    }
}

//--- the messages VirtHost doesn't model

// the native edit control asks its parent what colors to draw itself in
static bool OnCtlColor(MainWindow* win, VirtHostNativeMsg* ev) {
    LRESULT reflected = TryReflectMessages(win->hwndToolbar, ev->msg, ev->wp, ev->lp);
    if (reflected) {
        ev->res = reflected;
        return true;
    }
    if (ev->msg == WM_COMMAND) {
        return false;
    }
    HDC hdc = (HDC)ev->wp;
    SetTextColor(hdc, TbTextColor());
    SetBkColor(hdc, ThemeChromeColor());
    ev->res = (LRESULT)win->brChromeBgColor;
    return true;
}

// with the tabs in the title bar the toolbar is part of the caption, so
// dragging an empty part of it moves the window and a double click maximizes it
static bool OnCaptionDrag(MainWindow* win, VirtHostNativeMsg* ev) {
    HWND hwnd = win->hwndToolbar;
    Point pt = {GET_X_LPARAM(ev->lp), GET_Y_LPARAM(ev->lp)};
    HWND childAtPoint = HwndChildFromPoint(hwnd, pt);
    bool overChild = childAtPoint && childAtPoint != hwnd;
    // layout bounds are physical-left; WM_LBUTTONDOWN x is mirrored on RTL
    Point hitPt = pt;
    UnmirrorRtl(hwnd, hitPt);
    VirtCtrl* hit = ToolbarItemFromPoint(win, hitPt);
    if (overChild || (hit && hit->id != 0 && hit->id != PageInfoId)) {
        return false;
    }
    HWND hwndFrame = GetAncestor(hwnd, GA_ROOT);
    if (ev->msg == WM_LBUTTONDBLCLK) {
        WPARAM cmd = IsZoomed(hwndFrame) ? SC_RESTORE : SC_MAXIMIZE;
        PostMessageW(hwndFrame, WM_SYSCOMMAND, cmd, 0);
    } else {
        ReleaseCapture();
        SendMessageW(hwndFrame, WM_NCLBUTTONDOWN, HTCAPTION, 0);
    }
    ev->res = 0;
    return true;
}

#ifdef SOLOKPDF_PDFIUM
enum ToolbarMenuAction {
    kTbMenuPinned = 1,
    kTbMenuOverlay,
    kTbMenuHidden,
    kTbMenuTop,
    kTbMenuBottom,
    kTbMenuSize,
    kTbMenuButtons,
};

static MenuDef toolbarMenu[] = {
    {TrN("Pin Toolbar"), kTbMenuPinned},
    {TrN("Overlay Toolbar"), kTbMenuOverlay},
    {TrN("Hide Toolbar"), kTbMenuHidden},
    {StrL(kMenuSeparator)},
    {TrN("Place Toolbar at Top"), kTbMenuTop},
    {TrN("Place Toolbar at Bottom"), kTbMenuBottom},
    {StrL(kMenuSeparator)},
    {TrN("Toolbar Size..."), kTbMenuSize},
    {TrN("Configure Toolbar Buttons..."), kTbMenuButtons},
    {},
};

static bool ToolbarContextMenu(MainWindow* win, Point pt) {
    if (!HasPermission(Perm::SavePreferences)) return false;
    HWND hwnd = win->hwndToolbar;
    Point client = HwndScreenToClient(hwnd, pt);
    if (!HwndClientRect(hwnd).Contains(client)) return false;
    HWND child = HwndChildFromPoint(hwnd, client);
    UnmirrorRtl(hwnd, client);
    VirtCtrl* hit = ToolbarItemFromPoint(win, client);
    if ((child && child != hwnd) || (hit && hit->id != 0)) return false;

    HMENU popup = BuildMenuFromDef(toolbarMenu, CreatePopupMenu(), nullptr);
    int mode = ToolbarModeFromPrefs();
    int checked = mode == kToolbarOverlay ? kTbMenuOverlay : mode == kToolbarHide ? kTbMenuHidden : kTbMenuPinned;
    CheckMenuRadioItem(popup, kTbMenuPinned, kTbMenuHidden, checked, MF_BYCOMMAND);
    bool bottom = str::EqI(gSettings->toolbarPosition, StrL("bottom"));
    CheckMenuRadioItem(popup, kTbMenuTop, kTbMenuBottom, bottom ? kTbMenuBottom : kTbMenuTop, MF_BYCOMMAND);
    int cmd = TrackPopupMenu(popup, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, win->hwndFrame, nullptr);
    DestroyMenu(popup);
    if (!IsMainWindowValidAndNotClosing(win)) return true;

    switch (cmd) {
        case kTbMenuPinned:
        case kTbMenuOverlay:
        case kTbMenuHidden: {
            Str value = cmd == kTbMenuPinned ? StrL("show") : cmd == kTbMenuOverlay ? StrL("overlay") : StrL("hide");
            SetSettingsValueFromStr(StrL("Toolbar"), value);
            break;
        }
        case kTbMenuTop:
        case kTbMenuBottom:
            SetSettingsValueFromStr(StrL("ToolbarPosition"), cmd == kTbMenuTop ? StrL("top") : StrL("bottom"));
            break;
        case kTbMenuSize:
            RunCommandPalette(win, StrL("=ToolbarSize"), 0);
            break;
        case kTbMenuButtons:
            ShowToolbarSettings(win);
            break;
    }
    return true;
}
#endif

static void OnToolbarNativeMsg(MainWindow* win, VirtHostNativeMsg* ev) {
    switch (ev->msg) {
#ifdef SOLOKPDF_PDFIUM
        case WM_CONTEXTMENU:
            ev->didHandle = ToolbarContextMenu(win, {GET_X_LPARAM(ev->lp), GET_Y_LPARAM(ev->lp)});
            return;
#endif
        case WM_COMMAND:
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORSTATIC:
            ev->didHandle = OnCtlColor(win, ev);
            return;
        case WM_LBUTTONDOWN:
        case WM_LBUTTONDBLCLK:
            if (win->tabsInTitlebar) {
                ev->didHandle = OnCaptionDrag(win, ev);
            }
            return;
    }
}

void ToolbarSetNativeHooks(MainWindow* win, VirtHost* host) {
    host->onNativeMsg = MkFunc1(OnToolbarNativeMsg, win);
}
