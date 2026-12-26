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
#include "gui/win/ChromeCtrl.h"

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
#include "DarkMode.h"
#include "Notifications.h"
#include "SvgIcons.h"
#include "Favorites.h"
#include "Commands.h"
#include "Accelerators.h"
#include "PageThumbnails.h"
#include "TableOfContents.h"
#include "SignatureUI.h"
#include "LayersUI.h"
#include "AnnotFilterToolbar.h"
#include "DocumentProperties.h"
#include "FindBar.h"
#include "FindWindow.h"
#include "SidebarPanel.h"

static const char* ViewIcon(SidebarView v) {
    switch (v) {
        case SidebarView::Bookmarks:
            return gIconSidebarOutline;
        case SidebarView::Thumbnails:
            return gIconHomeThumbnails;
        case SidebarView::Signatures:
            return gIconSidebarSignatures;
        case SidebarView::Layers:
            return gIconSidebarLayers;
        case SidebarView::Annotations:
            return gIconSidebarAnnotations;
        default:
            return gIconSidebarFavorites;
    }
}

static Str ViewName(SidebarView v) {
    switch (v) {
        case SidebarView::Bookmarks:
            return Tr("Outline");
        case SidebarView::Thumbnails:
            return Tr("Thumbnails");
        case SidebarView::Signatures:
            return Tr("Signatures");
        case SidebarView::Layers:
            return Tr("Layers");
        case SidebarView::Annotations:
            return Tr("Annotations");
        default:
            return Tr("Favorites");
    }
}

static int ViewCommand(SidebarView v) {
    switch (v) {
        case SidebarView::Bookmarks:
            return CmdToggleBookmarks;
        case SidebarView::Thumbnails:
            return CmdToggleThumbnails;
        case SidebarView::Annotations:
            return CmdFindAnnotation;
        case SidebarView::Signatures:
            return CmdShowSignatures;
        case SidebarView::Layers:
            return CmdToggleLayers;
        default:
            return CmdFavoriteToggle;
    }
}

static void SetViewTooltip(VirtIconButton* button, Str name, int cmd) {
    button->SetUiaName(name);
    button->SetTooltip(CommandTipTemp(name, cmd));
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
        case SidebarView::Annotations:
            return AnnotsViewLayout(win);
        default:
            return win->favViewLayout;
    }
}

// the header's order; the enum's is that of the saved names
static const SidebarView kViewOrder[] = {
    SidebarView::Bookmarks, SidebarView::Thumbnails, SidebarView::Annotations,
    SidebarView::Favorites, SidebarView::Signatures, SidebarView::Layers,
};
static_assert(dimof(kViewOrder) == kSidebarViewCount);

// views about the current document only: shown only for documents that have them
static bool IsDocumentOnlyView(SidebarView v) {
    return v == SidebarView::Signatures || v == SidebarView::Layers || v == SidebarView::Annotations;
}

static bool PanelHostsAnnots(SidebarPanel* p) {
    return p->hosted && p->hosted == AnnotsViewLayout(p->win);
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
            return win->IsDocLoaded() && win->ctrl &&
                   (win->ctrl->HasToc() || EngineMupdfHeadingTocPending(win->CurrentTab()->GetEngine()));
        case SidebarView::Thumbnails:
            return CanShowThumbnails(win->CurrentTab());
        case SidebarView::Signatures:
            return TabHasSignatures(win->CurrentTab());
        case SidebarView::Layers:
            return TabHasLayers(win->CurrentTab());
        case SidebarView::Annotations:
            return AnnotsViewAvailable(win->CurrentTab());
        default:
            return !gPluginMode && CanAccessDisk();
    }
}

SidebarPanel* SidebarPanelShowing(MainWindow* win, SidebarView v) {
    SidebarPanel* p = win->sidebarPanel;
    if (p && win->uiState.sidebarVisible && p->view == v && !PropertiesDockVisible(win) && !FindDockVisible(win)) {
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

void ApplySidebarPanels(MainWindow* win) {
    SetTocVisibility(win, RequestedVisible(win));
}

bool PropertiesDockVisible(MainWindow* win) {
    if (!win->sidebarPanel || !win->sidebarPanel->propertiesDocked || !win->ctrl || win->InPresentation() ||
        FindDockVisible(win)) {
        return false;
    }
    WindowTab* tab = win->CurrentTab();
    return tab && tab->ctrl == win->ctrl;
}

HWND FindDockHwnd(MainWindow* win) {
    auto* p = win->sidebarPanel;
    return p && p->findSlot ? p->findSlot->hwnd : nullptr;
}

bool FindDockVisible(MainWindow* win) {
    return FindDockHwnd(win) && win->IsDocLoaded() && !win->InPresentation();
}

void SetSidebarFind(MainWindow* win, HWND hwnd) {
    auto* p = win->sidebarPanel;
    if (!p->findSlot) {
        p->findSlot = new HwndSlot();
    }
    p->findSlot->hwnd = hwnd;
    SetTocVisibility(win, RequestedVisible(win), SidebarResizeFrame::Adjust);
}

bool ShowPropertiesDock(MainWindow* win) {
    auto* p = win->sidebarPanel;
    if (!p || !win->IsDocLoaded() || win->InPresentation()) {
        return false;
    }
    if (!p->propertiesEdit) {
        Edit::CreateArgs args;
        args.parent = p->hwnd;
        args.isMultiLine = true;
        args.isRtl = IsUIRtl();
        args.font = GetDefaultGuiFont();
        auto* edit = new Edit();
        if (!edit->Create(args)) {
            delete edit;
            return false;
        }
        SendMessageW(edit->hwnd, EM_SETREADONLY, TRUE, 0);
        HwndSetUiaName(edit->hwnd, Tr("Document Properties"));
        p->propertiesEdit = edit;
        p->propertiesLayout = PadSidebarTree(edit, p->hwnd);
    }
    if (FindDockVisible(win)) {
        HideFindBar(win);
    }
    p->propertiesDocked = true;
    SetTocVisibility(win, RequestedVisible(win), SidebarResizeFrame::Adjust);
    FocusSidebarPanel(p);
    return true;
}

bool ClosePropertiesDock(MainWindow* win) {
    auto* p = win->sidebarPanel;
    if (!p || !p->propertiesDocked) {
        return false;
    }
    bool hadFocus = SidebarPanelHasFocus(p);
    p->propertiesDocked = false;
    SetTocVisibility(win, RequestedVisible(win), SidebarResizeFrame::Adjust);
    if (hadFocus) {
        HwndSetFocus(win->hwndFrame);
    }
    return true;
}

#if defined(SOLOKPDF_PDFIUM)
static Str UnavailableViewReason(MainWindow* win, SidebarView v) {
    if (v == SidebarView::Favorites) {
        return Tr("Favorites are unavailable with the current permissions");
    }
    if (!win->IsDocLoaded()) {
        return Tr("Open a document first");
    }
    switch (v) {
        case SidebarView::Bookmarks:
            return Tr("This document has no outline");
        case SidebarView::Signatures:
            return Tr("This document has no signatures");
        case SidebarView::Layers:
            return Tr("This document has no layers");
        case SidebarView::Annotations:
            return Tr("Annotation tools are unavailable for this document");
        default:
            return Tr("Thumbnails are unavailable for this document");
    }
}
#endif

// Home without a tab shows only Favorites
void ShowSidebarView(MainWindow* win, SidebarView v) {
    WindowTab* tab = win->CurrentTab();
    bool homeView = tab || v == SidebarView::Favorites;
    if (!homeView || !IsSidebarViewAvailable(win, v)) {
#if defined(SOLOKPDF_PDFIUM)
        ShowWarningNotification(win, UnavailableViewReason(win, v), kNotifDefaultTimeOut);
#endif
        return;
    }
    SidebarPanel* p = win->sidebarPanel;
    if (!SidebarPanelShowing(win, v)) {
        if (FindDockVisible(win)) {
            HideFindBar(win);
        }
        p->propertiesDocked = false;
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
    return win->uiState.sidebarVisible;
}

void ToggleSidebar(MainWindow* win) {
    if (FindDockVisible(win)) {
        HideFindBar(win);
        return;
    }
    if (PropertiesDockVisible(win) && ClosePropertiesDock(win)) {
        return;
    }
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
    if (PropertiesDockVisible(win) || FindDockVisible(win)) {
        ShowSidebarView(win, v);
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

static void OnAnnotationsClick(SidebarPanel* p, VirtMouseEvent*) {
    OnViewClick(p, SidebarView::Annotations);
}

static bool ShowsSearchBtn(SidebarPanel* p) {
    MainWindow* win = p->win;
    if (!p->hosted || p->hosted != ViewLayout(win, p->view)) return false;
    return p->view == SidebarView::Favorites || p->view == SidebarView::Annotations ||
           (p->view == SidebarView::Bookmarks && win->tocLoaded);
}

static void UpdateSearchTooltip(SidebarPanel* p) {
    if (p->view == SidebarView::Annotations) {
        Str label = str::Eq(trans::GetCurrentLangCode(), StrL("ja")) ? StrL("注釈を検索") : Tr("Search annotations");
        SetViewTooltip(p->searchBtn, label, CmdFindAnnotation);
        return;
    }
    bool favorites = p->view == SidebarView::Favorites;
    SetViewTooltip(p->searchBtn, favorites ? Tr("Search Favorites") : Tr("Search Outline"),
                   favorites ? 0 : CmdToggleOutlineSearch);
}

static void SetSearchShown(MainWindow* win, SidebarView view, Visibility visibility) {
    bool favorites = view == SidebarView::Favorites;
    Edit* edit = favorites ? win->favFilterEdit : win->tocFilterEdit;
    ILayout* row = favorites ? win->favFilterRow : win->tocFilterRow;
    TreeView* tree = favorites ? win->favTreeView : win->tocTreeView;
    if (!edit || !row || !tree) {
        return;
    }
    bool& shown = favorites ? win->favSearchShown : win->tocSearchShown;
    bool show = visibility == Visibility::Visible;
    bool hasText = len(edit->GetTextTemp()) > 0;
    if (shown == show && (show || !hasText)) {
        return;
    }
    if (!show && hasText) {
        edit->SetText(StrL(""));
    }
    shown = show;
    row->SetVisibility(visibility);
    bool visible = show && tree->IsVisible();
    ShowWindow(edit->hwnd, visible ? SW_SHOW : SW_HIDE);
    edit->SetIsVisible(visible);
    UpdateSidebarPanelsIcons(win);
    auto* host =
        favorites && win->favoritesTabPanel->hosted == win->favViewLayout ? win->favoritesTabPanel : win->sidebarPanel;
    RelayoutSidebarPanel(host);
}

void SetTocSearchShown(MainWindow* win, bool show) {
    SetSearchShown(win, SidebarView::Bookmarks, show ? Visibility::Visible : Visibility::Collapse);
}

void SetFavSearchShown(MainWindow* win, Visibility visibility) {
    SetSearchShown(win, SidebarView::Favorites, visibility);
}

void ToggleFavoritesSearch(MainWindow* win) {
    auto* host = win->favoritesTabPanel;
    if (host->hosted != win->favViewLayout) host = SidebarPanelShowing(win, SidebarView::Favorites);
    if (!host) return;
    if (win->favSearchShown) {
        SetFavSearchShown(win, Visibility::Collapse);
        FocusSidebarPanel(host);
        return;
    }
    SetFavSearchShown(win, Visibility::Visible);
    EditSetFocus(win->favFilterEdit);
}

static void ShowOutlineSearch(MainWindow* win) {
    if (!win->tocLoaded || !SidebarPanelShowing(win, SidebarView::Bookmarks)) {
        return;
    }
    SetTocSearchShown(win, true);
    EditSetFocus(win->tocFilterEdit);
}

// posted after the sidebar shows the Outline: another app or window that took the focus keeps it
static void PostedShowOutlineSearch(MainWindow* win) {
    if (!win->tocLoaded || !SidebarPanelShowing(win, SidebarView::Bookmarks)) {
        return;
    }
    SetTocSearchShown(win, true);
    HWND edit = win->tocFilterEdit->hwnd;
    if (!HwndMoveFocus(win->hwndFrame, edit)) {
        HwndMoveFocus(nullptr, edit);
    }
}

// CmdToggleOutlineSearch: the Outline with its search field focused, or the field
// hidden and its filter cleared
void ToggleOutlineSearch(MainWindow* win) {
    if (!win->tocFilterEdit || !win->sidebarPanel) {
        return;
    }
    if (win->tocSearchShown && SidebarPanelShowing(win, SidebarView::Bookmarks)) {
        SetTocSearchShown(win, false);
        FocusSidebarPanel(win->sidebarPanel);
        return;
    }
    if (SidebarPanelShowing(win, SidebarView::Bookmarks)) {
        ShowOutlineSearch(win);
        return;
    }
    // the sidebar shows the Outline at its next update, which would hide a search shown now
    ShowSidebarView(win, SidebarView::Bookmarks);
    PostForWindow(win, PostedShowOutlineSearch, "ShowOutlineSearch");
}

static void OnSearchClick(SidebarPanel* p, VirtMouseEvent*) {
    if (p->view == SidebarView::Annotations) {
        ToggleAnnotsSearch(p->win);
        return;
    }
    if (p->view == SidebarView::Favorites) {
        ToggleFavoritesSearch(p->win);
        return;
    }
    HwndSendCommand(p->win->hwndFrame, CmdToggleOutlineSearch);
}

enum SidebarMenuItem {
    kSidebarFirstView = 10,
    kSidebarThumbnailsFallback = kSidebarFirstView + kSidebarViewCount,
    kSidebarResetLayers,
    kSidebarCompactCards,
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
                                                                     : Tr("Show Thumbnails Without Outline");
        MenuAppendString(menu, label, kSidebarThumbnailsFallback);
        MenuSetChecked(menu, kSidebarThumbnailsFallback, gSettings->showThumbnailsIfNoToc);
    }
    if (PanelHostsAnnots(p)) {
        Str label = str::Eq(trans::GetCurrentLangCode(), StrL("ja")) ? StrL("注釈カードをコンパクトに表示")
                                                                     : Tr("Compact Annotation Cards");
        MenuAppendString(menu, label, kSidebarCompactCards);
        MenuSetChecked(menu, kSidebarCompactCards, gSettings->compactAnnotationCards);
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
        for (SidebarView v : kViewOrder) {
            if (IsSidebarViewAvailable(win, v)) {
                int id = kSidebarFirstView + (int)v;
                MenuAppendString(menu, ViewName(v), id);
                MenuSetChecked(menu, id, v == view && !PropertiesDockVisible(win) && !FindDockVisible(win));
            }
        }
    }
    int settingsStart = GetMenuItemCount(menu);
    AppendSidebarSettings(p, menu);
    if (settingsStart > 0 && GetMenuItemCount(menu) > settingsStart) {
        InsertMenuW(menu, settingsStart, MF_BYPOSITION | MF_SEPARATOR, 0, nullptr);
    }
    if (GetMenuItemCount(menu) == 0) {
        DestroyMenu(menu);
        return;
    }
    int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, screen.x, screen.y, 0, frame, nullptr);
    DestroyMenu(menu);
    // A tab switch or reload can replace the panel's contents during the popup.
    if (!cmd || !IsMainWindowValidAndNotClosing(win) || win->hwndFrame != frame || win->CurrentTab() != tab ||
        (tab && tab->documentLoadId != loadId) || !IsWindowVisible(hwnd) || p->view != view) {
        return;
    }
    if (cmd >= kSidebarFirstView && cmd < kSidebarThumbnailsFallback) {
        OnViewClick(p, (SidebarView)(cmd - kSidebarFirstView));
    } else if (HandleTocSetting(cmd)) {
        return;
    } else if (cmd == kSidebarThumbnailsFallback) {
        ToggleSettingsBool(&gSettings->showThumbnailsIfNoToc);
    } else if (cmd == kSidebarResetLayers) {
        ResetLayerVisibility(win);
    } else if (cmd == kSidebarCompactCards) {
        ToggleSettingsBool(&gSettings->compactAnnotationCards);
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
    if (p->hosted && p->hosted == p->findSlot) {
        return win->findEdit->hwnd;
    }
    if (p->hosted && p->hosted == p->propertiesLayout) {
        return p->propertiesEdit->hwnd;
    }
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
    if (p->hosted && (p->hosted == p->propertiesLayout || p->hosted == p->findSlot)) {
        return;
    }
    if (p->view == SidebarView::Thumbnails && p->root) {
        p->root->SetFocus(p->win->pageThumbs);
    }
    if (p->view == SidebarView::Signatures && p->root) {
        p->root->SetFocus(SignaturesView(win));
    }
    if (p->view == SidebarView::Layers && p->root) {
        p->root->SetFocus(LayersView(win));
    }
    if (p->view == SidebarView::Annotations && p->root) {
        p->root->SetFocus(AnnotsListView(win));
    }
}

static void FitSidebarHeader(SidebarPanel* p, int width) {
    auto* header = p->header;
    int count = 0;
    int freeDx = width;
    for (auto& child : header->children) {
        if (IsCollapsed(child.layout)) continue;
        freeDx -= child.layout->MinIntrinsicWidth(Inf);
        count++;
    }
    // Tighten only the gaps if that keeps the full-size buttons on one line.
    int gap = header->rowGap;
    header->colGap = count > 1 && freeDx >= 0 ? std::min(gap, freeDx / (count - 1)) : gap;
}

void LayoutSidebarPanel(SidebarPanel* p) {
    if (!p || !p->layout) {
        return;
    }
    Rect rc = HwndClientRect(p->hwnd);
    if (rc.IsEmpty()) {
        return;
    }
    if (p->layout->lastBounds.dx != rc.dx || p->layout->lastBounds.dy != rc.dy) {
        FitSidebarHeader(p, rc.dx);
        LayoutTreeToSize(p->hwnd, p->layout, {rc.dx, rc.dy}, &p->root);
        // a new layout drops the root's focus: the focused thumbnails keep it
        bool thumbsFocused = p->hosted && p->hosted == p->win->pageThumbs && GetFocus() == p->hwnd;
        if (thumbsFocused && p->root) {
            p->root->SetFocus(p->win->pageThumbs);
        }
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
    if (!docView && PanelHostsAnnots(p)) {
        docView = AnnotsListView(win);
    }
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
            } else if (docView && p->view == SidebarView::Annotations) {
                ShowSelectedAnnotsMenu(win);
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
    if (VirtHostOnMessage(hwnd, p->root, msg, wp, lp, res, ThemePanelColor())) {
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
ILayout* PadSidebarItem(ILayout* item, HWND parent) {
    int dpi = DpiGetForHwnd(parent);
    int dx = DpiScaleByDpi(dpi, kSidebarPadX);
    int dy = DpiScaleByDpi(dpi, kSidebarPadY);
    return new Padding(item, Insets{dy, dx, dy, dx});
}

ILayout* PadSidebarTree(ILayout* item, HWND parent) {
    int dpi = DpiGetForHwnd(parent);
    int dx = DpiScaleByDpi(dpi, kSidebarPadX);
    int dy = DpiScaleByDpi(dpi, kSidebarPadY);
    return new Padding(item, Insets{dy, dx, 0, dx});
}

static void UpdateViewIcons(SidebarPanel* p, int dpi) {
    Color bg = ThemePanelColor();
    p->header->colGap = DpiScaleByDpi(dpi, kCtrlGapDip);
    p->header->rowGap = p->header->colGap;
    for (int i = 0; i < kSidebarViewCount; i++) {
        VirtIconButton* b = p->viewBtns[i];
        SidebarView v = (SidebarView)i;
        StyleReaderIcon(b, Str(ViewIcon(v)), ReaderIconRole::View, dpi, bg);
        b->isToggle = true;
        b->SetSelected(p->view == v && p->hosted && p->hosted != p->propertiesLayout && p->hosted != p->findSlot);
        b->SetIsEnabled(IsSidebarViewAvailable(p->win, v));
        if (IsDocumentOnlyView(v)) {
            // only where it can be shown: other documents have no use for it
            b->SetIsVisible(p->kind == SidebarPanelKind::Sidebar && IsSidebarViewAvailable(p->win, v));
        }
        b->Invalidate();
    }
    VirtIconButton* search = p->searchBtn;
    StyleReaderIcon(search, Str(gIconSearch), ReaderIconRole::Action, dpi, bg);
    search->isToggle = true;
    bool selected = p->view == SidebarView::Favorites ? p->win->favSearchShown : p->win->tocSearchShown;
    if (p->view == SidebarView::Annotations) {
        selected = AnnotsSearchShown(p->win);
    }
    search->SetSelected(selected);
    search->SetIsVisible(ShowsSearchBtn(p));
    search->Invalidate();
    p->headerStrut->dy = DpiScaleByDpi(dpi, kReaderTargetDip);
    p->headerStrut->SetVisibility(
        search->IsVisible() || p->kind == SidebarPanelKind::FavoritesTab ? Visibility::Visible : Visibility::Collapse);
}

struct SidebarHeader : Wrap {
    VirtIconButton* search = nullptr;

    void SetBounds(Rect bounds) override {
        Wrap::SetBounds(bounds);
        if (!search->IsVisible()) return;
        // With extra document views, search can wrap past the flexible spacer.
        Rect r = search->lastBounds;
        if (r.y == bounds.y) return;
        r.x = rtl ? bounds.x : bounds.Right() - r.dx;
        search->SetBounds(r);
    }
};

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

    // [B][T][F] ... [S]; the Favorites tab has only the search button
    auto* header = new SidebarHeader();
    p->header = header;
    header->alignCross = CrossAxisAlign::CrossCenter;
    header->rtl = IsUIRtl();
    using ClickFn = void (*)(SidebarPanel*, VirtMouseEvent*);
    const ClickFn onClick[] = {OnBookmarksClick,  OnThumbnailsClick, OnFavoritesClick,
                               OnSignaturesClick, OnLayersClick,     OnAnnotationsClick};
    static_assert(dimof(onClick) == kSidebarViewCount);
    for (SidebarView v : kViewOrder) {
        int i = (int)v;
        auto* b = new VirtIconButton();
        b->onClick = MkFunc1(onClick[i], p);
        b->SetIsVisible(kind != SidebarPanelKind::FavoritesTab);
        p->viewBtns[i] = b;
        header->AddChild(b);
    }
    p->headerStrut = new Spacer(0, 0);
    header->AddChild(p->headerStrut, 1);
    p->searchBtn = new VirtIconButton();
    header->search = p->searchBtn;
    p->searchBtn->onClick = MkFunc1(OnSearchClick, p);
    header->AddChild(p->searchBtn);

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
    delete p->propertiesLayout;
    delete p->findSlot;
    delete p;
}

static void HostView(SidebarPanel* p, ILayout* view) {
    p->hosted = view;
    p->layout->children[1].layout = view ? view : p->noView;
    UpdateSearchTooltip(p);
}

static void UpdatePropertiesDock(SidebarPanel* p) {
    auto* edit = p->propertiesEdit;
    if (!edit) {
        return;
    }
    bool show = p->hosted == p->propertiesLayout;
    if (show) {
        WindowTab* tab = p->win->CurrentTab();
        if (p->propertiesDocId == 0 || p->propertiesDocId != tab->documentLoadId) {
            p->propertiesDocId = tab->documentLoadId;
            edit->SetText(DocumentPropertiesSummaryTemp(tab->ctrl));
            EditSetCursorPos(edit, 0);
        }
        edit->SetColors(ThemeWindowTextColor(), ThemePanelColor());
    }
    ShowWindow(edit->hwnd, show ? SW_SHOWNA : SW_HIDE);
    edit->SetIsVisible(show);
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
        bool show = host && (ctrls[i] != win->tocFilterEdit || win->tocSearchShown) &&
                    (ctrls[i] != win->favFilterEdit || win->favSearchShown);
        // SetIsVisible() only flips WS_VISIBLE, which Windows doesn't act on
        // until the window moves: ShowWindow() first, it's a no-op after
        ShowWindow(hwnd, show ? SW_SHOW : SW_HIDE);
        ctrls[i]->SetIsVisible(show);
    }
}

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
    bool properties = PropertiesDockVisible(win);
    bool find = FindDockVisible(win);
    if (!properties && !find && !hostOf[(int)side->view]) {
        hostOf[(int)side->view] = side;
    }
    SidebarPanel* panels[] = {side, favTab};
    for (SidebarPanel* p : panels) {
        ILayout* view = nullptr;
        if (p == side && find) {
            view = side->findSlot;
        } else if (p == side && properties) {
            view = side->propertiesLayout;
        } else if (hostOf[(int)p->view] == p) {
            view = ViewLayout(win, p->view);
        }
        HostView(p, view);
    }
    UpdatePropertiesDock(side);
    // A dock temporarily covers the tab's view without closing its search.
    if (side->view != SidebarView::Bookmarks) {
        SetTocSearchShown(win, false);
    }
    auto* favHost = hostOf[(int)SidebarView::Favorites];
    if (!properties && !find && (!favHost || GetParent(win->favTreeView->hwnd) != favHost->hwnd)) {
        SetFavSearchShown(win, Visibility::Collapse);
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
    if (VirtCtrl* annots = AnnotsListView(win)) {
        SidebarPanel* host = hostOf[(int)SidebarView::Annotations];
        if (!SidebarPanelHasFocus(host)) {
            annots->SetFlag(vwfFocused, false);
        }
        UpdateAnnotsView(win, host != nullptr);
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
            auto view = (SidebarView)i;
            SetViewTooltip(p->viewBtns[i], ViewName(view), ViewCommand(view));
        }
        UpdateSearchTooltip(p);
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
    UpdateFindDockDpi(win, dpi);
    SidebarPanel* panels[] = {win->sidebarPanel, win->favoritesTabPanel};
    for (SidebarPanel* p : panels) {
        if (!p) {
            continue;
        }
        UpdateViewIcons(p, dpi);
        if (p->propertiesEdit) {
            p->propertiesEdit->SetFont(GetDefaultGuiFont());
            auto* padding = (Padding*)p->propertiesLayout;
            int dx = DpiScaleByDpi(dpi, kSidebarPadX);
            int dy = DpiScaleByDpi(dpi, kSidebarPadY);
            padding->insets = Insets{dy, dx, 0, dx};
        }
        // force a layout even if the panel's size in pixels is unchanged
        p->layout->lastBounds = {};
    }
}
