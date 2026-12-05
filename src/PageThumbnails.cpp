/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

#include "base/Base.h"

#include "base/Pixmap.h"
#include "base/Win.h"
#include "base/UITask.h"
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
#include "PdfDarkMode.h"
#include "DisplayModel.h"
#include "MainWindow.h"
#include "Theme.h"
#include "AIChatTypes.h"
#include "WindowTab.h"
#include "SumatraPDF.h"
#include "Favorites.h"
#include "PdfTools.h"
#include "SidebarPanel.h"
#include "Translations.h"
#include "PagePosition.h"
#include "PageThumbnails.h"

constexpr int kThumbnailDx = 120;
constexpr int kThumbnailDy = 170;
constexpr int kThumbnailGap = 16;
constexpr int kThumbnailPadding = 16;
constexpr int kThumbnailSelectionGap = 4;
constexpr int kThumbnailSelectionWidth = 2;
// leave room for the selected ring at the sidebar edges
constexpr int kThumbnailSidebarPadding = 8;
constexpr int kThumbnailMaxCols = 6;
constexpr int kThumbnailRenderScreens = 1;
constexpr int kThumbnailKeepScreens = 2;

static Pixmap* const kThumbnailRenderFailed = (Pixmap*)(intptr_t)-1;

struct PageThumbnailsCache {
    Vec<Pixmap*> thumbnails;
    // shown until re-rendered, after the document changed (an annotation)
    Vec<u8> stale;
    PageThumbnailsCtrl* ctrl = nullptr;
    EngineBase* renderEngine = nullptr;
    BgJob job;
    int rotation = 0;
    int thumbDx = 0;
    int thumbDy = 0;
    u32 generation = 0;
    // render with the document's own engine, so unsaved page edits show;
    // else with a copy loaded from the file, which doesn't compete with the view
    bool liveEngine = false;
};

struct ThumbnailRowsModel : ListBoxModel {
    int rows = 0;

    int ItemsCount() override { return rows; }
    Str Item(int) override { return {}; }
};

struct ThumbnailRenderTask {
    PageThumbnailsCache* cache = nullptr;
    u32 generation = 0;
    int pageNo = 0;
    Location loc;
    Pixmap* bitmap = nullptr;
};

struct ThumbnailRenderWorker {
    PageThumbnailsCache* cache = nullptr;
    u32 generation = 0;
    EngineBase* sourceEngine = nullptr;
    Vec<int> pages;
    Vec<Location> locs;
    int rotation = 0;
    int thumbDx = 0;
    int thumbDy = 0;
    ViewPageOptions options;
};

static void FreeThumbnail(Pixmap* thumbnail) {
    if (thumbnail != kThumbnailRenderFailed) {
        FreePixmap(thumbnail);
    }
}

static Pixmap* ThumbnailToDraw(PageThumbnailsCache* cache, int idx) {
    Pixmap* thumbnail = cache->thumbnails[idx];
    return thumbnail == kThumbnailRenderFailed ? nullptr : thumbnail;
}

static void FreeThumbnailRenderEngine(PageThumbnailsCache* cache) {
    ReportIf(cache->job.IsRunning());
    if (cache->renderEngine) {
        cache->renderEngine->Release();
        cache->renderEngine = nullptr;
    }
}

static void DeleteThumbnailCache(PageThumbnailsCache* cache) {
    for (Pixmap* thumbnail : cache->thumbnails) {
        FreeThumbnail(thumbnail);
    }
    VecReset(cache->thumbnails);
    FreeThumbnailRenderEngine(cache);
    delete cache;
}

// the control is done with the cache; a running worker deletes it when it ends
static void DetachThumbnailCache(PageThumbnailsCache* cache) {
    if (!cache) {
        return;
    }
    cache->ctrl = nullptr;
    if (cache->job.Detach()) {
        DeleteThumbnailCache(cache);
    }
}

Pixmap* RenderPageThumbnail(EngineBase* engine, int pageNo, Location loc, int rotation, int thumbDx, int thumbDy,
                            const ViewPageOptions& viewOptions, BackgroundPageRender* background) {
    // reflow docs share one mediabox; don't use a flat pageNo that a clone's
    // chapter layout may have already shifted
    int boxPage = loc.IsValid() && engine->isReflowable ? 1 : pageNo;
    RectF pageRect = engine->PageMediabox(boxPage);
    if (pageRect.IsEmpty()) {
        return nullptr;
    }

    pageRect = engine->Transform(pageRect, boxPage, 1.0f, rotation);
    if (pageRect.dx <= 0 || pageRect.dy <= 0) {
        return nullptr;
    }
    float zoom = (float)thumbDx / pageRect.dx;
    pageRect.dy = std::min(pageRect.dy, (float)thumbDy / zoom);
    pageRect = engine->Transform(pageRect, boxPage, 1.0f, rotation, true);
    RenderPageArgs args(pageNo, zoom, rotation, &pageRect, RenderTarget::View);
    args.loc = loc;
    args.background = background;
    ViewPageOptions options = viewOptions;
    options.imageProbeScale = kThumbnailImageProbeScale;
    return PixmapToBgr(RenderViewPage(engine, args, options));
}

static void FinishThumbnailRender(ThumbnailRenderTask* task) {
    PageThumbnailsCache* cache = task->cache;
    int idx = task->pageNo - 1;
    bool isValid =
        !cache->job.IsDetached() && task->generation == cache->generation && idx >= 0 && idx < len(cache->thumbnails);
    if (isValid) {
        cache->stale[idx] = 0;
        if (task->bitmap) {
            FreeThumbnail(cache->thumbnails[idx]);
            cache->thumbnails[idx] = task->bitmap;
            task->bitmap = nullptr;
            if (cache->ctrl && cache->ctrl->active) {
                cache->ctrl->Invalidate();
            }
        } else if (!cache->thumbnails[idx]) {
            cache->thumbnails[idx] = kThumbnailRenderFailed;
        }
    }
    FreePixmap(task->bitmap);
    delete task;
}

#if defined(DEBUG)
bool PageThumbnails_UnitTestStale() {
    PageThumbnailsCache cache;
    VecAppendBlanks(cache.thumbnails, 1);
    VecAppend(cache.stale, (u8)1);
    cache.generation = 1;
    auto* task = new ThumbnailRenderTask;
    task->cache = &cache;
    task->pageNo = 1;
    task->bitmap = AllocPixmap(4, 4);
    FinishThumbnailRender(task);
    bool ok = !cache.thumbnails[0] && cache.stale[0];
    FreeThumbnail(cache.thumbnails[0]);
    return ok;
}
#endif

static void FinishThumbnailWorker(PageThumbnailsCache* cache) {
    if (cache->job.Finish()) {
        DeleteThumbnailCache(cache);
        return;
    }
    if (!cache->ctrl || !cache->ctrl->active) {
        FreeThumbnailRenderEngine(cache);
        return;
    }
    cache->ctrl->StartRendering();
}

static bool RenderAndPostThumbnail(ThumbnailRenderWorker* worker, EngineBase* engine, int pageNo, Location loc,
                                   BackgroundPageRender& background) {
    auto* task = new ThumbnailRenderTask;
    task->cache = worker->cache;
    task->generation = worker->generation;
    task->pageNo = pageNo;
    task->loc = loc;
    task->bitmap = RenderPageThumbnail(engine, pageNo, loc, worker->rotation, worker->thumbDx, worker->thumbDy,
                                       worker->options, &background);
    if (background.FinishPage()) {
        // Leave the cache slot pending so the next batch retries this page.
        FreePixmap(task->bitmap);
        delete task;
        return false;
    }
    uitask::Post(MkFunc0<ThumbnailRenderTask>(FinishThumbnailRender, task));
    return true;
}

static void RenderThumbnailsInBackground(ThumbnailRenderWorker* worker) {
    PageThumbnailsCache* cache = worker->cache;
    if (worker->sourceEngine) {
        if (cache->liveEngine) {
            // the reference taken for the worker becomes the cache's
            cache->renderEngine = worker->sourceEngine;
        } else {
            cache->renderEngine = worker->sourceEngine->Clone();
            worker->sourceEngine->Release();
        }
        worker->sourceEngine = nullptr;
    }
    EngineBase* engine = cache->renderEngine;
    if (engine) {
        BackgroundPageRender background(engine);
        int n = len(worker->pages);
        for (int i = 0; i < n; i++) {
            if (cache->job.IsCanceled() || background.IsCanceled()) {
                break;
            }
            Location loc = i < len(worker->locs) ? worker->locs[i] : kInvalidLocation;
            if (!RenderAndPostThumbnail(worker, engine, worker->pages[i], loc, background)) {
                break;
            }
        }
    }
    uitask::Post(MkFunc0<PageThumbnailsCache>(FinishThumbnailWorker, cache));
    delete worker;
}

// the tab's document, unless the window has moved on to another tab (which
// may have closed this one)
static DisplayModel* CurrentDoc(PageThumbnailsCtrl* c) {
    if (!IsCurrentTab(c->win, c->tab)) {
        return nullptr;
    }
    return c->tab->AsFixed();
}

PageThumbnailsCtrl::PageThumbnailsCtrl(MainWindow* win, PlatformFont* font, int dpi, ThumbnailsHost host) {
    this->host = host;
    this->win = win;
    this->font = font;
    this->dpi = dpi;
    // the palette's edit box keeps the keyboard focus; the sidebar takes it
    SetFlag(vwfFocusable, host == ThumbnailsHost::Sidebar);
    // the sidebar shows a cut-off last row: more pages are below (#6469).
    // The palette spreads whole rows over its height
    wholeRows = host == ThumbnailsHost::Palette;
    scrollbar = ListScrollbar::Custom;
    if (host == ThumbnailsHost::Palette) {
        colorDefaults = gColsListBoxRaised;
    } else {
        // Use the sidebar palette for thumbnails in the frame.
        SetColor(kColListText, ThemeWindowTextColor());
        SetColor(kColListBg, ThemeChromeColor());
    }

    rowsModel = new ThumbnailRowsModel();

    onDrawItem = MkMethod1<PageThumbnailsCtrl, DrawItemEvent*, &PageThumbnailsCtrl::DrawRow>(this);
    VirtCtrl::onMouseDown = MkMethod1<PageThumbnailsCtrl, VirtMouseEvent*, &PageThumbnailsCtrl::OnThumbMouseDown>(this);
    VirtCtrl::onMouseMove = MkMethod1<PageThumbnailsCtrl, VirtMouseEvent*, &PageThumbnailsCtrl::OnThumbMouseMove>(this);
    VirtCtrl::onMouseWheel =
        MkMethod1<PageThumbnailsCtrl, VirtMouseEvent*, &PageThumbnailsCtrl::OnThumbMouseWheel>(this);
    VirtCtrl::onDoubleClick =
        MkMethod1<PageThumbnailsCtrl, VirtMouseEvent*, &PageThumbnailsCtrl::OnThumbDoubleClick>(this);
    onContextMenu = MkMethod1<PageThumbnailsCtrl, VirtMouseEvent*, &PageThumbnailsCtrl::OnThumbContextMenu>(this);
    VirtCtrl::onKeyDown = MkMethod1<PageThumbnailsCtrl, VirtKeyEvent*, &PageThumbnailsCtrl::OnThumbKeyDown>(this);
    onMouseLeave = MkMethod0<PageThumbnailsCtrl, &PageThumbnailsCtrl::OnThumbMouseLeave>(this);

    SetTab(win->CurrentTab());
}

PageThumbnailsCtrl::~PageThumbnailsCtrl() {
    StopScrollbarAnim();
    DetachThumbnailCache(cache);
    cache = nullptr;
}

//--- scrollbar: the canvas's overlay bars' look, thickness and hover cross-fade

// repaint interval of the hover cross-fade, about the display's refresh
constexpr UINT kScrollbarAnimFrameMs = 16;

// as wide as a native bar, like the canvas's
int PageThumbnailsCtrl::ScrollbarDx() {
    if (MaxScrollY() <= 0) {
        return 0;
    }
    return DpiGetSystemMetrics(SM_CXVSCROLL, GetDpi());
}

// flush with the right edge over the whole height, like the canvas's bar, not
// inside the padding
Rect PageThumbnailsCtrl::ScrollbarRectLocal() {
    int dx = ScrollbarDx();
    if (dx == 0) {
        return {};
    }
    return {bounds.dx - dx, 0, dx, bounds.dy};
}

// a square arrow at each end, like a native bar
Rect PageThumbnailsCtrl::TrackRectLocal() {
    Rect sb = ScrollbarRectLocal();
    if (sb.IsEmpty()) {
        return {};
    }
    sb.SubTB(sb.dx, sb.dx);
    return sb;
}

void PageThumbnailsCtrl::PaintScrollbar(VirtPaintCtx& ctx) {
    Rect sb = ScrollbarRectLocal();
    Rect track = TrackRectLocal();
    if (sb.IsEmpty() || track.IsEmpty()) {
        return;
    }
    ThemedBarLook look;
    look.track = {0, track.y - sb.y, sb.dx, track.dy};
    look.arrowStart = {0, 0, sb.dx, track.y - sb.y};
    look.arrowEnd = {0, track.Bottom() - sb.y, sb.dx, sb.Bottom() - track.Bottom()};
    look.thumb = ThumbRectLocal();
    look.thumb.Offset(-sb.x, -sb.y);
    look.hover = sbHover || draggingThumb;
    look.thumbHot = sbThumbHot;
    look.pressed = draggingThumb;
    Pixmap* px = PaintThemedBar(sb.Size(), look, EaseOutProgress(sbAnimStart, sbAnimMs), GetColor(kColListBg));
    if (!px) {
        VirtListBox::PaintScrollbar(ctx);
        return;
    }
    sb.Offset(ctx.bounds.x, ctx.bounds.y);
    ctx.gfx->DrawPixmap(px, sb);
    FreePixmap(px);
}

void CALLBACK PageThumbnailsCtrl::ScrollbarAnimProc(HWND hwnd, UINT, UINT_PTR id, DWORD) {
    auto* ctrl = (PageThumbnailsCtrl*)id;
    if (EaseOutProgress(ctrl->sbAnimStart, ctrl->sbAnimMs) >= 255) {
        KillTimer(hwnd, id);
        ctrl->sbAnimHwnd = nullptr;
    }
    ctrl->Invalidate();
}

void PageThumbnailsCtrl::StopScrollbarAnim() {
    if (sbAnimHwnd) {
        KillTimer(sbAnimHwnd, (UINT_PTR)this);
        sbAnimHwnd = nullptr;
    }
}

// The mouse over the strip widens the bar, cross-fading over the theme's time;
// the thumb under it turns hot
void PageThumbnailsCtrl::UpdateScrollbarHover(Point pt, bool inside) {
    Rect sb = ScrollbarRectLocal();
    bool hover = inside && sb.Contains(pt);
    bool thumbHot = hover && ThumbRectLocal().Contains(pt);
    if (thumbHot != sbThumbHot) {
        sbThumbHot = thumbHot;
        Invalidate();
    }
    if (hover == sbHover) {
        return;
    }
    sbHover = hover;
    if (draggingThumb) {
        // stays wide until the drag ends
        return;
    }
    sbAnimMs = ThemedBarHoverMs(hover);
    sbAnimStart = GetTickCount64();
    HWND hwnd = GetHwnd();
    if (sbAnimMs > 0 && hwnd && !sbAnimHwnd) {
        sbAnimHwnd = hwnd;
        SetTimer(hwnd, (UINT_PTR)this, kScrollbarAnimFrameMs, ScrollbarAnimProc);
    }
    Invalidate();
}

void PageThumbnailsCtrl::OnThumbMouseLeave() {
    UpdateScrollbarHover({}, false);
    UpdatePageHover({}, false);
}

// the page under the mouse, 0 for none; derived from the mouse point so a
// scroll that moves another page under it moves the hover too
int PageThumbnailsCtrl::HoverPage() {
    if (!hasMousePt) {
        return 0;
    }
    return std::max(PageAtPoint(mousePt), 0);
}

void PageThumbnailsCtrl::UpdatePageHover(Point pt, bool inside) {
    int oldPage = HoverPage();
    hasMousePt = inside;
    mousePt = pt;
    if (HoverPage() != oldPage) {
        Invalidate();
    }
}

// (Re)start from the tab's document: its pages, the current page and the dpi.
// Rendered thumbnails are dropped; also called after the pages changed
void PageThumbnailsCtrl::SetTab(WindowTab* newTab) {
    tab = newTab;
    thumbDx = DpiScaleByDpi(dpi, kThumbnailDx);
    thumbDy = DpiScaleByDpi(dpi, kThumbnailDy);
    gap = DpiScaleByDpi(dpi, kThumbnailGap);
    rowGap = gap;
    itemDy = thumbDy + gap;
    int pad = host == ThumbnailsHost::Sidebar ? kThumbnailSidebarPadding : kThumbnailPadding;
    padding = DpiScaledInsets(pad, pad);

    dm = tab ? tab->AsFixed() : nullptr;
    pageCount = dm ? dm->PageCount() : 0;
    selectedPage = dm ? ClampI(dm->CurrentPageNo(), 1, std::max(pageCount, 1)) : 1;

    rowsModel->rows = (pageCount + cols - 1) / cols;
    SetModel(rowsModel);
    ResetCache();
    EnsureVisible((selectedPage - 1) / cols);
    Invalidate();
    if (active) {
        StartRendering();
    }
}

void PageThumbnailsCtrl::ResetCache() {
    DetachThumbnailCache(cache);
    cache = new PageThumbnailsCache();
    cache->ctrl = this;
    // the palette shows pages the way the view does; the sidebar the way they
    // are, which a view rotation doesn't change
    bool isPalette = host == ThumbnailsHost::Palette;
    cache->rotation = (dm && isPalette) ? dm->GetRotation() : 0;
    cache->liveEngine = !isPalette;
    cache->thumbDx = thumbDx;
    cache->thumbDy = thumbDy;
    VecAppendBlanks(cache->thumbnails, pageCount);
    VecAppendBlanks(cache->stale, pageCount);
}

// the document was re-rendered: so are the thumbnails, the old ones shown meanwhile
void PageThumbnailsCtrl::Refresh() {
    cache->generation++;
    for (int i = 0; i < len(cache->thumbnails); i++) {
        cache->stale[i] = cache->thumbnails[i] ? 1 : 0;
    }
    StartRendering();
}

// one page was re-rendered (e.g. an annotation on it moved)
void PageThumbnailsCtrl::RefreshPage(int pageNo) {
    int idx = pageNo - 1;
    if (idx < 0 || idx >= len(cache->thumbnails)) {
        return;
    }
    cache->generation++;
    cache->stale[idx] = cache->thumbnails[idx] ? 1 : 0;
    StartRendering();
}

void PageThumbnailsCtrl::SetBounds(Rect r) {
    int reservedScrollbarDx = DpiGetSystemMetrics(SM_CXVSCROLL, dpi);
    int availableDx = r.dx - padding.left - padding.right - reservedScrollbarDx;
    int naturalDx = DpiScaleByDpi(dpi, kThumbnailDx);
    int newThumbDx = host == ThumbnailsHost::Sidebar ? std::min(naturalDx, std::max(1, availableDx)) : naturalDx;
    int newThumbDy = Scale(DpiScaleByDpi(dpi, kThumbnailDy), newThumbDx, naturalDx);
    if (thumbDx != newThumbDx || thumbDy != newThumbDy) {
        thumbDx = newThumbDx;
        thumbDy = newThumbDy;
        ResetCache();
    }
    int newCols = (availableDx + gap) / (thumbDx + gap);
    newCols = ClampI(newCols, 1, kThumbnailMaxCols);
    if (newCols != cols) {
        cols = newCols;
        rowsModel->rows = (pageCount + cols - 1) / cols;
        SetModel(rowsModel);
    }

    // the palette spreads the rows over its height; the sidebar scrolls
    rowGap = gap;
    int visibleRows = std::max(1, (r.dy - gap) / (thumbDy + gap));
    visibleRows = std::min(visibleRows, rowsModel->rows);
    if (host == ThumbnailsHost::Palette && visibleRows > 0) {
        int freeDy = r.dy - (visibleRows * thumbDy);
        rowGap = std::max(gap, freeDy / (visibleRows + 1));
    }
    itemDy = thumbDy + rowGap;
    padding.top = rowGap;
    padding.bottom = DpiScaleByDpi(dpi, kThumbnailSelectionGap + kThumbnailSelectionWidth);

    VirtListBox::SetBounds(r);
    EnsureVisible((selectedPage - 1) / cols);
    if (active) {
        StartRendering();
    }
}

// the thumbnail of pageNo in window coords; empty when its row isn't visible
Rect PageThumbnailsCtrl::PageRect(int pageNo) {
    if (pageNo < 1 || pageNo > pageCount) {
        return {};
    }
    // A visible thumbnail can fit even when its row's trailing gap is clipped.
    Rect content = ContentRectInWindow();
    content.dx -= ScrollbarDx();
    content.dy = UsableDy();
    int gridDx = (cols * thumbDx) + ((cols - 1) * gap);
    int left = content.x + std::max(0, (content.dx - gridDx) / 2);
    int col = (pageNo - 1) % cols;
    int row = (pageNo - 1) / cols;
    Rect thumb{left + col * (thumbDx + gap), content.y + row * itemDy - scrollY, thumbDx, thumbDy};
    return thumb.Intersect(content);
}

void PageThumbnailsCtrl::DrawRow(DrawItemEvent* ev) {
    int gridDx = (cols * thumbDx) + ((cols - 1) * gap);
    int left = ev->itemRect.x + std::max(0, (ev->itemRect.dx - gridDx) / 2);
    int firstPage = (ev->itemIndex * cols) + 1;
    int lastPage = std::min(pageCount, firstPage + cols - 1);
    DisplayModel* dm = CurrentDoc(this);
    EngineBase* engine = dm ? dm->GetEngine() : nullptr;
    bool chapters = ShowChapterUi(dm);
    int hoverPage = HoverPage();
    Color listBg = GetColor(kColListBg);
    for (int pageNo = firstPage; pageNo <= lastPage; pageNo++) {
        int col = pageNo - firstPage;
        int x = left + (col * (thumbDx + gap));
        Rect pageRect{x, ev->itemRect.y, thumbDx, thumbDy};
        bool isCurrent = pageNo == selectedPage;
        Rect outline = pageRect;
        outline.Inflate(DpiScaleByDpi(dpi, kThumbnailSelectionGap), DpiScaleByDpi(dpi, kThumbnailSelectionGap));
        int ringDx = DpiScaleByDpi(dpi, kThumbnailSelectionWidth);
        if (isCurrent) {
            // the selection color around the page, inside its outline (E94)
            ev->gfx->FillRoundedRect(outline, ringDx, ThemeSelectionBg(listBg));
        }
        Color pageBg;
        ThemePageRenderColors(pageBg);
        ev->gfx->FillRect(pageRect, pageBg);

        Pixmap* thumbnail = ThumbnailToDraw(cache, pageNo - 1);
        if (thumbnail) {
            int drawDx = std::min(thumbnail->width, thumbDx);
            int drawDy = std::min(thumbnail->height, thumbDy);
            Rect target{x + ((thumbDx - drawDx) / 2), pageRect.y + ((thumbDy - drawDy) / 2), drawDx, drawDy};
            ev->gfx->DrawPixmap(thumbnail, target);
        }

        ev->gfx->DrawRect(pageRect, ThemeScrollbarThumbColor());
        if (isCurrent) {
            DrawSelectionOutline(ev->gfx, outline, ringDx, ringDx, ThemeSelectionEdgeOn(listBg));
        } else if (pageNo == hoverPage) {
            // the hovered page: the selection's outline at half strength, no fill (E95)
            DrawSelectionOutline(ev->gfx, outline, ringDx, ringDx, ThemeHoverEdgeOn(listBg));
        }

        TempStr label = fmt("%d", pageNo);
        if (chapters) {
            Location loc = engine->LocationFromPageNo(pageNo);
            if (loc.IsValid()) {
                label = fmt("%d / %d", loc.chapter, loc.page);
            }
        }
        Size ts = ev->gfx->MeasureText(label, font);
        int padX = DpiScaleByDpi(dpi, 6);
        int padY = DpiScaleByDpi(dpi, 2);
        int inset = DpiScaleByDpi(dpi, 4);
        int boxDx = std::min(ts.dx + (padX * 2), pageRect.dx - (inset * 2));
        int boxDy = ts.dy + (padY * 2);
        int boxX = pageRect.x + ((pageRect.dx - boxDx) / 2);
        int boxY = pageRect.y + pageRect.dy - boxDy - inset;
        if (boxY < pageRect.y + inset) {
            boxY = pageRect.y + inset;
        }
        Rect box{boxX, boxY, boxDx, boxDy};
        // a pill: half the height rounds the short sides into semicircles
        ev->gfx->FillRoundedRect(box, boxDy / 2, ThemeWindowBackgroundColor());
        ev->gfx->DrawText(label, box, gfxTextCenter | gfxTextVCenter, font, ThemeWindowTextColor());
    }
}

int PageThumbnailsCtrl::PageAtPoint(Point pt) {
    int row = ItemFromPoint(pt);
    if (row < 0) {
        return -1;
    }
    Point origin = OriginInWindow();
    Point windowPt{pt.x + origin.x, pt.y + origin.y};
    int firstPage = row * cols + 1;
    Rect firstThumb = PageRect(firstPage);
    if (firstThumb.IsEmpty() || windowPt.x < firstThumb.x) {
        return -1;
    }
    int col = (windowPt.x - firstThumb.x) / (thumbDx + gap);
    if (col >= cols) {
        return -1;
    }
    int pageNo = firstPage + col;
    return PageRect(pageNo).Contains(windowPt) ? pageNo : -1;
}

void PageThumbnailsCtrl::SelectPage(int pageNo) {
    if (pageCount <= 0) {
        return;
    }
    pageNo = ClampI(pageNo, 1, pageCount);
    if (pageNo == selectedPage) {
        return;
    }
    selectedPage = pageNo;
    EnsureVisible((selectedPage - 1) / cols);
    Invalidate();
    StartRendering();
}

// the document's current page changed: the sidebar follows it
void PageThumbnailsCtrl::SetCurrentPage(int pageNo) {
    if (pageCount <= 0 || pageNo == selectedPage) {
        return;
    }
    SelectPage(pageNo);
}

void PageThumbnailsCtrl::OpenPage(int pageNo) {
    DisplayModel* dm = CurrentDoc(this);
    if (!dm || !dm->ValidPageNo(pageNo)) {
        return;
    }
    // Facing and book view report the row's first page, which clears this highlight.
    dm->GoToPage(pageNo, 0, true);
    SelectPage(pageNo);
    onDismiss.Call();
}

// The dotted ring is for the keyboard, as in win32: a click that gave the
// sidebar the focus hides it, the keys bring it back (issue #6469)
void PageThumbnailsCtrl::ShowFocusRing(bool show) {
    // SolokPDF lists draw no dotted ring: the selection shows the focus
    show = false;
    if (host != ThumbnailsHost::Sidebar || showFocusRing == show) {
        return;
    }
    showFocusRing = show;
    Invalidate();
}

void PageThumbnailsCtrl::OnThumbMouseDown(VirtMouseEvent* ev) {
    if (ev->button != 0) {
        return;
    }
    ShowFocusRing(false);
    int pageNo = PageAtPoint(ev->pt);
    if (pageNo > 0) {
        SelectPage(pageNo);
        if (host == ThumbnailsHost::Sidebar) {
            OpenPage(pageNo);
        }
        ev->didHandle = true;
        return;
    }
    int oldScrollY = scrollY;
    VirtListBox::OnMouseDown(ev);
    if (scrollY != oldScrollY) {
        StartRendering();
    }
}

void PageThumbnailsCtrl::OnThumbMouseMove(VirtMouseEvent* ev) {
    UpdateScrollbarHover(ev->pt, true);
    UpdatePageHover(ev->pt, true);
    int oldScrollY = scrollY;
    VirtListBox::OnMouseMove(ev);
    if (scrollY != oldScrollY) {
        StartRendering();
    }
    if (ev->didHandle) {
        return;
    }
    if (host != ThumbnailsHost::Palette) {
        return;
    }
    int pageNo = PageAtPoint(ev->pt);
    if (pageNo > 0) {
        SelectPage(pageNo);
        ev->didHandle = true;
    }
}

// Scrolls in proportion to the delta, 3 thumbnails a notch, so a touchpad's
// small deltas scroll too. The wheel is ours even at the list's ends: unhandled,
// it would scroll the document
void PageThumbnailsCtrl::OnThumbMouseWheel(VirtMouseEvent* ev) {
    ev->didHandle = true;
    int dy = -(ev->wheelDelta * 3 * GetItemHeight()) / WHEEL_DELTA;
    if (ScrollBy(dy)) {
        StartRendering();
    }
}

void PageThumbnailsCtrl::OnThumbDoubleClick(VirtMouseEvent* ev) {
    int pageNo = PageAtPoint(ev->pt);
    if (pageNo <= 0) {
        return;
    }
    ev->didHandle = true;
    if (host == ThumbnailsHost::Sidebar) {
        return;
    }
    SelectPage(pageNo);
    OpenPage(pageNo);
}

enum class ThumbAction : UINT {
    Go = 1,
    AddFavorite,
    RemoveFavorite,
    SaveImage,
    Extract,
    Close,
};

static bool CanEditPageFavorites() {
    return CanAccessDisk() && HasPermission(Perm::SavePreferences);
}

void PageThumbnailsCtrl::ShowPageMenu(int pageNo, Point screen) {
    DisplayModel* ctrl = CurrentDoc(this);
    if (!ctrl || ctrl != dm || !root || !active) {
        return;
    }
    HWND owner = root->hwnd;
    WindowBase* ownerWindow = WindowBaseFromHwnd(owner);
    MainWindow* w = win;
    WindowTab* source = tab;
    u64 loadId = source->documentLoadId;
    bool sidebar = host == ThumbnailsHost::Sidebar;

    HMENU menu = CreatePopupMenu();
    if (!menu) {
        return;
    }
    auto append = [&](ThumbAction action, Str title) {
        AppendMenuW(menu, MF_STRING, (UINT_PTR)action, CWStrTemp(title));
    };
    if (ctrl->ValidPageNo(pageNo)) {
        append(ThumbAction::Go, Tr("Go to Page"));
        if (CanEditPageFavorites()) {
            bool favorite = IsPageInFavorites(source->filePath, pageNo, ctrl);
            Str label = favorite ? Tr("Remove page %s from favorites") : Tr("Add page %s to favorites");
            append(favorite ? ThumbAction::RemoveFavorite : ThumbAction::AddFavorite,
                   fmt(label.s, ctrl->GetPageLabeTemp(pageNo)));
        }
        if (CanSavePageAsImage(source)) {
            append(ThumbAction::SaveImage, Tr("Save Page As Image..."));
        }
        if (CanExtractPage(source)) {
            append(ThumbAction::Extract, Tr("Extract Pages"));
        }
    } else {
        append(ThumbAction::Close, Tr("Close"));
    }

    auto action =
        (ThumbAction)TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, screen.x, screen.y, 0, owner, nullptr);
    DestroyMenu(menu);
    if ((UINT)action == 0 || !IsMainWindowValidAndNotClosing(w) || !IsCurrentTab(w, source) ||
        source->documentLoadId != loadId || source->AsFixed() != ctrl || !IsWindow(owner)) {
        return;
    }
    // The popup can pump messages that close the palette or rehost the sidebar.
    if ((sidebar && w->pageThumbs != this) || (!sidebar && WindowBaseFromHwnd(owner) != ownerWindow)) {
        return;
    }
    if (!root || root->hwnd != owner || !active) {
        return;
    }
    if (action == ThumbAction::Close) {
        if (sidebar) {
            HideSidebarView(w, SidebarView::Thumbnails);
        } else {
            onDismiss.Call();
        }
        return;
    }
    if (!ctrl->ValidPageNo(pageNo)) {
        return;
    }
    switch (action) {
        case ThumbAction::Go:
            OpenPage(pageNo);
            break;
        case ThumbAction::AddFavorite:
            if (CanEditPageFavorites()) {
                AddFavoriteForPage(w, pageNo);
            }
            break;
        case ThumbAction::RemoveFavorite:
            if (CanEditPageFavorites()) {
                DelFavorite(source->filePath, pageNo, ctrl);
            }
            break;
        case ThumbAction::SaveImage:
            ShowSavePageAsImageDialog(w, pageNo);
            break;
        case ThumbAction::Extract:
            ShowPdfExtractPageDialog(w, pageNo);
            break;
        default:
            break;
    }
}

void PageThumbnailsCtrl::OnThumbContextMenu(VirtMouseEvent* ev) {
    ev->didHandle = true;
    ShowPageMenu(PageAtPoint(ev->pt), HwndClientToScreen(root->hwnd, ev->ptWindow));
}

void PageThumbnailsCtrl::ShowSelectedMenu() {
    if (!root) {
        return;
    }
    Rect page = PageRect(selectedPage);
    Point anchor = page.IsEmpty() ? OriginInWindow() : Point{page.x, page.Bottom()};
    ShowPageMenu(selectedPage, HwndClientToScreen(root->hwnd, anchor));
}

// the page a navigation key moves to, 0 for other keys
static int PageForKey(PageThumbnailsCtrl* c, int vkey) {
    int pageNo = c->selectedPage;
    int pageStep = std::max(1, c->UsableDy() / c->itemDy) * c->cols;
    switch (vkey) {
        case VK_LEFT:
            pageNo--;
            break;
        case VK_RIGHT:
            pageNo++;
            break;
        case VK_UP:
            pageNo -= c->cols;
            break;
        case VK_DOWN:
            pageNo += c->cols;
            break;
        case VK_PRIOR:
            pageNo -= pageStep;
            break;
        case VK_NEXT:
            pageNo += pageStep;
            break;
        case VK_HOME:
            pageNo = 1;
            break;
        case VK_END:
            pageNo = c->pageCount;
            break;
        default:
            return 0;
    }
    return ClampI(pageNo, 1, c->pageCount);
}

void PageThumbnailsCtrl::HandleKey(int vkey) {
    if (pageCount <= 0) {
        return;
    }
    if (vkey == VK_RETURN) {
        OpenPage(selectedPage);
        return;
    }
    int pageNo = PageForKey(this, vkey);
    if (pageNo > 0) {
        SelectPage(pageNo);
    }
}

// sidebar: Up / Down go to a page. The sidebar sends every other key to the canvas
void PageThumbnailsCtrl::OnThumbKeyDown(VirtKeyEvent* ev) {
    if (host == ThumbnailsHost::Palette || pageCount <= 0) {
        return;
    }
    if (ev->vkey != VK_UP && ev->vkey != VK_DOWN) {
        return;
    }
    ShowFocusRing(true);
    int pageNo = PageForKey(this, ev->vkey);
    SelectPage(pageNo);
    OpenPage(pageNo);
    ev->didHandle = true;
}

void PageThumbnailsCtrl::Activate() {
    if (active) {
        return;
    }
    active = true;
    cache->job.ClearCancel();
    EnsureVisible((selectedPage - 1) / cols);
    StartRendering();
    Invalidate();
}

void PageThumbnailsCtrl::Deactivate() {
    if (!active) {
        return;
    }
    active = false;
    cache->job.Cancel();
    if (!cache->job.IsRunning()) {
        FreeThumbnailRenderEngine(cache);
    }
}

int PageThumbnailsCtrl::RenderedCount() const {
    int n = 0;
    for (Pixmap* thumbnail : cache->thumbnails) {
        if (thumbnail && thumbnail != kThumbnailRenderFailed) {
            n++;
        }
    }
    return n;
}

// thumbnails shown until they are rendered again
int PageThumbnailsCtrl::StaleCount() const {
    int n = 0;
    for (u8 stale : cache->stale) {
        n += stale ? 1 : 0;
    }
    return n;
}

void PageThumbnailsCtrl::StartRendering() {
    if (!active || cache->job.IsRunning() || pageCount <= 0) {
        return;
    }
    DisplayModel* dm = CurrentDoc(this);
    if (!dm || dm->PageCount() != pageCount) {
        return;
    }
    if (host == ThumbnailsHost::Palette && dm->GetRotation() != cache->rotation) {
        return;
    }
    EngineBase* engine = dm->GetEngine();
    if (!engine) {
        return;
    }

    // rows cut by the top and bottom edges count as visible
    int firstRow = scrollY / itemDy;
    int lastRow = (scrollY + std::max(1, UsableDy()) - 1) / itemDy;
    int visibleRows = lastRow - firstRow + 1;
    int firstVisible = (firstRow * cols) + 1;
    int perScreen = std::max(1, visibleRows * cols);
    int lastVisible = std::min(pageCount, firstVisible + perScreen - 1);
    int firstPage = std::max(1, firstVisible - (kThumbnailRenderScreens * perScreen));
    int lastPage = std::min(pageCount, lastVisible + (kThumbnailRenderScreens * perScreen));

    int keepFirst = std::max(1, firstPage - (kThumbnailKeepScreens * perScreen));
    int keepLast = std::min(pageCount, lastPage + (kThumbnailKeepScreens * perScreen));
    for (int idx = 0; idx < len(cache->thumbnails); idx++) {
        int pageNo = idx + 1;
        if (cache->thumbnails[idx] && (pageNo < keepFirst || pageNo > keepLast)) {
            FreeThumbnail(cache->thumbnails[idx]);
            cache->thumbnails[idx] = nullptr;
            cache->stale[idx] = 0;
        }
    }

    auto* worker = new ThumbnailRenderWorker;
    auto queuePage = [&](int pageNo) {
        if (cache->thumbnails[pageNo - 1] && !cache->stale[pageNo - 1]) {
            return;
        }
        VecAppend(worker->pages, pageNo);
        VecAppend(worker->locs, engine->LocationFromPageNo(pageNo));
    };
    for (int pageNo = firstVisible; pageNo <= lastVisible; pageNo++) {
        queuePage(pageNo);
    }
    for (int pageNo = firstPage; pageNo < firstVisible; pageNo++) {
        queuePage(pageNo);
    }
    for (int pageNo = lastVisible + 1; pageNo <= lastPage; pageNo++) {
        queuePage(pageNo);
    }
    if (len(worker->pages) == 0) {
        delete worker;
        return;
    }

    worker->cache = cache;
    worker->generation = cache->generation;
    worker->rotation = cache->rotation;
    worker->thumbDx = cache->thumbDx;
    worker->thumbDy = cache->thumbDy;
    worker->options = CaptureViewOptions();
    worker->options.brightness = dm->brightness;
    worker->options.contrast = dm->contrast;
    if (!cache->renderEngine) {
        worker->sourceEngine = engine;
        engine->AddRef();
    }
    cache->job.Start();
    RunAsync(MkFunc0<ThumbnailRenderWorker>(RenderThumbnailsInBackground, worker), StrL("PageThumbnailsRender"));
}
