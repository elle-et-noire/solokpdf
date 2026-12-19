/* Copyright 2024 the SumatraPDF project authors (see AUTHORS file).
   License: Simplified BSD (see COPYING.BSD) */

#include "base/Base.h"
#include "base/Win.h"

#include "gui/UIModels.h"

#include "gui/Layout.h"
#include "gui/GuiColors.h"
#include "gui/win/WinGui.h"

static void TooltipApplyColors(HWND hwnd) {
    if (!hwnd) {
        return;
    }
    GuiColorsInitIfNeeded();
    // TOOLTIPS_CLASS ships with a visual style; TTM_SETTIP* colors are
    // ignored until the style is stripped (issue #6000).
    SetWindowTheme(hwnd, L"", L"");
    SendMessageW(hwnd, TTM_SETTIPBKCOLOR, (WPARAM)gColsWin[kColWinBg], 0);
    SendMessageW(hwnd, TTM_SETTIPTEXTCOLOR, (WPARAM)gColsWin[kColWinText], 0);
}

//--- Tooltip

// https://docs.microsoft.com/en-us/windows/win32/controls/tooltip-control-reference

static Kind kindTooltip = "tooltip";

static AtomicInt gTolltipID = 0;

// Canvas infotips (home thumbnails, page elements) are shown from WM_SETCURSOR
// via SetSingle. TTF_SUBCLASS on the canvas breaks after open→close→home
// (tooltip control subclasses the canvas; document UI / UIA / child edit
// churn leaves mouse tracking dead). Track mode shows/hides under our control
// and never subclasses the canvas.
static constexpr UINT kTrackToolFlags = TTF_TRACK | TTF_ABSOLUTE | TTF_TRANSPARENT;

static int GetNextTooltipID() {
    return AtomicIntInc(&gTolltipID);
}

int TooltipGetCount(HWND hwnd) {
    int n = (int)SendMessageW(hwnd, TTM_GETTOOLCOUNT, 0, 0);
    return n;
}

void TooltipRemoveAll(HWND hwnd) {
    if (!hwnd) {
        return;
    }
    int n = TooltipGetCount(hwnd);
    for (int i = n - 1; i >= 0; i--) {
        TOOLINFOW ti{};
        ti.cbSize = sizeof(ti);
        BOOL ok = (BOOL)SendMessageW(hwnd, TTM_ENUMTOOLSW, i, (LPARAM)&ti);
        if (ok) {
            SendMessageW(hwnd, TTM_DELTOOLW, 0, (LPARAM)&ti);
        }
    }
}

static TempStr TooltipGetTextTemp(HWND hwnd, HWND owner, int id) {
    WCHAR buf[512];
    TOOLINFOW ti = {};
    ti.cbSize = sizeof(ti);
    ti.hwnd = owner;
    ti.uId = (UINT_PTR)id;
    ti.lpszText = buf;
    SendMessageW(hwnd, TTM_GETTEXT, 512, (LPARAM)&ti);
    return ToUtf8Temp(buf);
}

constexpr int kMultilineInfotipWidthPx = 500;

static void SetMaxWidthForText(HWND hwnd, Str s, bool multiline) {
    int dx = -1;
    if (multiline || str::ContainsChar(s, '\n')) {
        // TODO: dpi scale
        dx = kMultilineInfotipWidthPx;
    }
    SendMessageW(hwnd, TTM_SETMAXTIPWIDTH, 0, dx);
}

static bool TooltipUpdateText(HWND hwnd, HWND owner, int id, Str s, bool multiline) {
    // avoid flickering
    TempStr s2 = TooltipGetTextTemp(hwnd, owner, id);
    if (str::Eq(s, s2)) {
        return false;
    }

    SetMaxWidthForText(hwnd, s, multiline);
    TempWStr ws = ToWStrTemp(s);
    TOOLINFOW ti = {};
    ti.cbSize = sizeof(ti);
    ti.hwnd = owner;
    ti.uId = (UINT_PTR)id;
    ti.lpszText = (WCHAR*)ws.s;
    ti.uFlags = kTrackToolFlags;
    SendMessageW(hwnd, TTM_UPDATETIPTEXT, 0, (LPARAM)&ti);
    bool isRtl = IsTextRtl(ws);
    HwndSetRtl(hwnd, isRtl);
    return true;
}

static void TooltipUpdateRect(HWND hwnd, HWND owner, int id, const Rect& rc) {
    TOOLINFOW ti = {};
    ti.cbSize = sizeof(ti);
    ti.hwnd = owner;
    ti.uId = (UINT_PTR)id;
    ti.rect = ToRECT(rc);
    SendMessageW(hwnd, TTM_NEWTOOLRECT, 0, (LPARAM)&ti);
}

static void TooltipTrackDeactivate(HWND hwndTT, HWND owner, int id) {
    if (!hwndTT || !owner || id == 0) {
        return;
    }
    TOOLINFOW ti = {};
    ti.cbSize = sizeof(ti);
    ti.hwnd = owner;
    ti.uId = (UINT_PTR)id;
    ti.uFlags = kTrackToolFlags;
    SendMessageW(hwndTT, TTM_TRACKACTIVATE, FALSE, (LPARAM)&ti);
}

static Size TooltipGetBubbleSize(HWND hwndTT, HWND owner, int id) {
    TOOLINFOW ti = {};
    ti.cbSize = sizeof(ti);
    ti.hwnd = owner;
    ti.uId = (UINT_PTR)id;
    ti.uFlags = kTrackToolFlags;
    LRESULT lr = SendMessageW(hwndTT, TTM_GETBUBBLESIZE, 0, (LPARAM)&ti);
    if (!lr) {
        return {};
    }
    return {LOWORD(lr), HIWORD(lr)};
}

// A tip never covers the cursor: a click there would land on the tip instead of
// the control under it. TTF_ABSOLUTE disables the tooltip control's own edge-flip,
// so this keeps it in the work area (issue #6002).
static Point TipPosNearCursor(Point pt, Size tipSz) {
    constexpr int kBelowDx = 12;
    constexpr int kBelowDy = 18;
    constexpr int kAboveGap = 4;
    Point pos{pt.x + kBelowDx, pt.y + kBelowDy};
    MONITORINFO mi{sizeof(mi)};
    HMONITOR mon = MonitorFromPoint(POINT{pt.x, pt.y}, MONITOR_DEFAULTTONEAREST);
    if (tipSz.dx <= 0 || tipSz.dy <= 0 || !GetMonitorInfoW(mon, &mi)) {
        return pos;
    }
    RECT wa = mi.rcWork;
    // below or above the cursor, a tip shifted left still doesn't cover it
    pos.x = std::max<int>(std::min<int>(pos.x, wa.right - tipSz.dx), wa.left);
    if (pos.y + tipSz.dy > wa.bottom) {
        pos.y = pt.y - kAboveGap - tipSz.dy;
    }
    pos.y = std::max<int>(pos.y, wa.top);
    return pos;
}

static void TooltipTrackActivateAtCursor(HWND hwndTT, HWND owner, int id) {
    if (!hwndTT || !owner || id == 0) {
        return;
    }
    Point pt = GetCursorPosition();
    Point pos = TipPosNearCursor(pt, TooltipGetBubbleSize(hwndTT, owner, id));
    SendMessageW(hwndTT, TTM_TRACKPOSITION, 0, MAKELPARAM(pos.x, pos.y));
    TOOLINFOW ti = {};
    ti.cbSize = sizeof(ti);
    ti.hwnd = owner;
    ti.uId = (UINT_PTR)id;
    ti.uFlags = kTrackToolFlags;
    SendMessageW(hwndTT, TTM_TRACKACTIVATE, TRUE, (LPARAM)&ti);
    // TTM_GETBUBBLESIZE can be 0 before the first show: place it by the real window
    RECT wr;
    if (!GetWindowRect(hwndTT, &wr)) {
        return;
    }
    Point real = TipPosNearCursor(pt, {wr.right - wr.left, wr.bottom - wr.top});
    if (real.x != wr.left || real.y != wr.top) {
        SetWindowPos(hwndTT, nullptr, real.x, real.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

// A tip shows over the control it describes: clicks go through it to the
// window below. Tracking tips don't do that by themselves, TTF_TRANSPARENT or not.
static void TipWndProc(Tooltip*, ControlBase::WndProcEvent* ev) {
    if (ev->msg == WM_NCHITTEST) {
        ev->result = HTTRANSPARENT;
        ev->didHandle = true;
    }
}

static void DeleteTip(Tooltip* tt) {
    tt->Delete();
}

// A tip is an unowned topmost popup: Windows leaves it on screen when its window hides or
// its frame is minimized. The owned popups layer takes it down then, and moves it along.
static void AnchorTip(Tooltip* tt) {
    AnchorArgs args;
    args.anchor = tt->parent;
    args.dismiss = tt->dismiss.IsValid() ? tt->dismiss : MkFunc0(DeleteTip, tt);
    args.minimize = AnchorMinimize::Dismiss;
    AnchorPopup(tt->hwnd, args);
}

Tooltip::Tooltip() {
    kind = kindTooltip;
}

Tooltip::~Tooltip() {
    str::Free(lastText);
}

HWND Tooltip::Create(const CreateArgs& args) {
    CreateControlArgs cargs;
    cargs.className = TOOLTIPS_CLASS;
    cargs.font = args.font;
    cargs.isRtl = args.isRtl;
    // Popup tip window; do not set cargs.parent (that would force WS_CHILD).
    cargs.style = WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP;
    cargs.exStyle = WS_EX_TOPMOST;
    cargs.visible = false;

    parent = args.parent;
    dismiss = args.dismiss;
    onWndProc = MkFunc1(TipWndProc, this);

    ControlBase::CreateControl(cargs);
    SetDelayTime(TTDT_AUTOPOP, 32767);
    TooltipApplyColors(hwnd);
    return hwnd;
}
Size Tooltip::GetIdealSize() {
    // not used as this is top-level window
    return {100, 32};
}

void Tooltip::SetMaxWidth(int dx) {
    SendMessageW(hwnd, TTM_SETMAXTIPWIDTH, 0, dx);
}

int Tooltip::Add(Str s, const Rect& rc, bool multiline) {
    TooltipApplyColors(hwnd);
    int id = GetNextTooltipID();
    SetMaxWidthForText(hwnd, s, multiline);
    TempWStr ws = ToWStrTemp(s);
    TOOLINFOW ti = {};
    ti.cbSize = sizeof(ti);
    ti.hwnd = parent;
    ti.uId = (UINT_PTR)id;
    ti.uFlags = kTrackToolFlags;
    ti.rect = ToRECT(rc);
    ti.lpszText = (WCHAR*)ws.s;
    BOOL ok = (BOOL)SendMessageW(hwnd, TTM_ADDTOOLW, 0, (LPARAM)&ti);
    if (!ok) {
        logf("Tooltip::Add: TTM_ADDTOOLW failed\n");
        return -1;
    }
    bool isRtl = IsTextRtl(ws);
    HwndSetRtl(hwnd, isRtl);
    VecAppend(tooltipIds, id);
    return id;
}

TempStr Tooltip::GetTextTemp(int id) {
    return TooltipGetTextTemp(hwnd, parent, id);
}

void Tooltip::Update(int id, Str s, const Rect& rc, bool multiline) {
    TooltipUpdateText(hwnd, parent, id, s, multiline);
    TooltipUpdateRect(hwnd, parent, id, rc);
}

// Let a native control relay mouse events for its own tip.
void Tooltip::SetControlText(Str text) {
    if (str::Eq(lastText, text)) return;
    Delete();
    if (len(text) == 0) return;
    TooltipApplyColors(hwnd);
    TOOLINFOW ti{};
    ti.cbSize = sizeof(ti);
    ti.hwnd = GetParent(parent);
    ti.uId = (UINT_PTR)parent;
    ti.uFlags = TTF_IDISHWND | TTF_SUBCLASS | TTF_TRANSPARENT;
    ti.lpszText = CWStrTemp(text);
    if (SendMessageW(hwnd, TTM_ADDTOOLW, 0, (LPARAM)&ti)) lastText = str::Dup(text);
}

// this assumes we only have at most one tool per this tooltip
int Tooltip::SetSingle(Str s, const Rect& rc, bool multiline) {
    if (!hwnd || !parent) {
        return -1;
    }
    if (len(s) > 256) {
        // pathological cases make for tooltips that take too long to display
        // https://github.com/sumatrapdfreader/sumatrapdf/issues/2814
        s = Str(ShortenStringUtf8InTheMiddleTemp(s, 250));
    }

    // Same tip text: keep the tool and leave it where it first appeared.
    // Re-tracking to the cursor made the bubble follow the mouse inside the
    // same control (home-page buttons, rich-text links, canvas infotips).
    // Compare against lastText, not TTM_GETTEXT: the latter can fail to echo
    // the string back and would then re-create the tip on every WM_SETCURSOR.
    if (len(tooltipIds) == 1 && str::Eq(s, lastText)) {
        TooltipUpdateRect(hwnd, parent, tooltipIds[0], rc);
        return tooltipIds[0];
    }

    // Different text or no tool: replace.
    Delete();
    int id = Add(s, rc, multiline);
    if (id < 0) {
        return -1;
    }
    str::ReplaceWithCopy(&lastText, s);
    TooltipTrackActivateAtCursor(hwnd, parent, id);
    AnchorTip(this);
    return id;
}

int Tooltip::Count() {
    if (!hwnd) {
        return 0;
    }
    return TooltipGetCount(hwnd);
}

void Tooltip::Delete(int id) {
    (void)id;
    str::Free(lastText);
    lastText = {};
    if (!hwnd) {
        VecReset(tooltipIds);
        return;
    }
    if (len(tooltipIds) > 0) {
        TooltipTrackDeactivate(hwnd, parent, tooltipIds[0]);
    }
    SendMessageW(hwnd, TTM_POP, 0, 0);
    TooltipRemoveAll(hwnd);
    VecReset(tooltipIds);
}

// https://docs.microsoft.com/en-us/windows/win32/controls/ttm-setdelaytime
// type is: TTDT_AUTOPOP, TTDT_INITIAL, TTDT_RESHOW, TTDT_AUTOMATIC
// timeInMs is max 32767 (~32 secs)
void Tooltip::SetDelayTime(int type, int timeInMs) {
    ReportIf(!IsValidDelayType(type));
    ReportIf(timeInMs < 0);
    ReportIf(timeInMs > 32767);
    SendMessageW(hwnd, TTM_SETDELAYTIME, type, (LPARAM)timeInMs);
}
