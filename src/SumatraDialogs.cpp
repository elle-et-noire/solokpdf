/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

#include "base/Base.h"
#include "base/Win.h"
#include "gui/Dpi.h"
#include "gui/UIModels.h"
#include "gui/Layout.h"
#include "gui/win/WinGui.h"
#include "gui/PlatformFont.h"
#include "gui/Gfx.h"
#include "gui/GuiColors.h"
#include "gui/VirtCtrl.h"
#include "gui/win/ChromeCtrl.h"

#include "Settings.h"
#include "AppSettings.h"

#include "SumatraConfig.h"
#include "SumatraPDF.h"
#include "resource.h"
#include "Translations.h"
#include "Theme.h"
#include "DarkMode.h"
#include "base/Pixmap.h"
#include "EngineBase.h"
#include "shared/PdfToolsCommon.h"
#include "SumatraDialogs.h"

// http://msdn.microsoft.com/en-us/library/ms645398(v=VS.85).aspx
#pragma pack(push, 1)
struct DLGTEMPLATEEX {
    WORD dlgVer;    // 0x0001
    WORD signature; // 0xFFFF
    DWORD helpID;
    DWORD exStyle;
    DWORD style;
    WORD cDlgItems;
    short x, y, cx, cy;
    /*
    sz_Or_Ord menu;
    sz_Or_Ord windowClass;
    WCHAR     title[titleLen];
    WORD      pointsize;
    WORD      weight;
    BYTE      italic;
    BYTE      charset;
    WCHAR     typeface[stringLen];
    */
};
#pragma pack(pop)

// allocated in arena, or with malloc() if arena is nullptr
static DLGTEMPLATE* DupTemplate(int dlgId, Arena* arena = nullptr) {
    HRSRC dialogRC = FindResourceW(nullptr, MAKEINTRESOURCE(dlgId), RT_DIALOG);
    ReportIf(!dialogRC);
    HGLOBAL dlgTemplate = LoadResource(nullptr, dialogRC);
    ReportIf(!dlgTemplate);
    void* orig = LockResource(dlgTemplate);
    int size = (int)SizeofResource(nullptr, dialogRC);
    ReportIf(size <= 0);
    DLGTEMPLATE* ret = (DLGTEMPLATE*)MemDup(arena, orig, (size_t)size);
    UnlockResource(orig);
    return ret;
}

/*
Type: sz_Or_Ord

A variable-length array of 16-bit elements that identifies a menu resource for the dialog box. If the first element of
this array is 0x0000, the dialog box has no menu and the array has no other elements. If the first element is 0xFFFF,
the array has one additional element that specifies the ordinal value of a menu resource in an executable file. If the
first element has any other value, the system treats the array as a null-terminated Unicode string that specifies the
name of a menu resource in an executable file.
*/
static u8* SkipSzOrOrd(u8* d) {
    WORD* pw = (WORD*)d;
    WORD w = *pw++;
    if (w == 0x0000) {
        // no menu
    } else if (w == 0xffff) {
        // menu id followed by another WORD item
        pw++;
    } else {
        // anything else: zero-terminated WCHAR*
        WCHAR* s = (WCHAR*)pw;
        while (*s) {
            s++;
        }
        s++;
        pw = (WORD*)s;
    }
    return (u8*)pw;
}

static u8* SkipSz(u8* d) {
    WCHAR* s = (WCHAR*)d;
    while (*s) {
        s++;
    }
    s++;
    return (u8*)s;
}

static bool IsDlgTemplateEx(DLGTEMPLATE* tpl) {
    return tpl->style == MAKELONG(0x0001, 0xFFFF);
}

static bool HasDlgTemplateExFont(DLGTEMPLATEEX* tpl) {
    DWORD style = tpl->style & (DS_SETFONT | DS_FIXEDSYS);
    return style != 0;
}

// gets a dialog template from the resources and sets the RTL flag
// cf. http://www.ureader.com/msg/1484387.aspx
static void SetDlgTemplateRtl(DLGTEMPLATE* tpl) {
    if (IsDlgTemplateEx(tpl)) {
        ((DLGTEMPLATEEX*)tpl)->exStyle |= WS_EX_LAYOUTRTL;
    } else {
        tpl->dwExtendedStyle |= WS_EX_LAYOUTRTL;
    }
}

static int ToFontPointSize(int fontSize) {
    int res = (fontSize * 72) / 96;
    return res;
}

// https://stackoverflow.com/questions/14370238/can-i-dynamically-change-the-font-size-of-a-dialog-window-created-with-c-in-vi
// TODO: if changing font name would have do more complicated dance of replacing
// variable string in the middle of the struct
static void SetDlgTemplateExFont(DLGTEMPLATE* tmp, bool isRtl, int fontSize) {
    ReportIf(!IsDlgTemplateEx(tmp));
    if (isRtl) {
        SetDlgTemplateRtl(tmp);
    }
    DLGTEMPLATEEX* tpl = (DLGTEMPLATEEX*)tmp;
    ReportIf(!HasDlgTemplateExFont(tpl));
    u8* d = (u8*)tpl;
    d += sizeof(DLGTEMPLATEEX);
    // sz_Or_Ord menu
    d = SkipSzOrOrd(d);
    // sz_Or_Ord windowClass;
    d = SkipSzOrOrd(d);
    // WCHAR[] title
    d = SkipSz(d);
    // WCHAR pointSize;
    WORD* wd = (WORD*)d;
    fontSize = ToFontPointSize(fontSize);
    *wd = (WORD)fontSize;
}

static DLGTEMPLATE* GetRtLDlgTemplateTemp(int dlgId) {
    DLGTEMPLATE* tpl = DupTemplate(dlgId, GetTempArena());
    SetDlgTemplateRtl(tpl);
    return tpl;
}

// creates a dialog box that dynamically gets a right-to-left layout if needed
[[maybe_unused]] static INT_PTR CreateDialogBox(int dlgId, HWND parent, DLGPROC DlgProc, LPARAM data) {
    bool isRtl = IsUIRtl();
    bool isDefaultFont = IsAppFontSizeDefault();
    if (!isRtl && isDefaultFont) {
        return DialogBoxParam(nullptr, MAKEINTRESOURCE(dlgId), parent, DlgProc, data);
    }

    DLGTEMPLATE* tpl = DupTemplate(dlgId);
    int fntSize = GetAppFontSize();
    if (isDefaultFont) {
        SetDlgTemplateRtl(tpl);
    } else {
        SetDlgTemplateExFont(tpl, isRtl, fntSize);
    }

    INT_PTR res = DialogBoxIndirectParamW(nullptr, tpl, parent, DlgProc, data);
    free(tpl);
    return res;
}

void PrintAdvancedInitDlg(HWND hDlg) {
    DarkModeApplyToWindow(hDlg);
    HwndSetDlgItemText(hDlg, IDC_SECTION_PRINT_COMPATIBILITY, Tr("Compatibility"));
}

// the RTL dialog template is allocated in the temp arena so the returned page
// must be used before the temp arena is reset (e.g. inside PrintDlgEx())
void PrintAdvancedSetPage(PROPSHEETPAGE* psp) {
    psp->pszTemplate = MAKEINTRESOURCE(IDD_PROPSHEET_PRINT_ADVANCED);
    if (IsUIRtl()) {
        psp->pResource = GetRtLDlgTemplateTemp(IDD_PROPSHEET_PRINT_ADVANCED);
        psp->dwFlags |= PSP_DLGINDIRECT;
    }
}

// A redrawn dialog moved to a monitor with another scale: its fonts, buttons,
// fields and spacing scale from the DPI they were made for, then it takes the
// suggested rect, grown if what it holds needs more. The fonts it keeps for
// controls it adds later scale with them
static void OnDlgDpiChanged(WindowBase* w, WindowBase::DpiChangedEvent* ev) {
    ev->didHandle = true;
    if (!w->layout) {
        return;
    }
    int dpi = (int)ev->dpiX;
    for (PlatformFont** f : w->layoutFonts) {
        *f = GetDpiScaledPlatformFont(*f, w->layoutDpi, dpi);
    }
    w->SetFont(GetDpiScaledPlatformFont(w->GetFont(), w->layoutDpi, dpi));
    ScaleLayoutForDpi(w->layout, w->layoutDpi, dpi);
    w->layoutDpi = dpi;
    ApplyDpiChangedRect(w->hwnd, ev, true);
    Rect rc = HwndClientRect(w->hwnd);
    LayoutAndSizeToContent(w->layout, rc.dx, rc.dy, w->hwnd);
    w->DoLayout();
}

// The window of a redrawn dialog's buttons restyles on a DPI change, unless it
// handles that itself: one place for every dialog that uses them
static void FollowDpiChanges(HWND hwnd) {
    WindowBase* w = WindowBaseFromHwnd(hwnd);
    if (!w || w->onDpiChanged.IsValid()) {
        return;
    }
    w->layoutDpi = DpiGetForHwnd(hwnd);
    w->onDpiChanged = MkFunc1(OnDlgDpiChanged, w);
}

// A redrawn dialog's button: the chrome's push button on the dialog's surface.
// The primary one is the default action, which Enter clicks
VirtButton* NewDlgButton(HWND hwndForDpi, Str text, PlatformFont* font, CtrlButton kind) {
    DpiSetFromHwnd(hwndForDpi);
    FollowDpiChanges(hwndForDpi);
    VirtButton* b = NewCtrlButton(hwndForDpi, text, font, CtrlSurface::Dialog, kind);
    b->SetIsDefault(kind == CtrlButton::Primary);
    return b;
}

void SetDlgButtonEnabled(VirtButton* b, bool enabled) {
    if (enabled == b->HasFlag(vwfEnabled)) {
        return;
    }
    b->SetFlag(vwfEnabled, enabled);
    b->Invalidate();
}

PlatformFont* DlgUiFont(int px) {
    return GetUserGuiFont(StrL("Segoe UI"), DpiScale(px));
}

// creates the hidden popup window of a tool dialog, with the app icon and
// the dialog colors; false if the window could not be created
bool CreateToolDialog(WindowBase* w, HWND owner, Str title, PlatformFont* font, Color txt, Color bg) {
    CreateCustomArgs args;
    args.owner = owner;
    args.title = title;
    args.visible = false;
    args.style = WS_POPUPWINDOW | WS_CAPTION;
    args.font = font;
    args.isRtl = IsUIRtl();
    args.bgColor = bg;
    args.icon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(GetAppIconID()));
    w->CreateCustom(args);
    if (!w->hwnd) {
        return false;
    }
    w->SetColors(txt, bg);
    return true;
}

// sizes the dialog to fit `layout` (at least minDx x minDy), lays it out and
// centers it on `centerOn`
void SizeToLayout(WindowBase* w, ILayout* layout, int minDx, int minDy, HWND centerOn) {
    LayoutAndSizeToContent(layout, minDx, minDy, w->hwnd);
    w->DoLayout();
    HwndCenterDialog(w->hwnd, centerOn);
}

// a label centered in a line `dy` dips high
VirtText* NewDlgLabel(Str s, PlatformFont* font, TextRole role, int dy, bool prefix) {
    VirtText* t = NewVirtText({.s = s, .font = font, .role = role, .isRtl = IsUIRtl(), .prefix = prefix});
    int lineDy = PlatformFontLineHeight(font);
    t->padding.top = std::max(0, (DpiScale(dy) - lineDy) / 2);
    t->padding.bottom = std::max(0, DpiScale(dy) - lineDy - t->padding.top);
    return t;
}

constexpr int kDlgCaptionPadDy = 14;

// muted text over the line it describes, cut with ... when too long
VirtText* NewDlgCaption(Str s, PlatformFont* font, TextRole role) {
    VirtText* t = NewVirtText({.s = s, .font = font, .role = role, .isRtl = IsUIRtl(), .ellipsis = true});
    int padDx = DpiScale(kToolDlgPadDx);
    t->padding = Insets{DpiScale(kDlgCaptionPadDy), padDx, 0, padDx};
    return t;
}

// controls side by side, centered, the dialogs' gap apart
HBox* NewDlgRow() {
    auto* row = new HBox();
    row->alignCross = CrossAxisAlign::CrossCenter;
    row->rtl = IsUIRtl();
    row->gap = DpiScale(kToolDlgGapDx);
    return row;
}

// `extra` (a quiet button) at the left, Cancel and the one filled action at
// the right
ILayout* NewDlgFooter(VirtButton* cancel, VirtButton* ok, VirtButton* extra) {
    HBox* row = NewDlgRow();
    if (extra) {
        row->AddChild(extra);
    }
    row->AddChild(new Spacer(0, 0), 1);
    if (cancel) {
        row->AddChild(cancel);
    }
    row->AddChild(ok);
    auto* box = new VBox();
    box->alignCross = CrossAxisAlign::Stretch;
    box->AddChild(new Padding(row, DpiScaledInsets(kToolDlgFootPadDy, kToolDlgPadDx)));
    return box;
}

ILayout* NewSettingsFooter(HBox* row, VirtButton* cancel, VirtButton* ok) {
    constexpr int kGap = 8;
    constexpr int kVerticalPad = 5;
    row->gap = DpiScale(kGap);
    row->AddChild(cancel);
    row->AddChild(ok);
    return new Padding(row, DpiScaledInsets(kVerticalPad, 2 * kGap, kVerticalPad, kGap));
}

constexpr int kDlgListRowDy = 24;
// the rows' text lines up with the dialog's fields
constexpr int kDlgListInsetDx = 8;
constexpr int kDlgListRadius = 4;

Rect DlgListTextRect(Rect rc, int dpi) {
    int inset = DpiScaleByDpi(dpi, kDlgListInsetDx);
    rc.SubLR(inset, inset);
    return rc;
}

void PaintDlgListRow(Gfx* gfx, Rect rc, int dpi, bool selected, Color& bg, Color& text) {
    gfx->FillRect(rc, bg);
    if (selected) {
        bg = ThemeSelectionBg(bg);
        text = ThemeSelectionText(bg, text);
        gfx->FillRoundedRect(rc, DpiScaleByDpi(dpi, kDlgListRadius), bg);
    }
}

// Draw the optional metadata at the opposite end of the row.
void DrawDlgListItem(VirtListBox* lb, Gfx* gfx, Rect rc, bool selected, Str text, Str meta) {
    Color colBg = lb->GetColor(kColListBg);
    Color colText = lb->GetColor(kColListText);
    int dpi = lb->dpi;
    PaintDlgListRow(gfx, rc, dpi, selected, colBg, colText);
    Rect rcText = DlgListTextRect(rc, dpi);
    bool isRtl = IsUIRtl();
    if (len(meta) > 0) {
        u32 fmtMeta = gfxTextVCenter | (isRtl ? (gfxTextLeft | gfxTextRtl) : gfxTextRight);
        Color colMeta =
            selected ? ThemeSelectionText(colBg, ThemeWindowDarkerTextColor()) : ThemeWindowDarkerTextColor();
        gfx->DrawText(meta, rcText, fmtMeta, lb->font, colMeta);
        int metaDx = gfx->MeasureText(meta, lb->font).dx + DpiScaleByDpi(lb->dpi, kToolDlgGapDx);
        rcText.dx -= metaDx;
        if (isRtl) {
            rcText.x += metaDx;
        }
    }
    u32 fmt = gfxTextEllipsis | gfxTextVCenter;
    fmt |= isRtl ? (gfxTextRight | gfxTextRtl) : gfxTextLeft;
    gfx->DrawText(text, rcText, fmt, lb->font, colText);
}

static void DrawDlgListRow(VirtListBox::DrawItemEvent* ev) {
    VirtListBox* lb = ev->listBox;
    DrawDlgListItem(lb, ev->gfx, ev->itemRect, ev->selected, lb->model->Item(ev->itemIndex), {});
}

void StyleSettingsList(VirtListBox* lb, int dpi, PlatformFont* font) {
    constexpr int kVerticalPad = 4;
    int padY = DpiScaleByDpi(dpi, kVerticalPad);
    int padX = DpiScaleByDpi(dpi, kDlgListInsetDx);
    lb->padding = Insets{padY, padX, padY, padX};
    lb->dpi = dpi;
    lb->font = font;
    lb->itemDy = DpiScaleByDpi(dpi, kDlgListRowDy);
    lb->onDrawItem = MkFunc1Void<VirtListBox::DrawItemEvent*>(DrawDlgListRow);
}

// a list on the dialog's background, its rows drawn by DrawDlgListRow
VirtListBox* NewDlgList(int dpi, PlatformFont* font) {
    auto* lb = new VirtListBox();
    lb->dpi = dpi;
    lb->font = font;
    lb->itemDy = DpiScaleByDpi(dpi, kDlgListRowDy);
    lb->showFocusRing = false;
    lb->onDrawItem = MkFunc1Void<VirtListBox::DrawItemEvent*>(DrawDlgListRow);
    return lb;
}

// the list under a hairline, its rows' text in line with the fields
ILayout* NewDlgListBox(VirtListBox* lb) {
    return new Padding(lb, DpiScaledInsets(kToolDlgFilesPadDy, kToolDlgPadDx - kDlgListInsetDx));
}

Edit* NewDlgBorderedEdit(HWND parent, PlatformFont* font, Str cue) {
    Edit::CreateArgs args;
    args.parent = parent;
    args.font = font;
    args.ctrlSurface = CtrlSurface::Dialog;
    args.isRtl = IsUIRtl();
    args.cueText = cue;
    auto* e = new Edit();
    HWND hwnd = e->Create(args);
    ReportIf(!hwnd);
    return e;
}

// a chrome field on the dialog's surface, as tall as its drop-downs
Edit* NewDlgEdit(HWND parent, PlatformFont* font, Str text, int idealChars) {
    Edit::CreateArgs args;
    args.parent = parent;
    args.font = font;
    args.ctrlSurface = CtrlSurface::Dialog;
    args.isRtl = IsUIRtl();
    args.text = text;
    args.idealWidthChars = idealChars;
    auto* e = new Edit();
    e->Create(args);
    return e;
}

static Checkbox* NewDlgCheckboxOrRadio(HWND parent, Str text, PlatformFont* font, bool checked, bool isRadio,
                                       bool groupStart) {
    Checkbox::CreateArgs args;
    args.parent = parent;
    args.text = text;
    args.font = font;
    args.isRtl = IsUIRtl();
    args.isRadio = isRadio;
    args.isGroupStart = groupStart;
    args.initialState = checked ? Checkbox::State::Checked : Checkbox::State::Unchecked;
    args.ctrlSurface = CtrlSurface::Dialog;
    auto* c = new Checkbox();
    c->Create(args);
    return c;
}

Checkbox* NewDlgCheckbox(HWND parent, Str text, PlatformFont* font, bool checked) {
    return NewDlgCheckboxOrRadio(parent, text, font, checked, false, false);
}

// groupStart: the first radio of its group
Checkbox* NewDlgRadio(HWND parent, Str text, PlatformFont* font, bool checked, bool groupStart) {
    return NewDlgCheckboxOrRadio(parent, text, font, checked, true, groupStart);
}

// a row of the dialog's controls, as tall as a row of a list
HBox* NewDlgFieldRow() {
    HBox* row = NewDlgRow();
    row->minDy = DpiScale(kToolDlgRowDy);
    return row;
}

// the controls between two hairlines, padded as the tool dialogs pad them
ILayout* NewDlgSection(ILayout* content) {
    return new Padding(content, DpiScaledInsets(kToolDlgFilesPadDy, kToolDlgPadDx));
}

// the labels as wide as the widest, so the fields after them line up
void AlignDlgLabels(const Vec<VirtText*>& labels) {
    int dx = 0;
    for (VirtText* t : labels) {
        dx = std::max(dx, t->GetIdealSize().dx);
    }
    for (VirtText* t : labels) {
        t->padding.right += dx - t->GetIdealSize().dx;
    }
}
