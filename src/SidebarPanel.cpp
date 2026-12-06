/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

#include "base/Base.h"
#include "base/Win.h"
#include "base/GuessFileType.h"
#include "gui/Dpi.h"

#include "gui/UIModels.h"
#include "gui/Layout.h"
#include "gui/win/WinGui.h"
#include "gui/PlatformFont.h"
#include "gui/Gfx.h"
#include "gui/GuiColors.h"
#include "gui/VirtCtrl.h"

#include "Settings.h"
#include "AppSettings.h"
#include "DisplayMode.h"
#include "DocController.h"
#include "EngineBase.h"
#include "EngineAll.h"
#include "DisplayModel.h"
#include "SumatraPDF.h"
#include "MainWindow.h"
#include "AIChatTypes.h"
#include "WindowTab.h"
#include "Translations.h"
#include "Theme.h"
#include "SvgIcons.h"
#include "Favorites.h"
#include "Commands.h"
#include "PageThumbnails.h"
#include "TableOfContents.h"
#include "SignatureUI.h"
#include "LayersUI.h"
#include "SidebarPanel.h"

constexpr int kViewIconDx = 16;
#if defined(SOLOKPDF_PDFIUM)
// icon tabs with room around the icon and soft corners, as Obsidian's (ADR-029)
constexpr int kViewIconPad = 6;
// the highlight's corners: a diameter, as FillRoundedRect takes it
constexpr int kViewIconRound = 8;
#else
constexpr int kViewIconPad = 3;
#endif

static const char* ViewIcon(SidebarView v) {
    switch (v) {
        case SidebarView::Bookmarks:
            return gIconSidebarBookmarks;
        case SidebarView::Thumbnails:
            return gIconHomeThumbnails;
        case SidebarView::Signatures:
            return gIconSidebarSignatures;
        case SidebarView::Layers:
            return gIconSidebarLayers;
        default:
            return gIconSidebarFavorites;
    }
}

static Str ViewName(SidebarView v) {
    switch (v) {
        case SidebarView::Bookmarks:
            return Tr("Bookmarks");
        case SidebarView::Thumbnails:
            return Tr("Thumbnails");
        case SidebarView::Signatures:
            return Tr("Signatures");
        case SidebarView::Layers:
            return Tr("Layers");
        default:
            return Tr("Favorites");
    }
}

// the window's controls for a view, and the layout that stacks them
static ILayout* ViewLayout(MainWindow* win, SidebarView v) {
    switch (v) {
        case SidebarView::Bookmarks:
            return win->tocViewLayout;
        case SidebarView::Thumbnails:
            return win->pageThumbs;
        case SidebarView::Signatures:
            return SignaturesView(win);
        case SidebarView::Layers:
            return LayersView(win);
        default:
            return win->favViewLayout;
    }
}

// views about the current document only: shown only for documents that have them
static bool IsDocumentOnlyView(SidebarView v) {
    return v == SidebarView::Signatures || v == SidebarView::Layers;
}

// the virtual control a document-only view shows, if p hosts one
static VirtCtrl* HostedDocumentView(SidebarPanel* p) {
    MainWindow* win = p->win;
    VirtCtrl* views[] = {SignaturesView(win), LayersView(win)};
    for (VirtCtrl* c : views) {
        if (c && p->hosted == c) {
            return c;
        }
    }
    return nullptr;
}

static int ViewControls(MainWindow* win, SidebarView v, ControlBase* out[2]) {
    switch (v) {
        case SidebarView::Bookmarks:
            out[0] = win->tocFilterEdit;
            out[1] = win->tocTreeView;
            return 2;
        case SidebarView::Favorites:
            out[0] = win->favFilterEdit;
            out[1] = win->favTreeView;
            return 2;
        default:
            return 0;
    }
}

bool IsSidebarViewAvailable(MainWindow* win, SidebarView v) {
    switch (v) {
        case SidebarView::Bookmarks:
            return win->IsDocLoaded() && win->ctrl && win->ctrl->HasToc();
        case SidebarView::Thumbnails:
            return CanShowThumbnails(win->CurrentTab());
        case SidebarView::Signatures:
            return TabHasSignatures(win->CurrentTab());
        case SidebarView::Layers:
            return TabHasLayers(win->CurrentTab());
        default:
            return !gPluginMode && CanAccessDisk();
    }
}

// the sidebar panel, if it is to show v
SidebarPanel* SidebarPanelShowing(MainWindow* win, SidebarView v) {
    SidebarPanel* p = win->sidebarPanel;
    bool shown = win->uiState.sidebarVisible && SidePanelGivingWay(win) != SidePanel::Sidebar;
    if (p && shown && p->view == v) {
        return p;
    }
    return nullptr;
}

bool IsSidebarViewShown(MainWindow* win, SidebarView v) {
    return SidebarPanelShowing(win, v) != nullptr;
}

// the view of the bottom panel that settings saved with stacked panels
// (ADR-027) showed in every document, taken at startup
static SidebarView gLegacyView = SidebarView::Favorites;
static bool gHasLegacyView = false;

// Settings saved with stacked panels load as one panel: the bottom panel's
// view shows in documents of this session whose own view is hidden. The
// stacked state is not written again.
void TakeLegacySidebarSettings() {
    gHasLegacyView = gSettings->showFavorites;
    gLegacyView = SidebarViewFromStr(gSettings->sidebarBottomView, SidebarView::Favorites);
    gSettings->showFavorites = false;
    str::FreePtr(&gSettings->sidebarBottomView);
    gSettings->showSidebarMiddle = false;
    gSettings->tocDy = 0;
    gSettings->sidebarMiddleDy = 0;
}

// a document whose own view is hidden, or can't show, shows the legacy view
// instead; returns whether the sidebar is to show
bool UseLegacySidebarView(MainWindow* win, WindowTab* tab, bool showToc) {
    if (!gHasLegacyView) {
        return showToc;
    }
    SidebarView own = tab->sidebarView;
    bool pending = own == SidebarView::Bookmarks && EngineMupdfHeadingTocPending(tab->GetEngine());
    if (showToc && (pending || IsSidebarViewAvailable(win, own))) {
        return true;
    }
    tab->sidebarView = gLegacyView;
    return true;
}

static bool RequestedVisible(MainWindow* win) {
    WindowTab* tab = win->CurrentTab();
    if (!tab) {
        return win->homeSidebarVisible;
    }
    return win->windowMode == WindowMode::Presentation ? tab->showTocPresentation : tab->showToc;
}

// shows the panel again as it is to be for the current tab
void ApplySidebarPanels(MainWindow* win) {
    SetTocVisibility(win, RequestedVisible(win));
}

// the panel shows v instead of its view, or shows v if it was closed. Home
// without a tab shows only Favorites
void ShowSidebarView(MainWindow* win, SidebarView v) {
    WindowTab* tab = win->CurrentTab();
    bool homeView = tab || v == SidebarView::Favorites;
    if (!homeView || !IsSidebarViewAvailable(win, v)) {
        return;
    }
    SidebarPanel* p = win->sidebarPanel;
    if (!SidebarPanelShowing(win, v)) {
        // AI Chat gives way to it in a narrow frame
        win->uiState.sidePanelLast = SidePanel::Sidebar;
        if (tab) {
            tab->sidebarView = v;
        }
        SetTocVisibility(win, true, SidebarResizeFrame::Adjust);
        ScheduleUiUpdate(win, kUiRelayout | kUiNoToolbars | kUiSidebarDirty);
    }
    FocusSidebarPanel(p);
}

void HideSidebarView(MainWindow* win, SidebarView v) {
    if (SidebarPanelShowing(win, v)) {
        SetTocVisibility(win, false, SidebarResizeFrame::Adjust);
    }
}

bool IsSidebarShown(MainWindow* win) {
    return win->uiState.sidebarVisible && SidePanelGivingWay(win) != SidePanel::Sidebar;
}

// Toggle Sidebar: hides the panel, or shows it with the view it had, else the
// first one the document has
void ToggleSidebar(MainWindow* win) {
    if (IsSidebarShown(win)) {
        SetTocVisibility(win, false, SidebarResizeFrame::Adjust);
        return;
    }
    WindowTab* tab = win->CurrentTab();
    SidebarView v = tab ? tab->sidebarView : SidebarView::Favorites;
    for (int i = 0; i < kSidebarViewCount && !IsSidebarViewAvailable(win, v); i++) {
        v = (SidebarView)i;
    }
    ShowSidebarView(win, v);
}

static void OnViewClick(SidebarPanel* p, SidebarView v) {
    MainWindow* win = p->win;
    WindowTab* tab = win->CurrentTab();
    if (!tab || !IsSidebarViewAvailable(win, v)) {
        return;
    }
    // the shown view's tab focuses it, as the other tabs do theirs
    if (p->view == v) {
        FocusSidebarPanel(p);
        return;
    }
    tab->sidebarView = v;
    SetTocVisibility(win, RequestedVisible(win));
    FocusSidebarPanel(p);
}

static void OnBookmarksClick(SidebarPanel* p, VirtMouseEvent*) {
    OnViewClick(p, SidebarView::Bookmarks);
}

static void OnThumbnailsClick(SidebarPanel* p, VirtMouseEvent*) {
    OnViewClick(p, SidebarView::Thumbnails);
}

static void OnFavoritesClick(SidebarPanel* p, VirtMouseEvent*) {
    OnViewClick(p, SidebarView::Favorites);
}

static void OnSignaturesClick(SidebarPanel* p, VirtMouseEvent*) {
    OnViewClick(p, SidebarView::Signatures);
}

static void OnLayersClick(SidebarPanel* p, VirtMouseEvent*) {
    OnViewClick(p, SidebarView::Layers);
}

// ✕: hides the sidebar; on the Favorites tab, closes the tab
static void OnCloseClick(SidebarPanel* p, VirtMouseEvent*) {
    MainWindow* win = p->win;
    if (p->kind == SidebarPanelKind::FavoritesTab) {
        if (WindowTab* favTab = FindFavoritesTab(win)) {
            CloseTab(favTab, false);
        }
        return;
    }
    SetTocVisibility(win, false, SidebarResizeFrame::Adjust);
}

enum SidebarMenuItem {
    kSidebarFirstView = 10,
    kSidebarClose = kSidebarFirstView + kSidebarViewCount,
    kSidebarThumbnailsFallback,
    kSidebarResetLayers,
};

static void AppendSidebarSettings(SidebarPanel* p, HMENU menu) {
    if (p->view == SidebarView::Bookmarks) {
        AppendTocSettings(menu);
    }
    if (p->view == SidebarView::Layers) {
        AppendResetLayersItem(p->win, menu, kSidebarResetLayers);
    }
    if (!HasPermission(Perm::SavePreferences)) {
        return;
    }
    if (p->kind != SidebarPanelKind::FavoritesTab) {
        MenuAppendString(menu, Tr("Auto-hide Sidebar"), CmdToggleSidebarAutoHide);
        MenuSetChecked(menu, CmdToggleSidebarAutoHide, gSettings->sidebarAutoHide);
    }
    if (p->view == SidebarView::Thumbnails) {
        Str label = str::Eq(trans::GetCurrentLangCode(), StrL("ja")) ? StrL("目次がない文書でサムネイルを表示")
                                                                     : Tr("Show Thumbnails Without Bookmarks");
        MenuAppendString(menu, label, kSidebarThumbnailsFallback);
        MenuSetChecked(menu, kSidebarThumbnailsFallback, gSettings->showThumbnailsIfNoToc);
    }
    if (p->view == SidebarView::Favorites) {
        MenuAppendString(menu, Tr("Sort By Name"), CmdToggleFavoritesSort);
        MenuSetChecked(menu, CmdToggleFavoritesSort, gSettings->sortFavoritesByName);
    }
    Str scrollbar = str::Eq(trans::GetCurrentLangCode(), StrL("ja")) ? StrL("アプリ全体のスクロールバーを変更…")
                                                                     : Tr("Change Scrollbars (App-wide)...");
    MenuAppendString(menu, scrollbar, CmdChangeScrollbar);
}

static void ShowSidebarHeaderMenu(SidebarPanel* p, Point screen) {
    MainWindow* win = p->win;
    HWND hwnd = p->hwnd;
    HWND frame = win->hwndFrame;
    WindowTab* tab = win->CurrentTab();
    u64 loadId = tab ? tab->documentLoadId : 0;
    SidebarView view = p->view;
    HMENU menu = CreatePopupMenu();
    if (!menu) {
        return;
    }
    if (p->kind != SidebarPanelKind::FavoritesTab) {
        for (int i = 0; i < kSidebarViewCount; i++) {
            SidebarView v = (SidebarView)i;
            if (IsSidebarViewAvailable(win, v)) {
                int id = kSidebarFirstView + i;
                MenuAppendString(menu, ViewName(v), id);
                MenuSetChecked(menu, id, v == view);
            }
        }
        if (GetMenuItemCount(menu) > 0) {
            AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        }
    }
    MenuAppendString(menu, Tr("Close"), kSidebarClose);
    int settingsStart = GetMenuItemCount(menu);
    AppendSidebarSettings(p, menu);
    if (GetMenuItemCount(menu) > settingsStart) {
        InsertMenuW(menu, settingsStart, MF_BYPOSITION | MF_SEPARATOR, 0, nullptr);
    }
    int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, screen.x, screen.y, 0, frame, nullptr);
    DestroyMenu(menu);
    // A tab switch or reload can replace the panel's contents during the popup.
    if (!cmd || !IsMainWindowValidAndNotClosing(win) || win->hwndFrame != frame || win->CurrentTab() != tab ||
        (tab && tab->documentLoadId != loadId) || !IsWindowVisible(hwnd) || p->view != view) {
        return;
    }
    if (cmd >= kSidebarFirstView && cmd < kSidebarClose) {
        OnViewClick(p, (SidebarView)(cmd - kSidebarFirstView));
    } else if (cmd == kSidebarClose) {
        OnCloseClick(p, nullptr);
    } else if (HandleTocSetting(cmd)) {
        return;
    } else if (cmd == kSidebarThumbnailsFallback) {
        ToggleSettingsBool(&gSettings->showThumbnailsIfNoToc);
    } else if (cmd == kSidebarResetLayers) {
        ResetLayerVisibility(win);
    } else {
        SendMessageW(frame, WM_COMMAND, cmd, 0);
    }
}

Point SidebarListMenuPos(VirtListBox* list, int row) {
    Rect rc = list->ItemRect(row);
    Point anchor = rc.IsEmpty() ? list->OriginInWindow() : Point{rc.x, rc.Bottom()};
    return HwndClientToScreen(list->root->hwnd, anchor);
}

// where the keyboard goes in the panel: its tree, or the panel for thumbnails
HWND SidebarPanelFocusHwnd(SidebarPanel* p) {
    MainWindow* win = p->win;
    switch (p->view) {
        case SidebarView::Bookmarks:
            return win->tocTreeView->FocusHwnd();
        case SidebarView::Favorites:
            return win->favTreeView->FocusHwnd();
        default:
            return p->hwnd;
    }
}

bool SidebarPanelHasFocus(SidebarPanel* p) {
    HWND focus = GetFocus();
    return p && focus && (focus == p->hwnd || IsChild(p->hwnd, focus));
}

// the panel's HWND shows only on the next relayout (see SetSidebarVisibility),
// so whether it's to show comes from uiState
void FocusSidebarPanel(SidebarPanel* p) {
    if (!p) {
        return;
    }
    MainWindow* win = p->win;
    bool shown = p->kind == SidebarPanelKind::FavoritesTab;
    shown |= p == win->sidebarPanel && win->uiState.sidebarVisible;
    if (!shown) {
        return;
    }
    HwndSetFocus(SidebarPanelFocusHwnd(p));
    if (p->view == SidebarView::Thumbnails && p->root) {
        p->root->SetFocus(p->win->pageThumbs);
    }
    if (p->view == SidebarView::Signatures && p->root) {
        p->root->SetFocus(SignaturesView(win));
    }
    if (p->view == SidebarView::Layers && p->root) {
        p->root->SetFocus(LayersView(win));
    }
}

void LayoutSidebarPanel(SidebarPanel* p) {
    if (!p || !p->layout) {
        return;
    }
    Rect rc = HwndClientRect(p->hwnd);
    if (rc.IsEmpty()) {
        return;
    }
    bool firstLayout = p->layout->lastBounds.IsEmpty();
    if (p->layout->lastBounds.dx != rc.dx || p->layout->lastBounds.dy != rc.dy) {
        LayoutTreeToSize(p->hwnd, p->layout, {rc.dx, rc.dy}, &p->root);
        // a new layout drops the root's focus: the focused thumbnails keep it
        bool thumbsFocused = p->hosted && p->hosted == p->win->pageThumbs && GetFocus() == p->hwnd;
        if (thumbsFocused && p->root) {
            p->root->SetFocus(p->win->pageThumbs);
        }
    }
    if (firstLayout && p->view == SidebarView::Bookmarks) {
        RefreshTocTreeIfNeeded(p->win);
    }
}

// after the view changed: lay out again, and let a hidden panel's virtual
// controls go (a view that moved on must not be painted or hit-tested here)
void RelayoutSidebarPanel(SidebarPanel* p) {
    if (!p || !p->layout) {
        return;
    }
    p->layout->lastBounds = {};
    Rect rc = HwndClientRect(p->hwnd);
    if (rc.IsEmpty()) {
        RefreshVirtTops(p->hwnd, p->layout, {}, &p->root);
        return;
    }
    LayoutSidebarPanel(p);
}

static bool PanelHostsThumbnails(SidebarPanel* p) {
    return p->hosted && p->hosted == p->win->pageThumbs;
}

static bool IsSidebarPanelHwnd(MainWindow* win, HWND hwnd) {
    SidebarPanel* panels[] = {win->sidebarPanel, win->favoritesTabPanel};
    for (SidebarPanel* p : panels) {
        if (p && p->hwnd == hwnd) {
            return true;
        }
    }
    return false;
}

static LRESULT CALLBACK WndProcSidebarPanel(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR /*subclassId*/,
                                            DWORD_PTR data) {
    SidebarPanel* p = (SidebarPanel*)data;
    MainWindow* win = p->win;

    // a tree view keeps notifying the panel it was created in after it moved
    // to the other one, which TryReflectMessages() ignores (not its parent)
    if (msg == WM_NOTIFY) {
        HWND from = ((NMHDR*)lp)->hwndFrom;
        ControlBase* ctrl = ControlFromHwnd(from);
        bool moved = ctrl && GetParent(from) != hwnd;
        if (moved && IsSidebarPanelHwnd(win, GetParent(from))) {
            return ctrl->DispatchNotifyReflect(wp, lp);
        }
    }

    LRESULT res = TryReflectMessages(hwnd, msg, wp, lp);
    if (res) {
        return res;
    }

    // the focus ring shows while the thumbnails have the keyboard
    bool thumbs = PanelHostsThumbnails(p);
    if ((msg == WM_SETFOCUS || msg == WM_KILLFOCUS) && p->root && thumbs) {
        p->root->SetFocus(msg == WM_SETFOCUS ? win->pageThumbs : nullptr);
        // a click that brought the focus hides the ring again in its mouse down
        if (msg == WM_SETFOCUS) {
            win->pageThumbs->ShowFocusRing(true);
        }
    }
    VirtCtrl* docView = HostedDocumentView(p);
    if ((msg == WM_SETFOCUS || msg == WM_KILLFOCUS) && p->root && docView) {
        p->root->SetFocus(msg == WM_SETFOCUS ? docView : nullptr);
    }
    // the root may have forgotten the control, which then keeps its focus ring
    if (msg == WM_KILLFOCUS && docView) {
        docView->SetFlag(vwfFocused, false);
        docView->Invalidate();
    }

    // with the thumbnails focused, every key they don't take goes to the canvas,
    // as if it had the focus (Tab included: it moves the focus on)
    bool isKey = msg == WM_KEYDOWN || msg == WM_CHAR;
    bool thumbsKey = msg == WM_KEYDOWN && ThumbnailsTakeKey(win, hwnd, wp);
    if (isKey && thumbs && !thumbsKey) {
        SendMessageW(win->hwndFrame, msg, wp, lp);
        return 0;
    }

    if (msg == WM_CONTEXTMENU && (HWND)wp == hwnd) {
        Rect header = p->layout->children[0].layout->lastBounds;
        Point pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        if (lp == -1) {
            if (thumbs) {
                win->pageThumbs->ShowSelectedMenu();
            } else if (docView && p->view == SidebarView::Signatures) {
                ShowSelectedSignatureMenu(win);
            } else if (docView && p->view == SidebarView::Layers) {
                ShowSelectedLayersMenu(win);
            } else {
                ShowSidebarHeaderMenu(p, HwndClientToScreen(hwnd, {header.x, header.Bottom()}));
            }
            return 0;
        }
        if (header.Contains(HwndScreenToClient(hwnd, pt))) {
            ShowSidebarHeaderMenu(p, pt);
            return 0;
        }
    }

    // the header and the thumbnails are virtual controls, so this window paints
    // them and hands them their input
    if (VirtHostOnMessage(hwnd, p->root, msg, wp, lp, res, ThemeChromeColor())) {
        return res;
    }

    if (msg == WM_SIZE) {
        LayoutSidebarPanel(p);
    }
    // DefWindowProc() passes an unhandled wheel on to the frame, which scrolls
    // the document
    if (msg == WM_MOUSEWHEEL || msg == WM_MOUSEHWHEEL) {
        return 0;
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
}

// room around a view's search field and tree (DIP): the field reads as a
// field, not a band across the sidebar, and rows don't touch its edges
constexpr int kItemPadX = 6;

ILayout* PadSidebarItem(ILayout* item, HWND parent) {
    int dpi = DpiGetForHwnd(parent);
    int dx = DpiScaleByDpi(dpi, kItemPadX);
    int dy = DpiScaleByDpi(dpi, kSidebarPadY);
    return new Padding(item, Insets{dy, dx, dy, dx});
}

ILayout* PadSidebarTree(ILayout* item, HWND parent) {
    int dpi = DpiGetForHwnd(parent);
    int dx = DpiScaleByDpi(dpi, kItemPadX);
    int dy = DpiScaleByDpi(dpi, kSidebarPadY);
    return new Padding(item, Insets{dy, dx, 0, dx});
}

static void UpdateViewIcons(SidebarPanel* p, int dpi) {
    int sz = RoundUp(DpiScaleByDpi(dpi, kViewIconDx), 4);
    int pad = DpiScaleByDpi(dpi, kViewIconPad);
    for (int i = 0; i < kSidebarViewCount; i++) {
        VirtIconButton* b = p->viewBtns[i];
        SidebarView v = (SidebarView)i;
        Str svg = Str(ViewIcon(v));
        b->pixmap = GetCachedPixmapForSvg(svg, sz, sz);
#if defined(SOLOKPDF_PDFIUM)
        // muted at rest, in the text color when hovered (ADR-029)
        b->pixmap = GetCachedPixmapForSvg(svg, sz, sz, ThemeMutedTextOn(ThemeChromeColor()));
        b->pixmapHover = GetCachedPixmapForSvg(svg, sz, sz, ThemeWindowTextColor());
        b->highlightRadius = DpiScaleByDpi(dpi, kViewIconRound);
#endif
        b->pixmapDisabled = GetCachedPixmapForSvg(svg, sz, sz, ThemeWindowTextDisabledColor());
        Color selBg = ThemeSelectionBg(ThemeChromeColor());
        b->pixmapSelected =
            GetCachedPixmapForSvg(svg, sz, sz, ThemeSelectionText(selBg, ThemeWindowTextColor()), selBg);
        b->padding = Insets{pad, pad, pad, pad};
        b->isSelected = p->view == v && p->hosted;
        b->SetColor(kColIconBtnBgHover, ThemeHoverColorOn(ThemeChromeColor()));
        b->SetColor(kColIconBtnBgSelected, selBg);
        b->SetIsEnabled(IsSidebarViewAvailable(p->win, v));
        if (IsDocumentOnlyView(v)) {
            // only where it can be shown: other documents have no use for it
            b->SetIsVisible(p->kind == SidebarPanelKind::Sidebar && IsSidebarViewAvailable(p->win, v));
        }
        b->Invalidate();
    }
}

SidebarPanel* CreateSidebarPanel(MainWindow* win, SidebarPanelKind kind) {
    auto* p = new SidebarPanel();
    p->win = win;
    p->kind = kind;
    if (kind == SidebarPanelKind::FavoritesTab) {
        p->view = SidebarView::Favorites;
    }

    HMODULE hmod = GetModuleHandle(nullptr);
    DWORD style = WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS;
    int dx = gSettings->sidebarDx;
    p->hwnd = CreateWindowExW(0, WC_STATIC, L"", style, 0, 0, dx, 0, win->hwndFrame, nullptr, hmod, nullptr);

    // [B][T][F] ... [x]; the Favorites tab has only the ✕
    auto* header = new HBox();
    header->alignMain = MainAxisAlign::MainStart;
    header->alignCross = CrossAxisAlign::CrossCenter;
    using ClickFn = void (*)(SidebarPanel*, VirtMouseEvent*);
    const ClickFn onClick[] = {OnBookmarksClick, OnThumbnailsClick, OnFavoritesClick, OnSignaturesClick, OnLayersClick};
    static_assert(dimof(onClick) == kSidebarViewCount);
    for (int i = 0; i < kSidebarViewCount; i++) {
        auto* b = new VirtIconButton();
        b->onClick = MkFunc1(onClick[i], p);
        b->SetIsVisible(kind != SidebarPanelKind::FavoritesTab);
        p->viewBtns[i] = b;
        header->AddChild(b);
    }
    header->AddChild(new Spacer(0, 0), 1);
    p->closeBtn = new VirtCloseButton();
    p->closeBtn->onClick = MkFunc1(OnCloseClick, p);
    header->AddChild(p->closeBtn);

    p->noView = new Spacer(0, 0);
    p->layout = new VBox();
    p->layout->alignMain = MainAxisAlign::MainStart;
    p->layout->alignCross = CrossAxisAlign::Stretch;
    p->layout->AddChild(header);
    p->layout->AddChild(p->noView, 1);

    p->subclassId = NextSubclassId();
    if (!SetWindowSubclass(p->hwnd, WndProcSidebarPanel, p->subclassId, (DWORD_PTR)p)) {
        // can fail under low memory / desktop heap exhaustion, so don't assert
        logf("CreateSidebarPanel: SetWindowSubclass() failed, err: %d\n", (int)GetLastError());
        p->subclassId = 0;
    }
    ApplyCloseButtonDpi(p->closeBtn, DpiGetForHwnd(p->hwnd));
    UpdateViewIcons(p, DpiGetForHwnd(p->hwnd));
    return p;
}

// the view's layout goes back to the window: the panel doesn't own it
void DeleteSidebarPanel(SidebarPanel* p) {
    if (!p) {
        return;
    }
    if (p->subclassId != 0) {
        RemoveWindowSubclass(p->hwnd, WndProcSidebarPanel, p->subclassId);
    }
    p->layout->children[1].layout = p->noView;
    delete p->layout;
    delete p->root;
    delete p;
}

static void HostView(SidebarPanel* p, ILayout* view) {
    p->hosted = view;
    p->layout->children[1].layout = view ? view : p->noView;
}

// shows a view's native controls in host, or hides them
static void PlaceViewControls(MainWindow* win, SidebarView v, SidebarPanel* host) {
    ControlBase* ctrls[2];
    int n = ViewControls(win, v, ctrls);
    for (int i = 0; i < n; i++) {
        HWND hwnd = ctrls[i]->hwnd;
        if (host && GetParent(hwnd) != host->hwnd) {
            SetParent(hwnd, host->hwnd);
        }
        // SetIsVisible() only flips WS_VISIBLE, which Windows doesn't act on
        // until the window moves: ShowWindow() first, it's a no-op after
        ShowWindow(hwnd, host ? SW_SHOW : SW_HIDE);
        ctrls[i]->SetIsVisible(host != nullptr);
    }
}

// Puts each view in the panel that shows it: the sidebar, or the Favorites
// tab's while that's the current tab. The others are hidden
void AttachSidebarViews(MainWindow* win) {
    SidebarPanel* side = win->sidebarPanel;
    SidebarPanel* favTab = win->favoritesTabPanel;
    if (!side || !favTab) {
        return;
    }
    bool favTabActive = win->CurrentTab() && win->CurrentTab()->IsFavoritesTab();
    SidebarPanel* hostOf[kSidebarViewCount]{};
    if (favTabActive) {
        hostOf[(int)SidebarView::Favorites] = favTab;
    }
    if (!hostOf[(int)side->view]) {
        hostOf[(int)side->view] = side;
    }
    SidebarPanel* panels[] = {side, favTab};
    for (SidebarPanel* p : panels) {
        ILayout* view = nullptr;
        if (hostOf[(int)p->view] == p) {
            view = ViewLayout(win, p->view);
        }
        HostView(p, view);
    }
    for (int i = 0; i < kSidebarViewCount; i++) {
        PlaceViewControls(win, (SidebarView)i, hostOf[i]);
    }
    PageThumbnailsCtrl* thumbs = win->pageThumbs;
    thumbs->SetIsVisible(hostOf[(int)SidebarView::Thumbnails] != nullptr);
    if (!SidebarPanelHasFocus(hostOf[(int)SidebarView::Thumbnails])) {
        // a panel's root forgets its focus when its controls change, the
        // control's flag stays: that would leave the focus ring on
        thumbs->SetFlag(vwfFocused, false);
    }
    UpdateSidebarThumbnails(win);
    if (win->signaturesCtrl) {
        SignaturesView(win)->SetIsVisible(hostOf[(int)SidebarView::Signatures] != nullptr);
        if (!SidebarPanelHasFocus(hostOf[(int)SidebarView::Signatures])) {
            SignaturesView(win)->SetFlag(vwfFocused, false);
        }
        UpdateSignaturesCtrl(win);
    }
    if (win->layersCtrl) {
        LayersView(win)->SetIsVisible(hostOf[(int)SidebarView::Layers] != nullptr);
        if (!SidebarPanelHasFocus(hostOf[(int)SidebarView::Layers])) {
            LayersView(win)->SetFlag(vwfFocused, false);
        }
        UpdateLayersCtrl(win);
    }
    for (SidebarPanel* p : panels) {
        UpdateViewIcons(p, DpiGetForHwnd(p->hwnd));
        RelayoutSidebarPanel(p);
    }
}

void UpdateSidebarPanelsText(MainWindow* win) {
    SidebarPanel* panels[] = {win->sidebarPanel, win->favoritesTabPanel};
    for (SidebarPanel* p : panels) {
        if (!p) {
            continue;
        }
        for (int i = 0; i < kSidebarViewCount; i++) {
            p->viewBtns[i]->SetTooltip(ViewName((SidebarView)i));
        }
    }
}

void UpdateSidebarPanelsIcons(MainWindow* win) {
    SidebarPanel* panels[] = {win->sidebarPanel, win->favoritesTabPanel};
    for (SidebarPanel* p : panels) {
        if (p) {
            UpdateViewIcons(p, DpiGetForHwnd(p->hwnd));
        }
    }
}

void UpdateSidebarPanelsDpi(MainWindow* win, int dpi) {
    SidebarPanel* panels[] = {win->sidebarPanel, win->favoritesTabPanel};
    for (SidebarPanel* p : panels) {
        if (!p) {
            continue;
        }
        ApplyCloseButtonDpi(p->closeBtn, dpi);
        UpdateViewIcons(p, dpi);
        // force a layout even if the panel's size in pixels is unchanged
        p->layout->lastBounds = {};
    }
}
