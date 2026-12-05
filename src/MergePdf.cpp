/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

#include "base/Base.h"

#include "base/Pixmap.h"
#include "base/File.h"
#include "base/Win.h"
#include "base/UITask.h"
#include "gui/Dpi.h"

#include <commdlg.h>

#include "gui/UIModels.h"
#include "gui/Layout.h"
#include "gui/win/WinGui.h"
#include "gui/PlatformFont.h"
#include "gui/Gfx.h"
#include "gui/GuiColors.h"
#include "gui/VirtCtrl.h"

#include "Settings.h"
#include "AppSettings.h"
#include "DocController.h"
#include "EngineBase.h"
#include "PdfDarkMode.h"
#include "base/GuessFileType.h"
#include "EngineAll.h"
#include "MainWindow.h"
#include "AIChatTypes.h"
#include "WindowTab.h"
#include "ExternalViewers.h"
#include "SumatraPDF.h"
#include "SumatraConfig.h"
#include "Translations.h"
#include "Theme.h"
#include "DarkMode.h"
#include "PageThumbnails.h"
#include "SumatraDialogs.h"
#include "shared/PdfToolsCommon.h"
#include "MergePdf.h"

// Merge PDF (issue #6070): the pages of the document and of PDFs added to it
// as a grid of thumbnails. Pages are dragged to a new place and marked as
// removed (not dropped, so they can be restored); the result is saved over the
// document or as a new PDF.
//
//   +----------------------------------------------------------+
//   |  [  ]   [  ]   [ x]   [  ]   [  ] ...  thumbnails (MergeGrid)
//   |   1      2     • 1     • 2    ...     page numbers, file dots
//   +----------------------------------------------------------+
//   • a.pdf  • b.pdf  • c.pdf ...                    files' colors (MergeLegend),
//   • d.pdf ...                                      in rows that wrap
//   Add PDF...  Remove  Restore  7 pages, 1 removed      [Cancel] [Save] [Save As...]

constexpr int kThumbDx = 140;
constexpr int kThumbDy = 198;
constexpr int kGap = 28;
constexpr int kDialogDx = 1100;
constexpr int kScrollbarDx = 10;
// the page number (and its file's dot) under a page
constexpr int kLabelDy = 26;
constexpr int kDotDx = 7;
// the selection and hover frame: around a page and its label
constexpr int kFramePad = 8;
constexpr int kFrameRadius = 6;
// the remove / restore button in a page's top-right corner
constexpr int kCornerBtnDx = 22;
constexpr int kCornerBtnInset = 6;
constexpr int kDropBarDx = 2;
constexpr int kRenderScreens = 1;
constexpr int kKeepScreens = 2;
constexpr UINT_PTR kAutoScrollTimerId = 1;
constexpr UINT kAutoScrollMs = 40;
constexpr u8 kRemovedVeilAlpha = 200;
constexpr u8 kCornerBtnAlpha = 225;
constexpr u8 kBandAlpha = 18;

static Pixmap* const kRenderFailed = (Pixmap*)(intptr_t)-1;
// 0, 90, 180, 270: each has its own thumbnail
constexpr int kRotations = 4;

// the files' colors on their pages, in the order they were added
static const Color kSourceColors[] = {
    MkRgb(0x1f, 0x77, 0xb4), MkRgb(0xff, 0x7f, 0x0e), MkRgb(0x2c, 0xa0, 0x2c),
    MkRgb(0xd6, 0x27, 0x28), MkRgb(0x94, 0x67, 0xbd), MkRgb(0x8c, 0x56, 0x4b),
    MkRgb(0xe3, 0x77, 0xc2), MkRgb(0xbc, 0xbd, 0x22), MkRgb(0x17, 0xbe, 0xcf),
};

struct MergeGrid;
struct MergePdfWnd;

// a PDF whose pages are in the grid
struct MergeSource {
    Str path;     // owned
    Str password; // owned
    // a reference; renders the thumbnails. For the document: its tab's engine
    EngineBase* engine = nullptr;
    int pageCount = 0;
    Color color = 0;
    // by ThumbIdx(); UI thread only
    Vec<Pixmap*> thumbs;
};

// The sources, shared by the dialog and the thread rendering their thumbnails.
// Deleted by whichever of the two is done last
struct MergeSources {
    Vec<MergeSource*> all;
    // null once the dialog is gone
    MergeGrid* grid = nullptr;
    BgJob job;
};

struct MergeItem {
    MergeSource* src = nullptr;
    int pageNo = 0;
    // degrees clockwise: 0, 90, 180 or 270
    int rotation = 0;
    bool removed = false;
    bool selected = false;
};

enum class MergePress {
    None,
    Page,
    CornerBtn,
    Band,
};

enum class MergeMenuTarget {
    Pages,
    Grid
};

struct MergeRowsModel : ListBoxModel {
    int rows = 0;

    int ItemsCount() override { return rows; }
    Str Item(int) override { return {}; }
};

// The pages as a grid of thumbnails. Click / Ctrl / Shift click and a rubber
// band select pages, dragging moves the selected ones
struct MergeGrid : VirtListBox {
    MergePdfWnd* wnd = nullptr;
    MergeSources* sources = nullptr;
    MergeRowsModel* rowsModel = nullptr;
    Vec<MergeItem> items;
    int cols = 1;
    int thumbDx = 0;
    int thumbDy = 0;
    int gap = 0;
    int hoverIdx = -1;
    // the keyboard's page
    int focusIdx = 0;
    int anchorIdx = 0;
    u64 selectionGeneration = 0;

    MergePress press = MergePress::None;
    int pressIdx = -1;
    Point pressPt; // window coords
    bool dragging = false;
    // while dragging pages or files: they'd go in front of this item
    // (len(items): at the end); -1 when not over the grid
    int dropBefore = -1;
    // the rubber band, in content coords (y + scrollY)
    Point bandFrom;
    Point bandTo;
    // the selection the band started from (Ctrl adds to it)
    Vec<u8> bandBase;
    // where the mouse was last, local coords; auto scroll goes on from it
    Point lastPt;
    bool autoScrolling = false;
    // the pages last copied or cut; pasted while the system clipboard is still
    // what copying them put there (clipSeq)
    Vec<MergeItem> clip;
    DWORD clipSeq = 0;

    MergeGrid(MergePdfWnd*, MergeSources*, PlatformFont*, int dpi);
    ~MergeGrid() override;

    void SetDpi(int dpi);
    void SetBounds(Rect) override;
    void ScaleForDpi(int fromDpi, int toDpi) override;
    void Paint(VirtPaintCtx&) override;
    void DrawRow(DrawItemEvent*);
    void DrawCell(Gfx*, int idx);
    void OnGridMouseDown(VirtMouseEvent*);
    void OnGridMouseMove(VirtMouseEvent*);
    void OnGridMouseUp(VirtMouseEvent*);
    void OnGridContextMenu(VirtMouseEvent*);
    void OnGridMouseWheel(VirtMouseEvent*);
    void OnGridKeyDown(VirtKeyEvent*);
    void OnGridCaptureLost();
    void OnGridMouseLeave();
    void OnGridTooltip(VirtTooltipEvent*);
    void AutoScrollStep();
    void EndPress();

    void ItemsChanged();
    void Changed();
    void StartRendering();
    Rect CellRect(int idx);
    Rect CornerBtnRect(int idx);
    int ItemAt(Point ptLocal);
    int DropPositionAt(Point ptLocal);
    void SetDropBefore(int);
    void MoveSelected(int before);
    void SetRemoved(bool removed);
    void Rotate(int degrees);
    void InsertPages(MergeSource*, int at);
    void CopySelected();
    void CutSelected();
    bool HasClipPages();
    void PastePages(int at);
    int SelectedCount();
    int SelectedRemovedCount();
    int InsertPosition();
    void SelectOnly(int idx);
    void SelectAll();
    void ShowContextMenu(Point, MergeMenuTarget);

    int FirstVisibleIdx();
    int LastVisibleIdx();

  protected:
    int GridLeft();
    void SetHover(int idx);
    void UpdateBand();
    void UpdateAutoScroll();
    void MoveFocus(int idx, bool shift);
};

// above the footer, as tall as its rows of files
struct MergeLegend : VirtCtrl {
    MergePdfWnd* wnd = nullptr;

    Size Layout(Constraints bc) override;
    int MinIntrinsicHeight(int width) override;
    void Paint(VirtPaintCtx&) override;
};

struct MergePdfWnd : WindowBase {
    MainWindow* win = nullptr;
    // the document the dialog was opened for; what Save writes
    Str docPath; // owned
    MergeSources* sources = nullptr;
    MergeGrid* grid = nullptr;
    VirtButton* btnAdd = nullptr;
    VirtButton* btnRemove = nullptr;
    VirtButton* btnRestore = nullptr;
    VirtButton* btnSave = nullptr;
    VirtButton* btnSaveAs = nullptr;
    VirtButton* btnCancel = nullptr;
    // the page count
    VirtCustom* info = nullptr;
    // the files' colors
    MergeLegend* legend = nullptr;
    Color colTxt = kColorUnset;
    Color colBg = kColorUnset;
    PlatformFont* fontText = nullptr;
    PlatformFont* fontMeta = nullptr;
    bool tornDown = false;

    ~MergePdfWnd() override;

    bool Create(MainWindow*, WindowTab*);
    MergeSource* AddSource(Str path, EngineBase* engine);
    bool AddPdf(Str path, int at);
    void UpdateUI();
    PdfMergeResult SaveTo(Str destPath);
    void SaveAndClose(Str destPath);
    void AfterSave(Str path);
    void Paste();

    void OnAdd(VirtMouseEvent* ev = nullptr);
    void OnRemove(VirtMouseEvent* ev = nullptr);
    void OnRestore(VirtMouseEvent* ev = nullptr);
    void OnSave(VirtMouseEvent* ev = nullptr);
    void OnSaveAs(VirtMouseEvent* ev = nullptr);
    void OnCancel(VirtMouseEvent* ev = nullptr);
    void OnKey(KeyEvent* ev);
    void OnTimer(WindowBase::TimerEvent* ev);
    void PaintInfo(VirtPaintCtx* ctx);
    TempStr InfoTemp();
    void LegendRects(int dx, Vec<Rect>& out);
    int LegendShownCount();
    void PaintLegend(VirtPaintCtx* ctx);
};

static MergePdfWnd* gMergeWnd = nullptr;

//--- thumbnails, rendered in the background

struct MergeThumbTask {
    MergeSources* sources = nullptr;
    MergeSource* src = nullptr;
    int pageNo = 0;
    int rotation = 0;
    // the box it was rendered for
    int thumbDx = 0;
    int thumbDy = 0;
    Pixmap* bitmap = nullptr;
};

struct MergeRenderBatch {
    MergeSources* sources = nullptr;
    Vec<MergeSource*> srcs;
    Vec<int> pageNos;
    Vec<int> rotations;
    int thumbDx = 0;
    int thumbDy = 0;
    ViewPageOptions options;
};

static int ThumbIdx(int pageNo, int rotation) {
    return ((pageNo - 1) * kRotations) + (rotation / 90);
}

static int ThumbIdx(const MergeItem& it) {
    return ThumbIdx(it.pageNo, it.rotation);
}

static void FreeThumb(Pixmap* thumb) {
    if (thumb != kRenderFailed) {
        FreePixmap(thumb);
    }
}

static void DeleteMergeSources(MergeSources* sources) {
    ReportIf(sources->job.IsRunning());
    for (MergeSource* src : sources->all) {
        for (Pixmap* thumb : src->thumbs) {
            FreeThumb(thumb);
        }
        if (src->engine) {
            src->engine->Release();
        }
        str::Free(src->path);
        str::Free(src->password);
        delete src;
    }
    delete sources;
}

static void FinishThumb(MergeThumbTask* task) {
    MergeSources* sources = task->sources;
    MergeSource* src = task->src;
    int idx = ThumbIdx(task->pageNo, task->rotation);
    MergeGrid* grid = sources->grid;
    // one rendered before a DPI change is for the old box
    bool fits = grid && task->thumbDx == grid->thumbDx && task->thumbDy == grid->thumbDy;
    if (fits && idx >= 0 && idx < len(src->thumbs) && !src->thumbs[idx]) {
        src->thumbs[idx] = task->bitmap ? task->bitmap : kRenderFailed;
        task->bitmap = nullptr;
        sources->grid->Invalidate();
    }
    FreePixmap(task->bitmap);
    delete task;
}

static void FinishRenderBatch(MergeSources* sources) {
    if (sources->job.Finish()) {
        DeleteMergeSources(sources);
        return;
    }
    // the grid may have scrolled meanwhile
    sources->grid->StartRendering();
}

static void RenderBatchAsync(MergeRenderBatch* batch) {
    MergeSources* sources = batch->sources;
    for (int i = 0; i < len(batch->pageNos); i++) {
        if (sources->job.IsCanceled()) {
            break;
        }
        auto* task = new MergeThumbTask;
        task->sources = sources;
        task->src = batch->srcs[i];
        task->pageNo = batch->pageNos[i];
        task->rotation = batch->rotations[i];
        task->thumbDx = batch->thumbDx;
        task->thumbDy = batch->thumbDy;
        task->bitmap = RenderPageThumbnail(task->src->engine, task->pageNo, kInvalidLocation, task->rotation,
                                           batch->thumbDx, batch->thumbDy, batch->options);
        uitask::Post(MkFunc0<MergeThumbTask>(FinishThumb, task));
    }
    uitask::Post(MkFunc0<MergeSources>(FinishRenderBatch, sources));
    delete batch;
}

//--- MergeGrid

MergeGrid::MergeGrid(MergePdfWnd* wnd, MergeSources* sources, PlatformFont* font, int dpi) {
    this->wnd = wnd;
    this->sources = sources;
    this->font = font;
    SetDpi(dpi);
    showFocusRing = false;

    rowsModel = new MergeRowsModel();
    SetModel(rowsModel);

    onDrawItem = MkMethod1<MergeGrid, DrawItemEvent*, &MergeGrid::DrawRow>(this);
    VirtCtrl::onMouseDown = MkMethod1<MergeGrid, VirtMouseEvent*, &MergeGrid::OnGridMouseDown>(this);
    VirtCtrl::onMouseMove = MkMethod1<MergeGrid, VirtMouseEvent*, &MergeGrid::OnGridMouseMove>(this);
    VirtCtrl::onMouseUp = MkMethod1<MergeGrid, VirtMouseEvent*, &MergeGrid::OnGridMouseUp>(this);
    onContextMenu = MkMethod1<MergeGrid, VirtMouseEvent*, &MergeGrid::OnGridContextMenu>(this);
    VirtCtrl::onMouseWheel = MkMethod1<MergeGrid, VirtMouseEvent*, &MergeGrid::OnGridMouseWheel>(this);
    // a second quick click is just another click
    VirtCtrl::onDoubleClick = {};
    VirtCtrl::onKeyDown = MkMethod1<MergeGrid, VirtKeyEvent*, &MergeGrid::OnGridKeyDown>(this);
    VirtCtrl::onCaptureLost = MkMethod0<MergeGrid, &MergeGrid::OnGridCaptureLost>(this);
    VirtCtrl::onMouseLeave = MkMethod0<MergeGrid, &MergeGrid::OnGridMouseLeave>(this);
    onGetTooltip = MkMethod1<MergeGrid, VirtTooltipEvent*, &MergeGrid::OnGridTooltip>(this);
}

MergeGrid::~MergeGrid() = default;

// the cells' sizes and spacing at dpi
void MergeGrid::SetDpi(int newDpi) {
    dpi = newDpi;
    thumbDx = DpiScaleByDpi(dpi, kThumbDx);
    thumbDy = DpiScaleByDpi(dpi, kThumbDy);
    gap = DpiScaleByDpi(dpi, kGap);
    itemDy = thumbDy + DpiScaleByDpi(dpi, kLabelDy) + gap;
    int pad = gap * 3 / 4;
    padding = {pad, pad, pad, pad};
}

// the cells follow the new scale and the thumbnails, rendered for the old
// cells, are rendered again
void MergeGrid::ScaleForDpi(int fromDpi, int toDpi) {
    VirtListBox::ScaleForDpi(fromDpi, toDpi);
    SetDpi(toDpi);
    for (MergeSource* src : sources->all) {
        for (Pixmap*& thumb : src->thumbs) {
            FreeThumb(thumb);
            thumb = nullptr;
        }
    }
}

// the number of rows follows the items; keeps the scroll position
void MergeGrid::ItemsChanged() {
    int oldScrollY = scrollY;
    rowsModel->rows = (len(items) + cols - 1) / cols;
    SetModel(rowsModel);
    ScrollTo(oldScrollY);
    focusIdx = ClampI(focusIdx, 0, std::max(0, len(items) - 1));
    anchorIdx = ClampI(anchorIdx, 0, std::max(0, len(items) - 1));
    hoverIdx = -1;
    Changed();
    StartRendering();
}

// the selection or the pages changed: the dialog's buttons and status follow
void MergeGrid::Changed() {
    ++selectionGeneration;
    Invalidate();
    if (wnd) {
        wnd->UpdateUI();
    }
}

void MergeGrid::SetBounds(Rect r) {
    int availableDx = r.dx - padding.left - padding.right - DpiScaleByDpi(dpi, kScrollbarDx);
    int newCols = std::max(1, (availableDx + gap) / (thumbDx + gap));
    VirtListBox::SetBounds(r);
    if (newCols != cols) {
        cols = newCols;
        ItemsChanged();
    }
    StartRendering();
}

// x of the first column, local coords: the grid is centered
int MergeGrid::GridLeft() {
    int sbDx = MaxScrollY() > 0 ? DpiScaleByDpi(dpi, kScrollbarDx) : 0;
    int itemsDx = bounds.dx - padding.left - padding.right - sbDx;
    int gridDx = (cols * thumbDx) + ((cols - 1) * gap);
    return padding.left + std::max(0, (itemsDx - gridDx) / 2);
}

// the thumbnail of item idx, local coords
Rect MergeGrid::CellRect(int idx) {
    int row = idx / cols;
    int col = idx % cols;
    return {GridLeft() + (col * (thumbDx + gap)), padding.top + (row * itemDy) - scrollY, thumbDx, thumbDy};
}

Rect MergeGrid::CornerBtnRect(int idx) {
    Rect r = CellRect(idx);
    int dx = DpiScaleByDpi(dpi, kCornerBtnDx);
    int inset = DpiScaleByDpi(dpi, kCornerBtnInset);
    return {r.x + r.dx - dx - inset, r.y + inset, dx, dx};
}

// -1 when not on a thumbnail
int MergeGrid::ItemAt(Point pt) {
    if (pt.y < padding.top || pt.y >= padding.top + ViewportDy()) {
        return -1;
    }
    int row = (pt.y - padding.top + scrollY) / itemDy;
    int col = (pt.x - GridLeft()) / (thumbDx + gap);
    if (pt.x < GridLeft() || col >= cols) {
        return -1;
    }
    int idx = (row * cols) + col;
    if (idx >= len(items) || !CellRect(idx).Contains(pt)) {
        return -1;
    }
    return idx;
}

// Where pages dropped at pt go: in front of the returned item, at the gap
// nearest to the point (len(items): after the last)
int MergeGrid::DropPositionAt(Point pt) {
    int n = len(items);
    if (pt.x < 0 || pt.y < 0 || pt.x >= bounds.dx || pt.y >= bounds.dy) {
        return -1;
    }
    int y = pt.y - padding.top + scrollY;
    int row = std::max(0, y / itemDy);
    if (y < 0) {
        row = 0;
    }
    if (row >= rowsModel->rows) {
        return n;
    }
    // left of a thumbnail's middle: in front of it
    int step = thumbDx + gap;
    int x = pt.x - GridLeft() - (thumbDx / 2);
    int slot = x < 0 ? 0 : ClampI((x / step) + 1, 0, cols);
    return std::min((row * cols) + slot, n);
}

void MergeGrid::SetDropBefore(int before) {
    if (before == dropBefore) {
        return;
    }
    dropBefore = before;
    Invalidate();
}

int MergeGrid::FirstVisibleIdx() {
    return (scrollY / itemDy) * cols;
}

int MergeGrid::LastVisibleIdx() {
    int rows = (ViewportDy() / itemDy) + 2;
    return std::min(len(items), FirstVisibleIdx() + (rows * cols)) - 1;
}

void MergeGrid::DrawRow(DrawItemEvent* ev) {
    int first = ev->itemIndex * cols;
    int last = std::min(len(items), first + cols) - 1;
    for (int idx = first; idx <= last; idx++) {
        DrawCell(ev->gfx, idx);
    }
}

// a circular arrow: the restore button's glyph
static void DrawRestoreGlyph(Gfx* gfx, Rect r, Color col, float thickness) {
    constexpr int kSegments = 10;
    constexpr float kPi = 3.14159265f;
    float cx = r.x + (r.dx / 2.f);
    float cy = r.y + (r.dy / 2.f);
    float radius = r.dx * 0.28f;
    // from the top, counterclockwise around to the right
    float from = -kPi / 2.f;
    float sweep = -1.5f * kPi;
    Point prev{(int)(cx + (radius * cosf(from))), (int)(cy + (radius * sinf(from)))};
    for (int i = 1; i <= kSegments; i++) {
        float a = from + ((sweep * i) / kSegments);
        Point pt{(int)(cx + (radius * cosf(a))), (int)(cy + (radius * sinf(a)))};
        gfx->DrawLineAA(prev, pt, col, thickness);
        prev = pt;
    }
    // the arrowhead at the start, pointing right
    Point tip{(int)cx + 1, (int)(cy - radius)};
    int head = (int)(radius * 0.7f);
    gfx->DrawLineAA(tip, {tip.x - head, tip.y - head}, col, thickness);
    gfx->DrawLineAA(tip, {tip.x - head, tip.y + head}, col, thickness);
}

// A page on its own: the thumbnail with a hairline edge, under it the page
// number after its file's dot. The selection and hover are a rounded frame
// around both, the keyboard's page a ring when it isn't selected
void MergeGrid::DrawCell(Gfx* gfx, int idx) {
    MergeItem& item = items[idx];
    Point origin = OriginInWindow();
    Rect r = CellRect(idx);
    r.Offset(origin.x, origin.y);
    Color colBg = GetColor(kColListBg);
    Color colTxt = ThemeWindowTextColor();
    Color colMuted = ThemeWindowDarkerTextColor();
    bool isFocused = HasFlag(vwfFocused);
    int labelDy = DpiScaleByDpi(dpi, kLabelDy);

    int framePad = DpiScaleByDpi(dpi, kFramePad);
    Rect fr{r.x - framePad, r.y - framePad, r.dx + (framePad * 2), r.dy + labelDy + framePad};
    int radius = DpiScaleByDpi(dpi, kFrameRadius);
    Color colFrame = kColorUnset;
    if (item.selected) {
        colFrame = ThemeSelectedColorOn(colBg);
    } else if (idx == hoverIdx && press == MergePress::None) {
        colFrame = ThemeHoverColorOn(colBg);
    }
    if (colFrame != kColorUnset) {
        gfx->FillRoundedRect(fr, radius, colFrame);
    } else if (idx == focusIdx && isFocused) {
        gfx->FillRoundedRect(fr, radius, colBg, ThemeFocusColorOn(colBg));
    }

    // the page is the thumbnail's size once rendered: rotated, it's landscape
    Pixmap* thumb = item.src->thumbs[ThumbIdx(item)];
    bool hasThumb = thumb && thumb != kRenderFailed;
    Rect page = r;
    if (hasThumb) {
        int drawDx = std::min(thumb->width, thumbDx);
        int drawDy = std::min(thumb->height, thumbDy);
        page = {r.x + ((thumbDx - drawDx) / 2), r.y + ((thumbDy - drawDy) / 2), drawDx, drawDy};
    }
    // white pages on a white grid need an edge
    Rect edge = page;
    edge.Inflate(1, 1);
    gfx->FillRect(edge, ThemeEdgeColor());
    gfx->FillRect(page, kColWhite);
    if (hasThumb) {
        gfx->DrawPixmap(thumb, page);
    }
    if (item.removed) {
        gfx->FillRects(&edge, 1, colFrame != kColorUnset ? colFrame : colBg, kRemovedVeilAlpha);
    }

    // the page number; its file's dot when there are more files
    TempStr label = fmt("%d", item.pageNo);
    Size ts = gfx->MeasureText(label, font);
    bool withDot = len(sources->all) > 1;
    int dotDx = DpiScaleByDpi(dpi, kDotDx);
    int dotGap = dotDx;
    int labelDx = ts.dx + (withDot ? dotDx + dotGap : 0);
    int x = r.x + ((r.dx - labelDx) / 2);
    Rect rl{x, r.y + r.dy, labelDx, labelDy};
    if (withDot) {
        Rect dot{x, rl.y + ((labelDy - dotDx) / 2), dotDx, dotDx};
        gfx->FillEllipse(dot, item.src->color, item.removed ? kBandAlpha * 4 : 255);
        rl.x += dotDx + dotGap;
        rl.dx = ts.dx;
    }
    Color colLabel = item.selected && !item.removed ? colTxt : colMuted;
    gfx->DrawText(label, rl, gfxTextVCenter, font, colLabel);

    // remove on the page under the mouse, restore on every removed page
    if (!item.removed && (idx != hoverIdx || dragging)) {
        return;
    }
    Rect btn = CornerBtnRect(idx);
    btn.Offset(origin.x, origin.y);
    gfx->FillEllipse(btn, colTxt, kCornerBtnAlpha);
    float thickness = 1.5f * dpi / 96.f;
    if (item.removed) {
        DrawRestoreGlyph(gfx, btn, colBg, thickness);
        return;
    }
    int d = btn.dx * 2 / 9;
    Point c{btn.x + (btn.dx / 2), btn.y + (btn.dy / 2)};
    gfx->DrawLineAA({c.x - d, c.y - d}, {c.x + d, c.y + d}, colBg, thickness);
    gfx->DrawLineAA({c.x - d, c.y + d}, {c.x + d, c.y - d}, colBg, thickness);
}

// the thumbnails, then where dragged pages or files would go and the rubber band
void MergeGrid::Paint(VirtPaintCtx& ctx) {
    VirtListBox::Paint(ctx);
    Point origin = OriginInWindow();
    Color colTxt = ThemeWindowTextColor();
    ctx.gfx->PushClip(ctx.clip.Intersect(ctx.bounds));
    int n = len(items);
    if (dropBefore >= 0 && n > 0) {
        bool atEnd = dropBefore >= n;
        Rect r = CellRect(atEnd ? n - 1 : dropBefore);
        r.Offset(origin.x, origin.y);
        int barDx = DpiScaleByDpi(dpi, kDropBarDx);
        int x = atEnd ? r.x + thumbDx + (gap / 2) : r.x - (gap / 2);
        ctx.gfx->FillRoundedRect({x - (barDx / 2), r.y, barDx, thumbDy}, barDx / 2, colTxt);
    }
    if (press == MergePress::Band) {
        int x0 = std::min(bandFrom.x, bandTo.x);
        int y0 = std::min(bandFrom.y, bandTo.y) - scrollY;
        Rect band{origin.x + x0, origin.y + y0, std::abs(bandTo.x - bandFrom.x), std::abs(bandTo.y - bandFrom.y)};
        ctx.gfx->FillRects(&band, 1, colTxt, kBandAlpha);
        ctx.gfx->DrawRect(band, ThemeHotEdgeColor());
    }
    ctx.gfx->PopClip();
}

int MergeGrid::SelectedCount() {
    int n = 0;
    for (MergeItem& it : items) {
        n += it.selected ? 1 : 0;
    }
    return n;
}

int MergeGrid::SelectedRemovedCount() {
    int n = 0;
    for (MergeItem& it : items) {
        n += (it.selected && it.removed) ? 1 : 0;
    }
    return n;
}

// where added pages go: after the last selected page, else at the end
int MergeGrid::InsertPosition() {
    for (int i = len(items) - 1; i >= 0; i--) {
        if (items[i].selected) {
            return i + 1;
        }
    }
    return len(items);
}

void MergeGrid::SelectOnly(int idx) {
    for (int i = 0; i < len(items); i++) {
        items[i].selected = i == idx;
    }
    anchorIdx = idx;
    focusIdx = idx;
    Changed();
}

void MergeGrid::SelectAll() {
    for (MergeItem& it : items) {
        it.selected = true;
    }
    Changed();
}

// the selected pages go together in front of item `before` and stay selected
void MergeGrid::MoveSelected(int before) {
    Vec<MergeItem> moved;
    Vec<MergeItem> rest;
    int at = before;
    for (int i = 0; i < len(items); i++) {
        if (!items[i].selected) {
            VecAppend(rest, items[i]);
            continue;
        }
        VecAppend(moved, items[i]);
        if (i < before) {
            at--;
        }
    }
    if (len(moved) == 0) {
        return;
    }
    VecReset(items);
    for (int i = 0; i < at; i++) {
        VecAppend(items, rest[i]);
    }
    VecAppendVec(items, moved);
    for (int i = at; i < len(rest); i++) {
        VecAppend(items, rest[i]);
    }
    focusIdx = at;
    anchorIdx = at;
    ItemsChanged();
}

void MergeGrid::SetRemoved(bool removed) {
    for (MergeItem& it : items) {
        if (it.selected) {
            it.removed = removed;
        }
    }
    Changed();
}

// degrees: 90 turns the selected pages clockwise, -90 counterclockwise
void MergeGrid::Rotate(int degrees) {
    for (MergeItem& it : items) {
        if (it.selected) {
            it.rotation = (((it.rotation + degrees) % 360) + 360) % 360;
        }
    }
    Changed();
    StartRendering();
}

// every page of src, selected, in front of item `at`
void MergeGrid::InsertPages(MergeSource* src, int at) {
    for (MergeItem& it : items) {
        it.selected = false;
    }
    at = ClampI(at, 0, len(items));
    for (int i = 0; i < src->pageCount; i++) {
        MergeItem it;
        it.src = src;
        it.pageNo = i + 1;
        it.selected = true;
        VecInsertAt(items, at + i, it);
    }
    focusIdx = at;
    anchorIdx = at;
    ItemsChanged();
    EnsureVisible(at / cols);
}

// the selected pages to our clipboard; the system one gets their names, so
// whatever is copied after them is pasted instead
void MergeGrid::CopySelected() {
    VecReset(clip);
    str::Builder text;
    for (MergeItem& it : items) {
        if (!it.selected) {
            continue;
        }
        VecAppend(clip, it);
        text.Append(fmt(Tr("%s, page %d").s, path::GetBaseNameTemp(it.src->path), it.pageNo));
        text.Append(StrL("\r\n"));
    }
    if (len(clip) == 0) {
        return;
    }
    CopyTextToClipboard(ToStrTemp(text));
    clipSeq = ClipboardSequence();
}

// copies the selected pages and takes them out; nothing is selected after
void MergeGrid::CutSelected() {
    CopySelected();
    if (len(clip) == 0) {
        return;
    }
    Vec<MergeItem> rest;
    int first = -1;
    for (int i = 0; i < len(items); i++) {
        if (!items[i].selected) {
            VecAppend(rest, items[i]);
        } else if (first < 0) {
            first = i;
        }
    }
    VecReset(items);
    VecAppendVec(items, rest);
    focusIdx = first;
    anchorIdx = first;
    ItemsChanged();
}

bool MergeGrid::HasClipPages() {
    return len(clip) > 0 && ClipboardSequence() == clipSeq;
}

// copies of the pages last copied or cut, selected, in front of item `at`
void MergeGrid::PastePages(int at) {
    for (MergeItem& it : items) {
        it.selected = false;
    }
    at = ClampI(at, 0, len(items));
    for (int i = 0; i < len(clip); i++) {
        MergeItem it = clip[i];
        it.selected = true;
        VecInsertAt(items, at + i, it);
    }
    focusIdx = at;
    anchorIdx = at;
    ItemsChanged();
    EnsureVisible(at / cols);
}

void MergeGrid::SetHover(int idx) {
    if (idx == hoverIdx) {
        return;
    }
    hoverIdx = idx;
    Invalidate();
}

// selects what the band touches, on top of what was selected when it started
void MergeGrid::UpdateBand() {
    Rect band{std::min(bandFrom.x, bandTo.x), std::min(bandFrom.y, bandTo.y), std::abs(bandTo.x - bandFrom.x),
              std::abs(bandTo.y - bandFrom.y)};
    band.Offset(0, -scrollY);
    for (int i = 0; i < len(items); i++) {
        bool base = i < len(bandBase) && bandBase[i];
        items[i].selected = base || !band.Intersect(CellRect(i)).IsEmpty();
    }
    Changed();
}

// near the top or bottom edge a drag scrolls, for as long as the mouse stays there
void MergeGrid::UpdateAutoScroll() {
    int edge = thumbDy / 4;
    bool needed = (dragging || press == MergePress::Band) && (lastPt.y < edge || lastPt.y > bounds.dy - edge);
    if (needed == autoScrolling) {
        return;
    }
    autoScrolling = needed;
    HWND hwnd = GetHwnd();
    if (needed) {
        SetTimer(hwnd, kAutoScrollTimerId, kAutoScrollMs, nullptr);
    } else {
        KillTimer(hwnd, kAutoScrollTimerId);
    }
}

void MergeGrid::AutoScrollStep() {
    int edge = thumbDy / 4;
    int dy = 0;
    if (lastPt.y < edge) {
        dy = -(edge - lastPt.y);
    } else if (lastPt.y > bounds.dy - edge) {
        dy = lastPt.y - (bounds.dy - edge);
    }
    if (dy == 0 || !ScrollBy(dy)) {
        return;
    }
    if (dragging) {
        SetDropBefore(DropPositionAt(lastPt));
    } else if (press == MergePress::Band) {
        bandTo = {lastPt.x, lastPt.y + scrollY};
        UpdateBand();
    }
    StartRendering();
}

void MergeGrid::EndPress() {
    press = MergePress::None;
    pressIdx = -1;
    dragging = false;
    VecReset(bandBase);
    SetDropBefore(-1);
    UpdateAutoScroll();
    if (root && root->captured == this) {
        root->ReleaseCapture();
    }
    Invalidate();
}

void MergeGrid::OnGridMouseDown(VirtMouseEvent* ev) {
    if (ev->button != 0) return;
    ev->didHandle = true;
    Point pt = ev->pt;
    lastPt = pt;
    // the scrollbar strip is the list's own
    bool onScrollbar = MaxScrollY() > 0 && pt.x >= bounds.dx - padding.right - DpiScaleByDpi(dpi, kScrollbarDx);
    if (onScrollbar) {
        int oldScrollY = scrollY;
        VirtListBox::OnMouseDown(ev);
        if (scrollY != oldScrollY) {
            StartRendering();
        }
        return;
    }
    int idx = ItemAt(pt);
    if (root) {
        root->SetCapture(this);
    }
    pressPt = ev->ptWindow;
    if (idx >= 0 && CornerBtnRect(idx).Contains(pt)) {
        press = MergePress::CornerBtn;
        pressIdx = idx;
        return;
    }
    if (idx < 0) {
        // a rubber band; Ctrl adds what it touches to the selection
        press = MergePress::Band;
        bandFrom = {pt.x, pt.y + scrollY};
        bandTo = bandFrom;
        VecReset(bandBase);
        for (MergeItem& it : items) {
            VecAppend(bandBase, (u8)(ev->isCtrl && it.selected ? 1 : 0));
        }
        UpdateBand();
        return;
    }
    press = MergePress::Page;
    pressIdx = idx;
    focusIdx = idx;
    if (ev->isShift) {
        for (int i = 0; i < len(items); i++) {
            bool inRange = i >= std::min(anchorIdx, idx) && i <= std::max(anchorIdx, idx);
            items[i].selected = inRange || (ev->isCtrl && items[i].selected);
        }
    } else if (ev->isCtrl) {
        items[idx].selected = !items[idx].selected;
        anchorIdx = idx;
    } else if (!items[idx].selected) {
        // a plain click on a selected page may start dragging all of them, so
        // only on release does it select just that page
        SelectOnly(idx);
    }
    Changed();
}

void MergeGrid::OnGridMouseMove(VirtMouseEvent* ev) {
    int oldScrollY = scrollY;
    VirtListBox::OnMouseMove(ev);
    if (scrollY != oldScrollY) {
        StartRendering();
    }
    ev->didHandle = true;
    if (press == MergePress::None) {
        int idx = ItemAt(ev->pt);
        SetHover(idx);
        bool onBtn = idx >= 0 && CornerBtnRect(idx).Contains(ev->pt);
        cursor = onBtn ? CursorId::Hand : CursorId::None;
        return;
    }
    // SetCapture synthesizes a move at the real cursor: not a gesture
    if (!ev->isLeftDown) {
        return;
    }
    // captured: ev->pt is in window coords
    Point origin = OriginInWindow();
    Point pt{ev->ptWindow.x - origin.x, ev->ptWindow.y - origin.y};
    lastPt = pt;
    if (press == MergePress::Band) {
        bandTo = {pt.x, pt.y + scrollY};
        UpdateBand();
        UpdateAutoScroll();
        return;
    }
    if (press != MergePress::Page) {
        return;
    }
    if (!dragging) {
        int dx = std::abs(ev->ptWindow.x - pressPt.x);
        int dy = std::abs(ev->ptWindow.y - pressPt.y);
        if (dx <= GetSystemMetrics(SM_CXDRAG) && dy <= GetSystemMetrics(SM_CYDRAG)) {
            return;
        }
        dragging = true;
        if (!items[pressIdx].selected) {
            SelectOnly(pressIdx);
        }
    }
    SetDropBefore(DropPositionAt(pt));
    UpdateAutoScroll();
}

void MergeGrid::OnGridMouseUp(VirtMouseEvent* ev) {
    if (ev->button != 0) return;
    VirtListBox::OnMouseUp(ev);
    MergePress what = press;
    int idx = pressIdx;
    bool wasDragging = dragging;
    int before = dropBefore;
    Point origin = OriginInWindow();
    Point pt{ev->ptWindow.x - origin.x, ev->ptWindow.y - origin.y};
    bool modifiers = ev->isCtrl || ev->isShift;
    EndPress();
    if (what == MergePress::CornerBtn) {
        // only if released over the button it went down on
        if (ItemAt(pt) == idx && CornerBtnRect(idx).Contains(pt)) {
            items[idx].removed = !items[idx].removed;
            Changed();
        }
        return;
    }
    if (what != MergePress::Page) {
        return;
    }
    if (wasDragging) {
        if (before >= 0) {
            MoveSelected(before);
        }
        return;
    }
    if (!modifiers) {
        SelectOnly(idx);
    }
}

void MergeGrid::OnGridCaptureLost() {
    VirtListBox::OnCaptureLost();
    press = MergePress::None;
    dragging = false;
    SetDropBefore(-1);
    UpdateAutoScroll();
}

void MergeGrid::OnGridMouseLeave() {
    if (press == MergePress::None) {
        SetHover(-1);
    }
}

void MergeGrid::OnGridMouseWheel(VirtMouseEvent* ev) {
    ev->didHandle = true;
    int dy = -(ev->wheelDelta * GetItemHeight()) / WHEEL_DELTA;
    if (ScrollBy(dy)) {
        SetHover(-1);
        StartRendering();
    }
}

void MergeGrid::OnGridTooltip(VirtTooltipEvent* ev) {
    int idx = ItemAt(ev->ptLocal);
    if (idx < 0) {
        return;
    }
    MergeItem& item = items[idx];
    if (CornerBtnRect(idx).Contains(ev->ptLocal)) {
        ev->tip = str::DupTemp(item.removed ? Tr("Restore page") : Tr("Remove page"));
        return;
    }
    ev->tip = fmt(Tr("%s, page %d").s, path::GetBaseNameTemp(item.src->path), item.pageNo);
}

// the keyboard's page moves; Shift selects from the anchor to it
void MergeGrid::MoveFocus(int idx, bool shift) {
    idx = ClampI(idx, 0, len(items) - 1);
    if (!shift) {
        SelectOnly(idx);
    } else {
        focusIdx = idx;
        for (int i = 0; i < len(items); i++) {
            items[i].selected = i >= std::min(anchorIdx, idx) && i <= std::max(anchorIdx, idx);
        }
        Changed();
    }
    EnsureVisible(idx / cols);
    StartRendering();
}

// arrows move through the pages, Delete removes (or restores) the selected ones
void MergeGrid::OnGridKeyDown(VirtKeyEvent* ev) {
    // pasting works without pages too
    if (ev->isCtrl && ev->vkey == 'V') {
        ev->didHandle = true;
        if (wnd) {
            wnd->Paste();
        }
        return;
    }
    int n = len(items);
    if (!ev->isCtrl && !ev->isAlt && (ev->vkey == VK_APPS || (ev->vkey == VK_F10 && ev->isShift))) {
        Point pt = OriginInWindow();
        if (n > 0) {
            int idx = ClampI(focusIdx, 0, n - 1);
            if (!items[idx].selected) SelectOnly(idx);
            EnsureVisible(idx / cols);
            Rect cell = CellRect(idx);
            pt.x += cell.x;
            pt.y += cell.Bottom();
        }
        ev->didHandle = true;
        ShowContextMenu(HwndClientToScreen(GetHwnd(), pt), n > 0 ? MergeMenuTarget::Pages : MergeMenuTarget::Grid);
        return;
    }
    if (n == 0) {
        return;
    }
    ev->didHandle = true;
    int pageStep = std::max(1, ViewportDy() / itemDy) * cols;
    switch (ev->vkey) {
        case VK_LEFT:
            MoveFocus(focusIdx - 1, ev->isShift);
            return;
        case VK_RIGHT:
            MoveFocus(focusIdx + 1, ev->isShift);
            return;
        case VK_UP:
            MoveFocus(focusIdx - cols, ev->isShift);
            return;
        case VK_DOWN:
            MoveFocus(focusIdx + cols, ev->isShift);
            return;
        case VK_PRIOR:
            MoveFocus(focusIdx - pageStep, ev->isShift);
            return;
        case VK_NEXT:
            MoveFocus(focusIdx + pageStep, ev->isShift);
            return;
        case VK_HOME:
            MoveFocus(0, ev->isShift);
            return;
        case VK_END:
            MoveFocus(n - 1, ev->isShift);
            return;
        case VK_DELETE:
            // all removed already: restore them
            SetRemoved(SelectedRemovedCount() < SelectedCount());
            return;
        // [ and ], as in the document window
        case VK_OEM_4:
            Rotate(-90);
            return;
        case VK_OEM_6:
            Rotate(90);
            return;
    }
    if (ev->isCtrl && ev->vkey == 'A') {
        SelectAll();
        return;
    }
    if (ev->isCtrl && ev->vkey == 'C') {
        CopySelected();
        return;
    }
    if (ev->isCtrl && ev->vkey == 'X') {
        CutSelected();
        return;
    }
    ev->didHandle = false;
}

void MergeGrid::OnGridContextMenu(VirtMouseEvent* ev) {
    int idx = ItemAt(ev->pt);
    if (idx >= 0 && !items[idx].selected) SelectOnly(idx);
    ev->didHandle = true;
    auto target = idx >= 0 ? MergeMenuTarget::Pages : MergeMenuTarget::Grid;
    ShowContextMenu(HwndClientToScreen(GetHwnd(), ev->ptWindow), target);
}

enum {
    kMenuRemove = 1,
    kMenuRestore,
    kMenuRotateLeft,
    kMenuRotateRight,
    kMenuSelectAll,
    kMenuCut,
    kMenuCopy,
    kMenuPaste,
    kMenuAddFiles,
};

void MergeGrid::ShowContextMenu(Point pt, MergeMenuTarget target) {
    int nSel = SelectedCount();
    int nRemoved = SelectedRemovedCount();
    HMENU menu = CreatePopupMenu();
    if (target == MergeMenuTarget::Pages) {
        if (nSel > nRemoved) AppendMenuW(menu, MF_STRING, kMenuRemove, CWStrTemp(Tr("&Remove")));
        if (nRemoved > 0) AppendMenuW(menu, MF_STRING, kMenuRestore, CWStrTemp(Tr("R&estore")));
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING, kMenuRotateLeft, CWStrTemp(fmt("%s\t[", Tr("Rotate &Left"))));
        AppendMenuW(menu, MF_STRING, kMenuRotateRight, CWStrTemp(fmt("%s\t]", Tr("Rotate &Right"))));
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING, kMenuCut, CWStrTemp(fmt("%s\tCtrl+X", Tr("Cu&t"))));
        AppendMenuW(menu, MF_STRING, kMenuCopy, CWStrTemp(fmt("%s\tCtrl+C", Tr("&Copy"))));
    } else {
        AppendMenuW(menu, MF_STRING, kMenuAddFiles, CWStrTemp(Tr("Add Files...")));
    }
    bool canPaste = HasClipPages() || ClipboardHasFormat(CF_HDROP);
    UINT pasteFlags = MF_STRING | (canPaste ? 0 : MF_GRAYED);
    AppendMenuW(menu, pasteFlags, kMenuPaste, CWStrTemp(fmt("%s\tCtrl+V", Tr("&Paste"))));
    if (len(items) > 0) {
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING, kMenuSelectAll, CWStrTemp(Tr("Select &All\tCtrl+A")));
    }
    MergePdfWnd* owner = wnd;
    u64 generation = selectionGeneration;
    int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, pt.x, pt.y, 0, GetHwnd(), nullptr);
    DestroyMenu(menu);
    if (!owner || owner != gMergeWnd || owner->tornDown || owner->grid != this || selectionGeneration != generation) {
        return;
    }
    if (cmd == kMenuRemove || cmd == kMenuRestore) {
        SetRemoved(cmd == kMenuRemove);
    } else if (cmd == kMenuRotateLeft || cmd == kMenuRotateRight) {
        Rotate(cmd == kMenuRotateRight ? 90 : -90);
    } else if (cmd == kMenuSelectAll) {
        SelectAll();
    } else if (cmd == kMenuCut) {
        CutSelected();
    } else if (cmd == kMenuCopy) {
        CopySelected();
    } else if (cmd == kMenuPaste) {
        wnd->Paste();
    } else if (cmd == kMenuAddFiles) {
        wnd->OnAdd();
    }
}

// Renders the thumbnails around the visible ones that aren't yet, and frees
// those far from them
void MergeGrid::StartRendering() {
    int n = len(items);
    if (sources->job.IsRunning() || n == 0 || ViewportDy() <= 0) {
        return;
    }
    int firstVisible = FirstVisibleIdx();
    int lastVisible = LastVisibleIdx();
    int perScreen = std::max(cols, lastVisible - firstVisible + 1);
    int firstIdx = std::max(0, firstVisible - (kRenderScreens * perScreen));
    int lastIdx = std::min(n - 1, lastVisible + (kRenderScreens * perScreen));
    int keepFirst = std::max(0, firstIdx - (kKeepScreens * perScreen));
    int keepLast = std::min(n - 1, lastIdx + (kKeepScreens * perScreen));

    // keep[src][ThumbIdx()]
    Vec<Vec<u8>*> keep;
    for (MergeSource* src : sources->all) {
        auto* k = new Vec<u8>();
        VecAppendBlanks(*k, len(src->thumbs));
        VecAppend(keep, k);
    }
    for (int i = keepFirst; i <= keepLast; i++) {
        int s = VecFind(sources->all, items[i].src);
        (*keep[s])[ThumbIdx(items[i])] = 1;
    }
    for (int s = 0; s < len(sources->all); s++) {
        MergeSource* src = sources->all[s];
        for (int i = 0; i < len(src->thumbs); i++) {
            if (src->thumbs[i] && !(*keep[s])[i]) {
                FreeThumb(src->thumbs[i]);
                src->thumbs[i] = nullptr;
            }
        }
        delete keep[s];
    }

    auto* batch = new MergeRenderBatch;
    auto queue = [&](int idx) {
        MergeItem& it = items[idx];
        if (it.src->thumbs[ThumbIdx(it)]) {
            return;
        }
        VecAppend(batch->srcs, it.src);
        VecAppend(batch->pageNos, it.pageNo);
        VecAppend(batch->rotations, it.rotation);
    };
    for (int i = firstVisible; i <= lastVisible; i++) {
        queue(i);
    }
    for (int i = firstIdx; i < firstVisible; i++) {
        queue(i);
    }
    for (int i = lastVisible + 1; i <= lastIdx; i++) {
        queue(i);
    }
    if (len(batch->pageNos) == 0) {
        delete batch;
        return;
    }
    batch->sources = sources;
    batch->thumbDx = thumbDx;
    batch->thumbDy = thumbDy;
    batch->options.colors = CapturePageColors();
    sources->job.Start();
    RunAsync(MkFunc0<MergeRenderBatch>(RenderBatchAsync, batch), StrL("MergePdfThumbnails"));
}

//--- dropping PDF files on the grid

static void PdfPathsFromHDrop(HDROP hDrop, StrVec& out) {
    int nFiles = DragQueryFileW(hDrop, DRAGQUERY_NUMFILES, nullptr, 0);
    WCHAR pathW[MAX_PATH]{};
    for (int i = 0; i < nFiles; i++) {
        DragQueryFileW(hDrop, i, pathW, dimof(pathW));
        TempStr path = ToUtf8Temp(pathW);
        if (str::EndsWithI(path, StrL(".pdf"))) {
            out.Append(path);
        }
    }
}

static void PdfPathsFromDataObject(IDataObject* dataObj, StrVec& out) {
    FORMATETC fmt = {CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
    STGMEDIUM medium{};
    if (FAILED(dataObj->GetData(&fmt, &medium)) || !medium.hGlobal) {
        return;
    }
    PdfPathsFromHDrop((HDROP)medium.hGlobal, out);
    ReleaseStgMedium(&medium);
}

// PDF files copied in a file manager
static void PdfPathsFromClipboard(HWND hwnd, StrVec& out) {
    if (!ClipboardHasFormat(CF_HDROP) || !ClipboardOpen(hwnd)) {
        return;
    }
    HANDLE h = ClipboardGetData(CF_HDROP);
    if (h) {
        PdfPathsFromHDrop((HDROP)h, out);
    }
    ClipboardClose();
}

struct AddDroppedPdfs {
    MergePdfWnd* wnd = nullptr;
    StrVec paths;
    int before = 0;
};

// after Drop() returned, so the drag source isn't kept waiting
static void AddDroppedPdfsNow(AddDroppedPdfs* d) {
    if (gMergeWnd == d->wnd && !d->wnd->tornDown) {
        int before = d->before;
        for (Str path : d->paths) {
            int n = len(d->wnd->grid->items);
            d->wnd->AddPdf(path, before);
            before += len(d->wnd->grid->items) - n;
        }
    }
    delete d;
}

class MergeDropTarget : public IDropTarget {
    AtomicInt refCount = 1;
    MergePdfWnd* wnd = nullptr;
    bool hasPdf = false;

    int PositionAt(POINTL ptScreen) {
        if (!hasPdf) {
            return -1;
        }
        POINT p{ptScreen.x, ptScreen.y};
        ScreenToClient(wnd->hwnd, &p);
        Point origin = wnd->grid->OriginInWindow();
        return wnd->grid->DropPositionAt({p.x - origin.x, p.y - origin.y});
    }

  public:
    explicit MergeDropTarget(MergePdfWnd* w) : wnd(w) {}

    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
        if (riid == IID_IUnknown || riid == IID_IDropTarget) {
            *ppv = this;
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return AtomicIntInc(&refCount); }
    ULONG STDMETHODCALLTYPE Release() override {
        LONG r = InterlockedDecrement(&refCount);
        if (r == 0) {
            delete this;
        }
        return r;
    }

    STDMETHODIMP DragEnter(IDataObject* dataObj, DWORD keys, POINTL pt, DWORD* pdwEffect) override {
        StrVec paths;
        PdfPathsFromDataObject(dataObj, paths);
        hasPdf = len(paths) > 0;
        return DragOver(keys, pt, pdwEffect);
    }

    STDMETHODIMP DragOver(DWORD /*keys*/, POINTL pt, DWORD* pdwEffect) override {
        int before = PositionAt(pt);
        wnd->grid->SetDropBefore(before);
        *pdwEffect = before >= 0 ? DROPEFFECT_COPY : DROPEFFECT_NONE;
        return S_OK;
    }

    STDMETHODIMP DragLeave() override {
        wnd->grid->SetDropBefore(-1);
        return S_OK;
    }

    STDMETHODIMP Drop(IDataObject* dataObj, DWORD /*keys*/, POINTL pt, DWORD* pdwEffect) override {
        int before = PositionAt(pt);
        wnd->grid->SetDropBefore(-1);
        *pdwEffect = DROPEFFECT_NONE;
        if (before < 0) {
            return S_OK;
        }
        auto* d = new AddDroppedPdfs();
        PdfPathsFromDataObject(dataObj, d->paths);
        d->wnd = wnd;
        d->before = before;
        uitask::Post(MkFunc0<AddDroppedPdfs>(AddDroppedPdfsNow, d));
        *pdwEffect = DROPEFFECT_COPY;
        return S_OK;
    }
};

//--- MergePdfWnd

MergePdfWnd::~MergePdfWnd() {
    str::FreePtr(&docPath);
    // ~WindowBase deletes `layout`, which owns the grid and the buttons
}

// the dialog is going away: the sources go with it, or with the render thread
static void TeardownMergeWnd(MergePdfWnd* w) {
    if (w->tornDown) {
        return;
    }
    w->tornDown = true;
    RevokeDragDrop(w->hwnd);
    KillTimer(w->hwnd, kAutoScrollTimerId);
    MergeSources* sources = w->sources;
    sources->grid = nullptr;
    w->grid->sources = nullptr;
    w->grid->wnd = nullptr;
    if (sources->job.Detach()) {
        DeleteMergeSources(sources);
    }
    w->sources = nullptr;
    if (gMergeWnd == w) {
        gMergeWnd = nullptr;
    }
    if (w->win && IsMainWindowValidAndNotClosing(w->win)) {
        RaiseAppWindow(w->win->hwndFrame, WindowRaise::Active);
    }
    w->ScheduleDelete();
}

static void OnMergeWndClose(WindowBase::CloseEvent* ev) {
    TeardownMergeWnd((MergePdfWnd*)ev->e->self);
}

static void OnMergeWndDestroy(WindowBase::DestroyEvent* ev) {
    TeardownMergeWnd((MergePdfWnd*)ev->e->self);
}

MergeSource* MergePdfWnd::AddSource(Str path, EngineBase* engine) {
    auto* src = new MergeSource();
    src->path = str::Dup(path);
    EngineBase* pdf = engine->isPasswordProtected && engine->HasAnnotationEditor()
                          ? engine->AnnotationEditor(EditorLoad::Load)
                          : engine;
    src->password = str::Dup(EngineMupdfToolPasswordTemp(pdf, path));
    src->engine = engine;
    src->pageCount = engine->PageCount();
    src->color = kSourceColors[len(sources->all) % dimof(kSourceColors)];
    VecAppendBlanks(src->thumbs, src->pageCount * kRotations);
    VecAppend(sources->all, src);
    return src;
}

// its pages go in front of item `at`
bool MergePdfWnd::AddPdf(Str path, int at) {
    EngineBase* engine = CreatePdfEngineForDialog(path, hwnd);
    if (!engine || engine->PageCount() <= 0) {
        if (engine) {
            engine->Release();
        }
        MessageBoxWarning(hwnd, fmt(Tr("Couldn't open '%s'").s, path::GetBaseNameTemp(path)), Tr("Merge PDF"));
        return false;
    }
    MergeSource* src = AddSource(path, engine);
    grid->InsertPages(src, at);
    // the legend may need another row
    DoLayout();
    return true;
}

// The page count. One control that takes the free space: a longer text needs
// no layout, which would end a drag
void MergePdfWnd::PaintInfo(VirtPaintCtx* ctx) {
    TempStr s = InfoTemp();
    Rect r = ctx->content;
    ctx->gfx->PushClip(ctx->clip.Intersect(r));
    ctx->gfx->DrawText(s, r, gfxTextVCenter, fontMeta, ThemeWindowDarkerTextColor());
    ctx->gfx->PopClip();
}

// "7 pages, 1 removed, 2 selected"
TempStr MergePdfWnd::InfoTemp() {
    int nPages = len(grid->items);
    int nRemoved = 0;
    for (MergeItem& it : grid->items) {
        nRemoved += it.removed ? 1 : 0;
    }
    TempStr s = fmt(Tr("%d pages").s, nPages - nRemoved);
    if (nRemoved > 0) {
        s = fmt(Tr("%d pages, %d removed").s, nPages - nRemoved, nRemoved);
    }
    int nSel = grid->SelectedCount();
    if (nSel > 0) {
        s = fmt("%s, %s", s, fmt(Tr("%d selected").s, nSel));
    }
    return s;
}

// Which file a page comes from: each file's dot and name, in rows that wrap at
// dx, so every file is named (issue #6397). Relative to the legend
void MergePdfWnd::LegendRects(int dx, Vec<Rect>& out) {
    VecReset(out);
    if (len(sources->all) < 2) {
        return;
    }
    int gap = fontMeta->averageCharWidth;
    int lineDy = PlatformFontMeasureText(fontMeta, StrL("M")).dy;
    int x = 0;
    int y = DpiScale(kToolDlgFootPadDy);
    for (MergeSource* src : sources->all) {
        int nameDx = MeasureLabel(fontMeta, path::GetBaseNameTemp(src->path)).dx;
        Rect r{0, 0, DpiScale(kDotDx) + gap + nameDx, lineDy};
        if (x > 0 && x + r.dx > dx) {
            x = 0;
            y += lineDy + (lineDy / 2);
        }
        r.x = x;
        r.y = y;
        x += r.dx + (gap * 4);
        if (IsUIRtl()) {
            r.x = dx - r.x - r.dx;
        }
        VecAppend(out, r);
    }
}

// the entries that fit in the legend; reported to tests
int MergePdfWnd::LegendShownCount() {
    Vec<Rect> rects;
    LegendRects(legend->bounds.dx, rects);
    int n = 0;
    for (Rect& r : rects) {
        n += (r.x >= 0 && r.x + r.dx <= legend->bounds.dx && r.y + r.dy <= legend->bounds.dy) ? 1 : 0;
    }
    return n;
}

void MergePdfWnd::PaintLegend(VirtPaintCtx* ctx) {
    Vec<Rect> rects;
    LegendRects(ctx->content.dx, rects);
    int dot = DpiScale(kDotDx);
    int gap = fontMeta->averageCharWidth;
    bool rtl = IsUIRtl();
    ctx->gfx->PushClip(ctx->clip.Intersect(ctx->content));
    for (int i = 0; i < len(rects); i++) {
        MergeSource* src = sources->all[i];
        Rect r = rects[i];
        r.Offset(ctx->content.x, ctx->content.y);
        int dotX = rtl ? r.x + r.dx - dot : r.x;
        int nameX = rtl ? r.x : r.x + dot + gap;
        ctx->gfx->FillEllipse({dotX, r.y + ((r.dy - dot) / 2), dot, dot}, src->color);
        ctx->gfx->DrawText(path::GetBaseNameTemp(src->path), {nameX, r.y, r.dx - dot - gap, r.dy}, gfxTextVCenter,
                           fontMeta, ThemeWindowDarkerTextColor());
    }
    ctx->gfx->PopClip();
}

Size MergeLegend::Layout(Constraints bc) {
    return bc.Constrain({bc.max.dx, MinIntrinsicHeight(bc.max.dx)});
}

int MergeLegend::MinIntrinsicHeight(int width) {
    Vec<Rect> rects;
    wnd->LegendRects(width, rects);
    return len(rects) > 0 ? VecLast(rects).Bottom() : 0;
}

void MergeLegend::Paint(VirtPaintCtx& ctx) {
    wnd->PaintLegend(&ctx);
}

static void PaintMergeInfo(MergePdfWnd* w, VirtPaintCtx* ctx) {
    w->PaintInfo(ctx);
}

// buttons and the page count after the pages or the selection changed
void MergePdfWnd::UpdateUI() {
    int nPages = len(grid->items);
    int nRemoved = 0;
    for (MergeItem& it : grid->items) {
        nRemoved += it.removed ? 1 : 0;
    }
    int nSel = grid->SelectedCount();
    int nSelRemoved = grid->SelectedRemovedCount();
    SetDlgButtonEnabled(btnRemove, nSel > nSelRemoved);
    SetDlgButtonEnabled(btnRestore, nSelRemoved > 0);
    bool canSave = nPages > nRemoved;
    SetDlgButtonEnabled(btnSave, canSave);
    SetDlgButtonEnabled(btnSaveAs, canSave);
    info->Invalidate();
}

//--- where Add PDF... puts the pages

//   Insert 'b.pdf':
//   ------------------------------- hairline
//   ( ) At the end
//   ( ) At the beginning
//   (o) After page  3__  of 12
//                     [Cancel] [Add]

constexpr int kInsertDlgDx = 340;
constexpr int kInsertPageChars = 4;
struct InsertPosWnd : WindowBase {
    // where the answer goes: the caller's, which outlives the modal loop
    int* atOut = nullptr;
    int nItems = 0;
    Checkbox* rbEnd = nullptr;
    Checkbox* rbStart = nullptr;
    Checkbox* rbAfter = nullptr;
    Edit* editPage = nullptr;
    Color colTxt = kColorUnset;
    Color colBg = kColorUnset;

    bool Create(HWND owner, Str what, int nItems, int afterPage);
    Checkbox* NewRadio(Str text, bool checked, bool groupStart);
    void OnPageEdited();
    void OnOk(VirtMouseEvent* ev = nullptr);
    void OnCancel(VirtMouseEvent* ev = nullptr);
};

static void OnInsertPosClose(WindowBase::CloseEvent* ev) {
    ((InsertPosWnd*)ev->e->self)->ScheduleDelete();
}

Checkbox* InsertPosWnd::NewRadio(Str text, bool checked, bool groupStart) {
    Checkbox::CreateArgs args;
    args.parent = hwnd;
    args.text = text;
    args.font = font;
    args.isRtl = IsUIRtl();
    args.isRadio = true;
    args.isGroupStart = groupStart;
    args.initialState = checked ? Checkbox::State::Checked : Checkbox::State::Unchecked;
    args.ctrlSurface = CtrlSurface::Dialog;
    auto* rb = new Checkbox();
    rb->Create(args);
    return rb;
}

// typing a page number picks "After page"
void InsertPosWnd::OnPageEdited() {
    if (rbAfter->IsChecked()) {
        return;
    }
    rbEnd->SetIsChecked(false);
    rbStart->SetIsChecked(false);
    rbAfter->SetIsChecked(true);
}

void InsertPosWnd::OnOk(VirtMouseEvent*) {
    int at = nItems;
    if (rbStart->IsChecked()) {
        at = 0;
    } else if (rbAfter->IsChecked()) {
        at = ClampI(ParseInt(editPage->GetTextTemp()), 0, nItems);
    }
    *atOut = at;
    ScheduleDelete();
}

void InsertPosWnd::OnCancel(VirtMouseEvent*) {
    ScheduleDelete();
}

// afterPage: 1-based, 0 when nothing is selected (then "At the end" is picked)
bool InsertPosWnd::Create(HWND owner, Str what, int n, int afterPage) {
    nItems = n;
    closeOnEsc = true;
    onClose = MkFunc1Void(OnInsertPosClose);
    colTxt = ThemeWindowTextColor();
    colBg = ThemeWindowControlBackgroundColor();
    PlatformFont* fontQuery = DlgUiFont(kToolDlgQueryFontPx);
    PlatformFont* fontText = DlgUiFont(kToolDlgTextFontPx);
    PlatformFont* fontMeta = DlgUiFont(kToolDlgMetaFontPx);
    SetFont(fontText);
    bool isRtl = IsUIRtl();

    CreateCustomArgs cargs;
    cargs.owner = owner;
    cargs.title = Tr("Add PDF");
    cargs.font = fontText;
    cargs.style = WS_POPUPWINDOW | WS_CAPTION;
    cargs.visible = false;
    cargs.isRtl = isRtl;
    cargs.bgColor = colBg;
    CreateCustom(cargs);
    if (!hwnd) {
        return false;
    }
    SetColors(colTxt, colBg);

    auto* vbox = new VBox();
    vbox->alignCross = CrossAxisAlign::Stretch;

    // what is added, in the larger font
    VirtText* header =
        NewVirtText({.s = fmt(Tr("Insert '%s':").s, what), .font = fontQuery, .isRtl = isRtl, .ellipsis = true});
    int headerPad = std::max(0, (DpiScale(kToolDlgLineDy) - PlatformFontLineHeight(fontQuery)) / 2);
    vbox->AddChild(new Padding(header, Insets{headerPad, DpiScale(kToolDlgPadDx), headerPad, DpiScale(kToolDlgPadDx)}));
    vbox->AddChild(new VirtLine());

    // the choices, a row each
    auto* choices = new VBox();
    choices->alignCross = CrossAxisAlign::Stretch;
    int rowDy = DpiScale(kToolDlgRowDy);
    auto addRow = [&](ILayout* l) {
        auto* row = new HBox();
        row->alignCross = CrossAxisAlign::CrossCenter;
        row->rtl = isRtl;
        row->gap = DpiScale(kToolDlgGapDx);
        row->AddChild(new Spacer(0, rowDy));
        row->AddChild(l);
        choices->AddChild(row);
        return row;
    };
    bool hasPage = afterPage > 0;
    rbEnd = NewRadio(Tr("At the &end"), !hasPage, true);
    addRow(rbEnd);
    rbStart = NewRadio(Tr("At the &beginning"), false, false);
    addRow(rbStart);
    rbAfter = NewRadio(Tr("&After page"), hasPage, false);
    HBox* rowAfter = addRow(rbAfter);

    // the page's field, then the count, muted
    Edit::CreateArgs eargs;
    eargs.parent = hwnd;
    eargs.font = fontText;
    eargs.ctrlSurface = CtrlSurface::Dialog;
    eargs.numbersOnly = true;
    eargs.selectAllOnFocus = true;
    eargs.isRtl = isRtl;
    eargs.text = fmt("%d", hasPage ? afterPage : nItems);
    eargs.idealWidthChars = kInsertPageChars;
    editPage = new Edit();
    editPage->Create(eargs);
    // set after Create(), which reports the initial text as a change
    editPage->onTextChanged = MkMethod0<InsertPosWnd, &InsertPosWnd::OnPageEdited>(this);
    // the radio pads its own text on the right
    rowAfter->gap = 0;
    rowAfter->AddChild(editPage);
    rowAfter->AddChild(new Spacer(DpiScale(kToolDlgGapDx), 0));
    rowAfter->AddChild(
        NewVirtText({.s = fmt(Tr("(of %d)").s, nItems), .font = fontMeta, .role = TextRole::Muted, .isRtl = isRtl}));
    vbox->AddChild(new Padding(choices, DpiScaledInsets(kToolDlgFilesPadDy, kToolDlgPadDx)));

    // Cancel and the one filled Add, on the right
    auto* footer = new HBox();
    footer->alignCross = CrossAxisAlign::CrossCenter;
    footer->rtl = isRtl;
    footer->gap = DpiScale(kToolDlgGapDx);
    footer->AddChild(new Spacer(0, 0), 1);
    auto* btnCancel = NewDlgButton(hwnd, Tr("Cancel"), fontText, CtrlButton::Secondary);
    btnCancel->onClick = MkMethod1<InsertPosWnd, VirtMouseEvent*, &InsertPosWnd::OnCancel>(this);
    footer->AddChild(btnCancel);
    auto* btnOk = NewDlgButton(hwnd, Tr("Add"), fontText, CtrlButton::Primary);
    btnOk->onClick = MkMethod1<InsertPosWnd, VirtMouseEvent*, &InsertPosWnd::OnOk>(this);
    footer->AddChild(btnOk);
    vbox->AddChild(new Padding(footer, DpiScaledInsets(kToolDlgFootPadDy, kToolDlgPadDx)));
    layout = vbox;

    SizeToLayout(this, layout, DpiScale(kInsertDlgDx), 0, owner);
    UpdateTheme();
    SetIsVisible(true);
    if (hasPage) {
        EditSelectAll(editPage);
        EditSetFocus(editPage);
    } else {
        HwndSetFocus(rbEnd->hwnd);
    }
    return true;
}

// Asks where to insert the pages of paths: at the end, the beginning or after a
// page, which starts as the last selected one. -1 when cancelled
static int AskInsertPosition(MergePdfWnd* w, const StrVec& paths) {
    int n = len(w->grid->items);
    int selected = w->grid->InsertPosition();
    int afterPage = w->grid->SelectedCount() > 0 ? selected : 0;
    Str what = path::GetBaseNameTemp(paths[0]);
    if (len(paths) > 1) {
        what = fmt(Tr("%d files").s, len(paths));
    }
    int at = -1;
    auto* dlg = new InsertPosWnd();
    dlg->atOut = &at;
    if (!dlg->Create(w->hwnd, what, n, afterPage)) {
        delete dlg;
        return -1;
    }
    RunModalWindow(dlg->hwnd, w->hwnd);
    return at;
}

void MergePdfWnd::OnAdd(VirtMouseEvent*) {
    // a multi-select buffer: the folder, then the file names, then an empty string
    constexpr int kBufSize = 64 * 1024;
    Vec<WCHAR> buf;
    VecAppendBlanks(buf, kBufSize);
    OPENFILENAME ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFile = buf.els;
    ofn.nMaxFile = kBufSize;
    ofn.lpstrFilter = L"PDF documents\0*.pdf\0";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_ALLOWMULTISELECT | OFN_EXPLORER;
    if (!GetOpenFileNameW(&ofn) || tornDown) {
        return;
    }
    StrVec paths;
    WCHAR* first = buf.els;
    WCHAR* name = first + wcslen(first) + 1;
    if (*name == 0) {
        // one file: the buffer is its full path
        paths.Append(ToUtf8Temp(first));
    }
    for (; *name; name += wcslen(name) + 1) {
        paths.Append(path::JoinTemp(ToUtf8Temp(first), ToUtf8Temp(name)));
    }
    int at = AskInsertPosition(this, paths);
    if (at < 0 || tornDown) {
        return;
    }
    for (Str path : paths) {
        int n = len(grid->items);
        AddPdf(path, at);
        at += len(grid->items) - n;
    }
    SetFocusTo(grid);
}

// Ctrl+V: the pages last copied or cut, else PDF files copied in a file
// manager; after the last selected page
void MergePdfWnd::Paste() {
    int at = grid->InsertPosition();
    if (grid->HasClipPages()) {
        grid->PastePages(at);
        return;
    }
    StrVec paths;
    PdfPathsFromClipboard(hwnd, paths);
    for (Str path : paths) {
        int n = len(grid->items);
        AddPdf(path, at);
        at += len(grid->items) - n;
    }
}

void MergePdfWnd::OnRemove(VirtMouseEvent*) {
    grid->SetRemoved(true);
}

void MergePdfWnd::OnRestore(VirtMouseEvent*) {
    grid->SetRemoved(false);
}

#if IS_DEBUG
static void CancelMergeCopy(file::CopyProgress* progress) {
    progress->cancel = progress->bytesCopied > 0;
}
#endif

// Stage and publish separately so a failed save preserves every source.
PdfMergeResult MergePdfWnd::SaveTo(Str destPath) {
    Vec<PdfMergePage> pages;
    for (MergeItem& it : grid->items) {
        if (!it.removed) {
            VecAppend(pages, PdfMergePage{VecFind(sources->all, it.src), it.pageNo, it.rotation});
        }
    }
    if (len(pages) == 0) {
        return PdfMergeResult::Failed;
    }
    Vec<PdfMergeSource> srcs;
    for (MergeSource* src : sources->all) {
        VecAppend(srcs, PdfMergeSource{src->path, src->password});
    }
    // unsaved changes of the document (annotations) are merged from a copy
    TempStr srcCopy;
    defer {
        if (len(srcCopy) > 0) {
            file::Delete(srcCopy);
        }
    };
    EngineBase* docEngine = sources->all[0]->engine;
    if (EngineHasUnsavedAnnotations(docEngine)) {
        srcCopy = GetTempFilePathTemp(StrL("merge"));
        if (len(srcCopy) == 0 || !EngineMupdfSaveCopy(docEngine, srcCopy)) {
            return PdfMergeResult::Failed;
        }
        srcs[0].path = srcCopy;
    }
    TempStr tmpPath = GetTempFilePathTemp(StrL("merge"));
    auto result = len(tmpPath) > 0 ? EngineMupdfMergePdfs(srcs, pages, tmpPath) : PdfMergeResult::Failed;
    if (result == PdfMergeResult::Saved) {
#if IS_DEBUG
        WCHAR failure[2]{};
        auto previous = file::gFileCopyProgressCb;
        defer {
            file::gFileCopyProgressCb = previous;
        };
        if (gForTesting && GetEnvironmentVariableW(L"SOLOKPDF_TEST_SAVE_FAILURE", failure, dimofi(failure))) {
            file::gFileCopyProgressCb = MkFunc1Void<file::CopyProgress*>(CancelMergeCopy);
        }
#endif
        if (!file::OverwriteAtomicRetry(destPath, tmpPath, 1, 0)) {
            result = PdfMergeResult::Failed;
        } else if (WindowTab* tab = FindTabByFilePath(destPath)) {
            MarkSavedForAutoReload(tab);
        }
    }
    if (len(tmpPath) > 0) {
        file::Delete(tmpPath);
    }
    logf("MergePdfWnd::SaveTo: %d pages from %d files to '%s', ok: %d\n", len(pages), len(srcs), destPath,
         (int)(result == PdfMergeResult::Saved));
    return result;
}

// closes the dialog and shows the saved file: reloaded where it's open, else in a new tab
void MergePdfWnd::AfterSave(Str path) {
    MainWindow* w = IsMainWindowValidAndNotClosing(win) ? win : nullptr;
    TempStr savedPath = str::DupTemp(path);
    Close();
    WindowTab* tab = FindTabByFilePath(savedPath);
    if (tab) {
        SelectTabInWindow(tab);
        ReloadDocument(tab->win, false);
        return;
    }
    if (!w) {
        return;
    }
    LoadArgs args(savedPath, w);
    StartLoadDocument(&args);
}

void MergePdfWnd::SaveAndClose(Str destPath) {
    auto result = SaveTo(destPath);
    if (result == PdfMergeResult::Saved) {
        AfterSave(destPath);
        return;
    }
    Str msg = result == PdfMergeResult::NeedsEncryptedBase
                  ? Tr("This merge includes pages from an encrypted PDF. Use Encrypt PDF on the starting document, "
                       "then restart the merge from the encrypted copy.")
                  : fmt(Tr("Couldn't save '%s'").s, destPath);
    MessageBoxWarning(hwnd, msg, Tr("Merge PDF"));
}

void MergePdfWnd::OnSave(VirtMouseEvent*) {
    SaveAndClose(docPath);
}

void MergePdfWnd::OnSaveAs(VirtMouseEvent*) {
    WCHAR dstFileName[MAX_PATH + 1]{};
    wstr::BufSet(WStr(dstFileName, MAX_PATH), ToWStrTemp(MakeUniqueFilePathTemp(docPath)));
    OPENFILENAME ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFile = dstFileName;
    ofn.nMaxFile = dimof(dstFileName);
    ofn.lpstrFilter = L"PDF documents\0*.pdf\0";
    ofn.lpstrDefExt = L"pdf";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    if (!(TakeTestSaveFileName(&ofn) || GetSaveFileNameW(&ofn)) || tornDown) {
        return;
    }
    SaveAndClose(ToUtf8Temp(dstFileName));
}

void MergePdfWnd::OnCancel(VirtMouseEvent*) {
    Close();
}

// Esc ends a drag rather than closing the dialog
void MergePdfWnd::OnKey(KeyEvent* ev) {
    if (ev->vkey == VK_ESCAPE && grid->press != MergePress::None) {
        grid->EndPress();
        ev->didHandle = true;
    }
}

void MergePdfWnd::OnTimer(WindowBase::TimerEvent* ev) {
    if (ev->timerId == kAutoScrollTimerId) {
        grid->AutoScrollStep();
    }
}

bool MergePdfWnd::Create(MainWindow* w, WindowTab* tab) {
    win = w;
    EngineBase* engine = tab->GetEngine();
    docPath = str::Dup(tab->filePath);
    sources = new MergeSources();
    engine->AddRef();
    AddSource(docPath, engine);

    closeOnEsc = true;
    onClose = MkFunc1Void(OnMergeWndClose);
    onDestroy = MkFunc1Void(OnMergeWndDestroy);
    onKeyDown = MkMethod1<MergePdfWnd, KeyEvent*, &MergePdfWnd::OnKey>(this);
    onTimer = MkMethod1<MergePdfWnd, WindowBase::TimerEvent*, &MergePdfWnd::OnTimer>(this);

    colTxt = ThemeWindowTextColor();
    colBg = ThemeWindowControlBackgroundColor();
    fontText = DlgUiFont(kToolDlgTextFontPx);
    fontMeta = DlgUiFont(kToolDlgMetaFontPx);
    // the page count and the legend are drawn with it
    VecAppend(layoutFonts, &fontMeta);
    SetFont(fontText);

    CreateCustomArgs cargs;
    cargs.title = fmt("%s - %s", Tr("Merge PDF"), path::GetBaseNameTemp(docPath));
    cargs.font = fontText;
    cargs.style = WS_OVERLAPPEDWINDOW;
    cargs.visible = false;
    cargs.isRtl = IsUIRtl();
    cargs.icon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(GetAppIconID()));
    cargs.bgColor = colBg;
    CreateCustom(cargs);
    if (!hwnd) {
        return false;
    }
    SetWindowLongPtrW(hwnd, GWLP_HWNDPARENT, (LONG_PTR)w->hwndFrame);
    SetColors(colTxt, colBg);

    grid = new MergeGrid(this, sources, fontMeta, GetDpi());
    sources->grid = grid;

    // the footer: the quiet page actions and the status on the left, Cancel,
    // Save and the one filled Save As... on the right
    auto* footer = new HBox();
    footer->alignCross = CrossAxisAlign::CrossCenter;
    footer->rtl = IsUIRtl();
    footer->gap = DpiScale(kToolDlgGapDx);
    btnAdd = NewDlgButton(hwnd, Tr("Add PDF..."), fontText, CtrlButton::Secondary);
    btnAdd->onClick = MkMethod1<MergePdfWnd, VirtMouseEvent*, &MergePdfWnd::OnAdd>(this);
    footer->AddChild(btnAdd);
    btnRemove = NewDlgButton(hwnd, Tr("Remove"), fontText, CtrlButton::Secondary);
    btnRemove->onClick = MkMethod1<MergePdfWnd, VirtMouseEvent*, &MergePdfWnd::OnRemove>(this);
    footer->AddChild(btnRemove);
    btnRestore = NewDlgButton(hwnd, Tr("Restore"), fontText, CtrlButton::Secondary);
    btnRestore->onClick = MkMethod1<MergePdfWnd, VirtMouseEvent*, &MergePdfWnd::OnRestore>(this);
    footer->AddChild(btnRestore);
    info = new VirtCustom();
    info->idealSize = {0, PlatformFontMeasureText(fontMeta, StrL("M")).dy};
    info->onPaint = MkFunc1(PaintMergeInfo, this);
    footer->AddChild(new Spacer(DpiScale(kToolDlgGapDx), 0));
    footer->AddChild(info, 1);
    btnCancel = NewDlgButton(hwnd, Tr("Cancel"), fontText, CtrlButton::Secondary);
    btnCancel->onClick = MkMethod1<MergePdfWnd, VirtMouseEvent*, &MergePdfWnd::OnCancel>(this);
    footer->AddChild(btnCancel);
    btnSave = NewDlgButton(hwnd, Tr("Save"), fontText, CtrlButton::Secondary);
    btnSave->onClick = MkMethod1<MergePdfWnd, VirtMouseEvent*, &MergePdfWnd::OnSave>(this);
    footer->AddChild(btnSave);
    btnSaveAs = NewDlgButton(hwnd, Tr("Save As..."), fontText, CtrlButton::Primary);
    btnSaveAs->onClick = MkMethod1<MergePdfWnd, VirtMouseEvent*, &MergePdfWnd::OnSaveAs>(this);
    footer->AddChild(btnSaveAs);

    legend = new MergeLegend();
    legend->wnd = this;

    // the pages take the window, edge to edge, then the legend and the footer
    auto* vbox = new VBox();
    vbox->alignCross = CrossAxisAlign::Stretch;
    vbox->AddChild(grid, 1);
    vbox->AddChild(new Padding(legend, DpiScaledInsets(0, kToolDlgPadDx)));
    vbox->AddChild(new Padding(footer, DpiScaledInsets(kToolDlgFootPadDy, kToolDlgPadDx)));
    layout = vbox;

    grid->InsertPages(sources->all[0], 0);
    grid->SelectOnly(ClampI(tab->ctrl->CurrentPageNo() - 1, 0, std::max(len(grid->items) - 1, 0)));

    // most of the work area of the document's monitor
    Rect work = GetWorkAreaRect(HwndWindowRect(w->hwndFrame), w->hwndFrame);
    int dx = std::min(work.dx, DpiScaleByDpi(GetDpi(), kDialogDx));
    int dy = work.dy * 85 / 100;
    SetWindowPos(hwnd, nullptr, 0, 0, dx, dy, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    DoLayout();
    HwndCenterDialog(hwnd, w->hwndFrame);
    HwndEnsureOnScreen(hwnd);
    UpdateTheme();
    UpdateUI();

    auto* dt = new MergeDropTarget(this);
    RegisterDragDrop(hwnd, dt);
    dt->Release(); // RegisterDragDrop AddRef'd it

    SetIsVisible(true);
    SetFocusTo(grid);
    grid->EnsureVisible(grid->focusIdx / grid->cols);
    grid->StartRendering();
    return true;
}

// the dialog handles its own keys: the owner frame's accelerators would take
// them (Ctrl+A selected the document's text, issue #6372)
bool IsHwndInMergePdfWindow(HWND hwnd) {
    HWND wnd = gMergeWnd ? gMergeWnd->hwnd : nullptr;
    return wnd && hwnd && (hwnd == wnd || IsChild(wnd, hwnd));
}

void ShowMergePdfDialog(MainWindow* win) {
    WindowTab* tab = win ? win->CurrentTab() : nullptr;
    if (!tab || !tab->IsDocLoaded() || len(tab->filePath) == 0 || !IsPdfDoc(tab)) {
        return;
    }
    if (gMergeWnd) {
        RaiseAppWindow(gMergeWnd->hwnd, WindowRaise::Top);
        return;
    }
    logf("ShowMergePdfDialog: '%s'\n", tab->filePath);
    auto* wnd = new MergePdfWnd();
    wnd->SetFont(GetDefaultGuiFont());
    if (!wnd->Create(win, tab)) {
        delete wnd;
        return;
    }
    gMergeWnd = wnd;
}

struct AskAndAddPdf {
    MergePdfWnd* wnd = nullptr;
    Str path; // owned
};

static void AskAndAddPdfNow(AskAndAddPdf* d) {
    if (gMergeWnd == d->wnd && !d->wnd->tornDown) {
        StrVec paths;
        paths.Append(d->path);
        int at = AskInsertPosition(d->wnd, paths);
        if (at >= 0 && gMergeWnd == d->wnd && !d->wnd->tornDown) {
            d->wnd->AddPdf(d->path, at);
        }
    }
    str::Free(d->path);
    delete d;
}

static void ReleaseCtrlKey() {
    BYTE keys[256];
    GetKeyboardState(keys);
    keys[VK_CONTROL] &= ~0x80;
    SetKeyboardState(keys);
}

// Drives the Merge PDF dialog and reports it. action: "open", "add" (arg: a
// PDF path, n: in front of that item, -1: where Add PDF... puts it), "askpos"
// (arg: a PDF path; asks where to add it, like Add PDF...), "move"
// (arg: 0-based items like "0,2", n: in front of that item), "remove" /
// "restore" (arg: items), "rotate" (arg: items, n: degrees), "copy" / "cut"
// (arg: items), "paste" (arg: items, the paste goes after the last), "save" /
// "saveas" (arg: the path), "save-ui" (arg: "save" or "saveas", runs the button
// handler), "ctrla" (presses Ctrl+A), "close" or "" (report
// only). Reports the items as src:page[@rotation] (r: removed, s: selected),
// the status text (info="...") and,
// for clicking, the dialog's hwnd and each visible thumbnail and its corner
// button in client coords. Used by tests/issue-6070.ts.
TempStr MergePdfResultTemp(Str action, Str arg, int n, int* exitCodeOut) {
    auto finish = [exitCodeOut](int code, TempStr s) -> TempStr {
        if (exitCodeOut) {
            *exitCodeOut = code;
        }
        return s;
    };
    if (str::Eq(action, StrL("open"))) {
        MainWindow* win = len(gWindows) > 0 ? gWindows[0] : nullptr;
        ShowMergePdfDialog(win);
    }
    MergePdfWnd* w = gMergeWnd;
    if (!w) {
        return finish(2, str::DupTemp(StrL("NOTREADY no-dialog")));
    }
    MergeGrid* grid = w->grid;
    auto selectItems = [&]() {
        StrVec parts;
        Split(&parts, arg, StrL(","), true);
        for (MergeItem& it : grid->items) {
            it.selected = false;
        }
        for (Str p : parts) {
            int idx = ParseInt(p);
            if (idx >= 0 && idx < len(grid->items)) {
                grid->items[idx].selected = true;
            }
        }
    };
    str::Builder out;
    if (str::Eq(action, StrL("add"))) {
        out.Append(fmt("added=%d ", (int)w->AddPdf(arg, n < 0 ? grid->InsertPosition() : n)));
    } else if (str::Eq(action, StrL("askpos"))) {
        // the question is modal: asked after this request has been answered
        auto* d = new AskAndAddPdf();
        d->wnd = w;
        d->path = str::Dup(arg);
        uitask::Post(MkFunc0<AskAndAddPdf>(AskAndAddPdfNow, d));
    } else if (str::Eq(action, StrL("move"))) {
        selectItems();
        grid->MoveSelected(n);
    } else if (str::Eq(action, StrL("remove")) || str::Eq(action, StrL("restore"))) {
        selectItems();
        grid->SetRemoved(str::Eq(action, StrL("remove")));
    } else if (str::Eq(action, StrL("rotate"))) {
        selectItems();
        grid->Rotate(n);
    } else if (str::Eq(action, StrL("copy"))) {
        selectItems();
        grid->CopySelected();
    } else if (str::Eq(action, StrL("cut"))) {
        selectItems();
        grid->CutSelected();
    } else if (str::Eq(action, StrL("paste"))) {
        selectItems();
        w->Paste();
    } else if (str::Eq(action, StrL("save")) || str::Eq(action, StrL("saveas"))) {
        Str path = str::Eq(action, StrL("save")) ? Str(w->docPath) : arg;
        bool ok = w->SaveTo(path) == PdfMergeResult::Saved;
        TempStr res = fmt("OK saved=%d", (int)ok);
        if (ok) {
            w->AfterSave(path);
        }
        return finish(0, res);
    } else if (str::Eq(action, StrL("save-ui"))) {
        if (str::Eq(arg, StrL("saveas"))) {
            w->OnSaveAs();
        } else {
            w->OnSave();
        }
        return finish(0, str::DupTemp(StrL("OK")));
    } else if (str::Eq(action, StrL("close"))) {
        w->Close();
        return finish(0, str::DupTemp(StrL("OK closed")));
    } else if (str::Eq(action, StrL("ctrla"))) {
        // Ctrl+A through the message loop (and its accelerators), Ctrl held
        // until the key has been processed
        BYTE keys[256];
        GetKeyboardState(keys);
        keys[VK_CONTROL] |= 0x80;
        SetKeyboardState(keys);
        PostMessageW(w->hwnd, WM_KEYDOWN, 'A', 1);
        PostMessageW(w->hwnd, WM_KEYUP, 'A', 0xC0000001);
        uitask::Post(MkFunc0Void(ReleaseCtrlKey));
    }
    out.Append(fmt("hwnd=%d focused=%d items=", (int)(intptr_t)w->hwnd, (int)grid->HasFlag(vwfFocused)));
    for (int i = 0; i < len(grid->items); i++) {
        MergeItem& it = grid->items[i];
        out.Append(fmt(i == 0 ? "%d:%d" : ",%d:%d", VecFind(w->sources->all, it.src), it.pageNo));
        if (it.rotation != 0) {
            out.Append(fmt("@%d", it.rotation));
        }
        if (it.removed) {
            out.AppendChar('r');
        }
        if (it.selected) {
            out.AppendChar('s');
        }
    }
    Point origin = grid->OriginInWindow();
    out.Append(fmt(" canSave=%d rects=", (int)w->btnSave->IsEnabled()));
    for (int i = grid->FirstVisibleIdx(); i <= grid->LastVisibleIdx(); i++) {
        Rect r = grid->CellRect(i);
        Rect b = grid->CornerBtnRect(i);
        if (r.y < 0 || r.y + r.dy > grid->bounds.dy) {
            continue;
        }
        out.Append(fmt("%d:%d,%d,%d,%d:%d,%d,%d,%d;", i, r.x + origin.x, r.y + origin.y, r.dx, r.dy, b.x + origin.x,
                       b.y + origin.y, b.dx, b.dy));
    }
    // the first page's rendered thumbnail, 0x0 until it is
    Pixmap* thumb = len(grid->items) > 0 ? grid->items[0].src->thumbs[ThumbIdx(grid->items[0])] : nullptr;
    bool rendered = thumb && thumb != kRenderFailed;
    out.Append(fmt(" thumb=%dx%d", rendered ? thumb->width : 0, rendered ? thumb->height : 0));
    out.Append(fmt(" info=\"%s\"", w->InfoTemp()));
    int nFiles = len(w->sources->all) > 1 ? len(w->sources->all) : 0;
    out.Append(fmt(" legend=%d/%d", w->LegendShownCount(), nFiles));
    return finish(0, fmt("OK %s", ToStrTemp(out)));
}
