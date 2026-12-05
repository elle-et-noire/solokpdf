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

// On WM_SIZE a combo box re-sets its edit's text (to the same string) and
// leaves all of it selected. Any relayout around us - the find bar's "n / m"
// slot widening as the count comes in - would then wipe out what the user is
// typing, so put the caret back where it was (issue #6068).
static LRESULT CALLBACK DropDownProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR) {
    if (IsTestClipboardMode() && (msg == WM_COPY || msg == WM_CUT || msg == WM_PASTE)) {
        COMBOBOXINFO info{};
        info.cbSize = sizeof(info);
        if (GetComboBoxInfo(hwnd, &info) && info.hwndItem) {
            HandleTestEditClipboard(info.hwndItem, msg);
        }
        return 0;
    }
    if (msg != WM_SIZE) {
        return DefSubclassProc(hwnd, msg, wp, lp);
    }
    int start = 0, end = 0;
    CbEditGetSelection(hwnd, start, end);
    LRESULT res = DefSubclassProc(hwnd, msg, wp, lp);
    CbEditSelectText(hwnd, start, end);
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

// Paints the whole control in place of the native frame and arrow: the shared
// frame, the chevron and, for a list drop-down, the selected item. An editable
// one's edit paints itself in the field's colors (OnMessageReflect)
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
    look.pressed = CbIsDropped(hwnd);
    look.hover = ctrlHover;
    // a list drop-down acts like a button; an editable one is a field
    CtrlRole role = edit ? CtrlRole::Field : CtrlRole::DropDown;

    Color fill = (edit && !IsSpecialColor(bgColor)) ? bgColor : kColorUnset;
    // a list drop-down shows its item too
    Str text = edit ? Str() : GetTextTemp();
    u32 extra = MurmurHash2(text) ^ (u32)rtl ^ (u32)(uintptr_t)font;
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
            gfx->DrawText(text, tr, flags, font, textCol);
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

// the closed drop-down as tall as the chrome's field: the native height follows
// the selection field's item height plus its own borders
void DropDown::FitCtrlHeight() {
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

// an editable drop-down's edit: inside the frame, the text padX from the
// outer edge, vertically centered, the arrow area left free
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
    if (!on) {
        // the mouse may have gone from the edit to the arrow, or the other way
        on = HwndWindowRect(hwnd).Contains(GetCursorPosition());
    }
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

static void TrackLeave(HWND hwnd) {
    TrackMouseLeave(hwnd);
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
                TrackLeave(hwnd);
                dd->SetCtrlHover(true);
            }
            break;
        case WM_MOUSELEAVE:
            dd->SetCtrlHover(false);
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

// the edit of an editable chrome drop-down passes its hover to the drop-down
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
        TrackLeave(edit);
        dd->SetCtrlHover(true);
    } else if (msg == WM_MOUSELEAVE) {
        dd->SetCtrlHover(false);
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

void DropDown::OnCommand(ControlBase::CommandEvent* ev) {
    auto code = HIWORD(ev->wparam);
    // the chrome look shows focus and the open list
    bool repaint = code == CBN_SETFOCUS || code == CBN_KILLFOCUS || code == CBN_DROPDOWN || code == CBN_CLOSEUP;
    if (ctrlSurface != CtrlSurface::None && repaint) {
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
        cargs.style |= CBS_DROPDOWN | CBS_AUTOHSCROLL | WS_VSCROLL;
    } else {
        cargs.style |= CBS_DROPDOWNLIST | WS_VSCROLL;
    }
    if (colorSwatches) {
        cargs.style |= CBS_OWNERDRAWFIXED | CBS_HASSTRINGS;
        static UINT nextId = 0x500;
        cargs.ctrlId = (HMENU)(INT_PTR)nextId++;
    }
    cargs.className = WC_COMBOBOX;
    cargs.font = args.font;

    ControlBase::CreateControl(cargs);
    if (!hwnd) {
        return nullptr;
    }

    // SetDropDownItems(hwnd, items);
    if (HWND hwndEdit = CbEditHwnd(hwnd)) {
        SetWindowSubclass(hwnd, DropDownProc, 0, 0);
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

Size DropDown::GetIdealSize() {
    Size s1 = PlatformFontMeasureText(font, StrL("Minimal"));
    if (ctrlSurface != CtrlSurface::None) {
        // the chrome look's height and padding (ChromeCtrl.h)
        CtrlMetrics m = DropDownMetrics(this);
        int textDx = s1.dx;
        for (int i = 0; i < len(items); i++) {
            textDx = std::max(textDx, MeasureLabel(font, items[i]).dx);
        }
        int dx = textDx + m.padX * 2 + m.chevronDx;
        if (idealDx > 0 && dx < idealDx) {
            dx = idealDx;
        }
        if (maxDx > 0 && dx > maxDx) {
            dx = maxDx;
        }
        return {dx, m.dy};
    }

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
