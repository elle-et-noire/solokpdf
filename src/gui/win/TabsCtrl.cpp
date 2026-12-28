/* Copyright 2024 the SumatraPDF project authors (see AUTHORS file).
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
#include "gui/VirtCtrl.h"
#include "gui/win/ChromeCtrl.h"
#include "AppHelpersCommon.h"
#include "gui/win/TabsCtrl.h"

// Forward declaration - defined in MainWindow.cpp
struct MainWindow;
MainWindow* FindMainWindowByHwnd(HWND hwnd);

//--- Tabs
//
// TabsCtrl is a VirtCtrl hosted in its own child HWND so the frame can
// SetWindowPos it, and so the drag loop can capture the mouse and map to
// screen coordinates. Each tab is a TabCtrl child with a VirtCloseButton.

static Kind kindTabs = "tabs";
static Kind kindTabCtrl = "tabCtrl";
static Kind kindTabsPlus = "tabsPlus";

using Gdiplus::Bitmap;
using Gdiplus::CompositingQualityHighQuality;
using Gdiplus::Font;
using Gdiplus::Graphics;
using Gdiplus::SolidBrush;
using Gdiplus::StringAlignmentCenter;
using Gdiplus::StringFormat;
using Gdiplus::TextRenderingHintClearTypeGridFit;
using Gdiplus::UnitPixel;

static const WStr kTabsCtrlClassName = L"SumatraTabsCtrlClass";

// narrower non-selected tabs hide their ✕ (DIP)
constexpr int kCloseMinTabDx = 100;
// how much a hovered ✕ moves toward the text color (AdjustLightness2 units)
constexpr float kCloseHoverStep = 50.0f;
constexpr int kPinIconDip = 12;
constexpr int kPinGapDip = 4;

// hwnd is kept LTR (like the canvas); UI direction comes from the parent frame
static bool IsTabsRtl(HWND hwnd) {
    HWND parent = GetParent(hwnd);
    return parent && HwndIsRtl(parent);
}

TabInfo::~TabInfo() {
    str::Free(text);
    str::Free(tooltip);
    str::Free(pageText);
}

//--- TabCtrl: one tab

// paints the tab (background, title, dirty dot) and hosts its ✕. It doesn't own
// its TabInfo: the control's `tabs` does
struct TabCtrl : VirtCtrl {
    TabsCtrl* tabsCtrl = nullptr;
    TabInfo* ti = nullptr;
    VirtCloseButton* closeBtn = nullptr;
    Size idealSize;
    // the ✕ glyph itself, inside the close button's larger hit area
    Rect rClose;

    TabCtrl();
    ~TabCtrl() override = default;

    int Idx();
    bool IsSelected();
    bool IsUnderMouse();
    bool HasCloseRoom();
    bool CloseVisible();
    Color BgColor();

    Size GetIdealSize() override;
    void SetBounds(Rect) override;
    void Paint(VirtPaintCtx&) override;
    Str UiaName() override;
    bool UiaIsOn() override;
    void UiaActivate() override;
    void OnMouseDown(VirtMouseEvent*);
    void OnMouseUp(VirtMouseEvent*);
    void OnGetTooltip(VirtTooltipEvent*);
    void OnCloseClick(VirtMouseEvent* ev = nullptr);
};

TabCtrl::TabCtrl() {
    kind = kindTabCtrl;
    colorDefaults = gColsTab;
    nColors = kColTabCount;
    onMouseDown = MkMethod1<TabCtrl, VirtMouseEvent*, &TabCtrl::OnMouseDown>(this);
    onMouseUp = MkMethod1<TabCtrl, VirtMouseEvent*, &TabCtrl::OnMouseUp>(this);
    onGetTooltip = MkMethod1<TabCtrl, VirtTooltipEvent*, &TabCtrl::OnGetTooltip>(this);
    uiaRole = VirtUiaRole::TabItem;
#if defined(SOLOKPDF_PDFIUM)
    SetFlag(vwfFocusable, true);
    SetFlag(vwfNoMouseFocus, true);
#endif
    closeBtn = new VirtCloseButton();
    closeBtn->onClick = MkMethod1<TabCtrl, VirtMouseEvent*, &TabCtrl::OnCloseClick>(this);
    closeBtn->visibility = Visibility::Collapse;
    AddChild(closeBtn);
}

int TabCtrl::Idx() {
    return tabsCtrl ? VecFind(tabsCtrl->tabs, ti) : -1;
}

bool TabCtrl::IsSelected() {
    int idx = Idx();
    if (idx < 0) {
        return false;
    }
    TabsCtrl* tc = tabsCtrl;
    if (tc->IsValidIdx(tc->tabForceShowSelected)) {
        return idx == tc->tabForceShowSelected;
    }
    return idx == tc->selectedIdx;
}

bool TabCtrl::IsUnderMouse() {
    return tabsCtrl && tabsCtrl->tabHighlighted == Idx();
}

Color TabCtrl::BgColor() {
    // the strip's colors: the app sets the selected tab's per window
    Color selected = tabsCtrl->GetColor(kColTabBg);
    Color inactive = tabsCtrl->GetColor(kColTabInactiveBg);
    bool isSelected = IsSelected();
    bool isUnderMouse = IsUnderMouse();
    // a tab with a color of its own keeps it, shaded when it isn't selected
    if (!IsSpecialColor(ti->tabColor)) {
        if (isSelected) {
            return ti->tabColor;
        }
        return AccentColor(ti->tabColor, isUnderMouse ? 35 : 25);
    }
    if (isSelected) {
        return selected;
    }
    return isUnderMouse ? AccentColor(inactive, 10) : inactive;
}

Size TabCtrl::GetIdealSize() {
    return idealSize;
}

// Close glyph grows with tab height (taller UI fonts / tab bar) so it
// stays usable on touch; floor 16 DIP, cap 28 DIP (issue #5220).
static int CloseGlyphDx(int tabDy) {
    int closeDy = limitValue(tabDy - DpiScale(6), DpiScale(16), DpiScale(28));
    return std::min(closeDy, tabDy);
}

// The ✕ is the circle's middle third, so the circle's own margin already
// spaces it from the edge.
static int CloseGlyphPad(int) {
    return DpiScale(4);
}

// what the ✕ takes from a tab sized to its label: the glyph, its padding and
// the gap before the label
static int CloseRoomDx(int tabDy) {
    int closeDx = CloseGlyphDx(tabDy);
    return closeDx + CloseGlyphPad(closeDx) + DpiScale(4);
}

void TabCtrl::SetBounds(Rect r) {
    VirtCtrl::SetBounds(r);
    HWND hwnd = GetHwnd();
    int dx = r.dx;
    int dy = r.dy;

    int closeDx = CloseGlyphDx(dy);
    // the ✕ is the toolbar's icon at the toolbar's size (ADR-024)
    closeBtn->iconPx = ChromeIconPx(DpiGetForHwnd(hwnd));
#if !defined(SOLOKPDF_PDFIUM)
    closeDx = std::max(closeDx, std::min(closeBtn->iconPx, dy));
#endif
    closeBtn->iconPx = std::max(1, closeBtn->iconPx * 3 / 4);
    int closePad = CloseGlyphPad(closeDx);
    // Keep the glyph inside the tab when tabs are very narrow.
    if (closeDx + closePad > dx) {
        closeDx = limitValue(dx - 2, 0, closeDx);
        closePad = std::max(0, (dx - closeDx) / 2);
    }
    closeBtn->iconPx = std::min(closeBtn->iconPx, closeDx);
    bool isRtl = IsTabsRtl(hwnd);
    int closeX = isRtl ? closePad : dx - closeDx - closePad;
    rClose = {r.x + closeX, r.y + (dy - closeDx) / 2, closeDx, closeDx};

#if defined(SOLOKPDF_PDFIUM)
    // Match the hover circle's bounds so the top edge selects the tab even above the ✕.
    closeBtn->SetBounds(rClose);
#else
    // Hit target: at least ~40 DIP wide (touch-friendly), full tab height.
    // Cap at half the tab so title still has a drag/select zone.
    int minHitDx = DpiScale(40);
    int hitDx = std::max(closeDx + (2 * closePad), minHitDx);
    hitDx = std::min(hitDx, std::max(closeDx + closePad, dx / 2));
    hitDx = std::min(hitDx, dx);

    Rect hit = {isRtl ? r.x : r.x + dx - hitDx, r.y, hitDx, dy};
    // the glyph is painted in the button's content rect, so the padding is what
    // makes the hit area bigger than the ✕ itself
    closeBtn->padding.left = rClose.x - hit.x;
    closeBtn->padding.top = rClose.y - hit.y;
    closeBtn->padding.right = hit.Right() - rClose.Right();
    closeBtn->padding.bottom = hit.Bottom() - rClose.Bottom();
    closeBtn->SetBounds(hit);
#endif

    closeBtn->visibility = CloseVisible() ? Visibility::Visible : Visibility::Collapse;
}

// Keep the middle of a document tab available for selection, even on hover.
bool TabCtrl::HasCloseRoom() {
    return ti->fitToLabel || bounds.dx >= 2 * CloseRoomDx(bounds.dy);
}

bool TabCtrl::CloseVisible() {
    if (!ti->canClose) {
        return false;
    }
#if defined(SOLOKPDF_PDFIUM)
    return HasCloseRoom() && (IsSelected() || IsUnderMouse());
#else
    return ti->fitToLabel || IsSelected() || bounds.dx >= DpiScale(kCloseMinTabDx);
#endif
}

void TabCtrl::Paint(VirtPaintCtx& ctx) {
    Gfx* gfx = ctx.gfx;
    HWND hwnd = GetHwnd();
    Rect r = ctx.bounds;
    Color tabBgCol = BgColor();
    Color textColor = TabTextColorForBackground(tabsCtrl->GetColor(kColTabText), tabBgCol);
    if (ti->isError) {
        // a tab whose document failed to load shows its title in red, shaded
        // to stay readable on light and dark tab backgrounds
        textColor = IsLightColor(tabBgCol) ? MkRgb(0xC4, 0x1E, 0x1E) : MkRgb(0xFF, 0x6A, 0x6A);
    }

#if defined(SOLOKPDF_PDFIUM)
    // Obsidian's tabs (ADR-029): the active one rises from the strip with
    // rounded top corners, a hovered one gets a soft rounded fill, the others
    // sit on the strip with a muted title
    Color stripCol = tabsCtrl->GetColor(kColTabInactiveBg);
    int round = std::min(r.dx, DpiScale(12));
    gfx->FillRect(r, stripCol);
    if (IsSelected() || !IsSpecialColor(ti->tabColor)) {
        gfx->PushClip(r);
        gfx->FillRoundedRect({r.x, r.y, r.dx, r.dy + round}, round, tabBgCol);
        gfx->PopClip();
    } else if (tabBgCol != stripCol) {
        int in = std::min(r.dx / 2, DpiScale(4));
        gfx->FillRoundedRect({r.x + (in / 2), r.y + in, r.dx - in, r.dy - (2 * in)}, DpiScale(8), tabBgCol);
    }
    if (!HasCloseRoom() && !IsSelected() && r.dx > 1) {
        int inset = r.dy / 4;
        gfx->FillRect({r.Right() - 1, r.y + inset, 1, r.dy - 2 * inset}, AccentColor(stripCol, 18));
    }
    if (!IsSelected() && !ti->isError) {
        textColor = TabTextColorForBackground(tabsCtrl->GetColor(kColTabInactiveText), tabBgCol);
    }
#else
    gfx->FillRect(r, tabBgCol);
#endif

    bool isRtl = IsTabsRtl(hwnd);
    PlatformFont* font = tabsCtrl->GetFont();

    // draw text — inset from the close glyph (size varies with tab height),
    // or using the full tab width when the ✕ is hidden
    Rect rTxt = r;
    int textPad = DpiScale(8);
    int textGap = DpiScale(4);
#if defined(SOLOKPDF_PDFIUM)
    // Keep the label and unsaved dot still when the close button appears.
    bool closeVisible = ti->canClose && HasCloseRoom();
    if (!HasCloseRoom()) {
        textPad = std::min(DpiScale(4), r.dx / 6);
    }
#else
    bool closeVisible = CloseVisible();
#endif
    if (isRtl) {
        // RTL: close on the left — text after the close circle
        int textLeft = closeVisible ? rClose.x + rClose.dx + textGap : r.x + textPad;
        rTxt.x = textLeft;
        rTxt.dx = std::max(0, (r.x + r.dx - textPad) - textLeft);
    } else {
        // LTR: close on the right — text before the close circle
        rTxt.x = r.x + textPad;
        int textRight = closeVisible ? rClose.x - textGap : r.x + r.dx - textPad;
        rTxt.dx = std::max(0, textRight - rTxt.x);
    }
    if (ti->isPinned) {
        int px = std::min(DpiScale(kPinIconDip), rTxt.dx);
        if (Pixmap* pin = ChromeIconPixmap(ChromeIcon::Pin, px, textColor)) {
            int x = isRtl ? rTxt.Right() - px : rTxt.x;
            gfx->DrawPixmap(pin, {x, rTxt.y + (rTxt.dy - px) / 2, px, px});
            int used = std::min(rTxt.dx, px + DpiScale(kPinGapDip));
            if (!isRtl) {
                rTxt.x += used;
            }
            rTxt.dx -= used;
        }
    }
    // Reserve the dot before eliding text so it never covers the name or the ✕.
    int dotDx = ti->isDirty ? std::min(rTxt.dx, 2 * DpiScale(3)) : 0;
    int dotGap = dotDx ? std::min(rTxt.dx - dotDx, DpiScale(3)) : 0;
    if (isRtl) {
        rTxt.x += dotDx + dotGap;
    }
    rTxt.dx -= dotDx + dotGap;
    PlatformFont* pageFont = font;
    int pageDx = 0;
    if (tabsCtrl->showPageText && len(ti->pageText) > 0) {
        PlatformFont* scaled = GetScaledPlatformFont(font, 85);
        if (scaled) {
            pageFont = scaled;
        }
        pageDx = gfx->MeasureText(ti->pageText, pageFont).dx;
        if (pageDx + DpiScale(12) >= rTxt.dx) {
            pageDx = 0;
        }
    }

    Rect rFile = rTxt;
    Rect rPage{};
    if (pageDx > 0) {
        if (isRtl) {
            rPage = {rTxt.x, rTxt.y, pageDx, rTxt.dy};
            rFile.x = rTxt.x + pageDx;
            rFile.dx = rTxt.dx - pageDx;
        } else {
            rFile.dx = rTxt.dx - pageDx;
            rPage = {rFile.Right(), rTxt.y, pageDx, rTxt.dy};
        }
    }

    u32 fmt = gfxTextEllipsis | gfxTextVCenter | (isRtl ? gfxTextRight : gfxTextLeft);
    if (ti->fitToLabel) {
        // the margins are the tab's own: see FitToLabelDx(). The label keeps its
        // place whether the ✕ shows or not
        rFile = r;
        int room = CloseRoomDx(r.dy);
        rFile.dx = std::max(0, rFile.dx - room);
        if (isRtl) {
            rFile.x += room;
        }
        fmt = gfxTextEllipsis | gfxTextVCenter | gfxTextCenter;
    }
    Str label = ti->text;
#if defined(SOLOKPDF_PDFIUM)
    // A sliver of a letter is hard to distinguish from the tab separators.
    if (!HasCloseRoom() && rFile.dx < rFile.dy && len(label) > 0) {
        int n = utf8RuneLen((const u8*)label.s);
        if (n > 0 && n <= len(label)) {
            Str first(label.s, n);
            int firstDx = gfx->MeasureText(first, font).dx;
            if (firstDx + gfx->MeasureText(StrL("..."), font).dx > rFile.dx) {
                label = firstDx <= rFile.dx ? first : Str{};
                fmt = gfxTextVCenter | gfxTextCenter;
            }
        }
    }
#endif
    if (len(label) > 0) {
        gfx->DrawText(label, rFile, fmt, font, textColor);
    }
    if (pageDx > 0) {
        Color pageCol = AccentColor(textColor, 40);
        u32 pageFmt = gfxTextVCenter | gfxTextNoClip | (isRtl ? gfxTextRight : gfxTextLeft);
        gfx->DrawText(ti->pageText, rPage, pageFmt, pageFont, pageCol);
    }

    // draw red dot after tab text for dirty (unsaved) tabs
    if (dotDx > 0) {
        int textDx = std::min(gfx->MeasureText(ti->text, font).dx, rFile.dx);
        int offset = (pageDx ? rTxt.dx : textDx) + dotGap;
        int dotX = isRtl ? rTxt.Right() - offset - dotDx : rTxt.x + offset;
        int dotY = r.y + (r.dy - dotDx) / 2;
        gfx->FillEllipse({dotX, dotY, dotDx, dotDx}, MkRgb(0xEE, 0x22, 0x22));
    }

    // the ✕ blends into the tab, so it takes the tab's background; hovered it
    // only steps toward the text color, without the red circle
    closeBtn->SetColor(kColCloseCircle, tabBgCol);
    closeBtn->SetColor(kColCloseCircleHover, kColorTransparent);
    Color x = closeBtn->GetColor(kColCloseX);
    float step = IsLightColor(tabBgCol) ? -kCloseHoverStep : kCloseHoverStep;
    closeBtn->SetColor(kColCloseXHover, AdjustLightness2(x, step));
#if defined(SOLOKPDF_PDFIUM)
    // hovered, the muted ✕ takes the title's color over a soft fill (ADR-029)
    closeBtn->SetColor(kColCloseCircleHover, AccentColor(tabBgCol, 10));
    closeBtn->SetColor(kColCloseXHover, TabTextColorForBackground(tabsCtrl->GetColor(kColTabText), tabBgCol));
    if (IsSelected() && GetFocus() == hwnd) {
        Rect frame = r;
        int edge = DpiScale(1);
        frame.Inflate(-edge, -edge);
        DrawSelectionOutline(gfx, frame, 2 * DpiScale(kCtrlRadiusDip), DpiScale(2), textColor);
    }
#endif
}

void TabCtrl::OnMouseDown(VirtMouseEvent* ev) {
    tabsCtrl->OnTabMouseDown(this, *ev);
    ev->didHandle = true;
}

void TabCtrl::OnMouseUp(VirtMouseEvent* ev) {
    // the drag / migration handling needs capture and screen coordinates, so it
    // stays in the host WndProc
    ev->didHandle = true;
}

// VirtRoot::UpdateTooltip shows this. A second TTF_SUBCLASS tooltip on the
// tab HWND used to appear as well, so the tip showed twice.
void TabCtrl::OnGetTooltip(VirtTooltipEvent* ev) {
    if (!tabsCtrl || !tabsCtrl->withToolTips || !ti) {
        return;
    }
    ev->tip = len(ti->tooltip) > 0 ? fmt("%s%s", ti->tooltip, ti->pageText) : Str{};
}

void TabCtrl::OnCloseClick(VirtMouseEvent*) {
    tabsCtrl->CloseTab(Idx());
}

Str TabCtrl::UiaName() {
    return ti ? ti->text : Str();
}

bool TabCtrl::UiaIsOn() {
    int idx = Idx();
    return idx >= 0 && idx == tabsCtrl->selectedIdx;
}

//--- TabsPlusBtn: the "+" after the tabs

struct TabStripButton : VirtCtrl {
    TabsCtrl* tabsCtrl = nullptr;
    ChromeIcon icon = ChromeIcon::Plus;
    Func0 action;

    TabStripButton();
    ~TabStripButton() override = default;

    Size GetIdealSize() override;
    void Paint(VirtPaintCtx&) override;
    void OnInvalidate();
    void OnClick(VirtMouseEvent*);
};

TabStripButton::TabStripButton() {
    kind = kindTabsPlus;
    colorDefaults = gColsTab;
    nColors = kColTabCount;
    cursor = CursorId::Hand;
    onMouseEnter = MkMethod0<TabStripButton, &TabStripButton::OnInvalidate>(this);
    onMouseLeave = MkMethod0<TabStripButton, &TabStripButton::OnInvalidate>(this);
    onClick = MkMethod1<TabStripButton, VirtMouseEvent*, &TabStripButton::OnClick>(this);
}

Size TabStripButton::GetIdealSize() {
    return bounds.Size();
}

void TabStripButton::Paint(VirtPaintCtx& ctx) {
    Gfx* gfx = ctx.gfx;
    Rect r = ctx.bounds;
    Color bgCol = tabsCtrl->GetColor(kColTabBg);
#if defined(SOLOKPDF_PDFIUM)
    // muted on the strip; hovered, the text color over a soft rounded fill (ADR-029)
    bgCol = tabsCtrl->GetColor(kColTabInactiveBg);
    Color col = TabTextColorForBackground(tabsCtrl->GetColor(kColTabInactiveText), bgCol);
    if (HasFlag(vwfHovered)) {
        bgCol = AccentColor(bgCol, 10);
        int in = DpiScale(4);
        int radius = 2 * DpiScale(kCtrlRadiusDip);
        gfx->FillRoundedRect({r.x + in, r.y + in, r.dx - (2 * in), r.dy - (2 * in)}, radius, bgCol);
        col = TabTextColorForBackground(tabsCtrl->GetColor(kColTabText), bgCol);
    }
#else
    if (HasFlag(vwfHovered)) {
        bgCol = AccentColor(tabsCtrl->GetColor(kColTabInactiveBg), 10);
        gfx->FillRect(r, bgCol);
    }
    Color col = TabTextColorForBackground(tabsCtrl->GetColor(kColTabText), bgCol);
#endif
    int dpi = DpiGetForHwnd(GetHwnd());
    int px = std::min({ChromeIconPx(dpi), r.dx, r.dy});
    bool drawSvg = px > 0;
#if defined(SOLOKPDF_PDFIUM)
    drawSvg &= icon != ChromeIcon::Plus;
#endif
    if (Pixmap* image = drawSvg ? ChromeIconPixmap(icon, px, col) : nullptr) {
        gfx->DrawPixmap(image, {r.x + (r.dx - px) / 2, r.y + (r.dy - px) / 2, px, px});
        return;
    }
    if (icon != ChromeIcon::Plus || px <= 0) {
        return;
    }
    int cx = r.x + (r.dx / 2);
    int cy = r.y + (r.dy / 2);
    constexpr int iconUnits = 24;
    int arm = std::max(1, MulDiv(px, 7, iconUnits));
#if defined(SOLOKPDF_PDFIUM)
    // Round the toolbar icon's 1.75-unit stroke to whole pixels.
    constexpr float chromeStroke = 1.75f;
    int thick = std::max(1, (int)lroundf(chromeStroke * px / iconUnits));
#else
    int thick = DpiScaleByDpi(dpi, 1);
#endif
    gfx->FillRect({cx - arm, cy - thick / 2, arm * 2, thick}, col);
    gfx->FillRect({cx - thick / 2, cy - arm, thick, arm * 2}, col);
}

void TabStripButton::OnInvalidate() {
    Invalidate();
}

void TabStripButton::OnClick(VirtMouseEvent* ev) {
    if (action.IsValid()) {
        ev->didHandle = true;
        action.Call();
    }
}

//--- TabsCtrl host window

static LRESULT CALLBACK TabsCtrlWindowProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    TabsCtrl* tabs = (TabsCtrl*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (msg == WM_NCCREATE) {
        CREATESTRUCT* cs = (CREATESTRUCT*)lparam;
        tabs = (TabsCtrl*)cs->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)tabs);
        tabs->hwnd = hwnd;
    }
    if (tabs && tabs->hwnd == hwnd) {
        return tabs->WndProc(hwnd, msg, wparam, lparam);
    }
    return DefWindowProcW(hwnd, msg, wparam, lparam);
}

static void RegisterTabsCtrlClass() {
    static ATOM atom = 0;
    if (atom) {
        return;
    }
    WNDCLASSEXW wcex = {};
    wcex.cbSize = sizeof(wcex);
    wcex.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wcex.lpfnWndProc = TabsCtrlWindowProc;
    wcex.hInstance = GetInstance();
    wcex.hCursor = GetCachedCursor(IDC_ARROW);
    wcex.lpszClassName = kTabsCtrlClassName.s;
    atom = RegisterClassExW(&wcex);
    ReportIf(!atom);
}

//--- TabsCtrl

TabsCtrl::TabsCtrl() {
    kind = kindTabs;
    colorDefaults = gColsTab;
    nColors = kColTabCount;
}

TabsCtrl::~TabsCtrl() {
    Destroy();
    DeleteVecMembers(tabs);
    // TabCtrl children are owned via VirtCtrl::children
}

void TabsCtrl::Destroy() {
    if (hwnd) {
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        HwndDestroyWindowSafe(&hwnd);
    }
    if (vroot) {
        // tops do not own us; clear root pointer before deleting
        VecReset(vroot->tops);
        delete vroot;
        vroot = nullptr;
    }
    SetRoot(nullptr);
}

void TabsCtrl::ScheduleRepaint() {
    if (hwnd) {
        HwndScheduleRepaint(hwnd);
    }
}

bool TabsCtrl::IsValidIdx(int idx) {
    return idx >= 0 && idx < TabCount();
}

int TabsCtrl::TabCount() {
    return len(tabs);
}

TabCtrl* TabsCtrl::TabCtrlAt(int idx) {
    if (!IsValidIdx(idx)) {
        return nullptr;
    }
    return tabCtrls[idx];
}

PlatformFont* TabsCtrl::GetFont() const {
    return font;
}

void TabsCtrl::SetFont(PlatformFont* fontIn) {
    font = fontIn;
    if (hwnd) {
        HwndSetFont(hwnd, fontIn ? fontIn->GetHFont() : nullptr);
    }
    ScheduleRepaint();
}

void TabsCtrl::SetIsVisible(bool show) {
    VirtCtrl::SetIsVisible(show);
    if (!hwnd) {
        return;
    }
    HwndSetWindowStyle(hwnd, WS_VISIBLE, show);
}

bool TabsCtrl::IsVisible() const {
    return VirtCtrl::IsVisible();
}

// the tab wnds are rebuilt whenever the tab list changes: there are few of them
// and it keeps the tree and the list impossible to get out of step
void TabsCtrl::RebuildTabCtrls() {
    RemoveAllChildren(true);
    VecReset(tabCtrls);
    int n = TabCount();
    for (int i = 0; i < n; i++) {
        auto* w = new TabCtrl();
        w->tabsCtrl = this;
        w->ti = tabs[i];
        VecAppend(tabCtrls, w);
        AddChild(w);
    }
    plusBtn = new TabStripButton();
    plusBtn->tabsCtrl = this;
    plusBtn->action = onPlusClick;
    plusBtn->SetTooltip(plusTip);
    AddChild(plusBtn);
    listBtn = nullptr;
    if (onListClick.IsValid()) {
        listBtn = new TabStripButton();
        listBtn->tabsCtrl = this;
        listBtn->action = onListClick;
        listBtn->icon = ChromeIcon::ChevronDown;
        listBtn->SetTooltip(listTip);
        listBtn->SetUiaName(listTip);
        listBtn->uiaRole = VirtUiaRole::Button;
        AddChild(listBtn);
    }
}

// Label plus one font size on each side and room for the ✕ (#6469).
static int FitToLabelDx(TabsCtrl* tabs, TabInfo* ti, int tabDy) {
    PlatformFont* font = tabs->GetFont();
    if (!font) {
        return tabs->tabDefaultDx;
    }
    constexpr float kPxPerPt = 96.f / 72.f;
    int rem = DpiScale((int)(font->GetSize() * kPxPerPt + 0.5f));
    return MeasureLabel(font, ti->text).dx + (2 * rem) + CloseRoomDx(tabDy);
}

// a document tab sized to its file name (TabsEqualWidth = false): the margins
// TabCtrl::Paint() uses, so the name isn't ellipsized. Room for the ✕ is kept
// when it's hidden, so selecting a tab doesn't resize it
static int FitToNameDx(TabsCtrl* tabs, TabInfo* ti, int tabDy) {
    PlatformFont* font = tabs->GetFont();
    if (!font) {
        return tabs->tabDefaultDx;
    }
    int dx = DpiScale(8) + MeasureLabel(font, ti->text).dx + 1;
    if (tabs->showPageText && len(ti->pageText) > 0) {
        PlatformFont* pageFont = GetScaledPlatformFont(font, 85);
        dx += MeasureLabel(pageFont ? pageFont : font, ti->pageText).dx;
    }
    if (ti->isDirty) {
        dx += DpiScale(9); // the red dot
    }
    if (ti->isPinned) {
        dx += DpiScale(kPinIconDip + kPinGapDip);
    }
    dx += CloseRoomDx(tabDy);
    return std::min(dx, tabs->tabDefaultDx);
}

int TabsCtrl::TabDx(int idx) {
    if (idx < 0 || idx >= len(tabCtrls)) {
        return 0;
    }
    return tabCtrls[idx]->idealSize.dx;
}

// Calculates the size of a tab and lays the children out.
void TabsCtrl::LayoutTabs() {
    if (!hwnd || !vroot) {
        return;
    }
    Rect rect = HwndClientRect(hwnd);
    int dy = rect.dy;
    int nTabs = TabCount();
    if (nTabs == 0) {
        // Do not ScheduleRepaint here: an empty bar with a forced repaint can
        // re-enter layout/paint forever if something keeps calling LayoutTabs
        // (issue #5861). The parent hides the control when there are no tabs.
        return;
    }
    // The "+" is always there. Fit-to-label tabs take what their label
    // needs, the others share the rest
    int plusDx = dy;
#if defined(SOLOKPDF_PDFIUM)
    plusDx = std::max(plusDx, DpiScale(kReaderTargetDip));
#endif
    int availDx = std::max(0, rect.dx - 5 - plusDx);
    int restDx = availDx;
    int nRest = 0;
    for (int i = 0; i < nTabs; i++) {
        if (!tabs[i]->fitToLabel) {
            nRest++;
            continue;
        }
        int fitDx = std::min(FitToLabelDx(this, tabs[i], dy), availDx / nTabs);
        tabCtrls[i]->idealSize = {fitDx, dy};
        restDx -= fitDx;
    }
    // TabsEqualWidth = false: as wide as the name, shrunk like equal-width
    // tabs when they don't fit, but never wider than the name needs
    Vec<int> nameDx;
    i64 preferredDx = (i64)nRest * tabDefaultDx;
    if (!equalWidth) {
        preferredDx = 0;
        for (int i = 0; i < nTabs; i++) {
            if (!tabs[i]->fitToLabel) {
                int width = FitToNameDx(this, tabs[i], dy);
                VecAppend(nameDx, width);
                preferredDx += width;
            }
        }
    }
    int listDx = 0;
    if (listBtn) {
        bool showList = nTabs > 1 && preferredDx > restDx && restDx > plusDx;
        listBtn->SetIsVisible(showList);
        if (showList) {
            listDx = plusDx;
            restDx -= listDx;
        }
    }
    int dx;
    if (tabWidthFrozen && frozenTabDx > 0) {
        dx = frozenTabDx;
    } else if (equalWidth) {
        dx = std::min(tabDefaultDx, nRest > 0 ? restDx / nRest : restDx);
    } else {
        dx = FairShareCap(nameDx, restDx);
    }
    tabSize = {dx, dy};

    int totalW = 0;
    int nameIdx = 0;
    for (int i = 0; i < nTabs; i++) {
        if (!tabs[i]->fitToLabel) {
            int tabDx = equalWidth ? dx : std::min(dx, nameDx[nameIdx++]);
            tabCtrls[i]->idealSize = {tabDx, dy};
        }
        totalW += tabCtrls[i]->idealSize.dx;
    }

    // pack tabs left-to-right (LTR) or right-aligned with reversed order (RTL)
    bool isRtl = IsTabsRtl(hwnd);
    int x = 0;
    if (isRtl && totalW + plusDx + listDx < rect.dx) {
        x = rect.dx - totalW - plusDx - listDx;
    }
    vroot->SetBounds(rect);
    VirtCtrl::SetBounds(rect);

    // RTL: the tabs run right to left, so what comes after them is on the left
    if (isRtl) {
        if (listDx) {
            listBtn->SetBounds({rect.x + x, rect.y, listDx, dy});
            x += listDx;
        }
        plusBtn->SetBounds({rect.x + x, rect.y, plusDx, dy});
        x += plusDx;
    }
    for (int i = 0; i < nTabs; i++) {
        int idx = isRtl ? (nTabs - 1 - i) : i;
        TabCtrl* t = tabCtrls[idx];
        Rect r = {x, 0, t->idealSize.dx, t->idealSize.dy};
        // absolute client coords; TabCtrl::SetBounds rebases via parent origin
        t->SetBounds({rect.x + r.x, rect.y + r.y, r.dx, r.dy});
        x += r.dx;
    }
    if (!isRtl) {
        plusBtn->SetBounds({rect.x + x, rect.y, plusDx, dy});
        if (listDx) {
            listBtn->SetBounds({rect.x + x + plusDx, rect.y, listDx, dy});
        }
    }
}

// Finds the index of the tab which contains the given point.
TabsCtrl::MouseState TabsCtrl::TabStateFromMousePosition(const Point& p) {
    TabsCtrl::MouseState res;
    if (p.x < 0 || p.y < 0 || !vroot) {
        return res;
    }
    Point ptLocal{0, 0};
    ILayout* el = ElementFromPoint(vroot, p, &ptLocal);
    VirtCtrl* hit = el ? el->AsVirtCtrl() : nullptr;
    // the only child of a tab is its ✕, so anything below a tab is the ✕
    bool overClose = hit && hit->parent && IsVirtCtrlOfKind(hit->parent, kindTabCtrl);
    TabCtrl* tab = nullptr;
    for (VirtCtrl* w = hit; w; w = w->parent) {
        if (IsVirtCtrlOfKind(w, kindTabCtrl)) {
            tab = (TabCtrl*)w;
            break;
        }
    }
    if (!tab) {
        return res;
    }
    res.tabIdx = tab->Idx();
    res.tabInfo = tab->ti;
    res.overClose = overClose && tab->CloseVisible();
    Rect r = tab->BoundsInWindow();
    Rect rightHalf = r;
    int halfDx = r.dx / 2;
    rightHalf.x = r.x + halfDx;
    rightHalf.dx = halfDx;
    res.inRightHalf = rightHalf.Contains(p);
    return res;
}

// which tab the mouse is on decides the highlight and which ✕ is shown
void TabsCtrl::UpdateHover(int tabUnderMouse) {
    bool changed = (tabHighlighted != tabUnderMouse);
    tabHighlighted = tabUnderMouse;
    int n = TabCount();
    for (int i = 0; i < n; i++) {
        TabCtrl* w = tabCtrls[i];
        auto vis = w->CloseVisible() ? Visibility::Visible : Visibility::Collapse;
        if (w->closeBtn->visibility != vis) {
            w->closeBtn->visibility = vis;
            changed = true;
        }
    }
    if (changed) {
        ScheduleRepaint();
    }
}

HBITMAP TabsCtrl::RenderForDragging(int idx) {
    TabInfo* ti = GetTab(idx);
    TabCtrl* tw = TabCtrlAt(idx);
    if (!ti || !tw) {
        return nullptr;
    }
    Rect r = tw->BoundsInWindow();
    Bitmap bitmap(r.dx, r.dy);
    Graphics* gfx = Graphics::FromImage(&bitmap);
    // DrawString() on a bitmap does not work with CompositingModeSourceCopy - obscure bug.
    gfx->SetCompositingMode(Gdiplus::CompositingModeSourceOver);
    gfx->SetCompositingQuality(CompositingQualityHighQuality);
    gfx->SetSmoothingMode(Gdiplus::SmoothingModeHighQuality);
    gfx->SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
    gfx->SetPageUnit(UnitPixel);

    StringFormat sfFile(StringFormat::GenericDefault());
    sfFile.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
    sfFile.SetLineAlignment(StringAlignmentCenter);
    sfFile.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
    StringFormat sfPage(StringFormat::GenericDefault());
    sfPage.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
    sfPage.SetLineAlignment(StringAlignmentCenter);
    sfPage.SetTrimming(Gdiplus::StringTrimmingNone);

    // the drag image is the tab as it looks while selected
    Color bgCol = GetColor(kColTabBg);
    Color textCol = TabTextColorForBackground(GetColor(kColTabText), bgCol);

    SolidBrush br(GdiRgbFromColor(bgCol));
    Gdiplus::Rect gr(0, 0, r.dx, r.dy);
    gfx->FillRectangle(&br, gr);

    Gdiplus::Font* f = GetFont() ? GetFont()->GetGdiplusFont() : nullptr;
    bool ownedFont = false;
    if (!f && GetFont()) {
        HDC hdc = GetDC(hwnd);
        f = new Font(hdc, GetFont()->GetHFont());
        ReleaseDC(hwnd, hdc);
        ownedFont = true;
    }

    Gdiplus::RectF rTxt(0, 0, (float)r.dx, (float)r.dy);
    rTxt.X += 8;
    rTxt.Width -= (8 + 8);

    int pageDx = 0;
    if (showPageText && len(ti->pageText) > 0 && GetFont()) {
        pageDx = MeasureLabel(GetFont(), ti->pageText).dx;
        if (pageDx + 12 >= (int)rTxt.Width) {
            pageDx = 0;
        }
    }
    Gdiplus::RectF rFile = rTxt;
    Gdiplus::RectF rPage = rTxt;
    if (pageDx > 0) {
        rFile.Width = rTxt.Width - (float)pageDx;
        rPage.X = rFile.X + rFile.Width;
        rPage.Width = (float)pageDx;
    }

    br.SetColor(GdiRgbFromColor(textCol));
    WCHAR* ws = CWStrTemp(ti->text);
    gfx->DrawString(ws, -1, f, rFile, &sfFile, &br);
    if (pageDx > 0) {
        br.SetColor(GdiRgbFromColor(AccentColor(textCol, 40)));
        WCHAR* wsPage = CWStrTemp(ti->pageText);
        gfx->DrawString(wsPage, -1, f, rPage, &sfPage, &br);
    }
    if (ownedFont) {
        delete f;
    }

    HBITMAP ret;
    bitmap.GetHBITMAP(Gdiplus::Color(255, 255, 255), &ret);
    delete gfx;
    return ret;
}

// must be called after LayoutTabs()
static void TabsCtrlUpdateAfterChangingTabsCount(TabsCtrl* tabs) {
    HWND hwnd = tabs->hwnd;
    if (hwnd && GetCapture() == hwnd) {
        ReleaseCapture();
    }
    tabs->tabBeingClosed = -1;
    Point mousePos = HwndGetCursorPos(hwnd);
    auto tabState = tabs->TabStateFromMousePosition(mousePos);
    bool canClose = tabState.tabInfo && tabState.tabInfo->canClose;
    bool overClose = tabState.overClose && canClose;
    int tabUnderMouse = tabState.tabIdx;
    tabs->UpdateHover(tabUnderMouse);
    tabs->tabHighlightedClose = overClose ? tabUnderMouse : -1;
    if (tabs->draggingTab) {
        tabs->draggingTab = false;
        ImageList_EndDrag();
    }
}

static void TriggerSelectionChanged(TabsCtrl* tabs) {
    if (!tabs->onSelectionChanged.IsValid()) {
        return;
    }
    TabsCtrl::SelectionChangedEvent ev;
    ev.tabs = tabs;
    ev.tabIdx = tabs->selectedIdx;
    tabs->onSelectionChanged.Call(&ev);
}

static bool TriggerSelectionChanging(TabsCtrl* tabs) {
    if (!tabs->onSelectionChanging.IsValid()) {
        // allow changing
        return false;
    }

    TabsCtrl::SelectionChangingEvent ev;
    tabs->onSelectionChanging.Call(&ev);
    return ev.preventChanging;
}

static void TriggerTabMigration(TabsCtrl* tabs, int tabIdx, Point p) {
    if (!tabs->onTabMigration.IsValid()) {
        return;
    }
    TabsCtrl::MigrationEvent ev;
    ev.tabs = tabs;
    ev.tabIdx = tabIdx;
    ev.releasePoint = p;
    tabs->onTabMigration.Call(&ev);
}

static void TriggerTabClosed(TabsCtrl* tabs, int tabIdx) {
    if ((tabIdx < 0) || !tabs->onTabClosed.IsValid()) {
        return;
    }
    TabsCtrl::ClosedEvent ev;
    ev.tabs = tabs;
    ev.tabIdx = tabIdx;
    tabs->onTabClosed.Call(&ev);
}

static void TriggerTabDragged(TabsCtrl* tabs, int tab1, int tab2) {
    if (!tabs->onTabDragged.IsValid()) {
        return;
    }
    TabsCtrl::DraggedEvent ev;
    ev.tabs = tabs;
    ev.tab1 = tab1;
    ev.tab2 = tab2;
    tabs->onTabDragged.Call(&ev);
}

static void UpdateAfterDrag(TabsCtrl* tabsCtrl, int tabIdxFrom, int tabIdxTo) {
    int nTabs = tabsCtrl->TabCount();
    bool badState =
        (tabIdxFrom == tabIdxTo) || (tabIdxFrom < 0) || (tabIdxTo < 0) || (tabIdxFrom >= nTabs) || (tabIdxTo > nTabs);
    if (badState) {
        logf("tabIdxFrom: %d, tabIdxTo: %d, nTabs: %d\n", tabIdxFrom, tabIdxTo, nTabs);
        ReportDebugIf(true);
        return;
    }

    auto&& tabs = tabsCtrl->tabs;
    TabInfo* moved = tabs[tabIdxFrom];
    VecRemoveAt(tabs, tabIdxFrom);
    if (tabIdxFrom < tabIdxTo) {
        // we moved from left to right e.g. from 1 to 3
        // after removing 1 we insert not at 3 but 2
        tabIdxTo -= 1;
    }
    VecInsertAt(tabs, tabIdxTo, moved);
    tabsCtrl->RebuildTabCtrls();
    tabsCtrl->SetSelected(tabIdxTo);
    tabsCtrl->LayoutTabs();
    TabsCtrlUpdateAfterChangingTabsCount(tabsCtrl);
}

// clicking a tab selects it (and arms a possible drag)
void TabsCtrl::OnTabMouseDown(TabCtrl* tab, VirtMouseEvent& ev) {
    int idx = tab->Idx();
    UpdateHover(idx);
    if (idx != selectedIdx) {
        if (TriggerSelectionChanging(this)) {
            return;
        }
        SetSelected(idx);
        TriggerSelectionChanged(this);
        // LoadModelIntoTab() can pump messages; ensure tabs are fully painted.
        HwndRepaintNow(hwnd);
    }
    // SetSelected/TriggerSelectionChanged above can pump messages
    // (LoadModelIntoTab), which may remove tabs and leave idx stale
    if (!GetTab(idx)) {
        return;
    }
    Rect r = tab->BoundsInWindow();
    grabLocation.x = ev.ptWindow.x - r.x;
    grabLocation.y = ev.ptWindow.y - r.y;
    SetCapture(hwnd);
}

// UI Automation's Select: a click without the drag that follows it
void TabCtrl::UiaActivate() {
    int idx = Idx();
    if (idx < 0 || idx == tabsCtrl->selectedIdx || TriggerSelectionChanging(tabsCtrl)) {
        return;
    }
    tabsCtrl->SetSelected(idx);
    TriggerSelectionChanged(tabsCtrl);
}

void TabsCtrl::CloseTab(int idx) {
    if (!IsValidIdx(idx)) {
        return;
    }
    // freeze tab widths so next close button stays under cursor;
    // unfreezes when mouse leaves the tab control
    frozenTabDx = tabSize.dx;
    tabWidthFrozen = true;
    TriggerTabClosed(this, idx);
    // TriggerTabClosed() might have destroyed the window and this TabsCtrl
    if (!FindMainWindowByHwnd(hwnd)) {
        return;
    }
    ScheduleRepaint();
    tabBeingClosed = -1;
}

void TabsCtrl::Paint(VirtPaintCtx&) {
    // children paint themselves; host WM_PAINT fills the background
}

LRESULT TabsCtrl::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
#if defined(SOLOKPDF_PDFIUM)
    if (vroot && (msg == WM_SETFOCUS || msg == WM_KILLFOCUS)) {
        vroot->SetFocus(msg == WM_SETFOCUS ? TabCtrlAt(selectedIdx) : nullptr);
    }
#endif
    if (msg == WM_MOUSEACTIVATE) {
        HWND frame = GetAncestor(hwnd, GA_ROOT);
        if (frame && HwndGetForeground() == frame) {
            return MA_NOACTIVATE;
        }
    }
    if (msg == WM_GETOBJECT) {
        // the tabs and their ✕ are UI Automation elements (VirtUia.cpp)
        LRESULT res = 0;
        if (VirtTreeOnMessage(hwnd, vroot, msg, wp, lp, res)) {
            return res;
        }
    }
    Point mousePos = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
    if (WM_MOUSELEAVE == msg) {
        mousePos = HwndGetCursorPos(hwnd);
    }

    TabsCtrl::MouseState tabState;

    bool overClose = false;
    bool canClose = true;
    int tabUnderMouse = -1;

    if ((msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST) || (msg == WM_MOUSELEAVE)) {
        tabState = TabStateFromMousePosition(mousePos);
        tabUnderMouse = tabState.tabIdx;
        canClose = tabState.tabInfo && tabState.tabInfo->canClose;
        overClose = tabState.overClose && canClose;
        lastMousePos = mousePos;
    }

    if (draggingTab && msg == WM_MOUSEMOVE) {
        Point p = HwndMapWindowPoint(hwnd, nullptr, mousePos);
        ImageList_DragMove(p.x, p.y);
        return 0;
    }

    // Check if mouse has moved beyond system drag threshold
    bool beyondDragThreshold = false;
    if (msg == WM_MOUSEMOVE && GetCapture() == hwnd && !draggingTab) {
        TabCtrl* hlCtrl = TabCtrlAt(tabHighlighted);
        if (hlCtrl) {
            int cxDrag = GetSystemMetrics(SM_CXDRAG);
            int cyDrag = GetSystemMetrics(SM_CYDRAG);
            Rect r = hlCtrl->BoundsInWindow();
            beyondDragThreshold =
                (abs(mousePos.x - grabLocation.x - r.x) > cxDrag) || (abs(mousePos.y - grabLocation.y - r.y) > cyDrag);
        }
    }

    switch (msg) {
        case WM_NCHITTEST: {
            // parts that are HTTRANSPARENT are used to move the window
            if (!inTitleBar || hwnd == GetCapture()) {
                return HTCLIENT;
            }
            mousePos = HwndScreenToClient(hwnd, mousePos);
            tabState = TabStateFromMousePosition(mousePos);
            if (tabState.tabIdx >= 0 || (plusBtn && plusBtn->BoundsInWindow().Contains(mousePos)) ||
                (listBtn && listBtn->IsVisible() && listBtn->BoundsInWindow().Contains(mousePos))) {
                return HTCLIENT;
            }
            return HTTRANSPARENT;
        }

        case WM_SIZE:
            LayoutTabs();
            break;

        case WM_MOUSELEAVE: {
            if (tabWidthFrozen) {
                tabWidthFrozen = false;
                LayoutTabs();
                ScheduleRepaint();
            }
            LRESULT res = 0;
            if (vroot) {
                vroot->OnMessage(msg, wp, lp, res);
            }
            tabHighlightedClose = -1;
            UpdateHover(-1);
            break;
        }

        case WM_MOUSEMOVE: {
            TrackMouseLeave(hwnd);
            bool isDragging = (GetCapture() == hwnd);
            int hl = tabHighlighted;
            if (isDragging && beyondDragThreshold) {
                if (hl < 0) {
                    return 0;
                }
                // move the tab out: draw it as a image and drag around the screen
                draggingTab = true;
                TabCtrl* hlCtrl = TabCtrlAt(hl);
                HBITMAP hbmp = RenderForDragging(hl);
                if (!hbmp || !hlCtrl) {
                    logf("TabsCtrl::WndProc: RenderForDragging failed for tab %d\n", hl);
                    return 0;
                }
                Rect r = hlCtrl->BoundsInWindow();
                HIMAGELIST himl = ImageList_Create(r.dx, r.dy, 0, 1, 0);
                ImageList_Add(himl, hbmp, nullptr);
                ImageList_BeginDrag(himl, 0, grabLocation.x, grabLocation.y);
                DeleteObject(hbmp);
                DeleteObject(himl);
                Point p = HwndMapWindowPoint(hwnd, nullptr, mousePos);
                ImageList_DragEnter(nullptr, p.x, p.y);
                return 0;
            }

            LRESULT res = 0;
            if (vroot) {
                vroot->OnMessage(msg, wp, lp, res);
            }

            if (hl != tabUnderMouse) {
                UpdateHover(tabUnderMouse);
                return 0;
            }
            int xHl = -1;
            if (overClose && !isDragging) {
                xHl = hl;
            }
            if (tabHighlightedClose != xHl) {
                tabHighlightedClose = xHl;
                ScheduleRepaint();
            }
            return 0;
        }

        case WM_LBUTTONDOWN: {
            // a ✕ closes only when both press and release are on it
            tabBeingClosed = overClose ? tabUnderMouse : -1;
            LRESULT res = 0;
            if (vroot) {
                vroot->OnMessage(msg, wp, lp, res);
            }
            return 0;
        }

        case WM_LBUTTONUP: {
            // end the drag before ReleaseCapture() so WM_CAPTURECHANGED doesn't cancel it
            bool droppingTab = draggingTab;
            if (draggingTab) {
                draggingTab = false;
                ImageList_EndDrag();
            }
            bool isDragging = (GetCapture() == hwnd);
            if (isDragging) {
                ReleaseCapture();
            }
            if (tabBeingClosed != -1 && tabUnderMouse == tabBeingClosed && overClose) {
                // the ✕ is a control of its own: it runs CloseTab() from here
                LRESULT res = 0;
                if (vroot) {
                    vroot->OnMessage(msg, wp, lp, res);
                }
                return 0;
            }
            // we don't always get WM_MOUSEMOVE before WM_LBUTTONUP so
            // update the hover state
            UpdateHover(tabUnderMouse);

            if (!droppingTab) {
                LRESULT res = 0;
                if (vroot) {
                    vroot->OnMessage(msg, wp, lp, res);
                }
                return 0;
            }
            int selectedTab = selectedIdx;
            if (tabUnderMouse < 0) {
                // migrate to new/different window
                Point scPoint = HwndClientToScreen(hwnd, mousePos);
                TriggerTabMigration(this, selectedTab, scPoint);
                return 0;
            }
            int dstIdx = tabUnderMouse;
            if (tabState.inRightHalf) {
                dstIdx++;
            }
            if (dstIdx == selectedTab) {
                return 0;
            }
            TriggerTabDragged(this, selectedTab, dstIdx);
            UpdateAfterDrag(this, selectedTab, dstIdx);
            ScheduleRepaint();
            return 0;
        }

        case WM_CAPTURECHANGED: {
            // capture lost mid-drag (Alt+Tab, a dialog): cancel it, or the next
            // button-up on the strip would drop the tab
            if (draggingTab) {
                draggingTab = false;
                ImageList_EndDrag();
            }
            break;
        }

        case WM_MBUTTONDOWN: {
            // middle-clicking unconditionally closes the tab
            tabBeingClosed = tabUnderMouse;
            if (tabBeingClosed < 0 || !canClose) {
                return 0;
            }
            CloseTab(tabBeingClosed);
            return 0;
        }

        case WM_RBUTTONUP:
        case WM_CONTEXTMENU: {
            LRESULT res = 0;
            if (VirtTreeOnMessage(hwnd, vroot, msg, wp, lp, res)) {
                return res;
            }
#ifdef SOLOKPDF_PDFIUM
            if (msg == WM_CONTEXTMENU) {
                Point pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
                Rect client = HwndClientRect(hwnd);
                if (pt == Point{-1, -1}) {
                    Rect target = IsValidIdx(selectedIdx) ? tabCtrls[selectedIdx]->BoundsInWindow() : client;
                    pt = {target.x + target.dx / 2, target.y + target.dy / 2};
                } else {
                    pt = HwndScreenToClient(hwnd, pt);
                }
                if (client.Contains(pt)) {
                    VirtMouseEvent ev;
                    ev.ptWindow = pt;
                    auto notify = onContextMenu;
                    notify.Call(&ev);
                    if (ev.didHandle) return 0;
                }
            }
#endif
            break;
        }

        case WM_SETCURSOR: {
            LRESULT res = 0;
            if (VirtTreeOnMessage(hwnd, vroot, msg, wp, lp, res)) {
                return res;
            }
            break;
        }

        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            // BeginPaint / EndPaint only to consume the update region: ValidateRect
            // doesn't clear it on a hidden control, so WM_PAINT was regenerated
            // forever (fullscreen hides the tab bar), starving the low-priority
            // WM_TIMER that drives smooth wheel scrolling (issue #5865).
            PAINTSTRUCT ps;
            BeginPaint(hwnd, &ps);
            defer {
                EndPaint(hwnd, &ps);
            };
            if (!IsWindowVisible(hwnd)) {
                return 0;
            }
            Rect clientRc = HwndClientRect(hwnd);
            if (clientRc.IsEmpty()) {
                return 0;
            }
            HDC hdc = GetDC(hwnd);
            // the strip is the unselected tabs' color; the selected tab stands out
            Color bgCol = GetColor(kColTabInactiveBg);
            if (vroot) {
                PaintVirtTree(vroot, hdc, clientRc, bgCol);
            } else {
                // no tabs: nothing but the background
                HdcFillRect(hdc, clientRc, bgCol);
            }
            ReleaseDC(hwnd, hdc);
            return 0;
        }

        case WM_NCDESTROY:
            // HWND is going away; detach without DestroyWindow
            if (this->hwnd == hwnd) {
                this->hwnd = nullptr;
            }
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            break;
    }

    return DefWindowProcW(hwnd, msg, wp, lp);
}

HWND TabsCtrl::Create(TabsCtrl::CreateArgs& args) {
    RegisterTabsCtrlClass();
    withToolTips = args.withToolTips;
    tabDefaultDx = args.tabDefaultDx;
    equalWidth = args.equalWidth;
    font = args.font;
    ctrlID = args.ctrlID;

    DWORD style = WS_CHILD | WS_CLIPSIBLINGS | WS_VISIBLE;
    DWORD exStyle = 0;
    if (args.isRtl) {
        exStyle |= WS_EX_LAYOUTRTL | WS_EX_NOINHERITLAYOUT;
    }

    HWND created = CreateWindowExW(exStyle, kTabsCtrlClassName.s, L"", style, 0, 0, 0, 0, args.parent,
                                   (HMENU)(INT_PTR)ctrlID, GetInstance(), this);
    ReportIf(!created || created != hwnd);
    if (!hwnd) {
        return nullptr;
    }
    if (font) {
        HwndSetFont(hwnd, font->GetHFont());
    }

    vroot = new VirtRoot(hwnd);
    // non-owning top: MainWindow owns TabsCtrl, TabsCtrl owns vroot
    Vec<VirtCtrl*> tops;
    VecAppend(tops, this);
    vroot->SetTops(tops);
    return hwnd;
}

Size TabsCtrl::GetIdealSize() {
    Size sz{32, 128};
    return sz;
}

// takes ownership of tab
int TabsCtrl::InsertTab(int idx, TabInfo* tab, bool update) {
    ReportIf(idx < 0);
    VecInsertAt(tabs, idx, tab);
    RebuildTabCtrls();
    if (update) {
        // LayoutTabs() must be before SetSelected() because SetSelected()
        // triggers sync repaint which paints tab texts in wrong positions
        // because we didn't position them yet in layout.
        LayoutTabs();
        SetSelected(idx);
        TabsCtrlUpdateAfterChangingTabsCount(this);
    }
    return idx;
}

void TabsCtrl::SetPageText(int idx, Str page) {
    TabInfo* tab = GetTab(idx);
    if (!tab) {
        return;
    }
    if (tab->pageText && page && str::Eq(tab->pageText, page)) {
        return;
    }
    str::ReplaceWithCopy(&tab->pageText, page);
    if (!showPageText) {
        return;
    }
    if (!equalWidth) {
        LayoutTabs();
    }
    ScheduleRepaint();
}

void TabsCtrl::SetTextAndTooltip(int idx, Str text, Str tooltip2) {
    TabInfo* tab = GetTab(idx);
    if (!tab) {
        return;
    }
    str::ReplaceWithCopy(&tab->text, text);
    str::ReplaceWithCopy(&tab->tooltip, tooltip2);
    LayoutTabs();
    // Immediate paint so F2 rename / path changes show without waiting for
    // hover or the next idle paint (tabs-in-titlebar caption especially).
    HwndRepaintNow(hwnd);
}

void TabsCtrl::SetTabDirty(int idx, bool dirty) {
    TabInfo* tab = GetTab(idx);
    if (tab && tab->isDirty != dirty) {
        tab->isDirty = dirty;
        LayoutTabs();
        // LayoutTabs only schedules a repaint; force it so the dirty (red dot)
        // indicator updates immediately (e.g. right after editing a form field)
        HwndRepaintNow(hwnd);
    }
}

// returns userData because it's not owned by TabsCtrl
UINT_PTR TabsCtrl::RemoveTab(int idx) {
    // GetTabIdx's "not found" is -1; a nested DDE CloseAllTabs / CloseWindow can
    // remove the tab before the outer CloseTab resumes. Do not index tabs[-1].
    if (idx < 0 || idx >= TabCount()) {
        if (idx < -1) {
            ReportIf(true);
        } else {
            logf("TabsCtrl::RemoveTab: out-of-range idx=%d (tabs=%d)\n", idx, TabCount());
        }
        return 0;
    }
    int selectedTab = selectedIdx;
    TabInfo* tab = tabs[idx];
    UINT_PTR userData = tab->userData;
    VecRemoveAt(tabs, idx);
    delete tab;
    RebuildTabCtrls();
    if (TabCount() > 0 && selectedTab >= 0) {
        if (idx < selectedTab) {
            selectedTab--;
        } else if (idx == selectedTab) {
            selectedTab = 0;
        }
        SetSelected(selectedTab);
    } else {
        selectedIdx = -1;
    }
    LayoutTabs();
    // the rebuilt tabs only show once painted; a close not from a tab's X (a
    // command, the context menu) has nothing else repaint the strip (#6469)
    if (TabCount() > 0) {
        ScheduleRepaint();
    }
    TabsCtrlUpdateAfterChangingTabsCount(this);
    return userData;
}

void TabsCtrl::SwapTabs(int idx1, int idx2) {
    TabInfo* tmp = tabs[idx1];
    tabs[idx1] = tabs[idx2];
    tabs[idx2] = tmp;
    RebuildTabCtrls();
}

// Note: the caller should take care of deleting userData
void TabsCtrl::RemoveAllTabs() {
    DeleteVecMembers(tabs);
    VecReset(tabs);
    selectedIdx = -1;
    RebuildTabCtrls();
    LayoutTabs();
    TabsCtrlUpdateAfterChangingTabsCount(this);
}

TabInfo* TabsCtrl::GetTab(int idx) {
    // This is the fail-safe accessor for tab indices that legitimately go out
    // of range: -1 ("no tab") and a stale index that can briefly occur during
    // teardown / DDE-triggered reload. Both are expected, so just bail to
    // nullptr (callers must null-check).
    if (idx < 0 || idx >= len(tabs)) {
        if (idx < -1) {
            // no sentinel ever produces an index below -1: treat as corruption
            ReportIf(true);
        } else if (idx != -1) {
            // idx >= tabs.Size() (idx >= 0): rare - a stale index during teardown
            // or a caller off-by-one. Log a breadcrumb so genuine caller bugs stay
            // diagnosable, without uploading a debug report. -1 ("no tab" sentinel)
            // is ubiquitous, so stay silent for it.
            logf("TabsCtrl::GetTab: out-of-range idx=%d (tabs=%d)\n", idx, len(tabs));
        }
        return nullptr;
    }
    return tabs[idx];
}

int TabsCtrl::GetSelected() {
    return selectedIdx;
}

int TabsCtrl::SetSelected(int idx) {
    int nTabs = TabCount();
    if (idx < 0 || idx >= nTabs) {
        logf("TabsCtrl::SetSelected(): idx: %d, TabsCount(): %d\n", idx, nTabs);
    }
    ReportIf(idx < 0 || idx >= nTabs);
    int prevSelectedIdx = selectedIdx;
    selectedIdx = idx;
    if (prevSelectedIdx != idx) {
        NotifyVirtUia(TabCtrlAt(idx), VirtUiaChange::Selected);
    }
#if defined(SOLOKPDF_PDFIUM)
    if (vroot && GetFocus() == hwnd) vroot->SetFocus(TabCtrlAt(idx));
#endif
    UpdateHover(tabHighlighted);
    HwndRepaintNow(hwnd);
    return prevSelectedIdx;
}

void TabsCtrl::SetHighlighted(int idx) {
    int oldSelectedIdx = selectedIdx;
    if (IsValidIdx(tabForceShowSelected)) {
        oldSelectedIdx = tabForceShowSelected;
    }
    int newSelectedIdx = selectedIdx;
    if (IsValidIdx(idx)) {
        newSelectedIdx = idx;
    }
    if (tabForceShowSelected == idx) {
        return;
    }
    tabForceShowSelected = idx;
    if (oldSelectedIdx == newSelectedIdx) {
        return;
    }
    UpdateHover(tabHighlighted);
    HwndRepaintNow(hwnd);
}
