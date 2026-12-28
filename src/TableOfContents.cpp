/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

#include "base/Base.h"
#include "gui/Dpi.h"
#include "base/File.h"
#include "base/UITask.h"
#include "base/Win.h"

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
#include "SumatraConfig.h"
#include "DocController.h"
#include "EngineBase.h"
#include "base/GuessFileType.h"
#include "EngineAll.h"
#include "SumatraPDF.h"
#include "MainWindow.h"
#include "DisplayModel.h"
#include "Favorites.h"
#include "AIChatTypes.h"
#include "WindowTab.h"
#include "resource.h"
#include "Commands.h"
#include "Translations.h"
#include "Tabs.h"
#include "Menu.h"
#include "MenuCommon.h"
#include "Accelerators.h"
#include "Theme.h"
#include "FilterHighlightDraw.h"
#include "PageThumbnails.h"
#include "SidebarPanel.h"
#include "SidebarTree.h"
#include "SignatureUI.h"
#include "LayersUI.h"
#include "AnnotFilterToolbar.h"
#include "TableOfContents.h"
#include "TableOfContentsCommon.h"

static void FocusTocFilterEdit(MainWindow* win);

// set tooltip for this item but only if the text isn't fully shown
// TODO: I might have lost something in translation
static void TocCustomizeTooltip(TreeView::GetTooltipEvent* ev) {
    auto* treeView = ev->treeView;
    auto ti = ev->treeItem;
    TocItem* tocItem = (TocItem*)ti;
    IPageDestination* link = tocItem->dest;
    if (!link) {
        return;
    }
    Str path = link->GetValue();
    if (len(path) == 0) {
        path = tocItem->title;
    }
    if (len(path) == 0) {
        return;
    }
    const auto* k = link->GetKind();
    // TODO: TocItem from Chm contain other types
    // we probably shouldn't set TocItem::dest there
    if (k == kindDestinationScrollTo) {
        return;
    }
    if (k == kindDestinationNone) {
        return;
    }

    bool isOk = IsLaunchLinkKind(k) || (k == kindDestinationLaunchEmbedded) || (k == kindDestinationMupdf) ||
                (k == kindDestinationDjVu) || (k == kindDestinationAttachment) || (k == kindDestinationJsMenu);
    ReportIf(!isOk);

    str::Builder infotip;

    // Display the item's full label, if it's overlong
    Rect rcLine, rcLabel;
    treeView->GetItemRect(ev->treeItem, false, rcLine);
    treeView->GetItemRect(ev->treeItem, true, rcLabel);

    // TODO: this causes a duplicate. Not sure what changed
    if (false && rcLine.x + rcLine.dx + 2 < rcLabel.x + rcLabel.dx) {
        Str currInfoTip = treeView->treeModel->Text(ti);
        infotip.Append(currInfoTip);
        infotip.Append(StrL("\r\n"));
    }

    if (kindDestinationLaunchEmbedded == k || kindDestinationAttachment == k) {
        TempStr tmp = fmt(Tr("Attachment: %s").s, path);
        infotip.Append(tmp);
    } else {
        infotip.Append(path);
    }

    ev->text = ToStrTemp(infotip);
}

// Deferred TOC navigation must not hold raw TocItem* / IPageDestination*
// pointers: the TOC tree can be rebuilt or freed before the uitask runs
// (while tab->ctrl still matches), which caused UAF in HandleLink
// (crash 8bfe7adb1000001: EngineMupdf::HandleLink / dest->GetKind).

#if IS_DEBUG
bool TableOfContents_UnitTestSnapshotNamedDest() {
    PageDestination source;
    source.kind = kindDestinationScrollTo;
    source.pageNo = 1;
    source.rect = RectF(2, 3, 4, 5);
    source.zoom = 125;
    source.value = str::Dup(StrL("value"));
    source.name = str::Dup(StrL("https://sumatrapdf.md/issue-5842.html#target-heading"));

    IPageDestination* snapshot = SnapshotDestForDeferredNav(&source, 7);
    bool ok = snapshot && snapshot->GetKind() == kindDestinationScrollTo && PageDestGetPageNo(snapshot) == 1 &&
              snapshot->GetRect() == source.rect && snapshot->GetZoom() == source.zoom &&
              str::Eq(snapshot->GetValue(), source.value) && str::Eq(snapshot->GetName(), source.name);
    delete snapshot;
    return ok;
}
#endif

void GoToTocLink(GoToTocLinkData* d) {
    AutoDelete delData(d);

    auto* tab = d->tab;
    auto* ctrl = d->ctrl;

    // validate tab before dereferencing — it may have been freed
    // while this task was queued (e.g. user closed the tab/window)
    if (!IsWindowTabValid(tab)) {
        return;
    }
    MainWindow* win = tab->win;
    // destination snapshot is invalid if the DocController has been replaced
    if (!ctrl || !IsMainWindowValidAndNotClosing(win) || !IsCurrentTab(win, tab) || tab->ctrl != ctrl) {
        return;
    }

    // make sure that the tree item that the user selected
    // isn't unselected in UpdateTocSelection right again
    win->tocKeepSelection = true;
    if (d->dest) {
        ctrl->HandleLink(d->dest, win->linkHandler);
    } else if (d->pageNo > 0) {
        ctrl->GoToPage(d->pageNo, true);
    }
    win->tocKeepSelection = false;

    // when driven from the command palette the tree wasn't the source of the
    // navigation, so the page-based UpdateTocSelection was suppressed above and
    // the tree still shows the old item. Move the selection to this item now
    // (programmatic SelectItem doesn't re-navigate -- see TocTreeSelectionChanged).
    if (d->selectInTree && win->tocLoaded && win->tocTreeView) {
        TocTree* tree = tab->currToc;
        TocItem* tocItem = nullptr;
        if (tree && tree->root) {
            tocItem = FindTocItemByTitlePage(tree->root, d->title, d->pageNo);
        }
        if (tocItem) {
            TreeView* treeView = win->tocTreeView;
            treeView->EnsureVisible((TreeItem)tocItem);
            treeView->SelectItem((TreeItem)tocItem);
        }
    }
}

static void SetTocModel(MainWindow* win, TocTree* model, Str emptyText = {}) {
    ++win->tocModelGeneration;
    win->tocTreeView->SetTreeModel(model);
    SetSidebarTreeEmptyText(win->tocTreeView, emptyText);
}

void ClearTocBox(MainWindow* win) {
    if (!win->tocLoaded) {
        return;
    }

    // set tocLoaded to false before SetText("") because SetText triggers
    // EN_CHANGE synchronously which calls ApplyTocFilter() re-entrantly
    // and we need it to bail out early
    win->tocLoaded = false;

    SetTocModel(win, nullptr);
    VecReset(win->tocMatchingItems);

    // clear filter state
    delete win->tocFilteredTree;
    win->tocFilteredTree = nullptr;
    if (win->tocFilterEdit) {
        win->tocFilterEdit->SetText(StrL(""));
    }
    SetTocSearchShown(win, false);

    win->currPageNo = 0;
}

// Fill win->tocMatchingItems with every entry that should look "current" for
// bestMatch: all TOC items on the same page, plus the ancestor chain (so a
// nested 6 / 6.1 / 6.1.1 path all highlight together). TreeView still has only
// one selection; extras are painted in OnTocItemStyle when TocHighlightAllMatches.
static void SetTocMultiHighlight(MainWindow* win, TreeView* treeView, TocItem* bestMatch) {
    Vec<TocItem*> next;
    if (gSettings->tocHighlightAllMatches && bestMatch && treeView) {
        // All bookmarks that point at the same page as the best match (the issue's
        // "subsequent" same-page entries that TreeView single-select cannot show).
        if (bestMatch->pageNo >= 1 && treeView->treeModel) {
            CollectTocItemsOnPage(treeView->treeModel, bestMatch->pageNo, next);
        }

        // Ancestor chain (chapter → section → subsection), including bestMatch.
        for (TocItem* p = bestMatch; p; p = p->parent) {
            if (!TocMatchingItemsContains(next, p)) {
                VecAppend(next, p);
            }
        }
    }

    // RelayoutFrame calls this on every resize. Re-invalidating an unchanged
    // set blanks the tree via WM_ERASEBKGND.
    if (TocMatchingItemsEq(win->tocMatchingItems, next)) {
        return;
    }
    win->tocMatchingItems = next;
    if (treeView && treeView->hwnd) {
        HwndInvalidate(treeView->hwnd, false);
    }
}

// TODO: I can't use TreeItem->IsExpanded() because it's not in sync with
// the changes user makes to TreeCtrl
static TocItem* FindVisibleParentTreeItem(TreeView* treeView, TocItem* ti) {
    if (!ti) {
        return nullptr;
    }
    while (true) {
        auto* parent = ti->parent;
        // The hidden root is always expanded.
        if (parent == nullptr || parent == (TocItem*)treeView->treeModel->Root()) {
            return ti;
        }
        if (treeView->IsExpanded((TreeItem)parent)) {
            return ti;
        }
        ti = parent;
    }
    return nullptr;
}

void UpdateTocSelection(MainWindow* win, int currPageNo) {
    if (win->pageThumbs && win->pageThumbs->active) {
        win->pageThumbs->SetCurrentPage(currPageNo);
    }
    auto* treeView = win->tocTreeView;
    if (!win->tocLoaded || !IsSidebarViewShown(win, SidebarView::Bookmarks) || !treeView) {
        return;
    }

    // Browser (WebView2) markdown/HTML docs render a whole file as a single
    // "page" and we can't detect which heading is scrolled into view, so a
    // page-based update would select/highlight every heading in the file. Skip
    // it and leave the TOC selection wherever the user's last click put it.
    if (win->ctrl && win->ctrl->AsMarkdown()) {
        return;
    }

    TocItem* item = nullptr;
    if (win->ctrl && win->ctrl->HasChapters()) {
        item = TreeItemForChapter(treeView->treeModel, win->ctrl->CurrentLocation().chapter, currPageNo);
    }
    if (!item) {
        item = TreeItemForPageNo(treeView->treeModel, currPageNo);
    }
    if (win->tocKeepSelection) {
        // the tree selection is deliberately left alone: the user clicked a
        // bookmark and GoToTocLink set tocKeepSelection so the page change
        // doesn't move the selection off it. The multi-match "current page"
        // highlight is a different thing though and must still follow the page,
        // otherwise the previous page's highlight stays until the sidebar is
        // rebuilt.
        SetTocMultiHighlight(win, treeView, item);
        return;
    }

    // only select the items that are visible i.e. are top nodes or
    // children of expanded node
    TreeItem toSelect = (TreeItem)FindVisibleParentTreeItem(treeView, item);
    treeView->SelectItem(toSelect);
    SetTocMultiHighlight(win, treeView, item);
}

// expand the table of contents tree down to the entry matching the current
// page, then select and scroll to it (issue #1998, like Explorer's
// "Expand to current folder")
void ExpandTocToCurrentPage(MainWindow* win) {
    if (!win || !win->IsDocLoaded()) {
        return;
    }
    // make sure the bookmarks (table of contents) are showing
    ShowSidebarView(win, SidebarView::Bookmarks);
    if (!win->tocLoaded || !IsSidebarViewShown(win, SidebarView::Bookmarks)) {
        return;
    }
    TreeView* treeView = win->tocTreeView;
    int currPageNo = win->ctrl->CurrentPageNo();
    TocItem* item = nullptr;
    if (win->ctrl->HasChapters()) {
        // unresolved chaptered items keep pageNo == -1; match by chapter first
        item = TreeItemForChapter(treeView->treeModel, win->ctrl->CurrentLocation().chapter, currPageNo);
    }
    if (!item) {
        item = TreeItemForPageNo(treeView->treeModel, currPageNo);
    }
    if (!item) {
        return;
    }
    if (!treeView->EnsureVisible((TreeItem)item)) {
        return;
    }
    treeView->SelectItem((TreeItem)item);
    SetTocMultiHighlight(win, treeView, item);
    HwndSetFocus(treeView->hwnd);
}

static void UpdateDocTocExpansionStateRecur(TreeView* treeView, Vec<int>& tocState, TocItem* tocItem) {
    while (tocItem) {
        // items without children cannot be toggled
        if (tocItem->child) {
            // Query loaded items; unloaded ones retain their saved model state.
            bool isExpanded = tocItem->IsExpanded();
            TreeItemExpansion expansion = treeView->GetLoadedExpansion((TreeItem)tocItem);
            if (expansion != TreeItemExpansion::Unavailable) {
                isExpanded = expansion == TreeItemExpansion::Expanded;
            }
            bool wasToggled = isExpanded != tocItem->isOpenDefault;
            if (wasToggled) {
                VecAppend(tocState, tocItem->id);
            }
            UpdateDocTocExpansionStateRecur(treeView, tocState, tocItem->child);
        }
        tocItem = tocItem->next;
    }
}

void UpdateTocExpansionState(Vec<int>& tocState, TreeView* treeView, TocTree* docTree) {
    if (treeView->treeModel != docTree) {
        // CrashMe();
        return;
    }
    VecReset(tocState);
    TocItem* tocItem = docTree->root->child;
    UpdateDocTocExpansionStateRecur(treeView, tocState, tocItem);
}

static void SaveAttachment(WindowTab* tab, Str fileName, int attachmentNo) {
    EngineBase* engine = tab->AsFixed()->GetEngine();
    Str data = EngineMupdfLoadAttachment(engine, attachmentNo);
    if (len(data) == 0) {
        return;
    }
    TempStr dir = path::GetDirTemp(tab->filePath);
    fileName = path::GetBaseNameTemp(fileName);
    TempStr dstPath = path::JoinTemp(dir, fileName);
    SaveDataToFile(tab->win->hwndFrame, dstPath, data);
    str::Free(data);
}

static void OpenEmbeddedFile(WindowTab* tab, Str path) {
    LoadArgs args(path, tab->win);
    args.activateExisting = true;
    args.activateExistingInWindow = true;
    LoadDocument(&args);
}

static void SaveEmbeddedFile(WindowTab* tab, Str srcPath, Str fileName) {
    Str data = LoadEmbeddedPDFFile(srcPath);
    if (len(data) == 0) {
        // TODO: show an error message
        return;
    }
    TempStr dir = path::GetDirTemp(tab->filePath);
    fileName = path::GetBaseNameTemp(fileName);
    TempStr dstPath = path::JoinTemp(dir, fileName);
    SaveDataToFile(tab->win->hwndFrame, dstPath, data);
    str::Free(data);
}

static void TocExpandToLevel(TreeView* tv, int level) {
    if (tv) {
        tv->ExpandToLevel(level);
    }
}

static void TocCollapseAll(TreeView* tv) {
    if (!tv || !tv->hwnd) {
        return;
    }
    tv->ExpandToLevel(1);
    TreeItem root = tv->treeModel->Root();
    if (tv->treeModel->ChildCount(root) == 1) {
        TreeItem first = tv->treeModel->ChildAt(root, 0);
        if (tv->treeModel->ChildCount(first) > 0) {
            tv->ExpandItem(first);
        }
    }
}

static void TocCollapseSameLevel(TreeView* tv, TreeItem ti) {
    if (tv && tv->hwnd) {
        tv->CollapseSiblings(ti);
    }
}

static void TocSetChapterExpanded(TreeView* tv, TreeItem ti, TreeExpansion expansion) {
    if (tv && tv->hwnd) {
        tv->ExpandSubtree(ti, expansion);
    }
}

enum TocMenuAction {
    kTocHighlightOnly = 1,
    kTocGoToBookmark,
    kTocCopyTitle,
    kTocOpenLink,
    kTocFocusSearch,
    kTocClearSearch,
    kTocPageNumbers,
    kTocWrapTitles,
};

static MenuDef tocRowMenu[] = {
    {TrN("Copy Link &Address"), CmdCopyLinkTarget},
    {TrN("Open Embedded PDF"), CmdOpenEmbeddedPDF},
    {TrN("Save Embedded File..."), CmdSaveEmbeddedFile},
    {TrN("Open Attachment"), CmdOpenAttachment},
    {TrN("Save Attachment..."), CmdSaveAttachment},
    {StrL("Add to favorites"), CmdFavoriteAdd},
    {StrL("Remove from favorites"), CmdFavoriteDel},
    {TrN("Expand Chapter"), CmdTocExpandChapter},
    {TrN("Collapse Chapter"), CmdTocCollapseChapter},
    {TrN("Collapse Same Level"), CmdTocCollapseSameLevel},
    {},
};

static MenuDef tocPanelMenu[] = {
    {TrN("Expand All"), CmdExpandAll},
    {TrN("Collapse All"), CmdCollapseAll},
    {TrN("Expand to Level 1"), CmdTocExpandToLevel1},
    {TrN("Expand to Level 2"), CmdTocExpandToLevel2},
    {TrN("Expand to Level 3"), CmdTocExpandToLevel3},
    {TrN("Expand to Current Page"), CmdExpandToCurrentPage},
    {},
};

static Str TocMenuTitle(Str title, Str japanese) {
    return str::Eq(trans::GetCurrentLangCode(), StrL("ja")) ? japanese : title;
}

static HMENU AppendTocGroup(HMENU popup, Str title, Str japanese) {
    HMENU group = CreatePopupMenu();
    if (!group) {
        return popup;
    }
    if (!AppendMenuW(popup, MF_POPUP, (UINT_PTR)group, CWStrTemp(TocMenuTitle(title, japanese)))) {
        DestroyMenu(group);
        return popup;
    }
    return group;
}

static void AppendTocAction(HMENU menu, TocMenuAction action, Str title, Str japanese, UINT flags = MF_STRING) {
    AppendMenuW(menu, flags, action, CWStrTemp(TocMenuTitle(title, japanese)));
}

void AppendTocSettings(HMENU popup) {
    uint flags = MF_STRING | (gSettings->tocHighlightAllMatches ? MF_UNCHECKED : MF_CHECKED);
    AppendTocAction(popup, kTocHighlightOnly, Tr("Highlight Only the Current Item"), StrL("現在の項目だけをハイライト"),
                    flags);
    flags = MF_STRING | (gSettings->showTocPageNumbers ? MF_CHECKED : MF_UNCHECKED);
    AppendTocAction(popup, kTocPageNumbers, Tr("Show Page Numbers"), StrL("ページ番号を表示"), flags);
    flags = MF_STRING | (gSettings->tocWrapText ? MF_CHECKED : MF_UNCHECKED);
    AppendTocAction(popup, kTocWrapTitles, Tr("Wrap Outline Titles"), StrL("見出しを折り返す"), flags);
}

bool HandleTocSetting(int cmd) {
    if (cmd == kTocPageNumbers) {
        SetSettingsValueFromStr(StrL("ShowTocPageNumbers"),
                                gSettings->showTocPageNumbers ? StrL("false") : StrL("true"));
        return true;
    }
    if (cmd == kTocWrapTitles) {
        SetSettingsValueFromStr(StrL("TocWrapText"), gSettings->tocWrapText ? StrL("false") : StrL("true"));
        return true;
    }
    if (cmd != kTocHighlightOnly) {
        return false;
    }
    SetSettingsValueFromStr(StrL("TocHighlightAllMatches"),
                            gSettings->tocHighlightAllMatches ? StrL("false") : StrL("true"));
    return true;
}

static int TrackTocMenu(MainWindow* win, HMENU popup, Point pt) {
    int cmd = TrackPopupMenu(popup, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, win->hwndFrame, nullptr);
    DestroyMenu(popup);
    if (IsMainWindowValidAndNotClosing(win) && HandleTocSetting(cmd)) {
        return 0;
    }
    return cmd;
}

static void SetTocFavoritesMenu(HMENU popup, DocController* ctrl, int pageNo) {
    if (pageNo < 1 || !CanAccessDisk() || !HasPermission(Perm::SavePreferences)) {
        MenuRemove(popup, CmdFavoriteAdd);
        MenuRemove(popup, CmdFavoriteDel);
        return;
    }

    bool isFavorite = IsPageInFavorites(ctrl->GetFilePath(), pageNo, ctrl);
    TempStr title;
    if (ctrl->HasChapters()) {
        Location loc = ctrl->LocationFromPageNo(pageNo);
        Str label =
            isFavorite ? Tr("Remove chapter %d page %d from favorites") : Tr("Add chapter %d page %d to favorites");
        title = fmt(label.s, loc.chapter, loc.page);
    } else {
        Str label = isFavorite ? Tr("Remove page %s from favorites") : Tr("Add page %s to favorites");
        title = fmt(label.s, ctrl->GetPageLabeTemp(pageNo));
    }
    int cmd = isFavorite ? CmdFavoriteDel : CmdFavoriteAdd;
    MenuRemove(popup, isFavorite ? CmdFavoriteAdd : CmdFavoriteDel);
    MenuSetText(popup, cmd, AppendAccelKeyToMenuStringTemp(title, cmd));
}

static void TocContextMenu(ContextMenuEvent* ev) {
    MainWindow* win = FindMainWindowByHwnd(ev->w->hwnd);
    if (!win || !win->ctrl || !win->tocLoaded) {
        return;
    }
    DocController* ctrl = win->ctrl;
    WindowTab* tab = win->CurrentTab();
    u64 generation = win->tocModelGeneration;

    Point pt = ev->mouseScreen;
    auto* tree = win->tocTreeView;
    TreeItem ti;
    if (ev->mouseWindow == Point{-1, -1}) {
        ti = GetOrSelectTreeItemAtPos(ev, pt);
        if (pt == Point{-1, -1}) {
            pt = HwndClientToScreen(tree->hwnd, {});
        }
    } else {
        ti = tree->GetItemAt(ev->mouseWindow.x, ev->mouseWindow.y);
    }
    auto* item = (TocItem*)ti;
    IPageDestination* dest = item ? item->dest : nullptr;
    Kind destKind = dest ? dest->GetKind() : nullptr;
    bool link = PageDestHasAddress(dest);
    bool attachment = destKind == kindDestinationAttachment;
    bool embedded = destKind == kindDestinationLaunchEmbedded;
    int pageNo = 0;
    if (item && !link && !attachment && !embedded) {
        int destPage = dest ? PageDestGetPageNo(dest) : 0;
        pageNo = destPage > 0 ? destPage : item->pageNo;
    }

    Str embeddedPath = embedded ? dest->GetValue() : Str{};
    Str fileName = attachment || embedded ? dest->GetName() : Str{};
    bool diskAccess = CanAccessDisk();
    bool canCopy = HasPermission(Perm::CopySelection);
    int attachmentNo = attachment ? ((PageDestination*)dest)->attachmentNo : -1;
    bool canSaveAttachment = diskAccess && attachmentNo >= 0 && tab->AsFixed() && len(fileName) > 0;
    bool canSaveEmbedded = diskAccess && len(fileName) > 0 && str::StartsWith(embeddedPath, tab->filePath) &&
                           ParseEmbeddedPdfName(embeddedPath).streamNoStr;
    bool pdf = str::EndsWithI(fileName, StrL(".pdf"));

    HMENU popup = CreatePopupMenu();
    if (!popup) {
        return;
    }
    if (item) {
        if (!link && !attachment && !embedded && (pageNo > 0 || (dest && dest->loc.chapter >= 1))) {
            AppendTocAction(popup, kTocGoToBookmark, Tr("Go to Item"), StrL("この項目へ移動"));
        }
        if (link && (diskAccess || (gPluginMode && destKind == kindDestinationLaunchURL))) {
            AppendTocAction(popup, kTocOpenLink, Tr("Open Link"), StrL("リンクを開く"));
        }
        if (canCopy && len(item->title) > 0) {
            AppendTocAction(popup, kTocCopyTitle, Tr("Copy Item Title"), StrL("見出しをコピー"));
        }
        BuildMenuFromDef(tocRowMenu, popup, nullptr);
        if (!canCopy || !link) {
            MenuRemove(popup, CmdCopyLinkTarget);
        }
        if (!canSaveEmbedded) {
            MenuRemove(popup, CmdSaveEmbeddedFile);
        }
        if (!canSaveEmbedded || !pdf) {
            MenuRemove(popup, CmdOpenEmbeddedPDF);
        }
        if (!canSaveAttachment) {
            MenuRemove(popup, CmdSaveAttachment);
        }
        if (!canSaveAttachment || !pdf) {
            MenuRemove(popup, CmdOpenAttachment);
        }
        if (!item->child) {
            MenuRemove(popup, CmdTocExpandChapter);
            MenuRemove(popup, CmdTocCollapseChapter);
        }
        SetTocFavoritesMenu(popup, ctrl, pageNo);
        AppendMenuW(popup, MF_SEPARATOR, 0, nullptr);
    }
    if (tree->treeModel) {
        HMENU expansion = item ? AppendTocGroup(popup, Tr("Outline Expansion"), StrL("目次全体の展開")) : popup;
        BuildMenuFromDef(tocPanelMenu, expansion, nullptr);
    }
    if (win->tocFilterEdit) {
        AppendTocAction(popup, kTocFocusSearch, Tr("Search Outline"), StrL("目次を検索"));
        if (len(win->tocFilterEdit->GetTextTemp()) > 0) {
            AppendTocAction(popup, kTocClearSearch, Tr("Clear Outline Search"), StrL("目次検索を解除"));
        }
    }

    if (!item && GetMenuItemCount(popup) > 0) {
        AppendMenuW(popup, MF_SEPARATOR, 0, nullptr);
    }
    AppendTocSettings(item ? AppendTocGroup(popup, Tr("Display Options"), StrL("表示設定")) : popup);

    int cmd = TrackTocMenu(win, popup, pt);
    // The popup runs a message loop. A filter change or document reload can free the clicked row.
    if (!cmd || !IsMainWindowValidAndNotClosing(win) || win->ctrl != ctrl || win->CurrentTab() != tab ||
        win->tocModelGeneration != generation || !IsSidebarViewShown(win, SidebarView::Bookmarks)) {
        return;
    }
    switch (cmd) {
        case kTocGoToBookmark:
        case kTocOpenLink:
            tree->SelectItem(ti);
            GoToTocTreeItem(win, item, true);
            break;
        case kTocCopyTitle:
            CopyTextToClipboard(item->title);
            break;
        case CmdCopyLinkTarget:
            CopyTextToClipboard(CleanupURLForClipbardCopyTemp(dest->GetValue()));
            break;
        case kTocFocusSearch:
            FocusTocFilterEdit(win);
            break;
        case kTocClearSearch:
            win->tocFilterEdit->SetText(StrL(""));
            break;
        case CmdExpandAll:
            win->tocTreeView->ExpandAll();
            break;
        case CmdCollapseAll:
            TocCollapseAll(win->tocTreeView);
            break;
        case CmdTocExpandToLevel1:
            TocExpandToLevel(win->tocTreeView, 1);
            break;
        case CmdTocExpandToLevel2:
            TocExpandToLevel(win->tocTreeView, 2);
            break;
        case CmdTocExpandToLevel3:
            TocExpandToLevel(win->tocTreeView, 3);
            break;
        case CmdTocCollapseSameLevel:
            TocCollapseSameLevel(win->tocTreeView, ti);
            break;
        case CmdTocExpandChapter:
            TocSetChapterExpanded(win->tocTreeView, ti, TreeExpansion::Expand);
            break;
        case CmdTocCollapseChapter:
            TocSetChapterExpanded(win->tocTreeView, ti, TreeExpansion::Collapse);
            break;
        case CmdExpandToCurrentPage:
            ExpandTocToCurrentPage(win);
            break;
        case CmdFavoriteAdd:
            AddFavoriteWithLabelAndName(win, pageNo, ctrl->GetPageLabeTemp(pageNo), item->title);
            break;
        case CmdFavoriteDel:
            DelFavorite(ctrl->GetFilePath(), pageNo, ctrl);
            break;
        case CmdSaveEmbeddedFile: {
            SaveEmbeddedFile(tab, embeddedPath, fileName);
        } break;
        case CmdOpenEmbeddedPDF:
            OpenEmbeddedFile(tab, embeddedPath);
            break;
        case CmdSaveAttachment: {
            SaveAttachment(tab, fileName, attachmentNo);
            break;
        }
        case CmdOpenAttachment: {
            OpenAttachment(tab, fileName, attachmentNo);
        }
    }
}

static void OnTocItemFont(TreeView::ItemFontEvent*);
static void OnTocItemStyle(TreeView::ItemStyleEvent*);
static void UpdateSidebarColors(MainWindow*);

void UpdateTocColors(MainWindow* win) {
    if (!win->tocTreeView) {
        return;
    }
    Color text = ThemeWindowTextColor();
    win->tocTreeView->SetColors(text, ThemePanelColor());
    ApplyCtrlColors(win->tocFilterEdit);
    win->tocFilterEdit->SetCueColor(ThemeWindowTextDisabledColor());
    UpdateSidebarColors(win);
}

void LoadTocTree(MainWindow* win) {
    WindowTab* tab = win->CurrentTab();
    if (!tab) {
        ReportIf(true);
        return;
    }

    if (win->tocLoaded) {
        return;
    }

    if (tab->ctrl && EngineMupdfHeadingTocPending(tab->GetEngine()) && !tab->ctrl->HasToc()) {
        SetSidebarTreeEmptyText(win->tocTreeView, Tr("Building outline…"));
        return;
    }

    // clear filter when loading new toc
    // null out currToc first so that SetText("") callback doesn't use stale pointer
    delete win->tocFilteredTree;
    win->tocFilteredTree = nullptr;
    tab->currToc = nullptr;
    if (win->tocFilterEdit) {
        win->tocFilterEdit->SetText(StrL(""));
    }
    SetTocSearchShown(win, false);

    auto* tocTree = tab->ctrl ? tab->ctrl->GetToc() : nullptr;
    if (!tocTree || !tocTree->root || !tocTree->root->child) {
        SetSidebarTreeEmptyText(win->tocTreeView, {});
        return;
    }

    tab->currToc = tocTree;
    win->tocLoaded = true;

    // consider a ToC tree right-to-left if a more than half of the
    // alphabetic characters are in a right-to-left script
    int l2r = 0, r2l = 0;
    GetLeftRightCounts(tocTree->root, l2r, r2l);
    bool isRTL = r2l > l2r;

    TreeView* treeView = win->tocTreeView;
    treeView->SetDirection(isRTL ? TreeDirection::RightToLeft : TreeDirection::LeftToRight);

    UpdateTocColors(win);
    SetInitialExpandState(tocTree->root, tab->tocState);
    AutoExpandTopLevelItems(tocTree->root->child);

    treeView->onGetItemFont = MkFunc1Void(OnTocItemFont);
    treeView->onGetItemStyle = MkFunc1Void(OnTocItemStyle);
    SetTocModel(win, tocTree);
    if (SidebarPanel* p = SidebarPanelShowing(win, SidebarView::Bookmarks)) {
        RelayoutSidebarPanel(p);
    }
}

// The controller swapped in a different TocTree (the markdown / html TOC is
// built in the background, see MarkdownModel). Show the new one, keeping the
// selection on the same entry when it's still there.
// Must not return while anything still points into the old tree: the caller
// deletes it as soon as we're done.
void ReloadTocTree(WindowTab* tab) {
    MainWindow* win = tab ? tab->win : nullptr;
    if (!win) {
        return;
    }
    // the tree view only ever shows the current tab; another tab picks up the
    // new tree when it's switched to
    if (!IsCurrentTab(win, tab) || !win->tocLoaded) {
        tab->currToc = nullptr;
        return;
    }

    // the items are about to be freed, so remember the selection the way the
    // user sees it rather than by pointer
    TreeView* treeView = win->tocTreeView;
    TempStr selTitle;
    int selPageNo = 0;
    if (treeView) {
        auto* sel = (TocItem*)treeView->GetSelection();
        if (sel) {
            selTitle = str::DupTemp(sel->title);
            selPageNo = sel->pageNo;
        }
    }
    int currPageNo = win->currPageNo;

    ClearTocBox(win);
    LoadTocTree(win);

    if (!treeView || !tab->currToc) {
        return;
    }
    TocItem* toSelect = nullptr;
    if (selTitle) {
        toSelect = FindTocItemByTitleAndPage(tab->currToc->root, selTitle, selPageNo);
    }
    if (toSelect) {
        treeView->SelectItem((TreeItem)toSelect);
        SetTocMultiHighlight(win, treeView, toSelect);
        return;
    }
    // nothing matched (or nothing was selected): fall back to the current page
    UpdateTocSelection(win, currPageNo);
}

static void OnTocItemFont(TreeView::ItemFontEvent* ev) {
    auto* item = (TocItem*)ev->treeItem;
    if (!item) return;
    if (gSettings->showTocPageNumbers && item->pageNo > 0) {
        MainWindow* win = FindMainWindowByHwnd(ev->treeView->hwnd);
        if (win && win->ctrl && win->ctrl->ValidPageNo(item->pageNo)) {
            ev->trailingLabel = win->ctrl->GetPageLabeTemp(item->pageNo);
        }
    }
    if (!item->fontFlags) return;
    bool bold = bit::IsSet(item->fontFlags, kFontBitBold);
    bool italic = bit::IsSet(item->fontFlags, kFontBitItalic);
    ev->font = GetAppTreeFontExForDpi(ev->dpi, bold, italic);
}

static void OnTocItemStyle(TreeView::ItemStyleEvent* ev) {
    auto* item = (TocItem*)ev->treeItem;
    if (!item) return;
    TreeView* tree = ev->treeView;
    MainWindow* win = FindMainWindowByHwnd(tree->hwnd);
    bool selected = ev->selected;
    Color bg = IsSpecialColor(tree->bgColor) ? ThemePanelColor() : tree->bgColor;
    // the current page's entries and their parents take a bar, not the
    // selection's fill, so the selection stays one row (ADR-026)
    if (TocItemIsMultiHighlight(win, item)) {
        ev->markColor = ThemeSelectionEdgeOn(bg);
    }
    if (selected && ev->focused && ThemeUsesHighContrastColors()) {
        ev->bgColor = GetSysColor(COLOR_HIGHLIGHT);
        ev->textColor = GetSysColor(COLOR_HIGHLIGHTTEXT);
        ev->focusOutline = true;
    } else if (selected) {
        Color text = IsSpecialColor(tree->textColor) ? ThemeWindowTextColor() : tree->textColor;
        ev->bgColor = ThemeSelectionBg(bg);
        ev->textColor = ThemeSelectionText(ev->bgColor, text);
    } else if (item->color != kColorUnset) {
        ev->textColor = item->color;
    }
    if (!selected && ev->hot && !ThemeUsesHighContrastColors()) {
        ev->bgColor = ThemeHoverColorOn(tree->bgColor);
    }
    // page numbers are secondary to the titles (ADR-024); a selected row keeps
    // its text color on the selection fill
    if (!selected) {
        Color rowBg = IsSpecialColor(ev->bgColor) ? bg : ev->bgColor;
        ev->labelColor = ThemePageNumberOn(rowBg);
    }
}

// disabled because of https://github.com/sumatrapdfreader/sumatrapdf/issues/2202
// it was added for https://github.com/sumatrapdfreader/sumatrapdf/issues/1716
// but unclear if its still needed
// this calls GoToTocLinkTask) which will eventually call GoToPage()
// which adds nav point. Maybe I should not add nav point
// if going to the same page?
// set when a mouse click changed the tree selection (handled by
// TocTreeSelectionChanged), so the NM_CLICK that follows doesn't navigate again
static bool gTocSelChangedByMouseClick = false;

static void TocTreeClick(TreeView::ClickEvent* ev) {
    bool handledBySelChange = gTocSelChangedByMouseClick;
    gTocSelChangedByMouseClick = false;
    // A normal click changes the selection and is handled by
    // TocTreeSelectionChanged. Clicking the item that is already selected fires
    // no selection-change notification, so handle that here to let the user
    // re-click the current bookmark to jump back to its page (#2465).
    if (ev->isDblClick || !ev->treeItem || handledBySelChange) {
        return;
    }
    MainWindow* win = FindMainWindowByHwnd(ev->treeView->hwnd);
    if (!win) {
        ReportIf(true);
        return;
    }
    GoToTocTreeItem(win, (TocItem*)ev->treeItem, true);
}

static void TocTreeSelectionChanged(TreeView::SelectionChangedEvent* ev) {
    MainWindow* win = FindMainWindowByHwnd(ev->treeView->hwnd);
    if (!win) {
        ReportIf(true);
        return;
    }

    // When the focus is set to the toc window the first item in the treeview is automatically
    // selected and a TVN_SELCHANGEDW notification message is sent with the special code pnmtv->action ==
    // 0x00001000. We have to ignore this message to prevent the current page to be changed.
    // The case pnmtv->action==TVC_UNKNOWN is ignored because
    // it corresponds to a notification sent by
    // the function TreeView_DeleteAllItems after deletion of the item.
    bool shouldHandle = ev->byKeyboard || ev->byMouse;
    if (!shouldHandle) {
        return;
    }
    if (ev->byMouse) {
        // remember that this click already navigated, so the following
        // NM_CLICK (TocTreeClick) doesn't navigate a second time (#2465)
        gTocSelChangedByMouseClick = true;
    }
    bool allowExternal = ev->byMouse;
    GoToTocTreeItem(win, (TocItem*)ev->selectedItem, allowExternal);
}

// Tab / Ctrl+Tab focus movement (also reused by Favorites tree)
void TocTreeKeyDown2(TreeView::KeyDownEvent* ev);

static void FocusTocFilterEdit(MainWindow* win) {
    if (!win || !win->tocFilterEdit || !win->tocFilterEdit->hwnd) {
        return;
    }
    SetTocSearchShown(win, true);
    EditSetFocus(win->tocFilterEdit);
    EditSetCursorPosAtEnd(win->tocFilterEdit);
}

// Select the first top-level bookmark (Down from the search box).
static void SelectFirstTocTreeItem(MainWindow* win) {
    TreeView* tv = win ? win->tocTreeView : nullptr;
    if (!tv || !tv->treeModel || !tv->hwnd) {
        return;
    }
    TreeModel* tm = tv->treeModel;
    TreeItem root = tm->Root();
    if (tm->ChildCount(root) == 0) {
        return;
    }
    TreeItem first = tm->ChildAt(root, 0);
    tv->SelectItem(first);
    tv->EnsureVisible(first);
}

// TOC tree keyboard: Esc hides the search and its filter; Up on first row returns
// to the shown search box. Tab (and Ctrl+Tab) stay in TocTreeKeyDown2 so Favorites can
// reuse that path.
static void TocTreeKeyDown(TreeView::KeyDownEvent* ev) {
    MainWindow* win = FindMainWindowByHwnd(ev->treeView->hwnd);
    if (ev->keyCode == VK_ESCAPE) {
        if (win && win->tocFilterEdit) {
            SetTocSearchShown(win, false);
            ev->result = 1;
            return;
        }
    }
    if (ev->keyCode == VK_UP && win && win->tocFilterEdit && win->tocSearchShown) {
        TreeItem sel = ev->treeView->GetSelection();
        if (sel && sel == ev->treeView->FirstItem()) {
            FocusTocFilterEdit(win);
            ev->result = 1;
            return;
        }
    }
    TocTreeKeyDown2(ev);
}

void TocTreeKeyDown2(TreeView::KeyDownEvent* ev) {
    if (ev->keyCode != VK_TAB) {
        ev->result = 0;
        return;
    }

    MainWindow* win = FindMainWindowByHwnd(ev->treeView->hwnd);
    if (win->tabsVisible && IsCtrlPressed()) {
        TabsOnCtrlTab(win, IsShiftPressed());
        ev->result = 1;
        return;
    }
    AdvanceFocus(win);
    ev->result = 1;
}

static void ApplyTocFilter(MainWindow* win, Str filter) {
    if (!win->tocLoaded) {
        return;
    }
    WindowTab* tab = win->CurrentTab();
    if (!tab || !tab->currToc) {
        return;
    }
    // free previous filtered tree
    delete win->tocFilteredTree;
    win->tocFilteredTree = nullptr;

    TocTree* origTree = tab->currToc;

    StrVec words;
    if (filter) {
        SplitFilterToWords(filter, words);
    }
    if (len(words) == 0) {
        // restore original tree
        SetInitialExpandState(origTree->root, tab->tocState);
        SetTocModel(win, origTree);
        return;
    }

    TocItem* filteredItems = FilterTocItemRec(origTree->root, words);
    if (!filteredItems) {
        SetTocModel(win, nullptr, Tr("No matching outline entries"));
        return;
    }
    // TreeView populates Root()'s children only (the root itself is invisible).
    // Promote-filter returns a sibling list of matching items, so wrap them in
    // a dummy root — same shape every engine uses for the unfiltered TocTree.
    auto* wrapRoot = AllocTocItem(nullptr, {}, 0);
    wrapRoot->child = filteredItems;
    for (TocItem* c = filteredItems; c; c = c->next) {
        c->parent = wrapRoot;
    }
    auto* filteredTree = new TocTree(wrapRoot);
    win->tocFilteredTree = filteredTree;
    SetTocModel(win, filteredTree);
}

void TocFilterChanged(MainWindow* win) {
    Edit* edit = win->tocFilterEdit;
    if (!edit) {
        return;
    }
    TempStr filter = edit->GetTextTemp();
    ApplyTocFilter(win, filter);
}

static void OnTocFilterTextChanged(MainWindow* win) {
    TocFilterChanged(win);
}

static LRESULT CALLBACK WndProcTocFilterEdit(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR /*subclassId*/,
                                             DWORD_PTR data) {
    MainWindow* win = (MainWindow*)data;
    if (msg == WM_KEYDOWN) {
        if (wp == VK_DOWN) {
            // move into the tree: first top-level bookmark
            if (win && win->tocTreeView) {
                SelectFirstTocTreeItem(win);
                HwndSetFocus(win->tocTreeView->hwnd);
            }
            return 0;
        }
        if (wp == VK_ESCAPE) {
            Edit* edit = win ? win->tocFilterEdit : nullptr;
            if (edit) {
                TempStr txt = edit->GetTextTemp();
                if (txt && len(txt) > 0) {
                    edit->SetText(StrL(""));
                    // onTextChanged will fire and restore the tree
                    return 0;
                }
                // empty: hide the search, the tree takes the keyboard
                SetTocSearchShown(win, false);
                if (win->tocTreeView) {
                    SetFocus(win->tocTreeView->hwnd);
                }
                return 0;
            }
        }
        if (wp == VK_RETURN) {
            // prevent ding; navigation is done from the tree
            return 0;
        }
    }
    if (msg == WM_CHAR && (wp == VK_RETURN || wp == '\r' || wp == '\n')) {
        return 0;
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
}

// The Bookmarks and Thumbnails views; a sidebar panel shows them (SidebarPanel.cpp)
// the visible bookmark rows, for tests: "OK rowDy=18 width=240 wrap=1", then
// "row y=0 dy=36 title=..." each (#1139)
TempStr TocRowsResultTemp(int* exitCodeOut) {
    *exitCodeOut = 2;
    MainWindow* win = len(gWindows) > 0 ? gWindows[0] : nullptr;
    TreeView* tv = win ? win->tocTreeView : nullptr;
    if (!tv || !tv->hwnd || !win->tocLoaded) {
        return str::DupTemp(StrL("NOTREADY no-toc\n"));
    }
    *exitCodeOut = 0;
    HWND hwnd = tv->hwnd;
    str::Builder out;
    int width = HwndClientRect(hwnd).dx;
    out.Append(fmt("OK rowDy=%d width=%d wrap=%d\n", tv->ItemHeight(), width, tv->wrapText ? 1 : 0));
    for (TreeItem ti = tv->FirstVisible(); ti; ti = tv->NextVisible(ti)) {
        Rect rc{};
        tv->GetItemRect(ti, false, rc);
        TocItem* item = (TocItem*)ti;
        out.Append(fmt("row y=%d dy=%d title=%s\n", rc.y, rc.dy, item->title));
    }
    return ToStrTemp(out);
}

void CreateToc(MainWindow* win) {
    HWND parent = win->sidebarPanel->hwnd;
    auto* filterEdit = new Edit();
    {
        Edit::CreateArgs eargs;
        eargs.parent = parent;
        eargs.ctrlSurface = CtrlSurface::Chrome;
        eargs.cueText = Tr("Search Outline");
        eargs.font = GetAppFont();
        filterEdit->Create(eargs);
    }
    win->tocFilterEdit = filterEdit;
    filterEdit->onTextChanged = MkFunc0(OnTocFilterTextChanged, win);
    SetWindowSubclass(filterEdit->hwnd, WndProcTocFilterEdit, NextSubclassId(), (DWORD_PTR)win);

    TreeView* treeView = CreateVirtualSidebarTree(SidebarTreeKind::Bookmarks, Tr("Outline"));
    treeView->lazyChildren = true;
    TreeView::CreateArgs args;
    args.parent = parent;
    args.font = GetAppTreeFont();
    args.fullRowSelect = true;
    args.exStyle = 0;
    args.isRtl = IsUIRtl();

    auto fn = MkFunc1Void(TocContextMenu);
    treeView->onContextMenu = fn;
    treeView->onSelectionChanged = MkFunc1Void(TocTreeSelectionChanged);
    treeView->onKeyDown = MkFunc1Void(TocTreeKeyDown);
    treeView->onGetTooltip = MkFunc1Void(TocCustomizeTooltip);
    treeView->onClick = MkFunc1Void(TocTreeClick);

    treeView->Create(args);
    ReportIf(!treeView->hwnd);
    win->tocTreeView = treeView;
    ApplyBookmarkRowSettings(treeView);

    // the filter edit over the tree, which takes the remaining height; hidden
    // until asked for (SetTocSearchShown)
    auto* vbox = new VBox();
    vbox->alignMain = MainAxisAlign::MainStart;
    vbox->alignCross = CrossAxisAlign::Stretch;
    ILayout* filterRow = PadSidebarItem(filterEdit, parent);
    filterRow->SetVisibility(Visibility::Collapse);
    vbox->AddChild(filterRow);
    vbox->AddChild(PadSidebarTree(treeView, parent), 1);
    win->tocViewLayout = vbox;
    win->tocFilterRow = filterRow;

    int dpi = DpiGetForHwnd(parent);
    win->pageThumbs = new PageThumbnailsCtrl(win, GetAppFont(), dpi, ThumbnailsHost::Sidebar);
    win->pageThumbs->SetIsVisible(false);
    CreateSignaturesCtrl(win);
    CreateLayersCtrl(win);
    CreateAnnotsView(win);

    UpdateTocColors(win);
    WatchWindowTheme(treeView->hwnd, MkFunc0(UpdateTocColors, win));
}

//--- Thumbnails view

bool CanShowThumbnails(WindowTab* tab) {
    return tab && tab->IsDocLoaded() && tab->AsFixed();
}

static void UpdateSidebarColors(MainWindow* win) {
    if (!win->pageThumbs) {
        return;
    }
    win->pageThumbs->SetColor(kColListText, ThemeWindowTextColor());
    win->pageThumbs->SetColor(kColListBg, ThemePanelColor());
    SignaturesCtrlColorsAndDpi(win, DpiGetForHwnd(win->hwndFrame));
    LayersCtrlColorsAndDpi(win, DpiGetForHwnd(win->hwndFrame));
    AnnotsViewColorsAndDpi(win, DpiGetForHwnd(win->hwndFrame));
    SigBarUpdate(win);
    UpdateSidebarPanelsIcons(win);
}

// the thumbnails render while a sidebar panel shows them
void UpdateSidebarThumbnails(MainWindow* win) {
    PageThumbnailsCtrl* thumbs = win->pageThumbs;
    if (!thumbs) {
        return;
    }
    WindowTab* tab = win->CurrentTab();
    if (!IsSidebarViewShown(win, SidebarView::Thumbnails) || !CanShowThumbnails(tab)) {
        thumbs->Deactivate();
        return;
    }
    DisplayModel* dm = tab->AsFixed();
    if (thumbs->tab != tab || thumbs->dm != dm || thumbs->pageCount != dm->PageCount()) {
        thumbs->SetTab(tab);
    }
    thumbs->Activate();
}

// Keys the focused thumbnails handle rather than the canvas: Up / Down. The
// message loop skips accelerators for them
bool ThumbnailsTakeKey(MainWindow* win, HWND hwnd, WPARAM key) {
    SidebarPanel* p = win ? SidebarPanelShowing(win, SidebarView::Thumbnails) : nullptr;
    if (!p || hwnd != p->hwnd || !CanShowThumbnails(win->CurrentTab())) {
        return false;
    }
    if (IsCtrlPressed() || IsAltPressed()) {
        return false;
    }
    return key == VK_UP || key == VK_DOWN;
}

// The document is going away: the thumbnails let go of it
void ClearSidebarThumbnails(MainWindow* win) {
    if (!win->pageThumbs) {
        return;
    }
    win->pageThumbs->Deactivate();
    win->pageThumbs->SetTab(nullptr);
}

// pages were moved, inserted or removed: the thumbnails start over
void SidebarPagesChanged(MainWindow* win) {
    PageThumbnailsCtrl* thumbs = win->pageThumbs;
    if (!thumbs || !IsCurrentTab(win, thumbs->tab)) {
        return;
    }
    thumbs->SetTab(thumbs->tab);
}
