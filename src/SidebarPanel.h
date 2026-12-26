/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

enum class SidebarPanelKind {
    // the sidebar: per tab, shown or not (WindowTab::showToc) and its view
    Sidebar,
    // the full-window Favorites tab: only favorites, no view icons
    FavoritesTab,
};

// The sidebar's one panel (ADR-027): a header with an icon per view and, for
// Outline, Annotations and Favorites, a search toggle above the view it shows. The views
// (bookmarks tree, page thumbnails, annotations, favorites tree) are the
// window's; the Favorites tab borrows its view.
//
//   +-----------------------+
//   | [B] [T] [F]       [S] |  header: B selected
//   | [search outline    ]  |  only while S is on
//   | tree ...              |  the view
//   +-----------------------+
struct SidebarPanel {
    MainWindow* win = nullptr;
    SidebarPanelKind kind = SidebarPanelKind::Sidebar;
    SidebarView view = SidebarView::Bookmarks;
    HWND hwnd = nullptr;
    UINT_PTR subclassId = 0;
    // VBox(header, view); the view's layout isn't owned, it's the window's
    VBox* layout = nullptr;
    Wrap* header = nullptr;
    VirtRoot* root = nullptr;
    VirtIconButton* viewBtns[kSidebarViewCount]{};
    VirtIconButton* searchBtn = nullptr;
    // keeps the Favorites tab header's height while the view is unattached
    Spacer* headerStrut = nullptr;
    // stands in for the view while the panel shows none
    ILayout* noView = nullptr;
    // the view's layout now in the panel (layout's second child)
    ILayout* hosted = nullptr;
    Edit* propertiesEdit = nullptr;
    ILayout* propertiesLayout = nullptr;
    u64 propertiesDocId = 0;
    bool propertiesDocked = false;
    HwndSlot* findSlot = nullptr;
};

SidebarPanel* CreateSidebarPanel(MainWindow*, SidebarPanelKind);
void DeleteSidebarPanel(SidebarPanel*);
void LayoutSidebarPanel(SidebarPanel*);
void RelayoutSidebarPanel(SidebarPanel*);
bool IsSidebarViewAvailable(MainWindow*, SidebarView);
SidebarPanel* SidebarPanelShowing(MainWindow*, SidebarView);
bool IsSidebarViewShown(MainWindow*, SidebarView);
void TakeLegacySidebarSettings();
bool UseLegacySidebarView(MainWindow*, WindowTab*, bool showToc);
void AttachSidebarViews(MainWindow*);
void ApplySidebarPanels(MainWindow*);
void ShowSidebarView(MainWindow*, SidebarView);
void HideSidebarView(MainWindow*, SidebarView);
bool IsSidebarShown(MainWindow*);
void ToggleSidebar(MainWindow*);
bool ShowPropertiesDock(MainWindow*);
bool ClosePropertiesDock(MainWindow*);
bool PropertiesDockVisible(MainWindow*);
bool FindDockVisible(MainWindow*);
HWND FindDockHwnd(MainWindow*);
void SetSidebarFind(MainWindow*, HWND);
Point SidebarListMenuPos(VirtListBox*, int row);
void FocusSidebarPanel(SidebarPanel*);
HWND SidebarPanelFocusHwnd(SidebarPanel*);
bool SidebarPanelHasFocus(SidebarPanel*);
void SetTocSearchShown(MainWindow*, bool show);
void ToggleOutlineSearch(MainWindow*);
void SetFavSearchShown(MainWindow*, Visibility);
void ToggleFavoritesSearch(MainWindow*);
void UpdateSidebarPanelsText(MainWindow*);
void UpdateSidebarPanelsDpi(MainWindow*, int dpi);
void UpdateSidebarPanelsIcons(MainWindow*);
ILayout* PadSidebarItem(ILayout*, HWND parent);
ILayout* PadSidebarTree(ILayout*, HWND parent);
