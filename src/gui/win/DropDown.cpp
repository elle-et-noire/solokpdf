/* Copyright 2024 the SumatraPDF project authors (see AUTHORS file).
   License: Simplified BSD (see COPYING.BSD) */

#include "base/Base.h"
#include "base/Win.h"
#include "gui/Dpi.h"

#include "gui/UIModels.h"

#include "gui/Layout.h"
#include "gui/PlatformFont.h"
#include "gui/Gfx.h"
#include "gui/GuiColors.h"
#include "gui/win/WinGui.h"
#include "gui/win/ChromeCtrl.h"

//- DropDown

// https://docs.microsoft.com/en-us/windows/win32/controls/combo-boxes

static Kind kindDropDown = "dropdown";

DropDown::DropDown() {
    kind = kindDropDown;
}

static void SetDropDownItems(HWND hwnd, StrVec& items) {
    CbResetContent(hwnd);
    int n = len(items);
    for (int i = 0; i < n; i++) {
        CbAddString(hwnd, items[i]);
    }
}

// Same result as SetDropDownItems() but without CB_RESETCONTENT, which on an
// editable combo also empties the edit control. Deleting an item the list has
// selected empties it too, so let go of the selection first - that way exactly
// one step here can disturb the edit, and the caller undoes it.
static void ReplaceDropDownItems(HWND hwnd, StrVec& items) {
    CbSetCurrentSelection(hwnd, -1);
    for (int i = CbGetItemsCount(hwnd) - 1; i >= 0; i--) {
        CbDeleteString(hwnd, i);
    }
    int n = len(items);
    for (int i = 0; i < n; i++) {
        CbInsertString(hwnd, i, items[i]);
    }
}

static void EditSelection(HWND edit, DWORD* start, DWORD* end) {
    SendMessageW(edit, EM_GETSEL, (WPARAM)start, (LPARAM)end);
}

// On WM_SIZE, a font or a text a combo box re-sets its edit's text and leaves
// all of it selected. Any relayout around us - the find bar's "n / m" slot
// widening as the count comes in - would then wipe out what the user is
// typing, so put the caret back where it was (issue #6068). Without the focus
// keep the selection whatever the combo does: its edit shows one even then
// (ES_NOHIDESEL), and Windows clears it when the focus leaves.
static LRESULT CALLBACK DropDownProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR data) {
    if (IsTestClipboardMode() && (msg == WM_COPY || msg == WM_CUT || msg == WM_PASTE)) {
        COMBOBOXINFO info{};
        info.cbSize = sizeof(info);
        if (GetComboBoxInfo(hwnd, &info) && info.hwndItem) {
            HandleTestEditClipboard(info.hwndItem, msg);
        }
        return 0;
    }
    HWND edit = (HWND)data;
    if (msg == WM_DESTROY || msg == WM_NCDESTROY || edit == hwnd || !IsWindow(edit)) {
        return DefSubclassProc(hwnd, msg, wp, lp);
    }
    DWORD start = 0, end = 0;
    EditSelection(edit, &start, &end);
    LRESULT res = DefSubclassProc(hwnd, msg, wp, lp);
    bool focused = HwndIsFocused(edit);
    if (msg == CB_SETEDITSEL || (focused && msg != WM_SIZE)) {
        return res;
    }
    DWORD start2 = 0, end2 = 0;
    EditSelection(edit, &start2, &end2);
    bool changed = start2 != start || end2 != end;
    // unfocused, only a selection the combo made: clearing one is Windows' own
    if (changed && (focused || start2 != end2)) {
        SendMessageW(edit, EM_SETSEL, (WPARAM)start, (LPARAM)end);
    }
    return res;
}

//--- the chrome drop-down (ADR-024)

// an editable drop-down's edit; a list drop-down reports itself as its item
static HWND InnerEdit(HWND combo) {
    HWND edit = CbEditHwnd(combo);
    return edit == combo ? nullptr : edit;
}

static CtrlMetrics DropDownMetrics(DropDown* dd) {
    return GetCtrlMetrics(CtrlRole::DropDown, dd->font, DpiGetForHwnd(dd->hwnd));
}

// An editable drop-down's edit paints itself in the field's colors (OnMessageReflect)
void DropDown::PaintCtrl(HDC hdc) {
    Rect r = HwndClientRect(hwnd);
    if (r.IsEmpty()) {
        return;
    }
    HWND edit = InnerEdit(hwnd);
    bool rtl = HwndIsRtl(hwnd);
    CtrlMetrics m = DropDownMetrics(this);
    CtrlLook look;
    look.disabled = !IsWindowEnabled(hwnd);
    look.focused = IsFocused();
    look.focusStyle = ctrlFocus;
    look.pressed = CbIsDropped(hwnd);
    look.hover = ctrlHover;
    // a list drop-down acts like a button; an editable one is a field
    CtrlRole role = edit ? CtrlRole::Field : CtrlRole::DropDown;

    Color fill = (edit && !IsSpecialColor(bgColor)) ? bgColor : kColorUnset;
    Str text = edit ? Str() : GetTextTemp();
    if (!edit && !len(text)) text = emptyLabel;
    bool compact = !edit && compactItem.index >= 0 && CbGetCurrentSelection(this) == compactItem.index;
    if (compact) text = compactItem.label;
    u32 extra = MurmurHash2(text) ^ (u32)rtl ^ (u32)(uintptr_t)font;
    if (compact) extra ^= (u32)compactItem.iconDx ^ MurmurHash2(&compactItem.icon, sizeof(compactItem.icon));
    if (!edit) {
        float spacing = GfxCurrentLetterSpacing();
        extra ^= MurmurHash2(&spacing, sizeof(spacing));
    }
    bool repaint = false;
    HDC mem = CtrlFrameBuffer(this, hdc, r.Size(), CtrlFrameKey(ctrlSurface, role, m, look, fill, extra), &repaint);
    if (!mem) {
        return;
    }
    if (repaint) {
        Gfx* gfx = GfxCreate(mem);
        PaintCtrlFrame(gfx, r, ctrlSurface, role, m, look, fill);
        Color textCol = CtrlTextColor(ctrlSurface, look);
        // the buffer isn't mirrored: place the arrow and text as a mirrored DC would
        Rect arrow{rtl ? 0 : r.dx - m.chevronDx, 0, m.chevronDx, r.dy};
        PaintCtrlChevron(gfx, arrow, m, textCol);
        if (!edit) {
            Rect tr{rtl ? m.chevronDx : m.padX, 0, r.dx - m.padX - m.chevronDx, r.dy};
            u32 flags = gfxTextVCenter | gfxTextSingleLine | gfxTextEllipsis;
            if (rtl) {
                flags |= gfxTextRight | gfxTextRtl;
            }
            int dx = compact ? compactItem.iconDx : 0;
            Pixmap* icon = dx && compactItem.icon ? compactItem.icon(dx, textCol) : nullptr;
            if (icon && !len(text)) {
                gfx->DrawPixmap(icon, {tr.x + (tr.dx - dx) / 2, (tr.dy - dx) / 2, dx, dx});
            } else {
                if (icon) {
                    gfx->DrawPixmap(icon, {rtl ? tr.Right() - dx : tr.x, (tr.dy - dx) / 2, dx, dx});
                    int inset = dx + DpiScaleByDpi(m.dpi, kCtrlGapDip);
                    if (!rtl) tr.x += inset;
                    tr.dx = std::max(0, tr.dx - inset);
                }
                gfx->DrawText(text, tr, flags, font, textCol);
            }
        }
        delete gfx;
    }

    int saved = SaveDC(hdc);
    if (edit && HwndIsVisible(edit)) {
        RECT er = ToRECT(ChildPosWithinParent(edit));
        ExcludeClipRect(hdc, er.left, er.top, er.right, er.bottom);
    }
    BitBlt(hdc, 0, 0, r.dx, r.dy, mem, 0, 0, SRCCOPY | (rtl ? NOMIRRORBITMAP : 0));
    RestoreDC(hdc, saved);
}

//--- the open list (ComboLBox) of a chrome drop-down: its rows are ours
// (CBS_OWNERDRAWFIXED), its frame painted in the surface's colors and its
// scroll bar drawn over the rows (no WS_VSCROLL)

static int ListItemDy(DropDown* dd) {
    CtrlMetrics m = DropDownMetrics(dd);
    return m.dy - m.padY;
}

constexpr int kListRowInsetDip = 2;
// The scroll bar, like the overlay bars: a thin thumb over the rows' far
// edge, as wide as the track while the mouse is on it; no arrows (DIP)
//
//    | row text...    |#|    thin: kListThumbDxDip, centered in the track
//    | row text...    |#|    track: kListTrackDxDip, kListBarGapDip from the edges
constexpr int kListThumbDxDip = 4;
constexpr int kListTrackDxDip = 8;
constexpr int kListBarGapDip = 2;
constexpr int kListMinThumbDip = 20;

static HWND ListHwnd(HWND combo) {
    COMBOBOXINFO info{sizeof(info)};
    return GetComboBoxInfo(combo, &info) ? info.hwndList : nullptr;
}

// The list's scroll bar in its client coords, its far side on the right (the
// left of a mirrored list): where the mouse works it, the track and the thumb
struct ListBar {
    Rect zone;
    Rect track;
    Rect thumb;
    int top = 0;
    int shown = 0;
    int range = 0;
};

// false while every row shows
static bool GetListBar(DropDown* dd, HWND list, ListBar* bar) {
    int count = (int)SendMessageW(list, LB_GETCOUNT, 0, 0);
    int itemDy = (int)SendMessageW(list, LB_GETITEMHEIGHT, 0, 0);
    Rect cr = HwndClientRect(list);
    bar->shown = itemDy > 0 ? cr.dy / itemDy : 0;
    if (bar->shown <= 0 || count <= bar->shown) {
        return false;
    }
    int dpi = DpiGetForHwnd(dd->hwnd);
    int gap = DpiScaleByDpi(dpi, kListBarGapDip);
    int dx = DpiScaleByDpi(dpi, kListTrackDxDip);
    bar->top = (int)SendMessageW(list, LB_GETTOPINDEX, 0, 0);
    bar->range = count - bar->shown;
    bar->zone = {cr.dx - dx - 2 * gap, 0, dx + 2 * gap, cr.dy};
    bar->track = {cr.dx - dx - gap, gap, dx, cr.dy - 2 * gap};
    int thumbDy = std::max(bar->track.dy * bar->shown / count, DpiScaleByDpi(dpi, kListMinThumbDip));
    thumbDy = std::min(thumbDy, bar->track.dy);
    int y = bar->track.y + MulDiv(bar->track.dy - thumbDy, std::min(bar->top, bar->range), bar->range);
    bar->thumb = {bar->track.x, y, bar->track.dx, thumbDy};
    return true;
}

// The bar's part in `area` of the list's client, painted into a buffer of
// `area` drawn left to right
static void PaintListBar(DropDown* dd, HWND list, Gfx* gfx, Rect area) {
    ListBar bar;
    if (!GetListBar(dd, list, &bar)) {
        return;
    }
    bool rtl = HwndIsRtl(list);
    auto local = [&](Rect r) {
        r.Offset(-area.x, -area.y);
        if (rtl) {
            r.x = area.dx - r.x - r.dx;
        }
        return r;
    };
    const Color* cols = CtrlPalette(dd->ctrlSurface);
    Rect thumb = bar.thumb;
    if (dd->listBar.hot || dd->listBar.dragging) {
        Rect track = local(bar.track);
        gfx->FillRoundShape(track, (float)track.dx / 2, cols[kColCtrlHover]);
    } else {
        int dx = std::min(DpiScaleByDpi(DpiGetForHwnd(dd->hwnd), kListThumbDxDip), thumb.dx);
        thumb = {thumb.x + (thumb.dx - dx) / 2, thumb.y, dx, thumb.dy};
    }
    thumb = local(thumb);
    gfx->FillRoundShape(thumb, (float)thumb.dx / 2, cols[kColCtrlThumb]);
}

// The wheel scrolls the rows by the system's lines per notch, keeping a part
// of a notch for the next one; a list without WS_VSCROLL ignores it
static void ListWheel(DropDown* dd, HWND list, int delta) {
    ListBar bar;
    if (!GetListBar(dd, list, &bar)) {
        return;
    }
    UINT lines = 3;
    SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
    int step = lines == WHEEL_PAGESCROLL ? bar.shown : (int)lines;
    int total = dd->listBar.wheelRest - delta * step;
    dd->listBar.wheelRest = total % WHEEL_DELTA;
    int top = std::clamp(bar.top + total / WHEEL_DELTA, 0, bar.range);
    if (top != bar.top) {
        SendMessageW(list, LB_SETTOPINDEX, top, 0);
    }
}

// repaints the list when it scrolled: the bar is drawn over the rows it moved
static void UpdateListBar(DropDown* dd, HWND list) {
    int top = (int)SendMessageW(list, LB_GETTOPINDEX, 0, 0);
    if (top == dd->listBar.top) {
        return;
    }
    dd->listBar.top = top;
    InvalidateRect(list, nullptr, TRUE);
}

static void SetListBarHot(DropDown* dd, HWND list, bool hot) {
    if (hot == dd->listBar.hot) {
        return;
    }
    dd->listBar.hot = hot;
    ListBar bar;
    if (!GetListBar(dd, list, &bar)) {
        return;
    }
    RECT rc = ToRECT(bar.zone);
    InvalidateRect(list, &rc, TRUE);
}

// True if the bar took the message; the list's own handling would pick the row
// under it and close
static bool ListBarMouse(DropDown* dd, HWND list, UINT msg, LPARAM lp) {
    auto& st = dd->listBar;
    Point pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
    ListBar bar;
    bool has = GetListBar(dd, list, &bar);
    switch (msg) {
        case WM_LBUTTONDOWN:
        case WM_LBUTTONDBLCLK: {
            if (!has || !bar.zone.Contains(pt)) {
                return false;
            }
            if (pt.y < bar.thumb.y || pt.y >= bar.thumb.Bottom()) {
                int dir = pt.y < bar.thumb.y ? -1 : 1;
                int top = std::clamp(bar.top + dir * bar.shown, 0, bar.range);
                SendMessageW(list, LB_SETTOPINDEX, top, 0);
                return true;
            }
            st.dragging = true;
            st.dragY = pt.y;
            st.dragTop = bar.top;
            // a list the keys opened hasn't the mouse
            st.tookCapture = GetCapture() != list;
            if (st.tookCapture) {
                SetCapture(list);
            }
            return true;
        }
        case WM_MOUSEMOVE: {
            if (st.dragging && has) {
                int span = bar.track.dy - bar.thumb.dy;
                int moved = span > 0 ? MulDiv(pt.y - st.dragY, bar.range, span) : 0;
                int top = std::clamp(st.dragTop + moved, 0, bar.range);
                if (top != bar.top) {
                    SendMessageW(list, LB_SETTOPINDEX, top, 0);
                }
                return true;
            }
            bool hot = has && bar.zone.Contains(pt) && HwndClientRect(list).Contains(pt);
            if (hot && !st.hot) {
                TrackMouseLeave(list);
            }
            SetListBarHot(dd, list, hot);
            return hot;
        }
        case WM_LBUTTONUP: {
            if (!st.dragging) {
                return false;
            }
            st.dragging = false;
            if (st.tookCapture) {
                st.tookCapture = false;
                ReleaseCapture();
            }
            SetListBarHot(dd, list, has && bar.zone.Contains(pt));
            InvalidateRect(list, nullptr, TRUE);
            return true;
        }
        case WM_MOUSELEAVE:
            if (!st.dragging) {
                SetListBarHot(dd, list, false);
            }
            return false;
        case WM_CAPTURECHANGED:
            if (st.dragging) {
                st.dragging = false;
                st.tookCapture = false;
                InvalidateRect(list, nullptr, TRUE);
            }
            return false;
    }
    return false;
}

// Paints r of hdc through a bitmap: no flicker, and gdiplus and Direct2D
// paint into a bitmap reliably, unlike into a window DC
template <typename Paint>
static void PaintBuffered(HDC hdc, Rect r, Paint paint) {
    if (r.IsEmpty()) {
        return;
    }
    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = mem ? CreateMemoryBitmap(r.Size()) : nullptr;
    HGDIOBJ prev = bmp ? SelectObject(mem, bmp) : nullptr;
    if (prev) {
        Gfx* gfx = GfxCreate(mem);
        paint(gfx, Rect{0, 0, r.dx, r.dy});
        delete gfx;
        bool rtl = (GetLayout(hdc) & LAYOUT_RTL) != 0;
        BitBlt(hdc, r.x, r.y, r.dx, r.dy, mem, 0, 0, SRCCOPY | (rtl ? NOMIRRORBITMAP : 0));
        SelectObject(mem, prev);
    }
    DeleteObject(bmp);
    if (mem) {
        DeleteDC(mem);
    }
}

// A row (ADR-026): the drop-down's current item in the selection color, the
// one under the mouse or the keys in the hover step
void DropDown::PaintListItem(DRAWITEMSTRUCT* dis) {
    // the closed drop-down is all ours (PaintCtrl)
    if (dis->itemState & ODS_COMBOBOXEDIT) {
        HwndInvalidate(hwnd);
        return;
    }
    const Color* cols = CtrlPalette(ctrlSurface);
    CtrlMetrics m = DropDownMetrics(this);
    int idx = (int)dis->itemID;
    bool current = idx >= 0 && idx == listSel;
    bool hot = idx >= 0 && (dis->itemState & ODS_SELECTED) != 0;
    TempStr text;
    LRESULT n = idx >= 0 ? SendMessageW(hwnd, CB_GETLBTEXTLEN, idx, 0) : 0;
    if (n > 0) {
        WCHAR* buf = AllocArrayTemp<WCHAR>((int)n + 1);
        SendMessageW(hwnd, CB_GETLBTEXT, idx, (LPARAM)buf);
        text = ToUtf8Temp(WStr(buf, (int)n));
    }
    bool rtl = HwndIsRtl(hwnd);
    Rect area = ToRect(dis->rcItem);
    PaintBuffered(dis->hDC, area, [&](Gfx* gfx, Rect r) {
        gfx->FillRect(r, cols[kColCtrlFill]);
        Rect row = r;
        row.Inflate(-DpiScaleByDpi(m.dpi, kListRowInsetDip), -m.edge);
        Color textCol = cols[kColCtrlText];
        if (current) {
            gfx->FillRoundShape(row, (float)m.radius, cols[kColCtrlSel]);
            textCol = cols[kColCtrlSelText];
        } else if (hot) {
            gfx->FillRoundShape(row, (float)m.radius, cols[kColCtrlHover]);
        }
        Rect tr = r;
        tr.SubLR(m.padX, m.padX);
        u32 flags = gfxTextVCenter | gfxTextSingleLine | gfxTextEllipsis;
        if (rtl) {
            flags |= gfxTextRight | gfxTextRtl;
        }
        gfx->DrawText(text, tr, flags, font, textCol);
        PaintListBar(this, ListHwnd(hwnd), gfx, area);
    });
}

// The list's border in the field's edge color, into hdc in window coords
static void PaintListFrame(DropDown* dd, HWND list, HDC hdc) {
    // drawn left to right in screen-relative coords
    int saved = SaveDC(hdc);
    SetLayout(hdc, 0);
    Rect wr = HwndWindowRect(list);
    Point origin = HwndClientToScreen(list, {});
    Rect cr = HwndClientRect(list);
    if (HwndIsRtl(list)) {
        origin.x -= cr.dx;
    }
    cr.x = origin.x - wr.x;
    cr.y = origin.y - wr.y;
    ExcludeClipRect(hdc, cr.x, cr.y, cr.Right(), cr.Bottom());

    const Color* cols = CtrlPalette(dd->ctrlSurface);
    PaintBuffered(hdc, {0, 0, wr.dx, wr.dy}, [&](Gfx* gfx, Rect r) {
        gfx->FillRect(r, cols[kColCtrlEdge]);
        // the border is as wide as the non-client strip above the rows
        Rect inner = r;
        inner.Inflate(-cr.y, -cr.y);
        gfx->FillRect(inner, cols[kColCtrlFill]);
    });
    RestoreDC(hdc, saved);
}

static void PaintListNc(DropDown* dd, HWND list) {
    HDC hdc = GetWindowDC(list);
    if (!hdc) {
        return;
    }
    PaintListFrame(dd, list, hdc);
    ReleaseDC(list, hdc);
}

static bool ListMayScroll(UINT msg) {
    switch (msg) {
        case WM_VSCROLL:
        case WM_KEYDOWN:
        case WM_CHAR:
        case WM_TIMER:
        case WM_MOUSEMOVE:
        case WM_SIZE:
        case LB_SETTOPINDEX:
        case LB_SETCURSEL:
            return true;
    }
    return false;
}

static LRESULT CALLBACK ChromeListProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR data) {
    auto* dd = (DropDown*)data;
    switch (msg) {
        case WM_NCDESTROY:
            RemoveWindowSubclass(hwnd, ChromeListProc, id);
            break;
        case WM_NCPAINT:
            PaintListNc(dd, hwnd);
            return 0;
        // the opening animation shows what the list prints
        case WM_PRINT: {
            LRESULT res = DefSubclassProc(hwnd, msg, wp, lp & ~PRF_NONCLIENT);
            if (lp & PRF_NONCLIENT) {
                PaintListFrame(dd, hwnd, (HDC)wp);
            }
            return res;
        }
        case WM_ERASEBKGND: {
            Color fill = CtrlPalette(dd->ctrlSurface)[kColCtrlFill];
            Rect area = HwndClientRect(hwnd);
            PaintBuffered((HDC)wp, area, [&](Gfx* gfx, Rect r) {
                gfx->FillRect(r, fill);
                PaintListBar(dd, hwnd, gfx, area);
            });
            return TRUE;
        }
        // the item it opens on is the drop-down's current one
        case WM_WINDOWPOSCHANGING:
            if (((WINDOWPOS*)lp)->flags & SWP_SHOWWINDOW) {
                dd->listSel = CbGetCurrentSelection(dd->hwnd);
                dd->listBar = {};
            }
            break;
        case WM_MOUSEWHEEL:
            ListWheel(dd, hwnd, GET_WHEEL_DELTA_WPARAM(wp));
            UpdateListBar(dd, hwnd);
            return 0;
        case WM_LBUTTONDOWN:
        case WM_LBUTTONDBLCLK:
        case WM_LBUTTONUP:
        case WM_MOUSEMOVE:
        case WM_MOUSELEAVE:
        case WM_CAPTURECHANGED:
            if (ListBarMouse(dd, hwnd, msg, lp)) {
                UpdateListBar(dd, hwnd);
                return 0;
            }
            break;
    }
    LRESULT res = DefSubclassProc(hwnd, msg, wp, lp);
    if (ListMayScroll(msg)) {
        UpdateListBar(dd, hwnd);
    }
    return res;
}

// the closed drop-down as tall as the chrome's field: the native height follows
// the selection field's item height plus its own borders
void DropDown::FitCtrlHeight() {
    CbSetItemHeight(hwnd, 0, ListItemDy(this));
    int want = DropDownMetrics(this).dy;
    int itemDy = (int)SendMessageW(hwnd, CB_GETITEMHEIGHT, (WPARAM)-1, 0);
    for (int i = 0; i < 2; i++) {
        int delta = want - HwndWindowRect(hwnd).dy;
        if (delta == 0 || itemDy + delta <= 0) {
            break;
        }
        itemDy += delta;
        CbSetItemHeight(hwnd, -1, itemDy);
    }
    PlaceCtrlEdit();
}

void DropDown::PlaceCtrlEdit() {
    HWND edit = InnerEdit(hwnd);
    if (!edit) {
        return;
    }
    Rect r = HwndClientRect(hwnd);
    CtrlMetrics m = DropDownMetrics(this);
    int lineDy = PlatformFontMeasureText(font, StrL("Minimal")).dy;
    int dx = std::max(r.dx - m.padX - m.chevronDx, 0);
    int dy = std::min(lineDy, std::max(r.dy - 2 * m.ring, 0));
    SendMessageW(edit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, 0);
    MoveWindow(edit, m.padX, (r.dy - dy) / 2, dx, dy, TRUE);
}

void DropDown::SetCtrlHover(bool on) {
    if (on == ctrlHover) {
        return;
    }
    ctrlHover = on;
    HwndInvalidate(hwnd);
}

// An editable drop-down's press in the drawn arrow area drops the list, as a
// press on the native button does: that button is narrower than the area
static LPARAM ArrowPress(DropDown* dd, LPARAM lp) {
    HWND hwnd = dd->hwnd;
    COMBOBOXINFO info{sizeof(info)};
    if (!InnerEdit(hwnd) || !GetComboBoxInfo(hwnd, &info) || IsRectEmpty(&info.rcButton)) {
        return lp;
    }
    Rect r = HwndClientRect(hwnd);
    int dx = DropDownMetrics(dd).chevronDx;
    // the arrow is on the native button's side, mirrored or not
    RECT btn = info.rcButton;
    int x0 = btn.left > r.dx / 2 ? r.dx - dx : 0;
    int x = GET_X_LPARAM(lp);
    if (x < x0 || x >= x0 + dx) {
        return lp;
    }
    return MAKELPARAM((btn.left + btn.right) / 2, (btn.top + btn.bottom) / 2);
}

static void RefreshCtrlHover(DropDown* dd) {
    HWND over = HwndWindowFromPoint(GetCursorPosition());
    bool hover = over && (over == dd->hwnd || over == InnerEdit(dd->hwnd));
    dd->SetCtrlHover(hover);
    if (hover) TrackMouseLeave(over);
}

static LRESULT CALLBACK ChromeDropDownProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR data) {
    auto* dd = (DropDown*)data;
    switch (msg) {
        case WM_NCDESTROY:
            RemoveWindowSubclass(hwnd, ChromeDropDownProc, id);
            break;
        case WM_ERASEBKGND:
            return TRUE;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            dd->PaintCtrl(hdc);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_PRINTCLIENT:
            dd->PaintCtrl((HDC)wp);
            return 0;
        case WM_MOUSEMOVE:
            if (!dd->ctrlHover) {
                TrackMouseLeave(hwnd);
                dd->SetCtrlHover(true);
            }
            break;
        case WM_MOUSELEAVE:
            RefreshCtrlHover(dd);
            break;
        case WM_LBUTTONDOWN:
        case WM_LBUTTONDBLCLK:
            return DefSubclassProc(hwnd, msg, wp, ArrowPress(dd, lp));
        case WM_SIZE: {
            LRESULT res = DefSubclassProc(hwnd, msg, wp, lp);
            dd->PlaceCtrlEdit();
            return res;
        }
        // a style or theme change (darkmodelib's) sizes and lays the edit out natively again
        case WM_STYLECHANGED:
        case WM_THEMECHANGED:
        case WM_SETFONT: {
            LRESULT res = DefSubclassProc(hwnd, msg, wp, lp);
            dd->FitCtrlHeight();
            return res;
        }
        case WM_SETFOCUS:
        case WM_KILLFOCUS:
        case WM_ENABLE:
        case WM_SETTEXT:
        case CB_SETCURSEL: {
            LRESULT res = DefSubclassProc(hwnd, msg, wp, lp);
            HwndInvalidate(hwnd);
            return res;
        }
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
}

static void ChromeEditHover(HWND edit, UINT msg) {
    HWND combo = GetParent(edit);
    if (!combo || InnerEdit(combo) != edit) {
        return;
    }
    auto* dd = (DropDown*)ControlFromHwnd(combo);
    if (!dd || dd->ctrlSurface == CtrlSurface::None) {
        return;
    }
    if (msg == WM_MOUSEMOVE && !dd->ctrlHover) {
        TrackMouseLeave(edit);
        dd->SetCtrlHover(true);
    } else if (msg == WM_MOUSELEAVE) {
        RefreshCtrlHover(dd);
    }
}

static LRESULT CALLBACK DropDownEditProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR) {
    if (HandleTestEditClipboard(hwnd, msg)) {
        return 0;
    }
    if (msg == WM_CHAR && EditHandleCtrlBack(hwnd, wp)) {
        return 0;
    }
    if (msg == WM_MOUSEMOVE || msg == WM_MOUSELEAVE) {
        ChromeEditHover(hwnd, msg);
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
}

static int DropDownListWidth(DropDown* dd, const CtrlMetrics& m) {
    int textDx = PlatformFontMeasureText(dd->font, StrL("Minimal")).dx;
    for (int i = 0; i < len(dd->items); i++) {
        textDx = std::max(textDx, MeasureLabel(dd->font, dd->items[i]).dx);
    }
    return textDx + m.padX * 2 + m.chevronDx;
}

void DropDown::OnCommand(ControlBase::CommandEvent* ev) {
    auto code = HIWORD(ev->wparam);
    if (code == CBN_DROPDOWN && sizeToSelection) {
        // The popup still needs room for the longest choice.
        SendMessageW(hwnd, CB_SETDROPPEDWIDTH, DropDownListWidth(this, DropDownMetrics(this)), 0);
    }
    // the chrome look shows focus and the open list
    bool repaint = code == CBN_SETFOCUS || code == CBN_KILLFOCUS || code == CBN_DROPDOWN || code == CBN_CLOSEUP;
    if (ctrlSurface != CtrlSurface::None && repaint) {
        // The native popup can take capture and cancel leave tracking.
        if (code == CBN_CLOSEUP) RefreshCtrlHover(this);
        HwndInvalidate(hwnd);
    }
    if (suppressNotify) {
        return;
    }
    if (code == CBN_EDITCHANGE && onTextChanged.IsValid()) {
        onTextChanged.Call();
        ev->didHandle = true;
        return;
    }
    if ((code == CBN_SELCHANGE) && onSelectionChanged.IsValid()) {
        onSelectionChanged.Call();
        // must leave didHandle false or else the drop-down list will not close
    }
    if (code == CBN_CLOSEUP && onCloseUp.IsValid()) {
        onCloseUp.Call();
    }
}

static int ColorSwatchItemDy(PlatformFont* font) {
    return PlatformFontMeasureText(font, StrL("Mg")).dy + DpiScale(6);
}

static void PaintCheckerSwatch(Gfx* gfx, Rect r) {
    gfx->FillRect(r, MkRgb(240, 240, 240));
    int s = std::max(r.dx / 4, 2);
    Color dark = MkRgb(180, 180, 180);
    for (int y = 0; y < r.dy; y += s) {
        for (int x = 0; x < r.dx; x += s) {
            if (((x / s) + (y / s)) & 1) {
                int dx = std::min(s, r.dx - x);
                int dy = std::min(s, r.dy - y);
                gfx->FillRect({r.x + x, r.y + y, dx, dy}, dark);
            }
        }
    }
}

static void DrawColorSwatchItem(DropDown* w, DRAWITEMSTRUCT* dis) {
    if (dis->itemID == (UINT)-1) {
        return;
    }
    // Combo owner-draw is a native list DC; GfxHdc paints immediately and
    // does not need Direct2D BindDC (which fails on some 24-bit combo DCs).
    GfxHdc gfx(dis->hDC);
    Rect rc = ToRect(dis->rcItem);
    bool selected = (dis->itemState & ODS_SELECTED) != 0;
    Color bg =
        selected ? GetSysColor(COLOR_HIGHLIGHT) : (IsSpecialColor(w->bgColor) ? GetSysColor(COLOR_WINDOW) : w->bgColor);
    Color txt = selected ? GetSysColor(COLOR_HIGHLIGHTTEXT)
                         : (IsSpecialColor(w->textColor) ? GetSysColor(COLOR_WINDOWTEXT) : w->textColor);
    gfx.FillRect(rc, bg);

    int pad = DpiScale(3);
    int sw = std::max(rc.dy - (2 * pad), 8);
    Rect swatch{rc.x + pad, rc.y + ((rc.dy - sw) / 2), sw, sw};
    Color col = kColorTransparent;
    if ((int)dis->itemID < len(w->itemColors)) {
        col = w->itemColors[(int)dis->itemID];
    }
    if (col == kColorTransparent || ColorSkipsPaint(col)) {
        PaintCheckerSwatch(&gfx, swatch);
    } else {
        gfx.FillRect(swatch, col);
    }
    gfx.DrawRect(swatch, MkRgb(80, 80, 80), 1);

    Str name;
    if ((int)dis->itemID < len(w->items)) {
        name = w->items[(int)dis->itemID];
    }
    if (name && w->font) {
        int gap = DpiScale(6);
        Rect textRc{swatch.x + swatch.dx + gap, rc.y, rc.Right() - (swatch.x + swatch.dx + gap + pad), rc.dy};
        gfx.DrawText(name, textRc, gfxTextVCenter | gfxTextSingleLine | gfxTextEllipsis, w->font, txt);
    }
    if (dis->itemState & ODS_FOCUS) {
        gfx.DrawFocusRect(rc);
    }
}

void DropDown::OnMessageReflect(ControlBase::MessageReflectEvent* ev) {
    if (colorSwatches && ev->msg == WM_MEASUREITEM) {
        auto* mis = (MEASUREITEMSTRUCT*)ev->lparam;
        if (mis->CtlType == ODT_COMBOBOX || mis->CtlType == ODT_LISTBOX) {
            mis->itemHeight = (UINT)ColorSwatchItemDy(font);
            ev->result = TRUE;
        }
        return;
    }
    if (colorSwatches && ev->msg == WM_DRAWITEM) {
        auto* dis = (DRAWITEMSTRUCT*)ev->lparam;
        if (dis->CtlType == ODT_COMBOBOX || dis->CtlType == ODT_LISTBOX) {
            DrawColorSwatchItem(this, dis);
            ev->result = TRUE;
        }
        return;
    }
    // the open list's rows: the combo box passes them on to its parent, which reflects them here
    if (ctrlSurface != CtrlSurface::None && ev->msg == WM_DRAWITEM) {
        PaintListItem((DRAWITEMSTRUCT*)ev->lparam);
        ev->result = TRUE;
        return;
    }
    if (ev->msg == WM_CTLCOLOREDIT || ev->msg == WM_CTLCOLORSTATIC || ev->msg == WM_CTLCOLORLISTBOX) {
        HDC hdc = (HDC)ev->wparam;
        if (!IsSpecialColor(textColor)) {
            SetTextColor(hdc, textColor);
        }
        if (!IsSpecialColor(bgColor)) {
            SetBkColor(hdc, bgColor);
            SetBkMode(hdc, OPAQUE);
        }
        ev->result = (LRESULT)BackgroundBrush();
    }
}

HWND DropDown::Create(const CreateArgs& args) {
    onCommand = MkMethod1<DropDown, ControlBase::CommandEvent*, &DropDown::OnCommand>(this);
    onMessageReflect = MkMethod1<DropDown, ControlBase::MessageReflectEvent*, &DropDown::OnMessageReflect>(this);
    colorSwatches = args.colorSwatches;
    CreateControlArgs cargs;
    cargs.parent = args.parent;
    cargs.isRtl = args.isRtl;
    cargs.style = WS_CHILD | WS_VISIBLE | WS_TABSTOP;
    if (args.isEditable) {
        cargs.style |= CBS_DROPDOWN | CBS_AUTOHSCROLL;
    } else {
        cargs.style |= CBS_DROPDOWNLIST;
    }
    // a chrome drop-down's list draws its own scroll bar (ListBar)
    if (args.ctrlSurface == CtrlSurface::None) {
        cargs.style |= WS_VSCROLL;
    }
    if (colorSwatches) {
        cargs.style |= CBS_OWNERDRAWFIXED | CBS_HASSTRINGS;
        static UINT nextId = 0x500;
        cargs.ctrlId = (HMENU)(INT_PTR)nextId++;
    }
    if (args.ctrlSurface != CtrlSurface::None) {
        cargs.style |= CBS_OWNERDRAWFIXED | CBS_HASSTRINGS;
    }
    cargs.className = WC_COMBOBOX;
    cargs.font = args.font;

    ControlBase::CreateControl(cargs);
    if (!hwnd) {
        return nullptr;
    }

    // SetDropDownItems(hwnd, items);
    if (HWND hwndEdit = CbEditHwnd(hwnd)) {
        SetWindowSubclass(hwnd, DropDownProc, 0, (DWORD_PTR)hwndEdit);
        SetWindowSubclass(hwndEdit, DropDownEditProc, 0, 0);
    }
    CbSetCurrentSelection(hwnd, -1);
    CbSetMinVisible(hwnd, 10);
    if (colorSwatches) {
        int dy = ColorSwatchItemDy(font);
        CbSetItemHeight(hwnd, 0, dy);
        CbSetItemHeight(hwnd, -1, dy);
    }
    ctrlSurface = args.ctrlSurface;
    if (ctrlSurface != CtrlSurface::None) {
        SetWindowSubclass(hwnd, ChromeDropDownProc, 1, (DWORD_PTR)this);
        if (HWND list = ListHwnd(hwnd)) {
            SetWindowSubclass(list, ChromeListProc, 1, (DWORD_PTR)this);
        }
        ApplyCtrlColors(this);
        FitCtrlHeight();
    }

    SizeToIdealSize(this);
    return hwnd;
}

// Editable combos keep the keyboard focus on the inner Edit. Focusing the
// ComboBox HWND itself uses the main accelerator table, so a leftover F from
// Ctrl+F can fire CmdToggleFullscreen and take focus away.
void DropDown::SetFocus() {
    HWND edit = CbEditHwnd(hwnd);
    HwndSetFocus(edit ? edit : hwnd);
}

bool DropDown::IsFocused() const {
    if (!hwnd) {
        return false;
    }
    if (HwndIsFocused(hwnd)) {
        return true;
    }
    HWND edit = CbEditHwnd(hwnd);
    return edit && HwndIsFocused(edit);
}

void DropDown::SetItems(StrVec& newItems) {
    items.Reset();
    VecReset(itemColors);
    int n = len(newItems);
    for (int i = 0; i < n; i++) {
        Str s = newItems[i];
        items.Append(s);
    }
    SetDropDownItems(hwnd, items);
    CbSetCurrentSelection(hwnd, -1);
}

// Rebuild the list under a user who is still typing, e.g. the find history
// growing while find-as-you-type runs. Do not go through SetItems: both the
// CB_RESETCONTENT it starts with and the CbSetCurrentSelection(-1) it ends
// with empty a CBS_DROPDOWN edit.
void DropDown::SetItemsKeepText(StrVec& newItems) {
    Str cur = str::Dup(GetTextTemp());
    int selStart = 0, selEnd = 0;
    CbEditGetSelection(hwnd, selStart, selEnd);
    bool prev = suppressNotify;
    suppressNotify = true;

    items.Reset();
    VecReset(itemColors);
    int nItems = len(newItems);
    for (int i = 0; i < nItems; i++) {
        items.Append(newItems[i]);
    }
    ReplaceDropDownItems(hwnd, items);

    // dropping the list selection empties the edit; put the text back. The
    // text is what the box means now - the list index it came from is stale
    // once the list is rebuilt.
    if (!str::Eq(GetTextTemp(), cur)) {
        SetText(cur);
        int n = len(cur);
        if (selStart > n) {
            selStart = n;
        }
        if (selEnd > n) {
            selEnd = n;
        }
        CbEditSelectText(hwnd, selStart, selEnd);
    }
    str::Free(cur);
    suppressNotify = prev;
}

static void DropDownItemsFromStringArray(StrVec& items, SeqStrings strings) {
    for (Str s = SeqStrFirst(strings); len(s) > 0; s = SeqStrNext(s)) {
        items.Append(s);
    }
}

void DropDown::SetItemsSeqStrings(SeqStrings items) {
    StrVec strings;
    DropDownItemsFromStringArray(strings, items);
    SetItems(strings);
}

void DropDown::ScaleForDpi(int fromDpi, int toDpi) {
    idealDx = MulDiv(idealDx, toDpi, fromDpi);
    maxDx = MulDiv(maxDx, toDpi, fromDpi);
    ControlBase::ScaleForDpi(fromDpi, toDpi);
}

Size DropDown::GetIdealSize() {
    if (ctrlSurface != CtrlSurface::None) {
        CtrlMetrics m = DropDownMetrics(this);
        int sel = sizeToSelection ? CbGetCurrentSelection(this) : -1;
        int dx;
        if (sel >= 0 && sel < len(items)) {
            bool compact = sel == compactItem.index;
            Str label = compact ? compactItem.label : items[sel];
            int content = MeasureLabel(font, label).dx;
            if (compact && compactItem.iconDx) {
                content += compactItem.iconDx;
                if (label) content += DpiScaleByDpi(m.dpi, kCtrlGapDip);
            }
            dx = content + m.padX * 2 + m.chevronDx;
        } else {
            dx = DropDownListWidth(this, m);
        }
        if (idealDx > 0 && dx < idealDx) {
            dx = idealDx;
        }
        if (maxDx > 0 && dx > maxDx) {
            dx = maxDx;
        }
        return {dx, m.dy};
    }

    Size s1 = PlatformFontMeasureText(font, StrL("Minimal"));
    int n = len(items);
    for (int i = 0; i < n; i++) {
        Str s = items[i];
        Size s2 = PlatformFontMeasureText(font, s);
        s1.dx = std::max(s1.dx, s2.dx);
        s1.dy = std::max(s1.dy, s2.dy);
    }
    // TODO: not sure if I want scrollbar. Only needed if a lot of items
    int dxPad = DpiGetSystemMetrics(SM_CXVSCROLL);
    int dx = s1.dx + dxPad + DpiScale(8);
    if (idealDx > 0 && dx < idealDx) {
        dx = idealDx;
    }
    if (maxDx > 0 && dx > maxDx) {
        dx = maxDx;
    }
    if (colorSwatches) {
        dx += s1.dy + DpiScale(10);
    }
    // TODO: 5 is a guessed number.
    int dyPad = DpiScale(4);
    int dy = s1.dy + dyPad;
    Rect rc = HwndWindowRect(hwnd);
    dy = std::max(rc.dy, dy);
    return {dx, dy};
}

void DropDown::SetCursorId(LPWSTR id) {
    cursorId = id;
}

// the base/Win.h combo box helpers, taking the control instead of its HWND
static HWND HwndOf(DropDown* dd) {
    return dd ? dd->hwnd : nullptr;
}

void CbSetCueBanner(DropDown* dd, Str s) {
    CbSetCueBanner(HwndOf(dd), s);
}

int CbGetTextLen(DropDown* dd) {
    return CbGetTextLen(HwndOf(dd));
}

bool CbIsDropped(DropDown* dd) {
    return CbIsDropped(HwndOf(dd));
}

// Handle Alt+arrows without relying on a native dialog message loop.
bool CbHandleAltArrow(DropDown* dd, KeyEvent* ev) {
    if (!dd || !ev->isAlt || ev->isCtrl || ev->isShift || (ev->vkey != VK_DOWN && ev->vkey != VK_UP)) {
        return false;
    }
    HWND hwnd = HwndOf(dd);
    if (!hwnd || (ev->hwnd != hwnd && ev->hwnd != CbEditHwnd(dd))) {
        return false;
    }
    SendMessageW(hwnd, CB_SHOWDROPDOWN, ev->vkey == VK_DOWN, 0);
    return true;
}

int CbGetCurrentSelection(DropDown* dd) {
    return CbGetCurrentSelection(HwndOf(dd));
}

void CbSetCurrentSelection(DropDown* dd, int n) {
    if (!dd) {
        return;
    }
    if (n < 0) {
        CbSetCurrentSelection(dd->hwnd, -1);
        return;
    }
    ReportIf(n >= len(dd->items));
    CbSetCurrentSelection(dd->hwnd, n);
}

HWND CbEditHwnd(DropDown* dd) {
    return CbEditHwnd(HwndOf(dd));
}

void CbEditSelectAll(DropDown* dd) {
    CbEditSelectAll(HwndOf(dd));
}

void CbEditSelectText(DropDown* dd, int start, int end) {
    CbEditSelectText(HwndOf(dd), start, end);
}

void CbEditGetSelection(DropDown* dd, int& start, int& end) {
    CbEditGetSelection(HwndOf(dd), start, end);
}

void CbEditSetModified(DropDown* dd, bool on) {
    CbEditSetModified(HwndOf(dd), on);
}

bool CbEditIsModified(DropDown* dd) {
    return CbEditIsModified(HwndOf(dd));
}
