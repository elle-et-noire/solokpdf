/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
   License: Simplified BSD (see COPYING.BSD) */

#include "base/Base.h"
#include "base/Win.h"
#include "gui/Dpi.h"
#include "gui/UIModels.h"
#include "gui/Layout.h"
#include "gui/win/WinGui.h"
#include "gui/PlatformFont.h"
#include "gui/Gfx.h"
#include "gui/GuiColors.h"
#include "gui/VirtHost.h"
#include "gui/win/ChromeCtrl.h"
#include "gui/win/VirtTreeState.h"
#include "gui/win/VirtTreeMetrics.h"
#include "OverlayScrollbar.h"
#include <uiautomation.h>
#include "TreeUia.h"
#include "VirtTree.h"

static constexpr u64 kTypeAheadTimeoutMs = 1000;
// a row's height over its text; SolokPDF spaces rows as Obsidian does (ADR-029)
#if defined(SOLOKPDF_PDFIUM)
static constexpr int kRowPadDip = 10;
#else
static constexpr int kRowPadDip = 6;
#endif
static constexpr int kCompactRowPadDip = 4;

struct VirtTree::Guard {
    VirtTree* tree;
    Guard* previous;
    u64 generation;
    u64 rowsGeneration;
    HWND window;
    explicit Guard(VirtTree* t)
        : tree(t),
          previous(t->guards),
          generation(t->state.generation),
          rowsGeneration(t->state.rowsGeneration),
          window(t->host ? t->host->native : nullptr) {
        t->guards = this;
    }
    ~Guard() {
        if (tree) tree->guards = previous;
    }
    bool SameWindow() const { return tree && tree->host && tree->host->native == window; }
    bool SameModel() const { return SameWindow() && tree->state.generation == generation; }
    bool SameRows() const { return SameModel() && tree->state.rowsGeneration == rowsGeneration; }
};

VirtTree::~VirtTree() {
    for (Guard* guard = guards; guard; guard = guard->previous) guard->tree = nullptr;
    str::Free(name);
    FreeAccess();
    str::Free(emptyText);
    OverlayScrollbarDestroy(barX);
    OverlayScrollbarDestroy(barY);
    if (host) host->Dispose();
}

bool VirtTree::Create(HWND parent, WStr className, TreeModel* model, PlatformFont* initialFont, int bottomPaddingDip,
                      TreeDirection direction) {
    VirtHost::CreateArgs args;
    args.parent = parent;
    args.className = className;
    host = VirtHost::Create(args);
    if (!host) return false;
    font = initialFont;
    bottomPad = DpiScaleByDpi(DpiGetForHwnd(parent), bottomPaddingDip);
    rowPadDip = kRowPadDip;
    state.SetModel(model);
    hotItem = TreeModel::kNullItem;
    if (!Measure()) return false;
    uiaData.hwnd = host->native;
    uiaData.state = &state;
    uiaData.scrollX = &scrollX;
    uiaData.scrollY = &scrollY;
    uiaData.bottomPad = &bottomPad;
    uiaData.emptyText = &emptyText;
    uiaData.onScroll = MkMethod0<VirtTree, &VirtTree::RefreshScroll>(this);
    uiaData.onSelect = MkMethod1<VirtTree, VirtTreeSelectEvent*, &VirtTree::Select>(this);
    uiaData.onExpand = MkMethod1<VirtTree, VirtTreeExpandEvent*, &VirtTree::Expand>(this);
    host->onPaint = MkMethod1<VirtTree, VirtHostPaintEvent*, &VirtTree::Paint>(this);
    host->onNativeMsg = MkMethod1<VirtTree, VirtHostNativeMsg*, &VirtTree::Message>(this);
    SetMode(VirtTreeBarMode::Windows);
    SetWindowTextW(host->native, CWStrTemp(ToWStrTemp(name)));
    rtl = direction == TreeDirection::RightToLeft;
    HwndSetRtl(host->native, rtl);
    return true;
}

HWND VirtTree::Hwnd() const {
    return host ? host->native : nullptr;
}

Rect VirtTree::ClientRect() const {
    return host->ClientRect();
}

PlatformFont* VirtTree::GetFont() const {
    return font;
}

int VirtTree::ItemHeight() const {
    return state.rowDy;
}

VirtTreeBarMode VirtTree::GetMode() const {
    return mode;
}

TreeDirection VirtTree::GetDirection() const {
    return rtl ? TreeDirection::RightToLeft : TreeDirection::LeftToRight;
}

void VirtTree::SetColors(Color text, Color bg) {
    textColor = text;
    bgColor = bg;
    if (Hwnd()) host->Invalidate();
    OverlayScrollbarRepaint(barX);
    OverlayScrollbarRepaint(barY);
}

Color VirtTree::PaintedBg() const {
    return IsSpecialColor(bgColor) ? GetSysColor(COLOR_WINDOW) : bgColor;
}

void VirtTree::GetBarSurface(Color* col) {
    *col = PaintedBg();
}

void VirtTree::SetDirection(TreeDirection direction) {
    Guard guard(this);
    rtl = direction == TreeDirection::RightToLeft;
    HwndSetRtl(host->native, rtl);
    if (guard.SameWindow()) SetMode(mode);
}

void VirtTree::SetAccessibleName(Str value) {
    if (str::Eq(name, value)) return;
    Guard guard(this);
    HWND window = Hwnd();
    BSTR before = window ? VirtTreeName(window) : nullptr;
    str::ReplaceWithCopy(&name, value);
    if (window) SetWindowTextW(window, CWStrTemp(ToWStrTemp(name)));
    if (!guard.SameWindow()) {
        SysFreeString(before);
        return;
    }
    BSTR after = window ? VirtTreeName(window) : nullptr;
    VirtTreeUiaTextChanged(uia, UIA_NamePropertyId, before, after);
    if (guard.SameWindow() && window) NotifyWinEvent(EVENT_OBJECT_NAMECHANGE, window, OBJID_CLIENT, CHILDID_SELF);
    SysFreeString(before);
    SysFreeString(after);
}

void VirtTree::SetEmptyText(Str text) {
    if (str::Eq(emptyText, text)) {
        return;
    }
    bool announce = uia && UiaClientsAreListening();
    WStr previous = announce ? ToWStrTemp(emptyText) : WStr{};
    BSTR before = announce ? SysAllocStringLen(previous.s, len(previous)) : nullptr;
    str::ReplaceWithCopy(&emptyText, text);
    if (host) {
        host->Invalidate();
    }
    if (announce) {
        WStr current = ToWStrTemp(emptyText);
        BSTR after = SysAllocStringLen(current.s, len(current));
        VirtTreeUiaTextChanged(uia, UIA_ItemStatusPropertyId, before, after);
        SysFreeString(after);
        SysFreeString(before);
    }
}

void VirtTree::SetModel(TreeModel* model) {
    state.SetModel(model);
    scrollX.SetPos(0);
    scrollY.SetPos(0);
    hotItem = TreeModel::kNullItem;
    if (!Measure()) return;
    VecReset(search);
    if (!UpdateBars()) return;
    host->Invalidate();
    VirtTreeUiaReset(uia);
    NotifyWinEvent(EVENT_OBJECT_REORDER, host->native, OBJID_CLIENT, CHILDID_SELF);
}

void VirtTree::SetBounds(Rect bounds) {
    host->SetBounds(bounds);
    UpdateBars();
}

void VirtTree::SetFont(PlatformFont* newFont, int dpi, int bottomPaddingDip, TreeDensity density) {
    font = newFont;
    if (dpi <= 0) dpi = DpiGetForHwnd(host->native);
    bottomPad = DpiScaleByDpi(dpi, bottomPaddingDip);
    rowPadDip = density == TreeDensity::Compact ? kCompactRowPadDip : kRowPadDip;
    Remeasure(dpi);
}

void VirtTree::SetWrapText(bool wrap) {
    wrapText = wrap;
    Remeasure();
}

void VirtTree::Remeasure(int dpi) {
    if (!Measure(dpi)) return;
    if (!UpdateBars()) return;
    host->Invalidate();
}

bool VirtTree::UpdateScrollbars() {
    return UpdateBars();
}

void VirtTree::Repaint() {
    host->Repaint();
}

bool VirtTree::GetItemRect(TreeItem item, VirtTreeRect part, Rect& rect) {
    int row = state.FindRow(item);
    if (row < 0 || !host || state.rowDy <= 0) return false;
    int node = state.rows[row];
    Rect client = host->ClientRect();
    i64 y = state.RowTop(row) - scrollY.pos;
    if (y < INT_MIN || y > INT_MAX) return false;
    rect = {0, (int)y, client.dx, state.RowHeight(row)};
    if (part == VirtTreeRect::Text) {
        int width = TextWidth(node, scrollX.viewport);
        i64 x = ((i64)state.nodes[node].depth + 1) * state.rowDy - scrollX.pos;
        if (rtl) x = (i64)client.dx - x - width;
        if (x < INT_MIN || x > INT_MAX) return false;
        rect.x = (int)x;
        rect.dx = width;
    }
    return true;
}

TreeItem VirtTree::GetItemAt(Point point) {
    Rect client = host->ClientRect();
    if (!client.Contains(point)) return TreeModel::kNullItem;
    int row = state.RowAt((i64)point.y + scrollY.pos);
    return row >= 0 ? state.nodes[state.rows[row]].item : TreeModel::kNullItem;
}

TreeItem VirtTree::FirstVisible() {
    int row = state.RowAt(scrollY.pos);
    return row >= 0 ? state.nodes[state.rows[row]].item : TreeModel::kNullItem;
}

TreeItemExpansion VirtTree::GetExpansion(TreeItem item) const {
    int node = state.FindNode(item);
    if (node < 0) return TreeItemExpansion::Unavailable;
    return state.nodes[node].expanded ? TreeItemExpansion::Expanded : TreeItemExpansion::Collapsed;
}

TreeItem VirtTree::GetSelection() const {
    return state.selected;
}

TreeItem VirtTree::FirstItem() const {
    return len(state.nodes) ? state.nodes[0].item : TreeModel::kNullItem;
}

VirtTreeRef VirtTree::MakeRef(TreeItem item) const {
    return state.MakeRef(item);
}

bool VirtTree::IsCurrent(VirtTreeRef ref) const {
    return ref.generation == state.generation;
}

bool VirtTree::IsValid(VirtTreeRef ref) const {
    return state.FindRef(ref) >= 0;
}

TreeItem VirtTree::NextVisible(TreeItem item) {
    int row = state.FindRow(item) + 1;
    return row > 0 && row < len(state.rows) ? state.nodes[state.rows[row]].item : TreeModel::kNullItem;
}

bool VirtTree::EnsureVisible(TreeItem item) {
    Guard guard(this);
    u64 generation = state.generation;
    HWND window = host->native;
    int node = state.FindNode(item);
    if (node < 0) return false;
    Vec<int> expanded;
    for (int parent = state.nodes[node].parent; parent >= 0; parent = state.nodes[parent].parent) {
        if (!state.nodes[parent].expanded) {
            state.nodes[parent].expanded = true;
            VecAppend(expanded, parent);
        }
    }
    if (len(expanded)) {
        state.RebuildRows();
        if (!MeasureRows()) return false;
        Guard update(this);
        if (!UpdateBars() || !update.SameRows()) return false;
        for (int parent : expanded) {
            NotifyWinEvent(EVENT_OBJECT_STATECHANGE, host->native, OBJID_CLIENT, parent + 1);
            if (!update.SameRows()) return false;
            VirtTreeUiaExpanded(uia, state.nodes[parent].item, VirtTreeExpansion::Expand);
            if (!update.SameRows()) return false;
        }
        NotifyWinEvent(EVENT_OBJECT_REORDER, host->native, OBJID_CLIENT, CHILDID_SELF);
        if (!update.SameRows()) return false;
    }
    int row = state.FindRow(item);
    if (row < 0) return false;
    i64 top = state.RowTop(row);
    int start = (int)std::min(top, (i64)INT_MAX);
    int end = state.RowEnd(row, bottomPad, scrollY.viewport);
    bool scrolled = scrollY.EnsureVisible(start, end);
    if (len(expanded) || scrolled) {
        u64 rowsGeneration = state.rowsGeneration;
        if (!UpdateBars() || !guard.tree || state.generation != generation || state.rowsGeneration != rowsGeneration ||
            host->native != window)
            return false;
        host->Invalidate();
    }
    return true;
}

bool VirtTree::SelectItem(TreeItem item) {
    if (item && !EnsureVisible(item)) return false;
    VirtTreeSelectEvent ev{item, false, VirtTreeSelectReason::Programmatic};
    Select(&ev);
    return true;
}

void VirtTree::ExpandItem(TreeItem item, VirtTreeExpansion expansion, VirtTreeSelectReason reason) {
    VirtTreeExpandEvent ev{item, expansion, reason};
    Expand(&ev);
}

void VirtTree::FreeAccess() {
    FreeVirtTreeUia(uia);
    uia = nullptr;
    FreeVirtTreeMsaa(msaa);
    msaa = nullptr;
}

void VirtTree::Select(VirtTreeSelectEvent* ev) {
    int node = state.FindNode(ev->item);
    if (ev->item && node < 0) return;
    TreeItem old = state.selected;
    bool changed = state.selected != ev->item;
    bool hadFocus = ::GetFocus() == host->native;
    state.selected = ev->item;
    if (ev->focus) ::SetFocus(host->native);
    if (changed) {
        if (ev->item) {
            NotifyWinEvent(EVENT_OBJECT_SELECTION, host->native, OBJID_CLIENT, node + 1);
            VirtTreeUiaSelected(uia, ev->item);
        } else {
            NotifyWinEvent(EVENT_OBJECT_SELECTIONWITHIN, host->native, OBJID_CLIENT, CHILDID_SELF);
            VirtTreeUiaRemoved(uia, old);
        }
    }
    if (hadFocus && (ev->focus || changed) && ::GetFocus() == host->native) {
        NotifyWinEvent(EVENT_OBJECT_FOCUS, host->native, OBJID_CLIENT, ev->item ? node + 1 : CHILDID_SELF);
        if (ev->item)
            VirtTreeUiaFocused(uia, ev->item);
        else
            VirtTreeUiaFocusRoot(uia);
    }
    host->Invalidate();
    if (changed && onSelectionChanged.IsValid()) {
        VirtTreeSelectionChanged event{old, ev->item, ev->reason};
        auto notify = onSelectionChanged;
        notify.Call(&event);
    }
}

void VirtTree::Expand(VirtTreeExpandEvent* ev) {
    TreeItem before = state.selected;
    int node = state.FindNode(ev->item);
    if (node < 0 || !state.SetExpanded(ev->item, ev->expansion)) return;
    if (!MeasureRows() || !UpdateBars()) return;
    Guard guard(this);
    host->Invalidate();
    NotifyWinEvent(EVENT_OBJECT_STATECHANGE, host->native, OBJID_CLIENT, node + 1);
    if (!guard.SameRows()) return;
    NotifyWinEvent(EVENT_OBJECT_REORDER, host->native, OBJID_CLIENT, CHILDID_SELF);
    if (!guard.SameRows()) return;
    VirtTreeUiaExpanded(uia, ev->item, ev->expansion);
    if (!guard.SameRows()) return;
    if (state.selected != before) {
        NotifyWinEvent(EVENT_OBJECT_SELECTION, host->native, OBJID_CLIENT, node + 1);
        if (!guard.SameRows()) return;
        VirtTreeUiaSelected(uia, state.selected);
        if (!guard.SameRows()) return;
        if (::GetFocus() == host->native) {
            NotifyWinEvent(EVENT_OBJECT_FOCUS, host->native, OBJID_CLIENT, node + 1);
            if (!guard.SameRows()) return;
            VirtTreeUiaFocused(uia, state.selected);
            if (!guard.SameRows()) return;
        }
        if (onSelectionChanged.IsValid()) {
            VirtTreeSelectionChanged event{before, state.selected, ev->reason};
            auto notify = onSelectionChanged;
            notify.Call(&event);
        }
    }
}

// Keep the collapse phase separate to preserve selection and notification order.
void VirtTree::ExpandToLevel(int level) {
    if (level < 1) return;
    Guard guard(this);
    ExpandRange(0, len(state.nodes), VirtTreeExpansion::Collapse);
    if (!guard.SameModel()) return;
    state.ExpandLevels(level);
    if (!MeasureRows() || !UpdateBars()) return;
    host->Invalidate();
    VirtTreeUiaReset(uia);
    NotifyWinEvent(EVENT_OBJECT_REORDER, host->native, OBJID_CLIENT, CHILDID_SELF);
}

void VirtTree::CollapseSiblings(TreeItem item) {
    Guard guard(this);
    int node = state.FindNode(item ? item : state.selected);
    int parent = node >= 0 ? state.nodes[node].parent : -1;
    int first = parent >= 0 ? parent + 1 : 0;
    int end = parent >= 0 ? state.nodes[parent].end : len(state.nodes);
    for (int i = first; i < end; i = state.nodes[i].end) {
        VirtTreeExpandEvent ev{state.nodes[i].item, VirtTreeExpansion::Collapse};
        Expand(&ev);
        if (!guard.SameModel()) return;
    }
}

void VirtTree::ExpandAll() {
    ExpandRange(0, len(state.nodes), VirtTreeExpansion::Expand);
}

void VirtTree::ExpandBranch(TreeItem item, VirtTreeExpansion expansion, VirtTreeSelectReason reason) {
    int node = state.FindNode(item);
    if (node < 0) return;
    ExpandRange(node, state.nodes[node].end, expansion, reason);
}

void VirtTree::ExpandRange(int first, int end, VirtTreeExpansion expansion, VirtTreeSelectReason reason) {
    if (first < 0 || first >= len(state.nodes) || first >= end) return;
    bool expanded = expansion == VirtTreeExpansion::Expand;
    Vec<int> changed;
    for (int i = first; i < end && i < len(state.nodes); i++) {
        if (state.nodes[i].childCount && state.nodes[i].expanded != expanded) VecAppend(changed, i);
    }
    TreeItem previous = state.selected;
    if (!state.SetRange(first, end, expansion)) return;
    if (!MeasureRows() || !UpdateBars()) return;
    Guard guard(this);
    host->Invalidate();
    for (int node : changed) {
        NotifyWinEvent(EVENT_OBJECT_STATECHANGE, host->native, OBJID_CLIENT, node + 1);
        if (!guard.SameRows()) return;
        VirtTreeUiaExpanded(uia, state.nodes[node].item, expansion);
        if (!guard.SameRows()) return;
    }
    VirtTreeUiaReset(uia);
    if (!guard.SameRows()) return;
    NotifyWinEvent(EVENT_OBJECT_REORDER, host->native, OBJID_CLIENT, CHILDID_SELF);
    if (!guard.SameRows()) return;
    if (previous != state.selected) {
        int selected = state.FindNode(state.selected);
        NotifyWinEvent(EVENT_OBJECT_SELECTION, host->native, OBJID_CLIENT, selected + 1);
        if (!guard.SameRows()) return;
        VirtTreeUiaSelected(uia, state.selected);
        if (!guard.SameRows()) return;
        if (::GetFocus() == host->native) {
            NotifyWinEvent(EVENT_OBJECT_FOCUS, host->native, OBJID_CLIENT, selected + 1);
            if (!guard.SameRows()) return;
            VirtTreeUiaFocused(uia, state.selected);
            if (!guard.SameRows()) return;
        }
        if (onSelectionChanged.IsValid()) {
            VirtTreeSelectionChanged event{previous, state.selected, reason};
            auto notify = onSelectionChanged;
            notify.Call(&event);
        }
    }
}

void VirtTree::RefreshScroll() {
    if (!UpdateBars()) return;
    host->Invalidate();
}

static bool IsTextBoundary(Str text, int offset) {
    return offset == 0 || offset == len(text) || ((u8)text.s[offset] & 0xc0) != 0x80;
}

Str VirtTree::Label(int node) const {
    return node < len(metrics.labels) ? metrics.labels[node] : Str{};
}

// Collapsed branches are measured when expanded (MeasureRows): a large outline opens and
// changes font without measuring every node.
bool VirtTree::Measure(int dpi) {
    ++measureGeneration;
    DpiScope scope(host->native);
    if (dpi <= 0) dpi = DpiGetForHwnd(host->native);
    measureDpi = dpi;
    state.rowDy = PlatformFontMeasureText(font, StrL("Ag")).dy + DpiScaleByDpi(dpi, rowPadDip);
    VecReset(state.rowOffsets);
    metrics.Reset(len(state.nodes));
    return MeasureRows();
}

// Measures rows not measured yet and updates the horizontal extent, which covers every row.
// False when a font query replaced the model, rows or measurements.
bool VirtTree::MeasureRows() {
    Guard guard(this);
    u64 measure = measureGeneration;
    DpiScope scope(host->native);
    for (int row = 0; row < len(state.rows); row++) {
        int node = state.rows[row];
        if (metrics.measured[node]) continue;
        AutoArenaSavepoint temp;
        VirtTreeFontQuery query{state.nodes[node].item, font, measureDpi};
        auto notify = onGetFont;
        notify.Call(&query);
        if (!guard.SameRows() || measureGeneration != measure) {
            return false;
        }
        if (!query.font) query.font = font;
        if (query.trailingLabel) {
            int width = MeasureLabel(query.font, query.trailingLabel).dx;
            metrics.SetLabel(node, query.trailingLabel, width);
        }
        Str text = state.model->Text(query.item);
        bool hasBold = query.boldFont && query.boldStart >= 0 && query.boldLength > 0 && query.boldStart < len(text) &&
                       query.boldLength <= len(text) - query.boldStart && IsTextBoundary(text, query.boldStart) &&
                       IsTextBoundary(text, query.boldStart + query.boldLength);
        int start = hasBold ? query.boldStart : 0;
        int boldLength = hasBold ? query.boldLength : 0;
        int width = MeasureLabel(query.font, text).dx;
        bool useLayout = false;
        if (hasBold) {
            Size layoutSize = D2DMeasureBoldText(query.font, text, start, boldLength);
            if (!layoutSize.IsEmpty()) {
                width = std::max(width, layoutSize.dx);
                useLayout = true;
            }
        }
        metrics.fonts[node] = query.font;
        metrics.boldStarts[node] = start;
        metrics.boldLengths[node] = boldLength;
        metrics.layoutBold[node] = (u8)useLayout;
        metrics.widths[node] = width;
        metrics.measured[node] = 1;
    }
    metrics.UpdateExtent(state, state.rowDy);
    contentDx = metrics.extent;
    wrapWidth = -1;
    return true;
}

// A wrapped title runs from its indent to TitleGap() before the label column.
// It never gets more than that, so a word too long for it is broken, not clipped
int VirtTree::TextWidth(int node, int viewport) const {
    if (!wrapText) return metrics.widths[node];
    i64 indent = ((i64)state.nodes[node].depth + 1) * state.rowDy;
    i64 room = (i64)viewport - indent - LabelColumn(viewport) - TitleGap();
    return (int)std::max(room, (i64)1);
}

int VirtTree::TitleGap() const {
    return DpiScaleByDpi(measureDpi, kCtrlGapDip);
}

int VirtTree::LabelColumn(int viewport) const {
    if (!metrics.labelWidth) return 0;
    return (int)std::min((i64)metrics.labelWidth + LabelPad(), (i64)viewport / 3);
}

int VirtTree::LabelPad() const {
    return state.rowDy / 4;
}

void VirtTree::LayoutRows(int viewport) {
    int column = LabelColumn(viewport);
    if (!wrapText) {
        contentDx = (int)std::min((i64)metrics.extent + column, (i64)INT_MAX);
        return;
    }
    if (wrapWidth == viewport) return;
    if (!VecResize(state.rowOffsets, len(state.rows) + 1)) return;
    wrapWidth = viewport;
    state.rowOffsets[0] = 0;
    contentDx = 0;
    int padding = DpiScaleByDpi(measureDpi, rowPadDip);
    // The drawing backend's line can be taller than gdi's, which rowDy is made
    // of: a one-line title keeps the row height every row has, more lines add
    // the backend's lines. Paint lets the last line into the bottom padding.
    PlatformFont* lineFont = nullptr;
    int lineSlack = 0;
    for (int row = 0; row < len(state.rows); ++row) {
        AutoArenaSavepoint temp;
        int node = state.rows[row];
        int width = TextWidth(node, viewport);
        Str text = state.model->Text(state.nodes[node].item);
        PlatformFont* nodeFont = metrics.fonts[node];
        if (nodeFont != lineFont) {
            lineFont = nodeFont;
            constexpr int kOneLineDx = 1 << 20;
            int backendDy = MeasureWrappedTextHeight(nodeFont, StrL("Ag"), kOneLineDx);
            int slack = backendDy - PlatformFontMeasureText(nodeFont, StrL("Ag")).dy;
            lineSlack = limitValue(slack, 0, padding / 2);
        }
        int height = MeasureWrappedTextHeight(nodeFont, text, width);
        int rowHeight = std::max(state.rowDy, height + padding - lineSlack);
        state.rowOffsets[row + 1] = state.RowTop(row) + rowHeight;
        i64 indent = ((i64)state.nodes[node].depth + 1) * state.rowDy;
        i64 extent = indent + std::min(width, metrics.widths[node]) + TitleGap() + column;
        contentDx = std::max(contentDx, (int)std::min(extent, (i64)INT_MAX));
    }
}

bool VirtTree::UpdateBars() {
    if (!host || !host->native) {
        return false;
    }
    Guard guard(this);
    HWND window = host->native;
    u64 generation = state.generation;
    u64 rowsGeneration = state.rowsGeneration;
    u64 bars = barsGeneration;
    auto valid = [&] {
        return guard.tree && state.generation == generation && state.rowsGeneration == rowsGeneration &&
               barsGeneration == bars && host->native == window;
    };
    for (int pass = 0; pass < 3; pass++) {
        Rect rc = host->ClientRect();
        const bool reserveOverlay = mode == VirtTreeBarMode::Overlay && barX && barY;
        int overlayWidth = reserveOverlay ? OverlayScrollbarThickness(barY) : 0;
        bool reuseWrapWidth = wrapWidth == rc.dx - overlayWidth && wrapClientHeight == rc.dy;
        LayoutRows(reuseWrapWidth ? wrapWidth : rc.dx);
        i64 height = state.RowTop(len(state.rows));
        if (height > 0) height += bottomPad;
        Size viewport{rc.dx, rc.dy};
        if (reserveOverlay) {
            int heightBar = OverlayScrollbarThickness(barX);
            bool horizontal = contentDx > rc.dx;
            bool vertical = height > rc.dy;
            // One permanent bar can make the other necessary.
            if (vertical) horizontal = horizontal || contentDx > std::max(0, rc.dx - overlayWidth);
            if (horizontal) vertical = vertical || height > std::max(0, rc.dy - heightBar);
            viewport.dx = std::max(0, rc.dx - (vertical ? overlayWidth : 0));
            if (viewport.dx != wrapWidth && wrapText) {
                LayoutRows(viewport.dx);
                height = state.RowTop(len(state.rows)) + bottomPad;
                horizontal = contentDx > viewport.dx;
            }
            viewport.dy = std::max(0, rc.dy - (horizontal ? heightBar : 0));
        }
        wrapClientHeight = rc.dy;
        scrollX.SetMetrics(contentDx, viewport.dx);
        scrollY.SetMetrics((int)std::min(height, (i64)INT_MAX), viewport.dy);
        for (int axis = 0; axis < 2; axis++) {
            VirtTreeScroll& scroll = axis == 0 ? scrollX : scrollY;
            SCROLLINFO si{sizeof(si), SIF_RANGE | SIF_PAGE | SIF_POS};
            si.nMin = 0;
            si.nMax = std::max(0, scroll.extent - 1);
            si.nPage = scroll.viewport;
            si.nPos = scroll.pos;
            if (mode == VirtTreeBarMode::Windows) {
                SetScrollInfo(host->native, axis == 0 ? SB_HORZ : SB_VERT, &si, TRUE);
                if (!valid()) return false;
            } else if (barX && barY) {
                OverlayScrollbar* bar = axis == 0 ? barX : barY;
                OverlayScrollbarSetInfo(bar, &si, true);
                if (!valid()) return false;
                OverlayScrollbarShow(bar, scroll.MaxPos() > 0);
                if (!valid()) return false;
            }
        }
        Rect after = host->ClientRect();
        if (rc.dx == after.dx && rc.dy == after.dy) {
            break;
        }
    }
    bool changed =
        haveReportedScroll && (scrollX.pos != reportedX.pos || scrollY.pos != reportedY.pos ||
                               scrollX.extent != reportedX.extent || scrollY.extent != reportedY.extent ||
                               scrollX.viewport != reportedX.viewport || scrollY.viewport != reportedY.viewport);
    VirtTreeScroll oldX = reportedX;
    VirtTreeScroll oldY = reportedY;
    reportedX = scrollX;
    reportedY = scrollY;
    haveReportedScroll = true;
    if (changed) {
        VirtTreeUiaScrolled(uia, oldX, oldY, scrollX, scrollY);
        if (!valid()) return false;
        NotifyWinEvent(EVENT_OBJECT_LOCATIONCHANGE, host->native, OBJID_CLIENT, CHILDID_SELF);
    }
    return valid();
}

static int CALLBACK FontFoundCb(const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM found) {
    *(bool*)found = true;
    return 0;
}

static bool IsFontInstalled(const WCHAR* name) {
    LOGFONTW lf{};
    lf.lfCharSet = DEFAULT_CHARSET;
    wcsncpy_s(lf.lfFaceName, name, _TRUNCATE);
    bool found = false;
    HDC dc = GetDC(nullptr);
    EnumFontFamiliesExW(dc, &lf, FontFoundCb, (LPARAM)&found, 0);
    ReleaseDC(nullptr, dc);
    return found;
}

// Segoe Fluent Icons (Windows 11), or Segoe MDL2 Assets (Windows 10) with the
// same code points; Marlett's triangles before Windows 10.
static PlatformFont* ChevronFont(int px, bool* marlett) {
    static int installed = -1;
    if (installed < 0) {
        installed = IsFontInstalled(L"Segoe Fluent Icons") ? 1 : IsFontInstalled(L"Segoe MDL2 Assets") ? 2 : 0;
    }
    *marlett = installed == 0;
    if (installed == 1) return GetUserGuiFont(StrL("Segoe Fluent Icons"), px);
    if (installed == 2) return GetUserGuiFont(StrL("Segoe MDL2 Assets"), px);
    return GetUserGuiFont(StrL("Marlett"), px);
}

static Color MixColor(Color fg, Color bg, u8 alpha) {
    u8 r1, g1, b1, r2, g2, b2;
    UnpackColor(fg, r1, g1, b1);
    UnpackColor(bg, r2, g2, b2);
    auto mix = [alpha](u8 a, u8 b) { return (u8)((a * alpha + b * (255 - alpha) + 127) / 255); };
    return MkRgb(mix(r1, r2), mix(g1, g2), mix(b1, b2));
}

// UTF-8 of the Segoe icon font chevrons U+E70D, U+E76B, U+E76C
#define kChevronDown "\xEE\x9C\x8D"
#define kChevronLeft "\xEE\x9D\xAB"
#define kChevronRight "\xEE\x9D\xAC"

// Explorer-style chevron in the row's text color: ChevronRight collapsed
// (ChevronLeft in RTL), ChevronDown expanded; softened unless the row is hot.
void VirtTree::DrawExpander(Gfx* gfx, Rect box, bool expanded, bool hot, Color color, Color bg) {
    constexpr int kChevronDip = 11;
    constexpr u8 kRestAlpha = 180;
    bool marlett = false;
    PlatformFont* chevrons = ChevronFont(DpiScaleByDpi(measureDpi, kChevronDip), &marlett);
    if (!chevrons) return;
    Str glyph = expanded ? StrL(kChevronDown) : rtl ? StrL(kChevronLeft) : StrL(kChevronRight);
    if (marlett) glyph = expanded ? StrL("6") : rtl ? StrL("3") : StrL("4");
    Color ink = hot ? color : MixColor(color, bg, kRestAlpha);
    gfx->DrawText(glyph, box, gfxTextCenter | gfxTextVCenter | gfxTextNoClip, chevrons, ink);
}

void VirtTree::Paint(VirtHostPaintEvent* ev) {
    Guard guard(this);
    u64 generation = state.generation;
    u64 rowsGeneration = state.rowsGeneration;
    u64 measure = measureGeneration;
    Rect rc = ev->clientRect;
    Color bg = PaintedBg();
    Color defaultText = IsSpecialColor(textColor) ? GetSysColor(COLOR_WINDOWTEXT) : textColor;
    ev->gfx->FillRect(rc, bg);
    int first = state.RowAt(scrollY.pos);
    if (first < 0) {
        if (emptyText) {
            int inset = DpiScaleByDpi(measureDpi, kRowPadDip);
            Rect label = {inset, inset, std::max(0, rc.dx - 2 * inset), std::max(0, rc.dy - 2 * inset)};
            u32 flags = gfxTextEllipsis | gfxTextWrap | (rtl ? gfxTextRight | gfxTextRtl : gfxTextLeft);
            ev->gfx->DrawText(emptyText, label, flags, font, defaultText);
        }
        return;
    }
    const int rowDy = state.rowDy;
    const int column = LabelColumn(scrollX.viewport);
    for (int i = first; i < len(state.rows); i++) {
        i64 y = state.RowTop(i) - scrollY.pos;
        if (y >= rc.dy) break;
        int nodeIndex = state.rows[i];
        VirtTreeNode node = state.nodes[nodeIndex];
        Rect row{0, (int)y, rc.dx, state.RowHeight(i)};
        bool selected = state.selected == node.item;
        VirtTreeStyle style{node.item,
                            selected ? GetSysColor(COLOR_HIGHLIGHTTEXT) : defaultText,
                            selected ? GetSysColor(COLOR_HIGHLIGHT) : bg,
                            selected,
                            ::GetFocus() == host->native,
                            node.item == hotItem};
        auto queryStyle = onGetStyle;
        queryStyle.Call(&style);
        if (!guard.tree || state.generation != generation || state.rowsGeneration != rowsGeneration ||
            measureGeneration != measure || !host->native)
            return;
#if defined(SOLOKPDF_PDFIUM)
        // a hovered or selected row is a soft rounded fill, apart from the next (ADR-029)
        if (style.bgColor != bg) {
            int inY = DpiScaleByDpi(measureDpi, 1);
            Rect fill{row.x, row.y + inY, row.dx, row.dy - (2 * inY)};
            ev->gfx->FillRoundedRect(fill, DpiScaleByDpi(measureDpi, 8), style.bgColor);
        }
#else
        if (style.bgColor != bg) ev->gfx->FillRect(row, style.bgColor);
#endif
        if (style.markColor != kColorUnset) {
            // a pill at the leading edge, half a line tall (Fluent's list indicator)
            constexpr int kMarkDip = 3;
            int markDx = DpiScaleByDpi(measureDpi, kMarkDip);
            int markDy = std::max(rowDy / 2, markDx);
            Rect mark{rtl ? rc.dx - markDx : 0, row.y + (row.dy - markDy) / 2, markDx, markDy};
            ev->gfx->FillRoundedRect(mark, markDx / 2, style.markColor);
        }
        if (column > 0) {
            // the label keeps LabelPad() from the edge; the title stops TitleGap() before it
            int inset = scrollX.viewport < rc.dx ? rc.dx - scrollX.viewport : 0;
            int left = rtl ? inset : scrollX.viewport - column;
            int pad = std::min(LabelPad(), column / 4);
            int gap = TitleGap();
            Rect labelRect{rtl ? left + pad : left, row.y, column - pad, rowDy};
            u32 alignment = rtl ? gfxTextLeft | gfxTextRtl : gfxTextRight;
            Color labelColor = style.labelColor == kColorUnset ? style.textColor : style.labelColor;
            ev->gfx->DrawText(Label(nodeIndex), labelRect, alignment | gfxTextVCenter | gfxTextEllipsis,
                              metrics.fonts[nodeIndex], labelColor);
            Rect titleClip{rtl ? left + column + gap : 0, row.y, scrollX.viewport - column - gap, row.dy};
            ev->gfx->PushClip(titleClip);
        }
        i64 x64 = ((i64)node.depth + 1) * rowDy - scrollX.pos;
        if (x64 < INT_MIN / 2 || x64 > INT_MAX / 2) {
            if (column > 0) ev->gfx->PopClip();
            if (style.focusOutline) ev->gfx->DrawRect(row, style.textColor);
            continue;
        }
        int x = (int)x64;
        Color color = style.textColor;
        if (node.childCount > 0) {
            int iconX = rtl ? rc.dx - x : x - rowDy;
            DrawExpander(ev->gfx, {iconX, row.y, rowDy, rowDy}, node.expanded, node.item == hotItem, color,
                         style.bgColor);
        }
        int textWidth = TextWidth(nodeIndex, scrollX.viewport);
        i64 textLeft = rtl ? (i64)rc.dx - x - textWidth : x;
        if (textLeft < INT_MIN || textLeft > INT_MAX) {
            if (column > 0) ev->gfx->PopClip();
            if (style.focusOutline) ev->gfx->DrawRect(row, style.textColor);
            continue;
        }
        Rect textRect{(int)textLeft, row.y, textWidth, row.dy};
        u32 flags = rtl ? gfxTextRight | gfxTextRtl : gfxTextLeft;
        if (wrapText) {
            flags |= gfxTextWrap;
            int pad = DpiScaleByDpi(measureDpi, rowPadDip) / 2;
            textRect.y += pad;
            textRect.dy -= pad;
        } else {
            flags |= gfxTextVCenter;
        }
        Str text = state.model->Text(node.item);
        int boldLen = metrics.boldLengths[nodeIndex];
        bool drawn = false;
        if (boldLen != 0 && metrics.layoutBold[nodeIndex]) {
            int start = metrics.boldStarts[nodeIndex];
            drawn = D2DDrawBoldText(ev->gfx, text, textRect, row, flags, metrics.fonts[nodeIndex], start, boldLen,
                                    color, style.bgColor);
        }
        if (!drawn) {
            ev->gfx->DrawText(text, textRect, flags, metrics.fonts[nodeIndex], color);
        }
        if (column > 0) ev->gfx->PopClip();
        if (style.focusOutline) ev->gfx->DrawRect(row, style.textColor);
    }
}

void VirtTree::SetMode(VirtTreeBarMode newMode) {
    Guard guard(this);
    barsGeneration++;
    u64 bars = barsGeneration;
    HWND window = host->native;
    auto valid = [&] { return guard.tree && barsGeneration == bars && host->native == window; };
    OverlayScrollbar* old = barX;
    barX = nullptr;
    OverlayScrollbarDestroy(old);
    if (!valid()) return;
    old = barY;
    barY = nullptr;
    OverlayScrollbarDestroy(old);
    if (!valid()) return;
    mode = newMode;
    LONG_PTR style = GetWindowLongPtrW(host->native, GWL_STYLE);
    style &= ~(WS_HSCROLL | WS_VSCROLL);
    if (mode == VirtTreeBarMode::Windows) {
        style |= WS_HSCROLL | WS_VSCROLL;
    }
    SetWindowLongPtrW(host->native, GWL_STYLE, style);
    if (!valid()) return;
    SetWindowPos(host->native, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    if (!valid()) return;
    if (mode == VirtTreeBarMode::Overlay || mode == VirtTreeBarMode::Smart) {
        auto barMode = mode == VirtTreeBarMode::Smart ? OverlayScrollbar::Mode::Smart : OverlayScrollbar::Mode::Thick;
        old = OverlayScrollbarCreate(host->native, OverlayScrollbar::Type::Horz, barMode);
        if (!valid()) {
            OverlayScrollbarDestroy(old);
            return;
        }
        barX = old;
        old = OverlayScrollbarCreate(host->native, OverlayScrollbar::Type::Vert, barMode);
        if (!valid()) {
            OverlayScrollbarDestroy(old);
            return;
        }
        barY = old;
        auto layout = rtl ? OverlayScrollbar::Layout::RightToLeft : OverlayScrollbar::Layout::LeftToRight;
        barX->layout = barY->layout = layout;
        barX->onGetSurface = barY->onGetSurface = MkMethod1<VirtTree, Color*, &VirtTree::GetBarSurface>(this);
    }
    if (!UpdateBars()) return;
    host->Invalidate();
}

void VirtTree::Scroll(UINT message, WPARAM wp) {
    bool horizontal = message == WM_HSCROLL;
    VirtTreeScroll& scroll = horizontal ? scrollX : scrollY;
    int delta = horizontal ? state.rowDy : state.rowDy * 3;
    int code = LOWORD(wp);
    if (horizontal && rtl) {
        if (code == SB_LINELEFT)
            code = SB_LINERIGHT;
        else if (code == SB_LINERIGHT)
            code = SB_LINELEFT;
        else if (code == SB_PAGELEFT)
            code = SB_PAGERIGHT;
        else if (code == SB_PAGERIGHT)
            code = SB_PAGELEFT;
        else if (code == SB_LEFT)
            code = SB_RIGHT;
        else if (code == SB_RIGHT)
            code = SB_LEFT;
    }
    if (code == SB_LINEUP) {
        scroll.MoveBy(-delta);
    } else if (code == SB_LINEDOWN) {
        scroll.MoveBy(delta);
    } else if (code == SB_PAGEUP) {
        scroll.MoveBy(-scroll.viewport);
    } else if (code == SB_PAGEDOWN) {
        scroll.MoveBy(scroll.viewport);
    } else if (code == SB_TOP) {
        scroll.SetPos(0);
    } else if (code == SB_BOTTOM) {
        scroll.SetPos(scroll.MaxPos());
    } else if (code == SB_THUMBTRACK || code == SB_THUMBPOSITION) {
        SCROLLINFO si{sizeof(si), SIF_TRACKPOS};
        OverlayScrollbar* bar = horizontal ? barX : barY;
        if (bar) {
            OverlayScrollbarGetInfo(bar, &si);
        } else {
            GetScrollInfo(host->native, horizontal ? SB_HORZ : SB_VERT, &si);
        }
        scroll.SetPos(si.nTrackPos);
    }
    if (!UpdateBars()) return;
    host->Invalidate();
}

#if IS_DEBUG
// Diagnostics copy only values; tests cannot retain the tree's storage.
VirtTreeTestInfo VirtTree::TestInfo() const {
    VirtTreeTestInfo info;
    info.scrollX = scrollX.pos;
    info.scrollY = scrollY.pos;
    info.maxX = scrollX.MaxPos();
    info.maxY = scrollY.MaxPos();
    info.rowCount = len(state.rows);
    info.itemCount = len(state.nodes);
    info.selectedRow = state.FindRow(state.selected);
    info.contentWidth = contentDx;
    for (u8 m : metrics.measured) info.measuredItems += m;
    info.viewportHeight = scrollY.viewport;
    info.generation = state.generation;
    info.barX = barX ? barX->hwnd : nullptr;
    info.barY = barY ? barY->hwnd : nullptr;
    info.barYState = barY ? (int)barY->state : -1;
    info.barYOwned = barY && barY->hwndOwner == Hwnd();
    return info;
}

VirtTreeTestRow VirtTree::TestRow(int row) const {
    VirtTreeTestRow info;
    if (row < 0 || row >= len(state.rows)) return info;
    int node = state.rows[row];
    info.item = state.nodes[node].item;
    info.customFont = metrics.fonts[node] != font;
    info.boldLength = metrics.boldLengths[node];
    info.layoutBold = metrics.layoutBold[node];
    if (!wrapText) return info;

    int width = TextWidth(node, scrollX.viewport);
    int indent = (state.nodes[node].depth + 1) * state.rowDy;
    int column = LabelColumn(scrollX.viewport);
    info.titleGap = column > 0 ? scrollX.viewport - column - (indent + width) : -1;
    HDC dc = GetDC(Hwnd());
    if (dc) {
        Gfx* gfx = GfxCreate(dc);
        int textDy = gfx->MeasureWrappedHeight(state.model->Text(info.item), metrics.fonts[node], width);
        delete gfx;
        ReleaseDC(Hwnd(), dc);
        int pad = DpiScaleByDpi(measureDpi, rowPadDip) / 2;
        info.overflow = textDy - (state.RowHeight(row) - pad);
    }
    return info;
}

Color VirtTree::TestTextColor(TreeItem item) {
    VirtTreeStyle style;
    style.item = item;
    style.textColor = textColor;
    style.bgColor = bgColor;
    auto notify = onGetStyle;
    notify.Call(&style);
    return style.textColor;
}

// as Paint draws it, for an unselected row at rest
Color VirtTree::TestLabelColor(TreeItem item) {
    VirtTreeStyle style;
    style.item = item;
    style.textColor = textColor;
    style.bgColor = bgColor;
    auto notify = onGetStyle;
    notify.Call(&style);
    return style.labelColor == kColorUnset ? style.textColor : style.labelColor;
}

int VirtTree::TestTextByte(int row, int offset, VirtTreeText part) const {
    if (row < 0 || row >= len(state.rows) || offset < 0) return 0;
    int node = state.rows[row];
    Str text = part == VirtTreeText::Label ? Label(node) : state.model->Text(state.nodes[node].item);
    return offset < len(text) ? (u8)text.s[offset] + 1 : 0;
}

bool VirtTree::TestMeasure() {
    return Measure();
}

void VirtTree::SetTestAccessHooks(Func1<VirtTreeExpandEvent*> expand, Func0 scroll) {
    uiaData.onExpand = expand;
    uiaData.onScroll = scroll;
}

// Force another scroll event after a subscriber destroys the tree.
void VirtTree::TestScrollEvent(Func0 onEvent) {
    if (!uia) return;
    uiaData.onTestScrollEvent = onEvent;
    constexpr int kViewport = 100;
    VirtTreeScroll before;
    before.SetMetrics(2 * kViewport, kViewport);
    VirtTreeScroll after = before;
    after.SetPos(kViewport);
    VirtTreeUiaScrolled(uia, before, before, after, after);
}
#endif

bool VirtTree::KeyDown(int key) {
    Guard guard(this);
    u64 generation = state.generation;
    HWND window = host->native;
    int row = state.FindRow(state.selected);
    int target = row;
    if (key == VK_HOME)
        target = 0;
    else if (key == VK_END)
        target = len(state.rows) - 1;
    else if (key == VK_DOWN)
        target = std::min(row + 1, len(state.rows) - 1);
    else if (key == VK_UP)
        target = row < 0 ? 0 : std::max(0, row - 1);
    else if (key == VK_PRIOR || key == VK_NEXT) {
        if (row < 0) {
            target = 0;
        } else if (!wrapText) {
            int step = std::max(1, scrollY.viewport / state.rowDy);
            target = ClampI(row + (key == VK_PRIOR ? -step : step), 0, len(state.rows) - 1);
        } else if (key == VK_PRIOR) {
            target = std::max(0, std::min(row - 1, state.RowAt(state.RowTop(row) - scrollY.viewport)));
        } else {
            int next = state.RowAt(state.RowTop(row) + scrollY.viewport);
            target = next < 0 ? len(state.rows) - 1 : std::min(len(state.rows) - 1, std::max(row + 1, next));
        }
    } else if (key == VK_LEFT || key == VK_RIGHT || key == VK_RETURN || key == VK_ADD || key == VK_SUBTRACT) {
        if (row < 0) return true;
        VirtTreeNode node = state.nodes[state.rows[row]];
        bool right = key == (rtl ? VK_LEFT : VK_RIGHT);
        bool left = key == (rtl ? VK_RIGHT : VK_LEFT);
        if (key == VK_ADD || key == VK_SUBTRACT) {
            VirtTreeExpandEvent ev{node.item, key == VK_ADD ? VirtTreeExpansion::Expand : VirtTreeExpansion::Collapse,
                                   VirtTreeSelectReason::Keyboard};
            Expand(&ev);
        } else if (key == VK_RETURN && node.childCount) {
            VirtTreeExpansion expansion = node.expanded ? VirtTreeExpansion::Collapse : VirtTreeExpansion::Expand;
            if (IsShiftPressed()) {
                int index = state.FindNode(node.item);
                int end = node.parent < 0 ? len(state.nodes) : state.nodes[node.parent].end;
                ExpandRange(index, end, expansion, VirtTreeSelectReason::Keyboard);
            } else {
                VirtTreeExpandEvent ev{node.item, expansion, VirtTreeSelectReason::Keyboard};
                Expand(&ev);
            }
        } else if (right && node.childCount && !node.expanded) {
            VirtTreeExpandEvent ev{node.item, VirtTreeExpansion::Expand, VirtTreeSelectReason::Keyboard};
            Expand(&ev);
        } else if (left && node.expanded) {
            VirtTreeExpandEvent ev{node.item, VirtTreeExpansion::Collapse, VirtTreeSelectReason::Keyboard};
            Expand(&ev);
        } else if (right && node.expanded && node.childCount) {
            target = row + 1;
        } else if (left && node.parent >= 0) {
            target = state.FindRow(state.nodes[node.parent].item);
        }
    } else if (key == VK_MULTIPLY || key == VK_DIVIDE) {
        VirtTreeExpansion expansion = key == VK_MULTIPLY ? VirtTreeExpansion::Expand : VirtTreeExpansion::Collapse;
        if (IsShiftPressed()) {
            int first = 0;
            int count = len(state.nodes);
            if (key == VK_DIVIDE && count > 0 && state.nodes[0].end == count) first = 1;
            ExpandRange(first, count, expansion, VirtTreeSelectReason::Keyboard);
        } else if (row >= 0) {
            TreeItem item = state.nodes[state.rows[row]].item;
            ExpandBranch(item, expansion, VirtTreeSelectReason::Keyboard);
        }
    } else {
        return false;
    }
    if (!guard.tree || state.generation != generation || host->native != window) return true;
    VecReset(search);
    if (target >= 0 && target < len(state.rows) && target != row) {
        VirtTreeSelectEvent ev{state.nodes[state.rows[target]].item, false, VirtTreeSelectReason::Keyboard};
        Select(&ev);
        if (!guard.tree || state.generation != generation || host->native != window) return true;
    }
    int selectedRow = state.FindRow(state.selected);
    if (selectedRow >= 0) {
        i64 top = state.RowTop(selectedRow);
        int start = (int)std::min(top, (i64)INT_MAX);
        int end = state.RowEnd(selectedRow, bottomPad, scrollY.viewport);
        if (scrollY.EnsureVisible(start, end)) {
            if (!UpdateBars()) return true;
            host->Invalidate();
        }
    }
    return true;
}

void VirtTree::Search(WCHAR ch) {
    u64 now = GetTickCount64();
    bool repeat = len(search) == 1 && CompareStringOrdinal(search.els, 1, &ch, 1, TRUE) == CSTR_EQUAL;
    bool fresh = len(search) == 0 || now - lastSearch > kTypeAheadTimeoutMs || repeat;
    if (fresh) VecReset(search);
    lastSearch = now;
    VecAppend(search, ch);
    if (ch >= 0xd800 && ch <= 0xdbff) return;
    int count = len(state.rows);
    if (count == 0) return;
    int selected = state.FindRow(state.selected);
    int start = fresh ? selected + 1 : std::max(0, selected);
    for (int i = 0; i < count; i++) {
        AutoArenaSavepoint temp;
        int row = (start + i) % count;
        TreeItem item = state.nodes[state.rows[row]].item;
        WStr text = ToWStrTemp(state.model->Text(item));
        if (len(text) < len(search) ||
            CompareStringOrdinal(text.s, len(search), search.els, len(search), TRUE) != CSTR_EQUAL) {
            continue;
        }
        i64 top = state.RowTop(row);
        int first = (int)std::min(top, (i64)INT_MAX);
        int end = state.RowEnd(row, bottomPad, scrollY.viewport);
        scrollY.EnsureVisible(first, end);
        if (!UpdateBars()) return;
        VirtTreeSelectEvent ev{item, false, VirtTreeSelectReason::Keyboard};
        Select(&ev);
        return;
    }
}

// Three rows per wheel notch. Precision touchpads send small deltas; the
// rest below a pixel carries over to the next message
int VirtTree::WheelPixels(int wheel, i64* rest) {
    i64 total = (i64)wheel * state.rowDy * 3 + *rest;
    i64 px = total / WHEEL_DELTA;
    *rest = total - px * WHEEL_DELTA;
    return (int)std::max((i64)INT_MIN, std::min(px, (i64)INT_MAX));
}

void VirtTree::Message(VirtHostNativeMsg* ev) {
    Guard guard(this);
    if (ev->msg == WM_DESTROY) {
        barsGeneration++;
        FreeAccess();
        OverlayScrollbarDestroy(barX);
        OverlayScrollbarDestroy(barY);
        barX = barY = nullptr;
    }
    if (onNativeMsg.IsValid()) {
        HWND window = host->native;
        u64 generation = state.generation;
        auto notify = onNativeMsg;
        notify.Call(ev);
        if (!guard.tree) {
            ev->didHandle = true;
            return;
        }
        if (ev->didHandle) return;
        if (host->native != window || state.generation != generation) {
            ev->didHandle = true;
            return;
        }
    }
    if (ev->msg == WM_KEYDOWN) suppressChar = 0;
    if (ev->msg == WM_GETOBJECT && (long)ev->lp == (long)UiaRootObjectId) {
        if (!uia) {
            uia = CreateVirtTreeUia(&uiaData);
        }
        ev->res = VirtTreeUiaObject(uia, ev->wp, ev->lp);
    } else if (ev->msg == WM_GETOBJECT && (long)ev->lp == OBJID_CLIENT) {
        if (!IsVirtTreeMsaaLive(msaa)) {
            FreeVirtTreeMsaa(msaa);
            msaa = CreateVirtTreeMsaa(&uiaData);
        }
        ev->res = VirtTreeMsaaObject(msaa, ev->wp);
    } else if (ev->msg == WM_VSCROLL || ev->msg == WM_HSCROLL) {
        Scroll(ev->msg, ev->wp);
    } else if (ev->msg == WM_MOUSEWHEEL) {
        scrollY.MoveBy(WheelPixels(-GET_WHEEL_DELTA_WPARAM(ev->wp), &wheelRestY));
        if (!UpdateBars()) {
            ev->didHandle = true;
            return;
        }
        host->Invalidate();
    } else if (ev->msg == WM_MOUSEHWHEEL) {
        int wheel = GET_WHEEL_DELTA_WPARAM(ev->wp);
        scrollX.MoveBy(WheelPixels(rtl ? -wheel : wheel, &wheelRestX));
        if (!UpdateBars()) {
            ev->didHandle = true;
            return;
        }
        host->Invalidate();
    } else if (ev->msg == WM_MOUSEMOVE || ev->msg == WM_MOUSELEAVE) {
        TreeItem hot = TreeModel::kNullItem;
        if (ev->msg == WM_MOUSEMOVE) {
            int row = state.RowAt((i64)GET_Y_LPARAM(ev->lp) + scrollY.pos);
            if (row >= 0) hot = state.nodes[state.rows[row]].item;
        }
        if (hot != hotItem) {
            hotItem = hot;
            host->Invalidate();
        }
    } else if (ev->msg == WM_KEYDOWN && KeyDown((int)ev->wp)) {
        if (!guard.tree) {
            ev->didHandle = true;
            return;
        }
        if (ev->wp == VK_ADD)
            suppressChar = '+';
        else if (ev->wp == VK_SUBTRACT)
            suppressChar = '-';
        else if (ev->wp == VK_MULTIPLY)
            suppressChar = '*';
        else if (ev->wp == VK_DIVIDE)
            suppressChar = '/';
    } else if (ev->msg == WM_CHAR && (ev->wp == VK_RETURN || ev->wp == suppressChar)) {
        suppressChar = 0;
    } else if (ev->msg == WM_CHAR && ev->wp >= 32 && ev->wp <= 0xffff) {
        Search((WCHAR)ev->wp);
    } else if (ev->msg == WM_SETFOCUS || ev->msg == WM_KILLFOCUS) {
        host->Invalidate();
        if (ev->msg == WM_SETFOCUS) {
            int node = state.FindNode(state.selected);
            NotifyWinEvent(EVENT_OBJECT_FOCUS, host->native, OBJID_CLIENT, node >= 0 ? node + 1 : CHILDID_SELF);
            if (node >= 0)
                VirtTreeUiaFocused(uia, state.selected);
            else
                VirtTreeUiaFocusRoot(uia);
        }
    } else if (ev->msg == WM_LBUTTONDOWN || ev->msg == WM_LBUTTONDBLCLK) {
        bool doubleClick = ev->msg == WM_LBUTTONDBLCLK;
        i64 y = (i64)GET_Y_LPARAM(ev->lp) + scrollY.pos;
        int row = state.RowAt(y);
        if (row >= 0) {
            VirtTreeNode node = state.nodes[state.rows[row]];
            u64 generation = state.generation;
            HWND window = host->native;
            i64 x = (i64)GET_X_LPARAM(ev->lp) + scrollX.pos;
            // like the native TreeView's button: toggle without selecting or clicking the item.
            // A collapse that moves the selection reports it as not by mouse (TVC_UNKNOWN)
            bool onExpander =
                node.childCount > 0 && x < ((i64)node.depth + 1) * state.rowDy && y - state.RowTop(row) < state.rowDy;
            if (onExpander) {
                VirtTreeExpandEvent expand{node.item,
                                           node.expanded ? VirtTreeExpansion::Collapse : VirtTreeExpansion::Expand,
                                           VirtTreeSelectReason::Programmatic};
                Expand(&expand);
                if (guard.tree && host->native == window) {
                    host->Invalidate();
                }
                ev->didHandle = true;
                return;
            }
            VirtTreeSelectEvent select{node.item, true, VirtTreeSelectReason::Mouse};
            Select(&select);
            if (!guard.tree || state.generation != generation || host->native != window) {
                ev->didHandle = true;
                return;
            }
            if (node.childCount > 0 && doubleClick) {
                VirtTreeExpandEvent expand{node.item,
                                           node.expanded ? VirtTreeExpansion::Collapse : VirtTreeExpansion::Expand,
                                           VirtTreeSelectReason::Mouse};
                Expand(&expand);
                if (!guard.tree || state.generation != generation || host->native != window) {
                    ev->didHandle = true;
                    return;
                }
            }
            host->Invalidate();
            if (onClick.IsValid()) {
                VirtTreeClick click{node.item, {GET_X_LPARAM(ev->lp), GET_Y_LPARAM(ev->lp)}, doubleClick};
                auto notify = onClick;
                notify.Call(&click);
                if (!guard.tree) {
                    ev->didHandle = true;
                    return;
                }
            }
        }
    } else {
        return;
    }
    ev->didHandle = true;
}
