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

//- Checkbox

// https://docs.microsoft.com/en-us/windows/win32/controls/buttons

static Kind kindCheckbox = "checkbox";

static Checkbox::State GetButtonState(HWND hwnd) {
    auto res = Button_GetCheck(hwnd);
    return (Checkbox::State)res;
}

static void SetButtonState(HWND hwnd, Checkbox::State newState) {
    ReportIf(!hwnd);
    Button_SetCheck(hwnd, newState);
}

Checkbox::Checkbox() {
    kind = kindCheckbox;
}

//--- the chrome check box (ADR-024)

// the box's side (DIP)
constexpr int kCheckBoxDip = 16;

static CtrlMark CheckMarkOf(HWND hwnd) {
    DWORD type = (DWORD)GetWindowLongW(hwnd, GWL_STYLE) & BS_TYPEMASK;
    bool radio = type == BS_RADIOBUTTON || type == BS_AUTORADIOBUTTON;
    return radio ? CtrlMark::Radio : CtrlMark::Box;
}

static CtrlCheck CheckOf(LRESULT state) {
    if (state & BST_INDETERMINATE) {
        return CtrlCheck::Mixed;
    }
    return (state & BST_CHECKED) ? CtrlCheck::On : CtrlCheck::Off;
}

// Paints the whole control in place of Windows' button: the box and the label
// in the surface's colors. Focus shows only after keyboard use, as Windows'
void Checkbox::PaintCtrl(HDC hdc) {
    Rect r = HwndClientRect(hwnd);
    if (r.IsEmpty()) {
        return;
    }
    int dpi = DpiGetForHwnd(hwnd);
    CtrlMetrics m = GetCtrlMetrics(CtrlRole::Field, font, dpi);
    LRESULT ui = SendMessageW(hwnd, WM_QUERYUISTATE, 0, 0);
    LRESULT state = SendMessageW(hwnd, BM_GETSTATE, 0, 0);
    CtrlLook look;
    look.hover = ctrlHover;
    look.pressed = (state & BST_PUSHED) != 0;
    look.focused = (state & BST_FOCUS) && !(ui & UISF_HIDEFOCUS);
    look.disabled = !IsWindowEnabled(hwnd);
    CtrlCheck check = CheckOf(state);
    CtrlMark mark = CheckMarkOf(hwnd);
    bool hideAccel = (ui & UISF_HIDEACCEL) != 0;
    bool rtl = HwndIsRtl(hwnd);
    TempStr text = HwndGetTextTemp(hwnd);

    u32 extra = MurmurHash2(text) ^ ((u32)check << 1) ^ ((u32)mark << 3) ^ ((u32)hideAccel << 4) ^ ((u32)rtl << 5) ^
                (u32)(uintptr_t)font;
    bool repaint = false;
    u32 key = CtrlFrameKey(ctrlSurface, CtrlRole::Field, m, look, kColorUnset, extra);
    HDC mem = CtrlFrameBuffer(this, hdc, r.Size(), key, &repaint);
    if (!mem) {
        return;
    }
    if (repaint) {
        // the buffer isn't mirrored: place the box as a mirrored DC would
        int boxDx = DpiScaleByDpi(dpi, kCheckBoxDip);
        Rect box{rtl ? r.dx - boxDx : 0, (r.dy - boxDx) / 2, boxDx, boxDx};
        Gfx* gfx = GfxCreate(mem);
        gfx->FillRect(r, CtrlPalette(ctrlSurface)[kColCtrlSurface]);
        PaintCtrlCheck(gfx, box, ctrlSurface, m, look, check, mark);
        delete gfx;

        // the label as Windows draws it: GDI, the mnemonic underlined after Alt
        int gap = DpiScaleByDpi(dpi, kCtrlLabelGapDip);
        RECT tr{box.Right() + gap, 0, r.dx, r.dy};
        UINT fmt = DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS;
        if (rtl) {
            tr = {0, 0, box.x - gap, r.dy};
            fmt |= DT_RIGHT | DT_RTLREADING;
        }
        if (hideAccel) {
            fmt |= DT_HIDEPREFIX;
        }
        SetBkMode(mem, TRANSPARENT);
        SetTextColor(mem, CtrlTextColor(ctrlSurface, look));
        HGDIOBJ prevFont = SelectObject(mem, GetHFont());
        DrawTextW(mem, ToWStrTemp(text).s, -1, &tr, fmt);
        SelectObject(mem, prevFont);
    }
    BitBlt(hdc, 0, 0, r.dx, r.dy, mem, 0, 0, SRCCOPY | (rtl ? NOMIRRORBITMAP : 0));
}

void Checkbox::SetCtrlHover(bool on) {
    if (on == ctrlHover) {
        return;
    }
    ctrlHover = on;
    HwndInvalidate(hwnd);
}

// Windows paints a button straight away on a state change, outside WM_PAINT:
// paint ours over it in the same message
static void RepaintNow(Checkbox* c) {
    HDC hdc = GetDC(c->hwnd);
    if (hdc) {
        c->PaintCtrl(hdc);
        ReleaseDC(c->hwnd, hdc);
    }
}

static bool ChangesLook(UINT msg) {
    switch (msg) {
        case BM_SETCHECK:
        case BM_SETSTATE:
        case BM_SETSTYLE:
        case WM_LBUTTONDOWN:
        case WM_LBUTTONDBLCLK:
        case WM_LBUTTONUP:
        case WM_KEYDOWN:
        case WM_KEYUP:
        case WM_SETFOCUS:
        case WM_KILLFOCUS:
        case WM_ENABLE:
        case WM_SETTEXT:
        case WM_SETFONT:
        case WM_UPDATEUISTATE:
        case WM_CAPTURECHANGED:
        case WM_MOUSEMOVE:
        case WM_STYLECHANGED:
        case WM_THEMECHANGED:
            return true;
    }
    return false;
}

static LRESULT CALLBACK ChromeCheckProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR data) {
    auto* c = (Checkbox*)data;
    switch (msg) {
        case WM_NCDESTROY:
            RemoveWindowSubclass(hwnd, ChromeCheckProc, id);
            return DefSubclassProc(hwnd, msg, wp, lp);
        case WM_ERASEBKGND:
            return TRUE;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            c->PaintCtrl(hdc);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_PRINTCLIENT:
            c->PaintCtrl((HDC)wp);
            return 0;
        case WM_MOUSEMOVE:
            if (!c->ctrlHover) {
                TrackMouseLeave(hwnd);
                c->ctrlHover = true;
            }
            break;
        case WM_MOUSELEAVE:
            c->SetCtrlHover(false);
            break;
    }
    LRESULT res = DefSubclassProc(hwnd, msg, wp, lp);
    if (ChangesLook(msg)) {
        RepaintNow(c);
    }
    return res;
}

HWND Checkbox::Create(const CreateArgs& args) {
    onCommand = MkMethod1<Checkbox, ControlBase::CommandEvent*, &Checkbox::OnCommand>(this);
    onMessageReflect = MkMethod1<Checkbox, ControlBase::MessageReflectEvent*, &Checkbox::OnMessageReflect>(this);
    CreateControlArgs cargs;
    cargs.parent = args.parent;
    cargs.isRtl = args.isRtl;
    cargs.text = args.text;
    cargs.font = args.font;
    cargs.className = WC_BUTTONW;
    cargs.style = WS_CHILD | WS_VISIBLE | WS_TABSTOP;
    cargs.style |= args.isRadio ? BS_AUTORADIOBUTTON : BS_AUTOCHECKBOX;
    if (args.isGroupStart) {
        cargs.style |= WS_GROUP;
    }

    ControlBase::CreateControl(cargs);
    SetButtonState(hwnd, args.initialState);
    ctrlSurface = args.ctrlSurface;
    if (ctrlSurface != CtrlSurface::None) {
        SetWindowSubclass(hwnd, ChromeCheckProc, 1, (DWORD_PTR)this);
        ApplyCtrlColors(this);
    }
    SizeToIdealSize(this);
    return hwnd;
}

// A checkbox draws its label on the parent's background, which by default is
// the gray button face. Answer the reflected WM_CTLCOLORSTATIC with our own
// colors so the control blends into a themed (or plain white) parent.
void Checkbox::OnMessageReflect(ControlBase::MessageReflectEvent* ev) {
    if (ev->msg == WM_CTLCOLORSTATIC || ev->msg == WM_CTLCOLORBTN) {
        HDC hdc = (HDC)ev->wparam;
        if (!IsSpecialColor(textColor)) {
            SetTextColor(hdc, textColor);
        }
        if (!IsSpecialColor(bgColor)) {
            SetBkColor(hdc, bgColor);
        }
        auto* br = BackgroundBrush();
        ev->result = (LRESULT)br;
    }
}

void Checkbox::OnCommand(ControlBase::CommandEvent* ev) {
    auto code = HIWORD(ev->wparam);
    if (code == BN_CLICKED && onStateChanged.IsValid()) {
        onStateChanged.Call();
        ev->didHandle = true;
    }
}

Size Checkbox::GetIdealSize() {
    if (ctrlSurface == CtrlSurface::None) {
        return ButtonGetIdealSize(hwnd);
    }
    // the box, the label gap and the label, with Windows' padding around them
    int dpi = DpiGetForHwnd(hwnd);
    RECT tr{};
    HDC hdc = GetDC(hwnd);
    HGDIOBJ prevFont = SelectObject(hdc, GetHFont());
    DrawTextW(hdc, ToWStrTemp(HwndGetTextTemp(hwnd)).s, -1, &tr, DT_SINGLELINE | DT_CALCRECT);
    SelectObject(hdc, prevFont);
    ReleaseDC(hwnd, hdc);
    int boxDx = DpiScaleByDpi(dpi, kCheckBoxDip);
    int dx = boxDx + DpiScaleByDpi(dpi, kCtrlLabelGapDip) + (tr.right - tr.left) + DpiScaleByDpi(dpi, kCtrlGapDip);
    int dy = std::max(boxDx, (int)(tr.bottom - tr.top)) + DpiScaleByDpi(dpi, kCtrlGapDip);
    return {dx, dy};
}

void Checkbox::SetState(State newState) {
    ReportIf(!hwnd);
    SetButtonState(hwnd, newState);
}

Checkbox::State Checkbox::GetState() const {
    return GetButtonState(hwnd);
}

void Checkbox::SetIsChecked(bool isChecked) {
    ReportIf(!hwnd);
    Checkbox::State newState = isChecked ? Checkbox::State::Checked : Checkbox::State::Unchecked;
    SetButtonState(hwnd, newState);
}

bool Checkbox::IsChecked() const {
    ReportIf(!hwnd);
    auto state = GetState();
    return state == Checkbox::State::Checked;
}
