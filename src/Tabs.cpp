/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

#include "base/Base.h"
#include "gui/Dpi.h"
#include "base/File.h"
#include "base/Win.h"

#include "gui/UIModels.h"
#include "gui/Layout.h"
#include "gui/win/WinGui.h"
#include "gui/PlatformFont.h"
#include "gui/Gfx.h"
#include "gui/VirtCtrl.h"
#include "gui/win/TabsCtrl.h"

#include "Settings.h"
#include "AppSettings.h"
#include "DocController.h"
#include "EngineBase.h"
#include "base/GuessFileType.h"
#include "EngineAll.h"
#include "DisplayModel.h"
#include "VimKeys.h"
#include "SumatraPDF.h"
#include "DocumentProperties.h"
#include "MainWindow.h"
#include "AIChatTypes.h"
#include "WindowTab.h"
#include "Commands.h"
#include "CommandPalette.h"
#include "CommandAvailability.h"
#include "FindBar.h"
#include "PagePosition.h"
#include "ReadingAutoScroll.h"
#include "ReadingBar.h"
#include "Menu.h"
#include "TableOfContents.h"
#include "FileHistory.h"
#include "Theme.h"
#include "Translations.h"
#include "HomePage.h"
#include "SidebarPanel.h"
#include "Tabs.h"
#include "MenuDefs.h"
#include "TabsCommon.h"

void UpdateTabPageText(WindowTab* tab) {
    if (!tab || !tab->win || !tab->win->tabsCtrl) {
        return;
    }
    int idx = tab->win->GetTabIdx(tab);
    tab->win->tabsCtrl->SetPageText(idx, TabPageSuffixTemp(tab));
}

static Str TabLabel(int idx, const Vec<WindowTab*>& peers, const Vec<Str>& labels) {
    WindowTab* tab = peers[idx];
    Str title = labels[idx];
    if (len(tab->filePath) == 0 || tab->displayName || gSettings->fullPathInTitle) {
        return title;
    }

    Str dir;
    Str folder;
    bool fullDir = false;
    for (int i = 0; i < len(peers); i++) {
        Str other = peers[i]->filePath;
        if (i == idx || !str::EqI(title, labels[i]) || len(other) == 0 || str::EqI(tab->filePath, other)) {
            continue;
        }
        if (str::IsNull(dir)) {
            dir = path::GetDirTemp(tab->filePath);
            folder = path::GetBaseNameTemp(dir);
        }
        Str otherDir = path::GetDirTemp(other);
        if (str::EqI(dir, otherDir)) {
            return fmt("%s | %s", path::GetBaseNameTemp(tab->filePath), title);
        }
        fullDir |= str::EqI(folder, path::GetBaseNameTemp(otherDir));
    }
    return dir ? fmt("%s | %s", fullDir || len(folder) == 0 ? dir : folder, title) : title;
}

static void UpdateTabLabels(MainWindow* win, WindowTab* refresh) {
    auto peers = win->Tabs();
    Vec<Str> labels;
    for (WindowTab* tab : peers) {
        VecAppend(labels, tab->GetTabTitle());
    }
    for (int i = 0; i < len(peers); i++) {
        WindowTab* tab = peers[i];
        TabInfo* ti = win->tabsCtrl->GetTab(i);
        Str title = TabLabel(i, peers, labels);
        if (tab != refresh && str::Eq(ti->text, title)) {
            continue;
        }
        Str tooltip = ti->tooltip;
        if (tab == refresh) {
            bool dirty = tab->AsFixed() && EngineHasUnsavedAnnotations(tab->AsFixed()->GetEngine());
            tooltip = MakeTabTooltipTemp(tab->filePath, dirty);
        }
        ti->fitToLabel = tab->IsAboutTab();
        ti->isPinned = tab->isPinned;
        win->tabsCtrl->SetTextAndTooltip(i, title, tooltip);
    }
}

static void UpdateTabTitle(WindowTab* tab) {
    if (!tab) {
        return;
    }
    MainWindow* win = tab->win;
    UpdateTabLabels(win, tab);
    UpdateTabPageText(tab);
}

// every tab's label and tooltip, e.g. after FullPathInTitle changed
void UpdateTabTitles(MainWindow* win) {
    if (!win || !win->tabsCtrl) {
        return;
    }
    UpdateTabLabels(win, nullptr);
}

int GetTabbarHeight(HWND hwnd, float factor) {
    DpiSetFromHwnd(hwnd);
    PlatformFont* font = GetAppFont();
    int tabDy = DpiScale(kTabBarDy);
    int fontDyWithPadding = PlatformFontLineHeight(font) + DpiScale(2);
    tabDy = std::max(fontDyWithPadding, tabDy);
    return (int)((float)tabDy * factor);
}

static void ShowTabBar(MainWindow* win, bool show) {
    if (show == win->tabsVisible) {
        return;
    }
    win->tabsVisible = show;
    if (win->tabsCtrl) {
        win->tabsCtrl->SetIsVisible(show);
    }
    ScheduleUiUpdate(win);
}

bool TabsShouldShow(MainWindow* win) {
    int nTabs = win->TabCount();
    bool showSingleTab = SettingsUseTabs() || win->tabsInTitlebar;
    return !win->isQuickLook && (nTabs > 1 || (showSingleTab && nTabs == 1));
}

// also shows/hides the tabbar when necessary
void UpdateTabWidth(MainWindow* win) {
    // TabWidth is stored in logical (96-DPI) units, same as other layout
    // settings; convert to physical pixels so HiDPI monitors honor the value
    // (issue #3850). Height already uses DpiScale via GetTabbarHeight.
    if (win->tabsCtrl) {
        HWND hwnd = win->tabsCtrl->hwnd ? win->tabsCtrl->hwnd : win->hwndFrame;
        win->tabsCtrl->tabDefaultDx = DpiScale(gSettings->tabWidth);
        win->tabsCtrl->equalWidth = gSettings->tabsEqualWidth;
        win->tabsCtrl->showPageText = gSettings->showPageNumberInTabs;
    }
    if (!TabsShouldShow(win)) {
        ShowTabBar(win, false);
        return;
    }
    ShowTabBar(win, true);
    if (win->tabsCtrl) {
        win->tabsCtrl->LayoutTabs();
    }
}

// posted: the click comes from the button that adding a tab rebuilds
static void OnTabsPlusClick(MainWindow* win) {
    HwndPostCommand(win->hwndFrame, CmdNewTab);
}

#ifdef SOLOKPDF_PDFIUM
static void OnTabsListClick(MainWindow* win) {
    RunCommandPalette(win, Str(kPalettePrefixTabs), 0);
}
#endif

void RemoveTab(WindowTab* tab) {
    if (!tab) {
        return;
    }
    MainWindow* win = tab->win;
    if (!win || !win->tabsCtrl) {
        return;
    }
    int idx = win->GetTabIdx(tab);
    if (idx < 0) {
        // nested close already took this tab out of the strip (DDE CloseAllTabs)
        return;
    }
    UpdateTabFileDisplayStateForTab(tab);
    VecRemove(*win->tabSelectionHistory, tab);
    // ask before removing: afterwards CurrentTab() follows the strip's new
    // selection unless currentTabTemp happens to be set
    bool closedCurrentTab = IsCurrentTab(win, tab);
    WindowTab* tab2 = win->tabsCtrl->RemoveTab<WindowTab*>(idx);
    ReportIf(tab != tab2);
    if (closedCurrentTab) {
        win->ctrl = nullptr;
        win->currentTabTemp = nullptr;
    }
    // Hide the bar before selecting Home so we don't flash Home's close button
    // when the last document closes (formerly a special case; now UpdateTabWidth
    // itself treats Home-only as "no tabs").
    UpdateTabWidth(win);
    UpdateTabLabels(win, nullptr);

    int nTabs = win->TabCount();
    if (nTabs < 1) {
        return;
    }
    if (!closedCurrentTab) {
        return;
    }
    // if the removed tab was the current one, select another
    // select tab to the right or to the left if nothing to the right
    int newIdx = idx;
    int lastIdx = nTabs - 1;
    newIdx = std::min(newIdx, lastIdx);
    win->tabsCtrl->SetSelected(newIdx);
    tab = win->CurrentTab();
    // seen in crash report that tab was WindowTab::Type::None
    // TODO: don't know how it could have happened
    if (tab && tab->type != WindowTab::Type::None) {
        LoadModelIntoTab(tab);
    }
}

static void MaybeMigrateTab(WindowTab* tab, MainWindow* newWin, Point releasePt) {
    MainWindow* oldWin = tab->win;

    // Home / Favorites tabs stay in their window
    if (tab->IsNonDocumentTab()) {
        return;
    }

    // don't migrate if it's only one document tab and not
    // dragging over a window
    int nDocTabs = 0;
    for (auto& t : oldWin->Tabs()) {
        if (t->IsNonDocumentTab()) continue;
        nDocTabs++;
    }
    if (nDocTabs == 1 && !newWin) return;

    // migration reloads by path; a document opened from memory (an embedded
    // attachment) has none
    if (len(tab->filePath) == 0) {
        return;
    }

    auto* engine = tab->GetEngine();
    if (EngineHasUnsavedAnnotations(engine)) {
        return;
    }

    RemoveTab(tab);

    if (!newWin) {
        if (IsZoomed(oldWin->hwndFrame)) {
            // dragging a tab out of a maximized window: like Chrome, create a
            // normal (non-maximized) window with the size the source window
            // would have when restored, positioned at the cursor so it lands
            // on the new window's tab strip
            WINDOWPLACEMENT wp{};
            wp.length = sizeof(wp);
            GetWindowPlacement(oldWin->hwndFrame, &wp);
            int dx = wp.rcNormalPosition.right - wp.rcNormalPosition.left;
            int dy = wp.rcNormalPosition.bottom - wp.rcNormalPosition.top;
            int x = releasePt.x - DpiScale(100);
            int y = releasePt.y - (GetTabbarHeight(oldWin->hwndFrame) / 2);
            Rect rect = ShiftRectToWorkArea(Rect(x, y, dx, dy), oldWin->hwndFrame, true);
            newWin = CreateAndShowMainWindow(nullptr, false);
            if (!newWin) {
                return;
            }
            HwndMoveWindow(newWin->hwndFrame, &rect);
            ShowMainWindow(newWin, WIN_STATE_NORMAL);
        } else {
            newWin = CreateAndShowMainWindow(nullptr);
        }
        if (!newWin) {
            return;
        }
    }

    // TODO: we should be able to just slide the existing tab
    // into the new window, preserving its controller and
    // the entire state, but this crashes/renders badly etc.
    // More work needed. The code that should work but doesn't:
    // tab->win = newWin;
    // newWin->currentTabTemp = AddTabToWindow(newWin, tab);
    // newWin->ctrl = tab->ctrl;
    // UpdateUiForCurrentTab(newWin);
    // newWin->showSelection = tab->selectionOnPage != nullptr;
    // HwndSetFocus(newWin->hwndFrame);
    // newWin->RedrawAll(true);
    // TabsOnChangedDoc(newWin);
    WindowTab* newTab = new WindowTab(newWin);
    newTab->isPinned = tab->isPinned;
    newTab->SetFilePath(tab->filePath);
    newTab->SetDisplayName(tab->displayName);
    newWin->currentTabTemp = AddTabToWindow(newWin, newTab);
    newWin->ctrl = nullptr;
    LoadArgs args(tab->filePath, newWin);
    args.SetDisplayName(tab->displayName);
    args.forceReuse = true;
    args.noSavePrefs = true;
    LoadDocument(&args);
    // newTab owns the file now: don't let ~WindowTab delete an open-cache copy
    str::FreePtr(&tab->filePath);
    delete tab;

    CloseWindowIfNoDocuments(oldWin);
}

void MaybeMigrateTab(WindowTab* tab, MainWindow* newWin) {
    MaybeMigrateTab(tab, newWin, Point{});
}

// Selects the given tab (0-based index)
// tabIndex can come from settings file so must be sanitized
void TabsSelect(MainWindow* win, int tabIndex) {
    auto tabs = win->Tabs();
    int nTabs = len(tabs);
    logf("TabsSelect: tabIndex: %d, nTabs: %d\n", tabIndex, nTabs);
    if (nTabs == 0) {
        logf("TabsSelect: skipping because nTabs = %d\n", nTabs);
        return;
    }
    if (tabIndex < 0 || tabIndex >= nTabs) {
        tabIndex = 0;
        logf("TabsSelect: fixing tabIndex to 0\n");
    }
    TabsCtrl* tabsCtrl = win->tabsCtrl;
    int currIdx = tabsCtrl->GetSelected();
    if (tabIndex == currIdx) {
        return;
    }
    ClearKeyCount(win);

    // same work as in onSelectionChanging and onSelectionChanged
    SaveCurrentWindowTab(win);
    int prevIdx = tabsCtrl->SetSelected(tabIndex);
    if (prevIdx < 0) {
        return;
    }
    WindowTab* tab = tabs[tabIndex];
    // page-info tip is restored via MainWindow::pageInfoWanted in LoadModelIntoTab
    LoadModelIntoTab(tab);
}

void CloseAllTabs(MainWindow* win) {
    if (!win) {
        return;
    }
    if (win->isBeingClosed || win->inCloseAllTabs) {
        logf("CloseAllTabs: skip isBeingClosed=%d inCloseAllTabs=%d\n", (int)win->isBeingClosed,
             (int)win->inCloseAllTabs);
        return;
    }
    win->inCloseAllTabs = true;
    defer {
        if (IsMainWindowValid(win)) {
            win->inCloseAllTabs = false;
        }
    };
    // can't close while iterating over the tabs so collect them first
    CloseCollectedTabs(win, win->Tabs());
}

#ifdef SOLOKPDF_PDFIUM
static MenuDef tabFileMenu[] = {
    {StrL(kMenuSeparator)},
    {TrN("Move Tab Left"), CmdMoveTabLeft},
    {TrN("Move Tab Right"), CmdMoveTabRight},
    {TrN("Reload"), CmdReloadDocument},
    {TrN("Re&name..."), CmdRenameFile},
    {},
};

static bool CanMoveTab(MainWindow* win, int idx, int target) {
    return idx >= 0 && idx < win->TabCount() && target >= 0 && target < win->TabCount();
}

static void MoveTabAt(MainWindow* win, int idx, int dir) {
    int target = idx + dir;
    if (!CanMoveTab(win, idx, target)) return;
    WindowTab* active = win->CurrentTab();
    win->tabsCtrl->SwapTabs(idx, target);
    win->tabsCtrl->SetSelected(win->GetTabIdx(active));
    win->tabsCtrl->LayoutTabs();
}

static void TabBarPopup(MainWindow* win, Point pt, VirtMouseEvent* ev) {
    auto ctx = NewAppCommandCtx(win);
    HMENU popup = BuildMenuFromDef(solokTabBarMenu, CreatePopupMenu(), &ctx);
    ev->didHandle = true;
    SetContextMenuIcons(popup, win->hwndFrame);
    int cmd = TrackPopupMenu(popup, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, win->hwndFrame, nullptr);
    DestroyMenu(popup);
    if (cmd && IsMainWindowValidAndNotClosing(win)) {
        HwndSendCommand(win->hwndFrame, cmd);
    }
}

static void SpecialTabPopup(WindowTab* tab, Point pt, VirtMouseEvent* ev) {
    MainWindow* win = tab->win;
    HMENU popup = CreatePopupMenu();
    AppendMenuW(popup, MF_STRING, CmdClose, CWStrTemp(Tr("Close")));
    ev->didHandle = true;
    SetContextMenuIcons(popup, win->hwndFrame);
    int cmd = TrackPopupMenu(popup, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, win->hwndFrame, nullptr);
    DestroyMenu(popup);
    if (cmd == CmdClose && IsMainWindowValidAndNotClosing(win) && win->GetTabIdx(tab) >= 0) {
        CloseTab(tab, false);
    }
}
#endif

static void TabsContextMenu(TabsCtrl* tabsCtrl, VirtMouseEvent* ev) {
    MainWindow* win = FindMainWindowByHwnd(tabsCtrl->hwnd);
    if (!win) {
        return;
    }
    TabsCtrl::MouseState tabState = tabsCtrl->TabStateFromMousePosition(ev->ptWindow);
    int tabIdx = tabState.tabIdx;
    Point pt = HwndClientToScreen(tabsCtrl->hwnd, ev->ptWindow);
    if (tabIdx < 0) {
#ifdef SOLOKPDF_PDFIUM
        TabBarPopup(win, pt, ev);
#endif
        return;
    }

    WindowTab* tabUnderMouse = win->Tabs()[tabIdx];
#ifdef SOLOKPDF_PDFIUM
    if (tabUnderMouse->IsNonDocumentTab()) {
        if (tabState.tabInfo->canClose) SpecialTabPopup(tabUnderMouse, pt, ev);
        return;
    }
#else
    if (tabUnderMouse->IsAboutTab()) {
        return;
    }
#endif

    Vec<WindowTab*> toCloseOther;
    Vec<WindowTab*> toCloseRight;
    Vec<WindowTab*> toCloseLeft;
    CollectTabsToClose(win, tabUnderMouse, toCloseOther, toCloseRight, toCloseLeft);

    BuildMenuCtx* ctx = NewBuildMenuCtx(tabUnderMouse);
    bool hasUnsavedAnnotations = ctx->hasUnsavedAnnotations;

    HMENU popup = BuildMenuFromDef(menuDefContextTab, CreatePopupMenu(), ctx);
#ifdef SOLOKPDF_PDFIUM
    u64 documentLoadId = tabUnderMouse->documentLoadId;
    BuildMenuFromDef(tabFileMenu, popup, ctx);
    Str pinTitle = tabUnderMouse->isPinned ? Tr("Unpin Tab") : Tr("Pin Tab");
    InsertMenuW(popup, 1, MF_BYPOSITION | MF_STRING, kPinTabMenuItem, CWStrTemp(pinTitle));
    if (!CanMoveTab(win, tabIdx, tabIdx - 1)) MenuRemove(popup, CmdMoveTabLeft);
    if (!CanMoveTab(win, tabIdx, tabIdx + 1)) MenuRemove(popup, CmdMoveTabRight);
    if (!CanAccessDisk() || !file::Exists(tabUnderMouse->filePath)) {
        MenuRemove(popup, CmdReloadDocument);
        MenuRemove(popup, CmdRenameFile);
        MenuRemove(popup, CmdDuplicateInNewWindow);
        MenuRemove(popup, CmdDuplicateInNewTab);
    }
    for (int pos = GetMenuItemCount(popup) - 1; pos >= 0; --pos) {
        HMENU sub = GetSubMenu(popup, pos);
        if (sub && GetMenuItemCount(sub) == 0) DeleteMenu(popup, pos, MF_BYPOSITION);
    }
    RemoveBadMenuSeparators(popup);
#endif
    DeleteBuildMenuCtx(ctx);

    if (!tabUnderMouse->ctrl) {
        MenuSetEnabled(popup, CmdSetTabColor, false);
    }
    // the save/discard items only make sense when the document has unsaved
    // changes (e.g. filled form fields, added annotations); otherwise remove
    // them, then clean up the separator they leave behind
    if (!hasUnsavedAnnotations) {
        DeleteMenu(popup, CmdSaveAnnotations, MF_BYCOMMAND);
        DeleteMenu(popup, CmdSaveAnnotationsNewFile, MF_BYCOMMAND);
        DeleteMenu(popup, CmdDiscardChanges, MF_BYCOMMAND);
        RemoveBadMenuSeparators(popup);
    }
    // handled: the menu loop can close the window and free tabsCtrl, so the
    // event must not bubble up to it
    ev->didHandle = true;
    uint flags = TPM_RETURNCMD | TPM_RIGHTBUTTON;
#ifdef SOLOKPDF_PDFIUM
    SetContextMenuIcons(popup, win->hwndFrame);
#endif
    int cmdId = TrackPopupMenu(popup, flags, pt.x, pt.y, 0, win->hwndFrame, nullptr);
    DestroyMenu(popup);
    if (!IsMainWindowValidAndNotClosing(win)) {
        return;
    }
    tabIdx = win->GetTabIdx(tabUnderMouse);
    if (tabIdx < 0) {
        return;
    }
    switch (cmdId) {
#ifdef SOLOKPDF_PDFIUM
        case kPinTabMenuItem: {
            tabUnderMouse->isPinned = !tabUnderMouse->isPinned;
            UpdateTabTitle(tabUnderMouse);
            ScheduleSaveSettings();
            return;
        }
        case CmdMoveTabLeft:
        case CmdMoveTabRight:
            MoveTabAt(win, tabIdx, cmdId == CmdMoveTabLeft ? -1 : 1);
            return;
        case CmdReloadDocument:
        case CmdRenameFile:
            if (tabUnderMouse->documentLoadId == documentLoadId && CanAccessDisk() &&
                file::Exists(tabUnderMouse->filePath)) {
                TabsSelect(win, tabIdx);
                if (IsMainWindowValidAndNotClosing(win) && win->CurrentTab() == tabUnderMouse) {
                    HwndSendCommand(win->hwndFrame, cmdId);
                }
            }
            return;
#endif
        case CmdClose: {
            CloseTab(tabUnderMouse, false);
            return;
        }

        case CmdCloseAllTabs: {
            CloseAllTabs(win);
            return;
        }
        case CmdCloseOtherTabs: {
            CloseCollectedTabs(win, toCloseOther);
            return;
        }
        case CmdCloseTabsToTheRight: {
            CloseCollectedTabs(win, toCloseRight);
            return;
        }
        case CmdCloseTabsToTheLeft: {
            CloseCollectedTabs(win, toCloseLeft);
            return;
        }
        case CmdShowInFolder: {
            ShowFileInFolder(win, tabUnderMouse->filePath);
            return;
        }
        case CmdCopyFilePath: {
            CopyFilePath(tabUnderMouse);
            return;
        }
        case CmdDuplicateInNewWindow: {
            DuplicateTabInNewWindow(tabUnderMouse);
            return;
        }
        case CmdDuplicateInNewTab: {
            DuplicateTabInNewTab(tabUnderMouse);
            return;
        }
        case CmdProperties: {
            ShowProperties(win->hwndFrame, tabUnderMouse->ctrl);
            return;
        }
        case CmdSetTabColor: {
            // handled in FrameOnCommand; forward the tab under the mouse encoded
            // in lp (the command palette invokes it on the current tab, lp == 0)
            HwndSendCommand(win->hwndFrame, CmdSetTabColor, (LPARAM)tabUnderMouse);
            return;
        }
        case CmdSaveAnnotations: {
            SaveAnnotationsToExistingFile(tabUnderMouse);
            return;
        }
        case CmdSaveAnnotationsNewFile: {
            SaveAnnotationsToMaybeNewPdfFile(tabUnderMouse);
            return;
        }
        case CmdDiscardChanges: {
            // revert to the on-disk version, discarding unsaved changes
            TabsSelect(win, tabIdx);
            ReloadDocument(win, false);
            return;
        }
    }
    // everything we forward to main window
    HwndSendCommand(win->hwndFrame, cmdId);
}

static void MainWindowTabClosed(MainWindow* win, TabsCtrl::ClosedEvent* ev) {
    int closedTabIdx = ev->tabIdx;
    WindowTab* tab = win->GetTab(closedTabIdx);
    CloseTab(tab, false);
}

static void MainWindowTabSelectionChanging(MainWindow* win, TabsCtrl::SelectionChangingEvent* ev) {
    // TODO: Should we allow the switch of the tab if we are in process of printing?
    SaveCurrentWindowTab(win);
    ev->preventChanging = false;
}

static void MainWindowTabSelectionChanged(MainWindow* win, TabsCtrl::SelectionChangedEvent* /*ev*/) {
    int currentIdx = win->tabsCtrl->GetSelected();
    WindowTab* tab = win->Tabs()[currentIdx];
    // page-info tip is restored via MainWindow::pageInfoWanted in LoadModelIntoTab
    LoadModelIntoTab(tab);
}

static void MainWindowTabMigration(MainWindow* win, TabsCtrl::MigrationEvent* ev) {
    WindowTab* tab = win->GetTab(ev->tabIdx);
    MainWindow* releaseWnd = nullptr;
    HWND hwnd = HwndWindowFromPoint(ev->releasePoint);
    if (hwnd != nullptr) {
        releaseWnd = FindMainWindowByHwnd(hwnd);
    }
    if (releaseWnd == win) {
        // don't re-add to the same window
        releaseWnd = nullptr;
    }
    MaybeMigrateTab(tab, releaseWnd, ev->releasePoint);
}

void CreateTabbar(MainWindow* win) {
    if (win->frameDpi > 0) {
        DpiSet(win->frameDpi, win->frameDpi);
    }
    TabsCtrl::CreateArgs args;
    args.parent = win->hwndFrame;
    args.withToolTips = true;
    args.font = GetAppFont();
    // logical TabWidth → physical (see UpdateTabWidth / issue #3850)
    args.tabDefaultDx = DpiScale(gSettings->tabWidth);
    args.equalWidth = gSettings->tabsEqualWidth;
    args.isRtl = false; // LTR hwnd; RTL tab order follows parent frame (see UpdateWindowRtlLayout)

    TabsCtrl* tabsCtrl = new TabsCtrl();
    tabsCtrl->showPageText = gSettings->showPageNumberInTabs;
    tabsCtrl->onTabClosed = MkFunc1(MainWindowTabClosed, win);
    tabsCtrl->onSelectionChanging = MkFunc1(MainWindowTabSelectionChanging, win);
    tabsCtrl->onSelectionChanged = MkFunc1(MainWindowTabSelectionChanged, win);
    tabsCtrl->onContextMenu = MkFunc1(TabsContextMenu, tabsCtrl);
    tabsCtrl->onTabMigration = MkFunc1(MainWindowTabMigration, win);
    tabsCtrl->onPlusClick = MkFunc0<MainWindow>(OnTabsPlusClick, win);
#ifdef SOLOKPDF_PDFIUM
    tabsCtrl->onListClick = MkFunc0<MainWindow>(OnTabsListClick, win);
    tabsCtrl->listTip = Tr("Find Tab");
#endif
    tabsCtrl->uiaRole = VirtUiaRole::Tab;
    tabsCtrl->SetUiaName(Tr("Tabs"));
    tabsCtrl->plusTip = Tr("New Tab");
    tabsCtrl->Create(args);
    win->tabsCtrl = tabsCtrl;
    win->tabSelectionHistory = new Vec<WindowTab*>();
}

// verifies that WindowTab state is consistent with MainWindow state
static NO_INLINE void VerifyWindowTab(MainWindow* win, WindowTab* tdata) {
    ReportIf(tdata->ctrl != win->ctrl);
    // Home / Favorites tabs have no document controller. Favorites layout
    // intentionally leaves canvas geometry alone (hidden), so canvasRc is not
    // kept in lockstep with win->canvasRc the way document tabs are.
    if (tdata->IsNonDocumentTab()) {
        return;
    }
    bool expectedSidebar = tdata->showToc;
    if (win->InPresentation()) {
        expectedSidebar = false; // WindowMode::PresentationBlack, WindowMode::PresentationWhite
        if (win->windowMode == WindowMode::Presentation) {
            expectedSidebar = tdata->showTocPresentation;
        }
    }
    expectedSidebar |= PropertiesDockVisible(win) || FindDockVisible(win);
    // Heading TOC is generated after the document is shown. Until that finishes
    // the sidebar stays hidden (uiState.sidebarVisible) but the tab keeps the
    // caller's showToc preference so we can open it when headings arrive.
    bool sidebarVisible = win->uiState.sidebarVisible;
    if (sidebarVisible != expectedSidebar) {
        bool headingPending = EngineMupdfHeadingTocPending(tdata->GetEngine());
        bool okPendingHide = headingPending && expectedSidebar && !sidebarVisible;
        ReportDebugIf(!okPendingHide);
    }
    ReportIf(tdata->canvasRc != win->canvasRc);
}

// Must be called when the active tab is losing selection.
// This happens when a new document is loaded or when another tab is selected.
void SaveCurrentWindowTab(MainWindow* win) {
    if (!win) {
        return;
    }
    if (!win->tabsCtrl) {
        return;
    }
    // the find UI (compact bar or floating window) belongs to the previous tab's
    // search; close it when leaving the tab (HideFindBar also drops the cached
    // results so the next tab can't show or navigate into the old document's
    // matches)
    HideFindBar(win);
    ReadingAutoScrollHideBar(win);
    ReadingBarCancelDrag(win);

    int current = win->tabsCtrl->GetSelected();
    if (-1 == current) {
        return;
    }
    if (!IsCurrentTab(win, win->Tabs()[current])) {
        return; // TODO: restore ReportIf() ?
    }

    WindowTab* tab = win->CurrentTab();
    if (win->tocLoaded && tab->ctrl) {
        TocTree* tocTree = tab->ctrl->GetToc();
        UpdateTocExpansionState(tab->tocState, win->tocTreeView, tocTree);
    }
    VerifyWindowTab(win, tab);

    // update the selection history
    VecRemove(*win->tabSelectionHistory, tab);
    VecAppend(*win->tabSelectionHistory, tab);
}

static void InsertHomeTab(MainWindow* win, int idx) {
    SaveCurrentWindowTab(win);
    WindowTab* homeTab = NewHomeTab(win);
    TabInfo* newTab = new TabInfo();
    newTab->text = str::Dup(StrL("Home"));
    newTab->fitToLabel = true;
    newTab->userData = (UINT_PTR)homeTab;
    int insertedIdx = win->tabsCtrl->InsertTab(idx, newTab, true);
    ReportIf(insertedIdx != idx);
    // InsertTab selects without TCN_SELCHANGE.
    UpdateTabWidth(win);
    LoadModelIntoTab(homeTab);
    HomePageTakeFocus(win);
}

// Select an existing Home tab or open one at the front.
void GoToHomeTab(MainWindow* win) {
    if (!win || !win->tabsCtrl || !SettingsUseTabs()) {
        return;
    }
    WindowTab* homeTab = FindHomeTab(win);
    if (homeTab) {
        TabsSelect(win, win->GetTabIdx(homeTab));
        HomePageTakeFocus(win);
        return;
    }

    InsertHomeTab(win, 0);
}

// The "+" button and Ctrl+T open Home after the last tab.
void AddHomeTab(MainWindow* win) {
    if (!win || !win->tabsCtrl || !SettingsUseTabs()) {
        return;
    }
    InsertHomeTab(win, win->TabCount());
}

WindowTab* AddTabToWindow(MainWindow* win, WindowTab* tab, bool deferUpdate) {
    ReportIf(!win);
    if (!win) {
        return nullptr;
    }
    if (!win->tabsCtrl) {
        return nullptr;
    }

    auto* tabs = win->tabsCtrl;
    int idx = win->TabCount();

    tab->canvasRc = win->canvasRc;
    TabInfo* newTab = new TabInfo();
    newTab->text = str::Dup(tab->GetTabTitle());
    newTab->pageText = str::Dup(TabPageSuffixTemp(tab));
    // same full path + size as UpdateTabTitle (was path-only, so size missing until
    // TabsOnChangedDoc for the active tab)
    newTab->tooltip = str::Dup(MakeTabTooltipTemp(tab->filePath, false));
    newTab->userData = (UINT_PTR)tab;
    newTab->isPinned = tab->isPinned;
    newTab->tabColor = tab->tabColor;
    // a failed load can arrive in a tab created for it (ShowLoadErrorInTab)
    newTab->isError = tab->loadState == WindowTab::LoadState::Error;

    int insertedIdx = tabs->InsertTab(idx, newTab, !deferUpdate);
    ReportIf(insertedIdx == -1);
    if (!deferUpdate) {
        tabs->SetSelected(insertedIdx);
        UpdateTabWidth(win);
        UpdateTabLabels(win, nullptr);
    }
    return tab;
}

// The tab control paints from TabInfo::tabColor, so WindowTab::tabColor has to
// be pushed into it whenever it changes. AddTabToWindow() does it at insert
// time, but a document's saved color is only known once it has loaded, well
// after that (issue #5884).
// copy tab->tabColor into the tab control's TabInfo (what it paints from)
void SetTabInfoColor(WindowTab* tab) {
    if (!tab || !tab->win || !tab->win->tabsCtrl) {
        return;
    }
    MainWindow* win = tab->win;
    TabInfo* ti = win->tabsCtrl->GetTab(win->GetTabIdx(tab));
    if (!ti || ti->tabColor == tab->tabColor) {
        return;
    }
    ti->tabColor = tab->tabColor;
    win->tabsCtrl->ScheduleRepaint();
}

// The tab control paints from TabInfo::isError, so it has to be re-synced from
// WindowTab::loadState when a load fails or a reload succeeds
void UpdateTabIsError(WindowTab* tab) {
    if (!tab || !tab->win || !tab->win->tabsCtrl) {
        return;
    }
    MainWindow* win = tab->win;
    TabInfo* ti = win->tabsCtrl->GetTab(win->GetTabIdx(tab));
    bool isError = tab->loadState == WindowTab::LoadState::Error;
    if (!ti || ti->isError == isError) {
        return;
    }
    ti->isError = isError;
    win->tabsCtrl->ScheduleRepaint();
}

// Refresh the tab's title
void TabsOnChangedDoc(MainWindow* win) {
    WindowTab* tab = win->CurrentTab();
    ReportIf(!tab != !win->TabCount());
    if (!tab) {
        return;
    }

    int tabIdx = win->GetTabIdx(tab);
    int selectedIdx = win->tabsCtrl->GetSelected();
    if (tabIdx != selectedIdx) {
        logf("TabsonChangeDoc: tabIdx (%d) != selectedIdx (%d)\n", tabIdx, selectedIdx);
        ReportDebugIf(tabIdx != selectedIdx);
    }
    VerifyWindowTab(win, tab);
    UpdateTabTitle(tab);
}

// Called when we're closing an entire window (quitting)
void TabsOnCloseWindow(MainWindow* win) {
    // TODO: I've seen a crash here where it seems like we've deleted the only main window
    // but somehow we still process Esc and we get here. this might not be enough
    if (!win->tabsCtrl) {
        return;
    }
    // Clear these BEFORE destroying tabs. Deleting a Markdown/CHM tab destroys
    // its WebView2, which pumps messages; canvas WndProc then called AsFixed()
    // on win->ctrl after another tab's DisplayModel had already been freed.
    win->ctrl = nullptr;
    win->currentTabTemp = nullptr;
    auto tabs = win->Tabs();
    // drop TabsCtrl userData first so CurrentTab() is null while WindowTab
    // dtors run (they refresh the annotation filter via CurrentTab)
    win->tabsCtrl->RemoveAllTabs();
    DeleteVecMembers(tabs);
    VecReset(*win->tabSelectionHistory);
}

void SetTabsInTitlebar(MainWindow* win, bool inTitleBar) {
    if (inTitleBar == win->tabsInTitlebar) {
        return;
    }
    win->tabsInTitlebar = inTitleBar;
    win->tabsCtrl->inTitleBar = inTitleBar;
    if (inTitleBar) {
        RelayoutCaption(win);
    }
    uint flags = SWP_FRAMECHANGED | SWP_NOZORDER | SWP_NOSIZE | SWP_NOMOVE;
    SetWindowPos(win->hwndFrame, nullptr, 0, 0, 0, 0, flags);
}

void MoveTab(MainWindow* win, int dir) {
    if (!win) {
        return;
    }
#ifdef SOLOKPDF_PDFIUM
    MoveTabAt(win, win->tabsCtrl->GetSelected(), dir);
#else
    int nTabs = win->TabCount();
    int idx = win->tabsCtrl->GetSelected();
    int newIdx = idx + dir;
    if (newIdx < 0) {
        return;
    }
    if (newIdx >= nTabs) {
        return;
    }
    win->tabsCtrl->SwapTabs(idx, newIdx);
    win->tabsCtrl->SetSelected(newIdx);
    win->tabsCtrl->LayoutTabs();
#endif
}
