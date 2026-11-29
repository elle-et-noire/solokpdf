/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

struct PageThumbnailsCache;
struct ThumbnailRowsModel;
struct Location;
struct Pixmap;
struct ViewPageOptions;
class BackgroundPageRender;

enum class ThumbnailsHost {
    // the command palette's "&" mode: the page under the mouse is selected,
    // Enter or double click goes to it
    Palette,
    // the sidebar's Thumbnails view: a click goes to a page
    Sidebar,
};

// A grid of page thumbnails, rendered in the background
struct PageThumbnailsCtrl : VirtListBox {
    ThumbnailsHost host = ThumbnailsHost::Palette;
    MainWindow* win = nullptr;
    WindowTab* tab = nullptr;
    // tab's document when SetTab() was called; only compared, never used
    DisplayModel* dm = nullptr;
    ThumbnailRowsModel* rowsModel = nullptr;
    PageThumbnailsCache* cache = nullptr;
    int pageCount = 0;
    // palette: the keyboard / mouse selection; sidebar: the current page
    int selectedPage = 1;
    int cols = 1;
    int thumbDx = 0;
    int thumbDy = 0;
    int gap = 0;
    int rowGap = 0;
    bool active = false;
    Func0 onDismiss;

    PageThumbnailsCtrl(MainWindow*, PlatformFont*, int dpi, ThumbnailsHost);
    ~PageThumbnailsCtrl() override;

    void SetTab(WindowTab*);
    void SetBounds(Rect) override;
    void DrawRow(DrawItemEvent*);
    void OnThumbMouseDown(VirtMouseEvent*);
    void OnThumbMouseMove(VirtMouseEvent*);
    void OnThumbMouseWheel(VirtMouseEvent*);
    void OnThumbDoubleClick(VirtMouseEvent*);
    void OnThumbContextMenu(VirtMouseEvent*);
    void OnThumbKeyDown(VirtKeyEvent*);
    void OnThumbMouseLeave();
    void ShowFocusRing(bool show);
    void Activate();
    void Deactivate();
    void HandleKey(int vkey);
    void ShowSelectedMenu();
    void StartRendering();
    void Refresh();
    void RefreshPage(int pageNo);
    int RenderedCount() const;
    int StaleCount() const;
    void SelectPage(int);
    void SetCurrentPage(int);
    Rect PageRect(int pageNo);
    int HoverPage();

  protected:
    int ScrollbarDx() override;
    Rect ScrollbarRectLocal() override;
    Rect TrackRectLocal() override;
    void PaintScrollbar(VirtPaintCtx&) override;
    int PageAtPoint(Point);
    void OpenPage(int pageNo);
    void ShowPageMenu(int pageNo, Point screen);
    void ResetCache();

  private:
    // the scrollbar's hover look and its cross-fade (like the canvas's bars)
    bool sbHover = false;
    bool sbThumbHot = false;
    u64 sbAnimStart = 0;
    int sbAnimMs = 0;
    HWND sbAnimHwnd = nullptr;
    // the mouse in local coords, while over the list; the hovered page follows scrolling
    bool hasMousePt = false;
    Point mousePt;

    void UpdatePageHover(Point pt, bool inside);
    void UpdateScrollbarHover(Point pt, bool inside);
    void StopScrollbarAnim();
    static void CALLBACK ScrollbarAnimProc(HWND, UINT, UINT_PTR, DWORD);
};

Pixmap* RenderPageThumbnail(EngineBase*, int pageNo, Location, int rotation, int thumbDx, int thumbDy,
                            const ViewPageOptions& options, BackgroundPageRender* background = nullptr);
