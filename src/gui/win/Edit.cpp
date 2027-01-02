/* Copyright 2024 the SumatraPDF project authors (see AUTHORS file).
   License: Simplified BSD (see COPYING.BSD) */

#include "base/Base.h"
#include "base/AutoWin.h"
#include "base/Win.h"
#include "base/UITask.h"
#include "gui/Dpi.h"

#include "gui/UIModels.h"

#include "gui/Layout.h"
#include "gui/PlatformFont.h"
#include "gui/GuiColors.h"
#include "gui/Gfx.h"
#include "gui/win/WinGui.h"
#include "gui/win/ChromeCtrl.h"

//--- Edit

// the base/Win.h edit helpers, taking the control instead of its HWND
static HWND HwndOf(Edit* e) {
    return e ? e->hwnd : nullptr;
}

void EditSelectAll(Edit* e) {
    EditSelectAll(HwndOf(e));
}

void EditSelectText(Edit* e, int start, int end) {
    EditSelectText(HwndOf(e), start, end);
}

void EditGetSelection(Edit* e, int& start, int& end) {
    EditGetSelection(HwndOf(e), start, end);
}

void EditSetCursorPos(Edit* e, int pos) {
    EditSetCursorPos(HwndOf(e), pos);
}

void EditSetCursorPosAtEnd(Edit* e) {
    EditSetCursorPosAtEnd(HwndOf(e));
}

int EditGetTextLen(Edit* e) {
    return EditGetTextLen(HwndOf(e));
}

void EditSetModified(Edit* e, bool on) {
    EditSetModified(HwndOf(e), on);
}

bool EditIsModified(Edit* e) {
    return EditIsModified(HwndOf(e));
}

void EditSetCueText(Edit* e, Str s) {
    if (!e) {
        return;
    }
    str::ReplaceWithCopy(&e->cueText, s);
    EditSetCueText(HwndOf(e), e->cueText);
    if (len(e->uiaName) > 0) {
        HwndSetUiaName(HwndOf(e), e->uiaName);
    }
    if (e->cueColor != kColorUnset) {
        HwndInvalidate(e->hwnd);
    }
}

// names the field for screen readers; later placeholders don't rename it
void EditSetUiaName(Edit* e, Str name) {
    if (!e) {
        return;
    }
    str::ReplaceWithCopy(&e->uiaName, name);
    HwndSetUiaName(HwndOf(e), e->uiaName);
}

void EditSetMargins(Edit* e, int left, int right) {
    EditSetMargins(HwndOf(e), left, right);
}

void EditSetNumbersOnly(Edit* e, bool on) {
    EditSetNumbersOnly(HwndOf(e), on);
}

void EditSetPasswordVisible(Edit* e, bool show) {
    EditSetPasswordVisible(HwndOf(e), show);
}

void EditSetFocus(Edit* e) {
    HwndSetFocus(HwndOf(e));
}

// after the current mouse/focus message so the edit's default processing
// does not undo the selection
static void DelayedEditSelectAll(HWND hwnd) {
    if (hwnd && ::IsWindow(hwnd)) {
        EditSelectAll(hwnd);
    }
}

void PostDelayedEditSelectAll(HWND hwnd) {
    if (!hwnd) {
        return;
    }
    uitask::Post(MkFunc0(DelayedEditSelectAll, hwnd), "DelayedEditSelectAll");
}

// https://docs.microsoft.com/en-us/windows/win32/controls/edit-controls

// TODO:
// - expose EN_UPDATE
// https://docs.microsoft.com/en-us/windows/win32/controls/en-update
// - fuller border decorations via WM_NCCALCSIZE / WM_NCPAINT / WM_NCHITTEST
//   etc., http://www.catch22.net/tuts/insert-buttons-edit-control

static Kind kindEdit = "edit";

// 1px non-client underline for withBottomBorder (must not sit in the client
// area: edit client paint on typing would overwrite a WM_PAINT GetDC line)
static constexpr int kEditBottomBorderDy = 1;

// space between the text and the left / right edges of the client area, in
// (already DPI-scaled) pixels
// the placeholder text shown while the edit is empty
static int EditWidthForChars(PlatformFont* font, int nChars) {
    if (nChars <= 0) {
        return 0;
    }
    return font->averageCharWidth * nChars;
}

Edit::Edit() {
    kind = kindEdit;
}

Edit::~Edit() {
    str::Free(cueText);
    str::Free(uiaName);
    // DeleteObject(bgBrush);
}

// null restores the edit's own cursor (I-beam). Must not be done with
// GCLP_HCURSOR: that is per window class (WC_EDIT), i.e. every edit in the
// process, so one edit would change the cursor of all the others
void Edit::SetCursorId(LPWSTR id) {
    cursorId = id;
}

void Edit::SetCueColor(Color col) {
    cueColor = col;
    HwndInvalidate(hwnd);
}

// Native cue banners ignore the edit's text color.
void Edit::PaintCue(HDC dc) {
    if (!dc || cueColor == kColorUnset || len(cueText) == 0 || imeComposing || GetWindowTextLengthW(hwnd) > 0) {
        return;
    }
    LONG style = GetWindowLongW(hwnd, GWL_STYLE);
    bool multiline = (style & ES_MULTILINE) != 0;
    int saved = SaveDC(dc);
    if (!multiline) {
        // Cover the native cue before drawing its themed replacement.
        HBRUSH bg = BackgroundBrush();
        if (HwndIsFocused(hwnd) || !bg) {
            RestoreDC(dc, saved);
            return;
        }
        RECT client{};
        GetClientRect(hwnd, &client);
        FillRect(dc, &client, bg);
    }
    RECT textRc{};
    SendMessageW(hwnd, EM_GETRECT, 0, (LPARAM)&textRc);
    SelectObject(dc, GetHFont());
    SetTextColor(dc, cueColor);
    SetBkMode(dc, TRANSPARENT);
    WStr text = ToWStrTemp(cueText);
    UINT flags = DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
    flags |= multiline ? DT_TOP : DT_VCENTER;
    if (style & ES_RIGHT) {
        flags |= DT_RIGHT;
    } else if (style & ES_CENTER) {
        flags |= DT_CENTER;
    }
    if (HwndIsRtl(hwnd)) {
        flags |= DT_RTLREADING;
    }
    DrawTextW(dc, text.s, len(text), &textRc, flags);
    RestoreDC(dc, saved);
}

// preferred GetIdealSize width ≈ nChars average character widths (0 clears)
// set preferred / max width to ~nChars average character widths (0 clears)
void Edit::SetIdealWidthChars(int nChars) {
    if (!hwnd || nChars <= 0) {
        idealDx = 0;
        return;
    }
    idealDx = EditWidthForChars(font, nChars);
}

// cap GetIdealSize width at ≈ nChars average character widths (0 clears)
void Edit::SetMaxWidthChars(int nChars) {
    if (!hwnd || nChars <= 0) {
        maxDx = 0;
        return;
    }
    maxDx = EditWidthForChars(font, nChars);
}

void Edit::SetIdealWidthFromText(Str s, int extraPx) {
    if (!hwnd || len(s) == 0) {
        return;
    }
    HDC dc = GetDC(hwnd);
    Size sz;
    {
        AutoRestoreFont selectFont(dc, GetHFont());
        // GetTextExtent, not HwndMeasureText: DT_EDITCONTROL underestimates digits
        sz = HdcGetTextExtentPoint32(dc, s);
    }
    ReleaseDC(hwnd, dc);
    idealDx = sz.dx + extraPx;
}

// a multi-line chrome field: the strip its frame shows the scroll position in (DIP)
constexpr int kScrollMarkDxDip = 3;

static bool IsCtrlField(Edit* e) {
    return e->ctrlSurface != CtrlSurface::None;
}

static bool IsMultiLine(HWND hwnd) {
    return (GetWindowStyle(hwnd) & ES_MULTILINE) != 0;
}

static bool IsNoWrap(HWND hwnd) {
    DWORD style = GetWindowStyle(hwnd);
    return (style & ES_MULTILINE) && (style & ES_AUTOHSCROLL);
}

static int ScrollMarkDx(HWND hwnd) {
    return DpiScaleByDpi(DpiGetForHwnd(hwnd), kScrollMarkDxDip);
}

// The vertical mark is where Windows puts the scroll bar: on the left in an RTL
// UI, where an edit made WS_EX_LAYOUTRTL gets WS_EX_LEFTSCROLLBAR instead
static bool MarkOnLeft(HWND hwnd) {
    return (GetWindowLongW(hwnd, GWL_EXSTYLE) & WS_EX_LEFTSCROLLBAR) != 0;
}

static CtrlMetrics FieldMetrics(Edit* e) {
    return GetCtrlMetrics(CtrlRole::Field, e->font, DpiGetForHwnd(e->hwnd));
}

// The text sits padX from the outer edge, the frame taking ring of it. A
// multi-line field's text rect (ApplyTextPadding) replaces the margins
static void ApplyFieldPadding(Edit* e) {
    CtrlMetrics m = FieldMetrics(e);
    if (!IsMultiLine(e->hwnd)) {
        int pad = std::max(m.padX - m.ring, 0);
        EditSetMargins(e->hwnd, pad, pad);
        return;
    }
    EditSetMargins(e->hwnd, 0, 0);
    e->textPadding = std::max(m.padY - m.ring, 0);
    e->ApplyTextPadding();
}

static void RedrawFrame(HWND hwnd) {
    RedrawWindow(hwnd, nullptr, nullptr, RDW_FRAME | RDW_INVALIDATE);
}

static bool MayScroll(UINT msg) {
    switch (msg) {
        case WM_KEYDOWN:
        case WM_CHAR:
        case WM_SETTEXT:
        case WM_SIZE:
        case WM_LBUTTONUP:
        case WM_PASTE:
        case WM_CUT:
        case WM_UNDO:
        case WM_IME_COMPOSITION:
        case WM_IME_ENDCOMPOSITION:
        case EM_REPLACESEL:
        case EM_LINESCROLL:
        case EM_SCROLL:
        case EM_SCROLLCARET:
        case EM_SETSEL:
            return true;
        case WM_MOUSEMOVE:
            return (GetKeyState(VK_LBUTTON) & 0x8000) != 0;
    }
    return false;
}

// A multi-line field's scroll mark, in window coords as drawn left to right:
// the strip its frame shows it in, the track and the mark
struct ScrollMarkGeom {
    Rect strip;
    Rect track;
    Rect mark;
    int lines = 0;
    int shown = 0;
    int first = 0;
};

// false while every line shows
static bool GetScrollMark(Edit* e, ScrollMarkGeom* g) {
    HWND hwnd = e->hwnd;
    if (!IsMultiLine(hwnd)) {
        return false;
    }
    int lineDy = e->LineDy();
    g->lines = (int)SendMessageW(hwnd, EM_GETLINECOUNT, 0, 0);
    RECT textRc{};
    SendMessageW(hwnd, EM_GETRECT, 0, (LPARAM)&textRc);
    g->shown = lineDy > 0 ? (textRc.bottom - textRc.top) / lineDy : 0;
    if (g->shown <= 0 || g->lines <= g->shown) {
        return false;
    }
    g->first = (int)SendMessageW(hwnd, EM_GETFIRSTVISIBLELINE, 0, 0);
    Rect wr = HwndWindowRect(hwnd);
    CtrlMetrics m = FieldMetrics(e);
    int markDx = ScrollMarkDx(hwnd);
    bool left = MarkOnLeft(hwnd);
    g->strip = {left ? 0 : wr.dx - m.ring - markDx, 0, m.ring + markDx, wr.dy};
    // it ends above the sideways mark's strip, on the strip's side toward the text
    int bottom = IsNoWrap(hwnd) ? wr.dy - m.ring - markDx : wr.dy - m.padY;
    int trackX = left ? m.ring + m.edge : g->strip.x;
    g->track = {trackX, m.padY, markDx - m.edge, bottom - m.padY};
    int range = g->lines - g->shown;
    int markDy = std::max(g->track.dy * g->shown / g->lines, markDx);
    int y = g->track.y + (g->track.dy - markDy) * std::min(g->first, range) / range;
    g->mark = {g->track.x, y, g->track.dx, markDy};
    return true;
}

// a screen point in the window's coords as drawn left to right
static Point WindowPointLtr(HWND hwnd, Point screen) {
    Rect wr = HwndWindowRect(hwnd);
    int x = HwndIsRtl(hwnd) ? wr.Right() - 1 - screen.x : screen.x - wr.x;
    return {x, screen.y - wr.y};
}

// Mouse on the scroll mark (ADR-024): a press on the track pages, on the mark
// starts a drag that scrolls the lines as far as the mark moves
static bool ScrollMarkMouse(Edit* e, ControlBase::WndProcEvent* ev) {
    HWND hwnd = ev->hwnd;
    ScrollMarkGeom g;
    switch (ev->msg) {
        case WM_MOUSEWHEEL: {
            if (!GetScrollMark(e, &g)) {
                return false;
            }
            int delta = GET_WHEEL_DELTA_WPARAM(ev->wparam);
            int top = CtrlWheelTop(delta, g.first, g.shown, g.lines - g.shown, e->wheelRest);
            if (top != g.first) {
                SendMessageW(hwnd, EM_LINESCROLL, 0, top - g.first);
                e->UpdateScrollMark();
            }
            ev->result = 0;
            return true;
        }
        case WM_NCHITTEST: {
            if (!GetScrollMark(e, &g)) {
                return false;
            }
            // the strip is a few px: the mark's width of the text margin counts too
            Rect hit = g.strip;
            if (!MarkOnLeft(hwnd)) {
                hit.x -= g.track.dx;
            }
            hit.dx += g.track.dx;
            Point pt = WindowPointLtr(hwnd, {GET_X_LPARAM(ev->lparam), GET_Y_LPARAM(ev->lparam)});
            if (!hit.Contains(pt)) {
                return false;
            }
            ev->result = HTVSCROLL;
            return true;
        }
        case WM_NCLBUTTONDOWN: {
            if (ev->wparam != HTVSCROLL) {
                return false;
            }
            if (GetScrollMark(e, &g)) {
                int y = WindowPointLtr(hwnd, {GET_X_LPARAM(ev->lparam), GET_Y_LPARAM(ev->lparam)}).y;
                if (y < g.mark.y || y >= g.mark.y + g.mark.dy) {
                    SendMessageW(hwnd, EM_SCROLL, y < g.mark.y ? SB_PAGEUP : SB_PAGEDOWN, 0);
                } else {
                    e->scrollMarkDrag = true;
                    e->scrollMarkDragY = GET_Y_LPARAM(ev->lparam);
                    e->scrollMarkDragFirst = g.first;
                    SetCapture(hwnd);
                }
                e->UpdateScrollMark();
            }
            ev->result = 0;
            return true;
        }
        case WM_MOUSEMOVE: {
            if (!e->scrollMarkDrag) {
                return false;
            }
            if (GetScrollMark(e, &g)) {
                Point pt = HwndClientToScreen(hwnd, {GET_X_LPARAM(ev->lparam), GET_Y_LPARAM(ev->lparam)});
                int span = g.track.dy - g.mark.dy;
                int range = g.lines - g.shown;
                int moved = span > 0 ? MulDiv(pt.y - e->scrollMarkDragY, range, span) : 0;
                int want = std::clamp(e->scrollMarkDragFirst + moved, 0, range);
                if (want != g.first) {
                    SendMessageW(hwnd, EM_LINESCROLL, 0, want - g.first);
                }
                e->UpdateScrollMark();
            }
            ev->result = 0;
            return true;
        }
        case WM_LBUTTONUP: {
            if (!e->scrollMarkDrag) {
                return false;
            }
            e->scrollMarkDrag = false;
            ReleaseCapture();
            ev->result = 0;
            return true;
        }
        case WM_CAPTURECHANGED:
            e->scrollMarkDrag = false;
            return false;
    }
    return false;
}

static int TextDx(Edit* e) {
    if (e->textDx >= 0) {
        return e->textDx;
    }
    TempWStr s = ToWStrTemp(HwndGetTextTemp(e->hwnd));
    RECT rc{};
    HDC dc = GetDC(e->hwnd);
    {
        AutoRestoreFont selectFont(dc, e->GetHFont());
        DrawTextW(dc, s.s, len(s), &rc, DT_CALCRECT | DT_NOPREFIX | DT_EXPANDTABS);
    }
    ReleaseDC(e->hwnd, dc);
    e->textDx = rc.right - rc.left;
    return e->textDx;
}

// how far the text is scrolled sideways, in px
static int ScrollX(HWND hwnd) {
    RECT fmt{};
    SendMessageW(hwnd, EM_GETRECT, 0, (LPARAM)&fmt);
    LRESULT pos = SendMessageW(hwnd, EM_POSFROMCHAR, 0, 0);
    if (pos == -1) {
        return 0;
    }
    return std::max((int)fmt.left - (int)(short)LOWORD(pos), 0);
}

// A no-wrap field's sideways scroll mark, in window coords as drawn left to
// right: the bottom strip, the track left of the other mark's strip, the mark
struct HScrollMarkGeom {
    Rect strip;
    Rect track;
    Rect mark;
    int textDx = 0;
    int viewDx = 0;
    int x = 0;
};

// false while every line fits
static bool GetHScrollMark(Edit* e, HScrollMarkGeom* g) {
    HWND hwnd = e->hwnd;
    if (!IsNoWrap(hwnd)) {
        return false;
    }
    RECT fmt{};
    SendMessageW(hwnd, EM_GETRECT, 0, (LPARAM)&fmt);
    g->viewDx = fmt.right - fmt.left;
    g->textDx = TextDx(e);
    if (g->viewDx <= 0 || g->textDx <= g->viewDx) {
        return false;
    }
    g->x = ScrollX(hwnd);
    Rect wr = HwndWindowRect(hwnd);
    CtrlMetrics m = FieldMetrics(e);
    int markDx = ScrollMarkDx(hwnd);
    // beside the other mark's strip, at the frame's padding on the far side
    int side = m.ring + markDx;
    bool left = MarkOnLeft(hwnd);
    int x0 = left ? side : m.padX;
    int x1 = left ? wr.dx - m.padX : wr.dx - side;
    g->strip = {left ? side : 0, wr.dy - side, wr.dx - side, side};
    g->track = {x0, g->strip.y, x1 - x0, markDx - m.edge};
    int range = g->textDx - g->viewDx;
    int markW = std::max(g->track.dx * g->viewDx / g->textDx, markDx);
    int x = g->track.x + (g->track.dx - markW) * std::min(g->x, range) / range;
    g->mark = {x, g->track.y, markW, g->track.dy};
    return true;
}

// scrolls the text about dx px sideways: the edit moves by whole average chars
static void ScrollXBy(Edit* e, int dx) {
    HWND hwnd = e->hwnd;
    TEXTMETRICW tm{};
    HDC dc = GetDC(hwnd);
    {
        AutoRestoreFont selectFont(dc, e->GetHFont());
        GetTextMetricsW(dc, &tm);
    }
    ReleaseDC(hwnd, dc);
    int charDx = std::max((int)tm.tmAveCharWidth, 1);
    int n = (dx + (dx < 0 ? -charDx / 2 : charDx / 2)) / charDx;
    if (n != 0) {
        SendMessageW(hwnd, EM_LINESCROLL, n, 0);
    }
}

static bool HScrollMarkMouse(Edit* e, ControlBase::WndProcEvent* ev) {
    HWND hwnd = ev->hwnd;
    HScrollMarkGeom g;
    switch (ev->msg) {
        case WM_NCHITTEST: {
            if (!GetHScrollMark(e, &g)) {
                return false;
            }
            Rect hit = g.strip;
            hit.y -= g.track.dy;
            hit.dy += g.track.dy;
            Point pt = WindowPointLtr(hwnd, {GET_X_LPARAM(ev->lparam), GET_Y_LPARAM(ev->lparam)});
            if (!hit.Contains(pt)) {
                return false;
            }
            ev->result = HTHSCROLL;
            return true;
        }
        case WM_NCLBUTTONDOWN: {
            if (ev->wparam != HTHSCROLL) {
                return false;
            }
            if (GetHScrollMark(e, &g)) {
                int x = WindowPointLtr(hwnd, {GET_X_LPARAM(ev->lparam), GET_Y_LPARAM(ev->lparam)}).x;
                if (x < g.mark.x || x >= g.mark.x + g.mark.dx) {
                    ScrollXBy(e, x < g.mark.x ? -g.viewDx : g.viewDx);
                } else {
                    e->hScrollMarkDrag = true;
                    e->hScrollMarkDragX = GET_X_LPARAM(ev->lparam);
                    e->hScrollMarkDragFirst = g.x;
                    SetCapture(hwnd);
                }
                e->UpdateScrollMark();
            }
            ev->result = 0;
            return true;
        }
        case WM_MOUSEMOVE: {
            if (!e->hScrollMarkDrag) {
                return false;
            }
            if (GetHScrollMark(e, &g)) {
                Point pt = HwndClientToScreen(hwnd, {GET_X_LPARAM(ev->lparam), GET_Y_LPARAM(ev->lparam)});
                int span = g.track.dx - g.mark.dx;
                int range = g.textDx - g.viewDx;
                int moved = span > 0 ? MulDiv(pt.x - e->hScrollMarkDragX, range, span) : 0;
                int want = std::clamp(e->hScrollMarkDragFirst + moved, 0, range);
                ScrollXBy(e, want - g.x);
                e->UpdateScrollMark();
            }
            ev->result = 0;
            return true;
        }
        case WM_LBUTTONUP: {
            if (!e->hScrollMarkDrag) {
                return false;
            }
            e->hScrollMarkDrag = false;
            ReleaseCapture();
            ev->result = 0;
            return true;
        }
        case WM_CAPTURECHANGED:
            e->hScrollMarkDrag = false;
            return false;
    }
    return false;
}

static UINT ScrollMarkMsg() {
    static UINT msg = RegisterWindowMessageW(L"SumatraEditScrollMark");
    return msg;
}

// 0 shows the real text; the bullet matches the old password dialog.
HWND Edit::Create(const CreateArgs& args) {
    // https://docs.microsoft.com/en-us/windows/win32/controls/edit-control-styles
    onWndProc = MkMethod1<Edit, ControlBase::WndProcEvent*, &Edit::WndProc>(this);
    onCommand = MkMethod1<Edit, ControlBase::CommandEvent*, &Edit::OnCommand>(this);
    onMessageReflect = MkMethod1<Edit, ControlBase::MessageReflectEvent*, &Edit::OnMessageReflect>(this);
    CreateControlArgs cargs;
    cargs.className = WC_EDITW;
    cargs.parent = args.parent;
    cargs.font = args.font;
    cargs.isRtl = args.isRtl;
    cargs.style = WS_CHILD | WS_VISIBLE | WS_TABSTOP;
    cargs.style |= args.alignRight ? ES_RIGHT : ES_LEFT;
    if (args.numbersOnly) {
        cargs.style |= ES_NUMBER;
    }
    if (args.isPassword) {
        cargs.style |= ES_PASSWORD;
    }
    if (args.withBorder) {
        createdWithBorder = true;
        // no WS_EX_CLIENTEDGE: a themed edit draws a blue bottom accent (Win11)
        createdWithFrame = true;
    }
    if (args.withFrame) {
        createdWithFrame = true;
    }
    ctrlSurface = args.ctrlSurface;
    bool chrome = IsCtrlField(this);
    if (chrome) {
        createdWithBorder = false;
        createdWithFrame = false;
    }
    createdWithBottomBorder = args.withBottomBorder && !createdWithFrame && !chrome;
    centerTextVert = args.centerTextVert && !args.isMultiLine;
    selectAllOnFocus = args.selectAllOnFocus;
    if (args.isMultiLine) {
        cargs.style |= ES_MULTILINE | ES_WANTRETURN;
        cargs.style |= (args.noScrollBars || chrome) ? ES_AUTOVSCROLL : WS_VSCROLL;
        if (args.noWrap) {
            cargs.style |= ES_AUTOHSCROLL;
            if (!args.noScrollBars && !chrome) {
                cargs.style |= WS_HSCROLL;
            }
        }
    } else {
        cargs.style |= ES_AUTOHSCROLL;
    }
    idealSizeLines = args.idealSizeLines;
    idealSizeLines = std::max(idealSizeLines, 1);
    ControlBase::CreateControl(cargs);
    if (!hwnd) {
        return nullptr;
    }
    if (args.noTheme || createdWithFrame || chrome) {
        // strip the Win11 CFD/fluent style so it cannot draw a blue accent
        SetWindowTheme(hwnd, L"", L"");
    }
    // character-based ideal/max width (needs hwnd + font for measurement)
    if (args.idealWidthChars > 0) {
        SetIdealWidthChars(args.idealWidthChars);
    }
    if (args.maxWidthChars > 0) {
        SetMaxWidthChars(args.maxWidthChars);
    }
    if (args.textPadding > 0) {
        textPadding = DpiScale(args.textPadding);
    }
    if (args.marginLeft || args.marginRight) {
        EditSetMargins(hwnd, args.marginLeft, args.marginRight);
    }
    if (chrome) {
        ApplyFieldPadding(this);
        ApplyCtrlColors(this);
    }
    SizeToIdealSize(this);
    ApplyTextPadding();

    if (createdWithBottomBorder || createdWithFrame || centerTextVert || chrome) {
        // apply the NC strip from WM_NCCALCSIZE (frame and/or vertical centering)
        SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    }

    if (args.cueText) {
        EditSetCueText(this, args.cueText);
    }
    if (args.text) {
        SetText(args.text);
    }
    return hwnd;
}

// inset the text from the client edges by textPadding. The edit control resets
// its formatting rectangle to the full client area on every resize, so this has
// to be re-applied after each WM_SIZE. Ignored by single-line edit controls.
void Edit::ApplyTextPadding() {
    if (!hwnd || (textPadding <= 0 && textReserveDx <= 0)) {
        return;
    }
    RECT rc;
    GetClientRect(hwnd, &rc);
    int padX = textPadding;
    if (IsCtrlField(this)) {
        CtrlMetrics m = FieldMetrics(this);
        padX = std::max(m.padX - m.ring, 0);
    }
    InflateRect(&rc, -padX, -textPadding);
    rc.right -= textReserveDx;
    if (rc.right <= rc.left || rc.bottom <= rc.top) {
        return;
    }
    SendMessageW(hwnd, EM_SETRECTNP, 0, (LPARAM)&rc);
}

// the brush the control's client is painted with: whatever the parent answers
// to the control-color message (which our own OnMessageReflect answers when
// the colors were set), or the system default if it doesn't answer
HBRUSH Edit::CtlColorBrush(HDC hdc) {
    HWND parent = GetParent(hwnd);
    if (!parent || !hdc) {
        return nullptr;
    }
    // a read-only edit is coloured with WM_CTLCOLORSTATIC (see OnMessageReflect)
    bool readOnly = bit::IsMaskSet(GetWindowLong(hwnd, GWL_STYLE), (long)ES_READONLY);
    UINT msg = readOnly ? WM_CTLCOLORSTATIC : WM_CTLCOLOREDIT;
    auto br = (HBRUSH)SendMessageW(parent, msg, (WPARAM)hdc, (LPARAM)hwnd);
    if (!br) {
        br = (HBRUSH)DefWindowProcW(parent, msg, (WPARAM)hdc, (LPARAM)hwnd);
    }
    return br;
}

// Clipboard history and rdpclip open the clipboard the moment it changes, so
// OpenClipboard right after a copy often fails. Same pause as OpenClipboardForUpdate.
static bool OpenClipboardRetry(HWND hwnd) {
    constexpr int kTries = 10;
    constexpr int kPauseMs = 20;
    for (int i = 0; i < kTries; i++) {
        if (ClipboardOpen(hwnd)) {
            return true;
        }
        Sleep(kPauseMs);
    }
    return false;
}

static WStr GetClipboardTextTemp(HWND hwnd) {
    if (!OpenClipboardRetry(hwnd)) {
        return {};
    }
    WStr res;
    HANDLE h = ClipboardGetData(CF_UNICODETEXT);
    WCHAR* s = h ? (WCHAR*)GlobalLock(h) : nullptr;
    if (s) {
        size_t maxChars = GlobalSize(h) / sizeof(WCHAR);
        size_t n = 0;
        while (n < maxChars && s[n]) n++;
        res = str::DupTemp(WStr(s, (int)n));
        GlobalUnlock(h);
    }
    ClipboardClose();
    return res;
}

// A multi-line edit only breaks lines on CRLF. Browsers (e.g. GitHub's copy
// button) put LF-only text on the clipboard, which would paste as one line.
// Returns false to let the edit paste as usual.
static bool PasteWithCRLF(HWND hwnd) {
    DWORD style = GetWindowStyle(hwnd);
    if (!(style & ES_MULTILINE) || (style & ES_READONLY)) {
        return false;
    }
    TempStr text = ToUtf8Temp(GetClipboardTextTemp(hwnd));
    TempStr crlf = str::LFToCRLFTemp(text);
    if (len(crlf) == len(text)) {
        // no bare LF
        return false;
    }
    SendMessageW(hwnd, EM_REPLACESEL, TRUE, (LPARAM)ToWStrTemp(crlf).s);
    return true;
}

// Focuses hwnd attached to the foreground thread's input, so the click
// takes focus while another app is in the foreground.
static void SetFocusAttached(HWND hwnd) {
    HWND hwndFg = GetForegroundWindow();
    DWORD fgTid = hwndFg ? GetWindowThreadProcessId(hwndFg, nullptr) : 0;
    DWORD ourTid = GetCurrentThreadId();
    bool attached = false;
    if (fgTid && fgTid != ourTid) {
        attached = AttachThreadInput(ourTid, fgTid, TRUE) != 0;
    }
    ::SetFocus(hwnd);
    if (attached) {
        AttachThreadInput(ourTid, fgTid, FALSE);
    }
}

void Edit::WndProc(ControlBase::WndProcEvent* ev) {
    HWND hwnd = ev->hwnd;
    UINT msg = ev->msg;
    WPARAM wp = ev->wparam;
    LPARAM lp = ev->lparam;
    if (IsCtrlField(this)) {
        CtrlFieldMsg(ev);
        if (ev->didHandle) {
            return;
        }
    }
    switch (msg) {
        case WM_PAINT: {
            if (cueColor == kColorUnset || len(cueText) == 0) {
                break;
            }
            ev->result = WndProcDefault(hwnd, msg, wp, lp);
            HDC dc = GetDC(hwnd);
            PaintCue(dc);
            ReleaseDC(hwnd, dc);
            ev->didHandle = true;
            return;
        }

        case WM_PRINTCLIENT: {
            if (cueColor == kColorUnset || len(cueText) == 0) {
                break;
            }
            ev->result = WndProcDefault(hwnd, msg, wp, lp);
            PaintCue((HDC)wp);
            ev->didHandle = true;
            return;
        }
        case WM_IME_STARTCOMPOSITION:
        case WM_IME_ENDCOMPOSITION:
        case WM_KILLFOCUS: {
            bool composing = msg == WM_IME_STARTCOMPOSITION;
            if (imeComposing != composing) {
                imeComposing = composing;
                if (cueColor != kColorUnset) {
                    HwndInvalidate(hwnd);
                }
            }
            break;
        }
        case WM_COPY:
        case WM_CUT: {
            if (HandleTestEditClipboard(hwnd, msg)) {
                ev->result = 0;
                ev->didHandle = true;
                return;
            }
            break;
        }
        case WM_SIZE: {
            LRESULT res = WndProcDefault(hwnd, msg, wp, lp);
            ApplyTextPadding();
            ev->result = res;
            ev->didHandle = true;
            return;
        }

        case WM_CHAR: {
            if (EditHandleCtrlBack(hwnd, wp)) {
                ev->result = 0;
                ev->didHandle = true;
                return;
            }
            if (onChar.IsValid()) {
                CharEvent ce;
                ce.c = (int)wp;
                onChar.Call(&ce);
                if (ce.didHandle) {
                    ev->result = 1;
                    ev->didHandle = true;
                    return;
                }
            }
            break;
        }

        case WM_SETCURSOR: {
            if (cursorId && (HWND)wp == hwnd) {
                SetCursor(GetCachedCursor(cursorId));
                ev->result = TRUE;
                ev->didHandle = true;
                return;
            }
            break;
        }

        case WM_LBUTTONDOWN: {
            if (selectAllOnFocus) {
                delaySelectAll = !HwndIsFocused(hwnd);
                if (delaySelectAll) {
                    SetFocusAttached(hwnd);
                }
            }
            break;
        }

        case WM_LBUTTONUP: {
            if (selectAllOnFocus && delaySelectAll) {
                int selStart = 0;
                int selEnd = 0;
                EditGetSelection(hwnd, selStart, selEnd);
                if (selStart == selEnd) {
                    PostDelayedEditSelectAll(hwnd);
                }
                delaySelectAll = false;
            }
            break;
        }

        case WM_SETFOCUS: {
            if (selectAllOnFocus && !delaySelectAll) {
                PostDelayedEditSelectAll(hwnd);
            }
            break;
        }

        case WM_PASTE: {
            if (HandleTestEditClipboard(hwnd, msg)) {
                ev->result = 0;
                ev->didHandle = true;
                return;
            }
            if (PasteWithCRLF(hwnd)) {
                ev->result = 0;
                ev->didHandle = true;
                return;
            }
            break;
        }

        case WM_NCCALCSIZE: {
            bool chrome = IsCtrlField(this);
            if (!createdWithBottomBorder && !createdWithFrame && !centerTextVert && !chrome) {
                break;
            }
            LRESULT res = WndProcDefault(hwnd, msg, wp, lp);
            RECT* rc = (wp == TRUE) ? &((NCCALCSIZE_PARAMS*)lp)->rgrc[0] : (RECT*)lp;
            if (chrome) {
                int ring = FieldMetrics(this).ring;
                int right = CtrlInsetMarkSide();
                int bottom = CtrlInsetBottom();
                if (rc->right - rc->left > ring + right) {
                    // the scroll mark's side is the wider one
                    bool left = MarkOnLeft(hwnd);
                    rc->left += left ? right : ring;
                    rc->right -= left ? ring : right;
                }
                if (rc->bottom - rc->top > ring + bottom) {
                    rc->top += ring;
                    rc->bottom -= bottom;
                }
            } else if (createdWithFrame) {
                if (rc->right - rc->left > 2) {
                    rc->left += 1;
                    rc->right -= 1;
                }
                if (rc->bottom - rc->top > 2) {
                    rc->top += 1;
                    rc->bottom -= 1;
                }
            } else if (createdWithBottomBorder && rc->bottom - rc->top > kEditBottomBorderDy) {
                // reserve a 1px strip under the client so typing never paints over the line
                rc->bottom -= kEditBottomBorderDy;
            }
            // a single-line edit puts its text at the top of the client area, so
            // the only way to move it down is to start the client area lower
            ncCenterTop = 0;
            if (centerTextVert) {
                int surplus = (int)(rc->bottom - rc->top) - LineDy();
                if (surplus > 1) {
                    ncCenterTop = surplus / 2;
                    rc->top += ncCenterTop;
                }
            }
            ev->result = res;
            ev->didHandle = true;
            return;
        }

        case WM_NCPAINT: {
            if (IsCtrlField(this)) {
                HDC hdc = GetWindowDC(hwnd);
                if (hdc) {
                    PaintCtrlNc(hdc);
                    ReleaseDC(hwnd, hdc);
                }
                ev->result = 0;
                ev->didHandle = true;
                return;
            }
            if (!createdWithBottomBorder && !createdWithFrame && ncCenterTop <= 0) {
                break;
            }
            // borderless edit has no default NC chrome; still call default then draw
            WndProcDefault(hwnd, msg, wp, lp);
            HDC hdc = GetWindowDC(hwnd);
            if (hdc) {
                RECT wr{};
                GetWindowRect(hwnd, &wr);
                int w = wr.right - wr.left;
                int h = wr.bottom - wr.top;
                // the strip WM_NCCALCSIZE took off the top is outside the client
                // area, so the edit never paints it: fill it like the client
                // SetColors() is optional, so BackgroundBrush() can be null - and
                // then the strip kept whatever pixels happened to be on screen
                // under the control. Nobody else ever paints them: they are
                // outside the client area the edit paints and inside the child
                // rect WS_CLIPCHILDREN keeps the parent out of. Restoring the
                // maximized Save Image window moves the path box onto where the
                // image was, so the image's checkered background stayed in the
                // strip, a few pixels inside the box's top edge.
                HBRUSH bgBr = BackgroundBrush();
                if (!bgBr && ncCenterTop > 0) {
                    bgBr = CtlColorBrush(hdc);
                }
                if (ncCenterTop > 0 && bgBr) {
                    int inset = createdWithFrame ? 1 : 0;
                    RECT tr{inset, inset, w - inset, inset + ncCenterTop};
                    FillRect(hdc, &tr, bgBr);
                }
                Color col = gColsEdit[kColEditBottomBorder];
                if (createdWithFrame) {
                    RECT fr{0, 0, w, h};
                    HBRUSH br = CreateSolidBrush(col);
                    FrameRect(hdc, &fr, br);
                    DeleteObject(br);
                } else {
                    HPEN pen = CreatePen(PS_SOLID, 1, col);
                    HGDIOBJ old = SelectObject(hdc, pen);
                    MoveToEx(hdc, 0, h - 1, nullptr);
                    LineTo(hdc, w, h - 1);
                    SelectObject(hdc, old);
                    DeleteObject(pen);
                }
                ReleaseDC(hwnd, hdc);
            }
            ev->result = 0;
            ev->didHandle = true;
            return;
        }
    }
}

int Edit::CtrlInsetMarkSide() {
    CtrlMetrics m = FieldMetrics(this);
    if (!IsMultiLine(hwnd)) {
        return m.ring;
    }
    return m.ring + ScrollMarkDx(hwnd);
}

int Edit::CtrlInsetBottom() {
    int ring = FieldMetrics(this).ring;
    return IsNoWrap(hwnd) ? ring + ScrollMarkDx(hwnd) : ring;
}

void Edit::CtrlFieldMsg(ControlBase::WndProcEvent* ev) {
    HWND hwnd = ev->hwnd;
    UINT msg = ev->msg;
    if (msg == ScrollMarkMsg()) {
        scrollMarkPosted = false;
        // measured again now the text is in: a paint while it was set measured the old one
        if (textDxStale) {
            textDxStale = false;
            textDx = -1;
        }
        UpdateScrollMark();
        ev->didHandle = true;
        return;
    }
    if (ScrollMarkMouse(this, ev) || HScrollMarkMouse(this, ev)) {
        ev->didHandle = true;
        return;
    }
    if (msg == WM_SETTEXT || msg == WM_SETFONT) {
        textDx = -1;
        textDxStale = true;
    }
    if (IsMultiLine(hwnd) && MayScroll(msg) && !scrollMarkPosted) {
        scrollMarkPosted = PostMessageW(hwnd, ScrollMarkMsg(), 0, 0) != 0;
    }
    switch (msg) {
        case WM_MOUSEMOVE:
            if (!ctrlHover) {
                ctrlHover = true;
                TrackMouseLeave(hwnd);
                RedrawFrame(hwnd);
            }
            return;
        case WM_MOUSELEAVE:
            ctrlHover = false;
            RedrawFrame(hwnd);
            return;
        case WM_SETFOCUS:
        case WM_KILLFOCUS:
        case WM_ENABLE:
            RedrawFrame(hwnd);
            return;
        case WM_SETFONT: {
            ev->result = WndProcDefault(hwnd, msg, ev->wparam, ev->lparam);
            ev->didHandle = true;
            ApplyFieldPadding(this);
            SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
            return;
        }
    }
}

void Edit::UpdateScrollMark() {
    int first = (int)SendMessageW(hwnd, EM_GETFIRSTVISIBLELINE, 0, 0);
    int lines = (int)SendMessageW(hwnd, EM_GETLINECOUNT, 0, 0);
    bool noWrap = IsNoWrap(hwnd);
    int x = noWrap ? ScrollX(hwnd) : 0;
    int dx = noWrap ? TextDx(this) : 0;
    if (first == scrollMarkFirst && lines == scrollMarkLines && x == scrollMarkX && dx == scrollMarkTextDx) {
        return;
    }
    scrollMarkFirst = first;
    scrollMarkLines = lines;
    scrollMarkX = x;
    scrollMarkTextDx = dx;
    RedrawFrame(hwnd);
}

// The frame around the client area, in the window DC
void Edit::PaintCtrlNc(HDC hdc) {
    Rect wr = HwndWindowRect(hwnd);
    Rect r{0, 0, wr.dx, wr.dy};
    Point origin = HwndClientToScreen(hwnd, Point());
    Rect client = HwndClientRect(hwnd);
    int cx = origin.x - wr.x;
    int cy = origin.y - wr.y;
    if (HwndIsRtl(hwnd)) {
        // a mirrored window DC counts x from the right edge; the client origin is its top right
        cx = wr.Right() - origin.x;
    }
    int saved = SaveDC(hdc);
    ExcludeClipRect(hdc, cx, cy, cx + client.dx, cy + client.dy);

    CtrlMetrics m = FieldMetrics(this);
    CtrlLook look;
    look.focused = HwndIsFocused(hwnd);
    look.focusStyle = ctrlFocus;
    look.hover = ctrlHover;
    look.disabled = !IsWindowEnabled(hwnd);
    Color fill = IsSpecialColor(bgColor) ? kColorUnset : bgColor;
    ScrollMarkGeom g;
    bool hasMark = GetScrollMark(this, &g);
    HScrollMarkGeom h;
    bool hasHMark = GetHScrollMark(this, &h);
    Rect marks[2] = {hasMark ? g.mark : Rect{}, hasHMark ? h.mark : Rect{}};
    u32 markKey = hasMark || hasHMark ? MurmurHash2(marks, (int)sizeof(marks)) : 0;
    u32 key = CtrlFrameKey(ctrlSurface, CtrlRole::Field, m, look, fill, markKey);

    bool repaint = false;
    HDC buf = CtrlFrameBuffer(this, hdc, r.Size(), key, &repaint);
    if (!buf || repaint) {
        Gfx* gfx = GfxCreate(buf ? buf : hdc);
        PaintCtrlFrame(gfx, r, ctrlSurface, CtrlRole::Field, m, look, fill);
        Color col = CtrlPalette(ctrlSurface)[kColCtrlEdgeHover];
        if (hasMark) {
            gfx->FillRoundShape(g.mark, (float)g.mark.dx / 2.0f, col);
        }
        if (hasHMark) {
            gfx->FillRoundShape(h.mark, (float)h.mark.dy / 2.0f, col);
        }
        delete gfx;
    }
    if (buf) {
        BitBlt(hdc, 0, 0, r.dx, r.dy, buf, 0, 0, SRCCOPY | (HwndIsRtl(hwnd) ? NOMIRRORBITMAP : 0));
    }
    RestoreDC(hdc, saved);
}

void Edit::ScaleForDpi(int fromDpi, int toDpi) {
    idealDx = MulDiv(idealDx, toDpi, fromDpi);
    maxDx = MulDiv(maxDx, toDpi, fromDpi);
    idealDy = MulDiv(idealDy, toDpi, fromDpi);
    textPadding = MulDiv(textPadding, toDpi, fromDpi);
    // the chrome field's padding follows the font (WM_SETFONT)
    ControlBase::ScaleForDpi(fromDpi, toDpi);
}

// height of one line of text in the control's font
int Edit::LineDy() {
    return PlatformFontMeasureText(font, StrL("Minimal")).dy;
}

bool Edit::HasBorder() {
    // CreateArgs.withBorder, not window styles: we draw a 1px frame instead
    // of WS_EX_CLIENTEDGE (a themed client-edge is a blue bottom accent on Win11)
    return createdWithBorder;
}

Size Edit::GetIdealSize() {
    Size s1 = PlatformFontMeasureText(font, StrL("Minimal"));
    // logf("Edit::GetIdealSize: s1.dx=%d, s2.dy=%d\n", (int)s1.cx, (int)s1.cy);
    TempStr txt = HwndGetTextTemp(hwnd);
    Size s2 = PlatformFontMeasureText(font, txt);
    // logf("Edit::GetIdealSize: s2.dx=%d, s2.dy=%d\n", (int)s2.cx, (int)s2.cy);

    int dx = std::max(s1.dx, s2.dx);
    // preferred width in characters (or pixels via idealDx)
    if (idealDx > 0 && dx < idealDx) {
        dx = idealDx;
    }
    // max width in characters (or pixels via maxDx)
    if (maxDx > 0 && dx > maxDx) {
        dx = maxDx;
    }
    // for multi-line text, this measures multiple line.
    // TODO: maybe figure out better protocol
    int dy = std::min(s1.dy, s2.dy);
    if (dy == 0) {
        dy = std::max(s1.dy, s2.dy);
    }
    dy = dy * idealSizeLines;
    if (idealDy > 0 && dy < idealDy) {
        dy = idealDy;
    }
    // logf("Edit::GetIdealSize: dx=%d, dy=%d\n", (int)dx, (int)dy);

    LRESULT margins = SendMessageW(hwnd, EM_GETMARGINS, 0, 0);
    int lm = (int)LOWORD(margins);
    int rm = (int)HIWORD(margins);
    dx += lm + rm;

    if (IsCtrlField(this)) {
        // the chrome's field height (ChromeCtrl.h), whatever the caller's idealDy
        CtrlMetrics m = FieldMetrics(this);
        dx += m.ring + CtrlInsetMarkSide();
        if (IsMultiLine(hwnd)) {
            dx += 2 * std::max(m.padX - m.ring, 0);
        }
        dy = std::max(s1.dy, 1) * idealSizeLines + 2 * m.padY + CtrlInsetBottom() - m.ring;
        return {dx, dy};
    }
    if (HasBorder()) {
        // room for the 1px frame plus a bit of padding, so a dialog edit is
        // not just text-height + 1px (withFrame-only callers set their own size)
        dx += DpiScale(4);
        dy += DpiScale(8);
    } else if (createdWithFrame) {
        dx += 2;
        dy += 2;
    } else if (createdWithBottomBorder) {
        dy += kEditBottomBorderDy;
    }
    // the text is inset on all 4 sides, so the client area has to grow to still
    // show idealSizeLines lines
    dx += textPadding * 2;
    dy += textPadding * 2;
    // logf("Edit::GetIdealSize(): dx=%d, dy=%d\n", int(res.cx), int(res.cy));
    return {dx, dy};
}

// horizontal offset of the text from the control's left (window) edge: the
// border (WS_EX_CLIENTEDGE) plus the internal left margin. Useful to align a
// borderless Static label's text with this edit's text.
// horizontal offset of the text from the control's left edge (border +
// internal margin); used to align a borderless label with the edit's text
int Edit::GetLeftTextMargin() {
    int border = 0;
    // a chrome field's frame is non-client too
    if (HasBorder() || IsCtrlField(this)) {
        Point clientOrigin = HwndClientToScreen(hwnd, Point());
        Rect wr = HwndWindowRect(hwnd);
        border = clientOrigin.x - wr.x;
    }
    DWORD margins = (DWORD)SendMessageW(hwnd, EM_GETMARGINS, 0, 0);
    int leftMargin = (int)LOWORD(margins);
    return border + leftMargin;
}

// https://docs.microsoft.com/en-us/windows/win32/controls/en-change
// EN_CHANGE → onTextChanged; EN_KILLFOCUS → onKillFocus (separate, so a
// filter field that only sets onTextChanged is not re-entered when focus
// moves to an in-place editor — that UAF'd Advanced Settings enum drop-downs).
void Edit::OnCommand(ControlBase::CommandEvent* ev) {
    auto code = HIWORD(ev->wparam);
    if (code == EN_CHANGE) {
        textDx = -1;
    }
    if (code == EN_CHANGE && onTextChanged.IsValid()) {
        onTextChanged.Call();
        ev->didHandle = true;
        return;
    }
    if (code == EN_KILLFOCUS && onKillFocus.IsValid()) {
        onKillFocus.Call();
        ev->didHandle = true;
        return;
    }
    if (code == EN_SETFOCUS && onFocus.IsValid()) {
        onFocus.Call();
        ev->didHandle = true;
    }
}

void Edit::OnMessageReflect(ControlBase::MessageReflectEvent* ev) {
    // a read-only edit is coloured with WM_CTLCOLORSTATIC, not WM_CTLCOLOREDIT,
    // so handling only the latter left read-only edits with the default white
    // background whatever SetColors() said - like the advanced settings dialog's
    // description field on a dark theme (issue #5895)
    if (ev->msg == WM_CTLCOLOREDIT || ev->msg == WM_CTLCOLORSTATIC) {
        HDC hdc = (HDC)ev->wparam;
        if (!IsSpecialColor(textColor)) {
            SetTextColor(hdc, textColor);
        }
        if (!IsSpecialColor(bgColor)) {
            SetBkColor(hdc, bgColor);
            // OPAQUE so character cells are filled before ClearType glyphs.
            // TRANSPARENT left trails / harsh-soft flicker when inserting text
            // (e.g. at the start of the translate dialog source box, issue #5935).
            SetBkMode(hdc, OPAQUE);
        }
        ev->result = (LRESULT)BackgroundBrush();
    }
}
