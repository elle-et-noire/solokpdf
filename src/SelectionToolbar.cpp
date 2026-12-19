/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

#include "base/Base.h"
#include "base/AutoWin.h"
#include "base/Win.h"
#include "gui/Dpi.h"
#include "base/Pixmap.h"

#include "gui/UIModels.h"
#include "gui/Layout.h"
#include "gui/win/WinGui.h"
#include "gui/PlatformFont.h"
#include "gui/Gfx.h"
#include "gui/GuiColors.h"
#include "gui/VirtCtrl.h"
#include "gui/VirtHost.h"

#include "Settings.h"
#include "DocController.h"
#include "EngineBase.h"
#include "DisplayModel.h"
#include "TextSelection.h"
#include "SumatraPDF.h"
#include "MainWindow.h"
#include "AIChatTypes.h"
#include "WindowTab.h"
#include "Canvas.h"
#include "Selection.h"
#include "Commands.h"
#include "AnnotPlacement.h"
#include "Menu.h"
#include "Accelerators.h"
#include "CommandPalette.h"
#include "CommandAvailability.h"
#include "AppSettings.h"
#include "Translations.h"
#include "Theme.h"
#include "SvgIcons.h"
#include "Toolbar.h"
#include "SumatraDialogs.h"
#include "ToolbarCommon.h"
#include "Notifications.h"
#include "SelectionToolbar.h"
#include "SelectionToolbarCommon.h"

// A small floating toolbar shown under/over a finished text selection with
// the most common selection actions (copy, read aloud, highlight etc.).
// Ported from dengxibo/sumatrapdf-plus (db0b32b7a and follow-ups); button
// availability rewritten on top of CommandAvailability.

constexpr const WCHAR* kSelectionToolbarClassName = L"SumatraSelectionToolbar";

struct SelectionToolbar {
    MainWindow* win = nullptr;
    WindowTab* tab = nullptr; // tab the current selection belongs to
    // the popup window; owns the row of buttons and the virtual controls
    VirtHost* host = nullptr;
    PlatformFont* font = nullptr;
    Size size;
    Rect lastPlaced;    // last screen rect we moved the window to (avoids redundant SetWindowPos)
    Rect lastSelBounds; // last canvas-space selection bounds used for placement
    DWORD lastPositionUpdateTick = 0;
    Vec<SelectionToolbarButton> buttons;
    // the bar's control of each button; null for those in the ⌄ menu
    Vec<VirtCtrl*> ctrls;
    // opens the ⌄ menu; null without one
    VirtCtrl* overflowBtn = nullptr;
    BarShadow shadow;
};

constexpr int kBtnPadX = 8; // horizontal padding inside a button
constexpr int kBtnPadY = 4; // vertical padding inside a button
constexpr int kMargin = 5;  // margin around the row of buttons
constexpr int kBtnGap = 2;  // gap between buttons
constexpr int kCornerRadius = 10;
constexpr int kButtonRadius = 6;
constexpr int kToolbarFontPct = 108;
constexpr int kDotDx = 16; // a color dot's diameter
// Throttle position moves during frequent canvas paints (plus 3229c8b2c).
constexpr DWORD kSelTbPositionUpdateMinMs = 32;

static int SelectionBoundsSlack() {
    return DpiScale(3);
}

static bool SelectionBoundsChanged(Rect a, Rect b, int slack) {
    if (slack <= 0) {
        return a != b;
    }
    return abs(a.x - b.x) > slack || abs(a.y - b.y) > slack || abs(a.dx - b.dx) > slack || abs(a.dy - b.dy) > slack;
}

// A border and shadow distinguish the floating bar from the page.
static Color SelBarBg() {
#if defined(SOLOKPDF_PDFIUM)
    return ThemeChromeFieldColor();
#else
    return ThemeRaisedColor();
#endif
}

static Color SelBarBorderColor() {
    return ThemeEdgeColor();
}

static Color SelBarTextColor() {
    return ThemeWindowTextColor();
}

static Color SelBarMutedTextColor() {
    return ThemeWindowTextDisabledColor();
}

static Color SelBarHoverBg(Color bg) {
    return ThemeHoverColorOn(bg);
}

static void UpdateButtonIcons(SelectionToolbar* tb, int size) {
    Color fgCol = SelBarTextColor();
    Color disabledCol = SelBarMutedTextColor();
    for (SelectionToolbarButton& b : tb->buttons) {
        if (len(b.svgIcon) == 0) {
            continue;
        }
        b.icon = GetCachedPixmapForSvg(b.svgIcon, size, size, fgCol);
        b.iconDisabled = GetCachedPixmapForSvg(b.svgIcon, size, size, disabledCol);
    }
}

// The buttons are pills, not rectangles: they draw their hover background with
// the same rounded corners as the card they sit on, so they get their own Paint
// the hover highlight is a rounded rect this draws itself, so the button's own
// box and border stay unpainted
struct SelToolbarTextButton : VirtButton {
    SelToolbarTextButton(Str s, PlatformFont* f) : VirtButton(s, f) {
        SetColor(kColBtnBg, kColorTransparent);
        SetColor(kColBtnBgHover, kColorTransparent);
        SetColor(kColBtnBorder, kColorTransparent);
    }
    void Paint(VirtPaintCtx& ctx) override {
        if (IsEnabled() && HasFlag(vwfHovered) && hoverBg != kColorUnset) {
            int radius = DpiScale(kButtonRadius);
            ctx.gfx->FillRoundedRect(ctx.bounds, radius, hoverBg);
        }
        VirtButton::Paint(ctx);
    }
    Color hoverBg = kColorUnset;
};

struct SelToolbarIconButton : VirtIconButton {
    SelToolbarIconButton() {
        SetColor(kColIconBtnBgHover, kColorTransparent);
        SetColor(kColIconBtnBgSelected, kColorTransparent);
    }
    void Paint(VirtPaintCtx& ctx) override {
        if (IsEnabled() && HasFlag(vwfHovered) && hoverBg != kColorUnset) {
            int radius = DpiScale(kButtonRadius);
            ctx.gfx->FillRoundedRect(ctx.bounds, radius, hoverBg);
        }
        VirtIconButton::Paint(ctx);
#if defined(SOLOKPDF_PDFIUM)
        if (hasDropdown && IsEnabled() && pixmap && !ThemeUsesHighContrastColors()) {
            Rect r = ctx.content;
            int dx = pixmap->width;
            int x = r.x + (r.dx - DropdownDx() - dx) / 2;
            int y = r.Bottom() - DpiScale(3);
            ctx.gfx->FillRect({x, y, dx, DpiScale(2)}, AnnotColorForCmd(CmdCreateAnnotHighlight) & 0xffffff);
        }
#endif
    }
    // square, as tall as the row: the icon is centered in it
    Size GetIdealSize() override { return {sideLen + DropdownDx(), sideLen}; }
    Color hoverBg = kColorUnset;
    int sideLen = 0;
};

// A highlight color as a filled circle, as in the toolbar's color drop-down
struct SelToolbarDotButton : SelToolbarIconButton {
    Color dotColor = kColorUnset;
    void Paint(VirtPaintCtx& ctx) override {
        Rect r = ctx.bounds;
        if (IsEnabled() && HasFlag(vwfHovered) && hoverBg != kColorUnset) {
            ctx.gfx->FillRoundedRect(r, DpiScale(kButtonRadius), hoverBg);
        }
        int d = DpiScale(kDotDx);
        Rect circle{r.x + ((r.dx - d) / 2), r.y + ((r.dy - d) / 2), d, d};
        ctx.gfx->FillEllipse(circle, ThemeEdgeColor());
        int t = DpiScale(1);
        circle.Inflate(-t, -t);
        u8 a = GetAlpha(dotColor);
        u8 alpha = a == 0 ? 255 : a;
        ctx.gfx->FillEllipse(circle, dotColor & 0xffffff, IsEnabled() ? alpha : alpha / 3);
    }
    Size GetIdealSize() override { return {DpiScale(kDotDx) + DpiScale(kBtnPadX), sideLen}; }
};

static void PaintSelectionToolbarSeparator(VirtCustom*, VirtPaintCtx* ctx) {
    Rect r = ctx->bounds;
    int inset = DpiScale(5);
    int dy = r.dy - (2 * inset);
    if (dy <= 0) {
        return;
    }
    int x = r.x + (r.dx / 2);
    ctx->gfx->FillRect({x, r.y + inset, 1, dy}, SelBarMutedTextColor());
}

static VirtCtrl* MakeSelectionToolbarSeparator(int rowDy) {
    auto* sep = new VirtCustom();
    sep->idealSize = {DpiScale(8), rowDy};
    sep->onPaint = MkFunc1(PaintSelectionToolbarSeparator, sep);
    sep->SetFlag(vwfNoHitTest, true);
    return sep;
}

static bool GetSelectionEndPoint(MainWindow* win, Point& out);
static void RepositionSelectionToolbar(MainWindow* win);

// The toolbar has done its job once an action is picked, so hide it until the
// selection changes. Sticky-note placement records the selection end first,
// because the command drops the selection.
void InvokeSelectionToolbarCommand(MainWindow* win, int cmdId) {
    SelectionToolbar* tb = win ? win->selectionToolbar : nullptr;
    if (!tb || !cmdId) {
        return;
    }
    LPARAM commandPoint = 0;
    if (cmdId == CmdCreateAnnotText) {
        Point selectionEnd;
        if (GetSelectionEndPoint(win, selectionEnd)) {
            commandPoint = MAKELPARAM(selectionEnd.x, selectionEnd.y);
        }
        DeleteOldSelectionInfo(win, true);
    }
    HideSelectionToolbar(win);
    win->selectionToolbarDismissed = true;

    if (cmdId != CmdCopySelection) {
        HwndPostCommand(win->hwndFrame, cmdId, commandPoint);
        return;
    }
    // run it now so the confirmation only follows a copy that happened
    HwndSendCommand(win->hwndFrame, cmdId, commandPoint);
    if (!HasPermission(Perm::CopySelection)) {
        return;
    }
    NotificationCreateArgs args;
    args.win = win;
    args.groupId = kNotifCopiedToClipboard;
    args.timeoutMs = kCopiedNotifTimeoutMs;
    args.msg = Tr("Copied to clipboard");
    RemoveNotificationsForGroup(win, kNotifCopiedToClipboard);
    ShowNotification(args);
}

static void ShowHighlightColors(SelectionToolbar* tb, Rect btn);

static void OnSelToolbarButtonClicked(SelectionToolbar* tb, VirtMouseEvent* ev) {
    int cmdId = ev->target ? ev->target->id : 0;
    if (!cmdId) {
        return;
    }
    auto* ib = AsVirtIconButton(ev->target);
    if (ib && ib->hasDropdown && ev->pt.x >= ib->bounds.dx - ib->DropdownDx()) {
        ev->didHandle = true;
        ShowHighlightColors(tb, ib->bounds);
        return;
    }
    InvokeSelectionToolbarCommand(tb->win, cmdId);
}

// One click highlights in that color and makes it the highlight color, as
// picking it in the toolbar's color drop-down does
static void InvokeSelectionToolbarColor(MainWindow* win, Color col) {
    if (!win || !win->selectionToolbar) {
        return;
    }
    SetAnnotPresetColor(CmdCreateAnnotHighlight, col);
    UpdateToolbarState(win);
    InvokeSelectionToolbarCommand(win, CmdCreateAnnotHighlight);
}

static void ShowHighlightColors(SelectionToolbar* tb, Rect btn) {
    MainWindow* win = tb->win;
    WindowTab* tab = tb->tab;
    Vec<Color> colors;
    AnnotPresetColors(CmdCreateAnnotHighlight, colors);
    Color current = AnnotColorForCmd(CmdCreateAnnotHighlight);
    if (!VecContains(colors, current)) VecInsertAt(colors, 0, current);
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    constexpr Str dot = StrL(
        R"(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24"><circle cx="12" cy="12" r="9" fill="currentColor"/></svg>)");
    int size = DpiScale(16);
    for (int i = 0; i < len(colors); i++) {
        Color color = colors[i];
        UINT flags = MF_STRING | (color == current ? MF_CHECKED : MF_UNCHECKED);
        AppendMenuW(menu, flags, i + 1, CWStrTemp(AnnotColorNameTemp(color)));
        Pixmap* icon = GetCachedPixmapForSvg(dot, size, size, color & 0xffffff);
        if (icon && icon->hbmp) {
            MENUITEMINFOW info{sizeof(info)};
            info.fMask = MIIM_BITMAP;
            info.hbmpItem = icon->hbmp;
            SetMenuItemInfoW(menu, i, TRUE, &info);
        }
    }
    Point pt = HwndClientToScreen(tb->host->native, Point(btn.x, btn.y + btn.dy));
    int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, win->hwndFrame, nullptr);
    DestroyMenu(menu);
    if (cmd > 0 && cmd <= len(colors) && IsMainWindowValidAndNotClosing(win) && IsCurrentTab(win, tab) &&
        IsSelectionToolbarVisible(win)) {
        InvokeSelectionToolbarColor(win, colors[cmd - 1]);
    }
}

static void OnSelToolbarDotClicked(SelectionToolbar* tb, VirtMouseEvent* ev) {
    // only dots take this handler
    auto* dot = (SelToolbarDotButton*)ev->target;
    if (dot) {
        InvokeSelectionToolbarColor(tb->win, dot->dotColor);
    }
}

// the ⌄ menu: the standard set's less used actions
static void ShowSelToolbarOverflow(SelectionToolbar* tb, Rect btn) {
    MainWindow* win = tb->win;
    HMENU menu = CreatePopupMenu();
    for (const SelectionToolbarButton& b : tb->buttons) {
        if (!b.overflow || b.cmdId == 0) {
            continue;
        }
        UINT flags = MF_STRING | (b.enabled ? 0 : MF_GRAYED);
        TempStr label = ButtonLabel(b);
        label = AppendAccelKeyToMenuStringTemp(label, b.cmdId);
        AppendMenuW(menu, flags, (UINT)b.cmdId, CWStrTemp(label));
    }
    Point pt = HwndClientToScreen(tb->host->native, Point(btn.x, btn.y + btn.dy));
    int cmd = TrackContextMenu(menu, win->hwndFrame, pt);
    DestroyMenu(menu);
    if (cmd != 0 && IsMainWindowValidAndNotClosing(win) && IsSelectionToolbarVisible(win)) {
        InvokeSelectionToolbarCommand(win, cmd);
    }
}

static void OnSelToolbarOverflowClicked(SelectionToolbar* tb, VirtMouseEvent* ev) {
    if (ev->target) {
        ShowSelToolbarOverflow(tb, ev->target->bounds);
    }
}

// Build the layout tree for the current buttons and measure it into tb->size
// (the window region is applied after SetWindowPos).
static void LayoutToolbar(SelectionToolbar* tb) {
    int padX = DpiScale(kBtnPadX);
    int padY = DpiScale(kBtnPadY);
    int margin = DpiScale(kMargin);
    int gap = DpiScale(kBtnGap);

    Color bgCol = SelBarBg();
    Color hoverBg = SelBarHoverBg(bgCol);
    Color textCol = SelBarTextColor();
    Color mutedCol = SelBarMutedTextColor();

    int textDy = PlatformFontMeasureText(tb->font, StrL("Mg")).dy;
    int iconSize = ToolbarIconSize();
    int rowDy = std::max(textDy, iconSize) + (2 * padY);
    UpdateButtonIcons(tb, iconSize);

    auto* box = new HBox();
    box->alignCross = CrossAxisAlign::Stretch;
    bool isFirst = true;
    VecReset(tb->ctrls);
    tb->overflowBtn = nullptr;
    bool hasOverflow = false;
    for (SelectionToolbarButton& b : tb->buttons) {
        if (b.overflow) {
            hasOverflow = hasOverflow || b.cmdId != 0;
            VecAppend(tb->ctrls, (VirtCtrl*)nullptr);
            continue;
        }
        VirtCtrl* w;
        if (b.cmdId == 0) {
            w = MakeSelectionToolbarSeparator(rowDy);
        } else if (b.color != kColorUnset) {
            auto* dot = new SelToolbarDotButton();
            dot->dotColor = b.color;
            dot->sideLen = rowDy;
            dot->hoverBg = hoverBg;
            dot->cursor = CursorId::Hand;
            dot->SetTooltip(ButtonLabel(b));
            dot->onClick = MkFunc1(OnSelToolbarDotClicked, tb);
            w = dot;
        } else if (b.svgIcon) {
            auto* ib = new SelToolbarIconButton();
            ib->pixmap = b.icon;
            ib->pixmapDisabled = b.iconDisabled;
            ib->sideLen = rowDy;
            ib->hoverBg = hoverBg;
#if defined(SOLOKPDF_PDFIUM)
            ib->hasDropdown = b.cmdId == CmdCreateAnnotHighlight;
#endif
            Str label = ButtonLabel(b);
            ib->SetTooltip(CommandTipTemp(label, b.cmdId));
            ib->onClick = MkFunc1(OnSelToolbarButtonClicked, tb);
            w = ib;
        } else {
            auto* tbtn = new SelToolbarTextButton(ButtonLabel(b), tb->font);
            tbtn->textPadding = {padY, padX, padY, padX};
            tbtn->SetColor(kColBtnText, textCol);
            tbtn->SetColor(kColBtnTextDisabled, mutedCol);
            tbtn->align = VirtTextAlign::Center;
            tbtn->hoverBg = hoverBg;
            tbtn->onClick = MkFunc1(OnSelToolbarButtonClicked, tb);
            w = tbtn;
        }
        w->id = b.cmdId;
        if (b.cmdId != 0) {
            w->SetIsEnabled(b.enabled);
        }
        VecAppend(tb->ctrls, w);
        ILayout* child = w;
        if (!isFirst) {
            child = new Padding(w, Insets{0, 0, 0, gap});
        }
        isFirst = false;
        box->AddChild(child);
    }
    if (hasOverflow) {
        auto* more = new SelToolbarIconButton();
        more->pixmap = GetCachedPixmapForSvg(Str(gIconToolbarMore), iconSize, iconSize, textCol);
        more->sideLen = rowDy;
        more->hoverBg = hoverBg;
        more->SetTooltip(Tr("More"));
        more->onClick = MkFunc1(OnSelToolbarOverflowClicked, tb);
        tb->overflowBtn = more;
        box->AddChild(isFirst ? (ILayout*)more : new Padding(more, Insets{0, 0, 0, gap}));
    }
    auto* content = new Padding(box, Insets{margin, margin, margin, margin});
    tb->size = tb->host->SetLayoutSizedToContent(content);
}

// Sticky-note (Text) annots are placed at a canvas point; use the selection end.
// Ported from dengxibo/sumatrapdf-plus 89e4edfed.
static bool GetSelectionEndPoint(MainWindow* win, Point& out) {
    DisplayModel* dm = win->AsFixed();
    if (!dm || !dm->textSelection || len(dm->textSelection->result) <= 0) {
        return false;
    }
    Vec<TextSel>& result = dm->textSelection->result;
    int i = len(result) - 1;
    Rect r = dm->CvtToScreen(result[i].pageNo, ToRectF(result[i].rect));
    if (r.IsEmpty()) {
        return false;
    }
    out = Point(r.x + r.dx, r.y + (r.dy / 2));
    return true;
}

// the card itself; the buttons on it are virtual controls painted on top
static void PaintToolbar(SelectionToolbar*, VirtHostPaintEvent* ev) {
    int cornerRadius = DpiScale(kCornerRadius);
    ev->gfx->FillRoundedRect(ev->clientRect, cornerRadius, SelBarBg(), SelBarBorderColor());
}

bool IsSelectionToolbarVisible(MainWindow* win) {
    SelectionToolbar* tb = win ? win->selectionToolbar : nullptr;
    return tb && tb->host && tb->host->IsVisible();
}

BarShadow* SelectionToolbarShadow(MainWindow* win) {
    return IsSelectionToolbarVisible(win) ? &win->selectionToolbar->shadow : nullptr;
}

// the part of the canvas a selection can show in
Rect SelectionCanvasRect(MainWindow* win, DisplayModel*) {
    return win->canvasRc;
}

// Prefer above the selection, fall back to below; clamp to the canvas.
// Returns true if the window was moved/resized (caller may need a repaint).
static bool PositionToolbar(SelectionToolbar* tb, const Rect& sel) {
    MainWindow* win = tb->win;
    Rect canvas = win->canvasRc;
    int gap = DpiScale(6);
    int w = tb->size.dx;
    int h = tb->size.dy;

    int x = sel.x + (sel.dx / 2) - (w / 2);
    int y = sel.y - gap - h;
    if (y < canvas.y) {
        y = sel.y + sel.dy + gap;
    }
#if defined(SOLOKPDF_PDFIUM)
    if (w > canvas.dx || h > canvas.dy) {
        HideSelectionToolbar(win);
        return false;
    }
    if (y + h > canvas.Bottom()) {
        // Try beside the selection before placing anything over selected content.
        y = sel.y;
        x = sel.Right() + gap;
        if (x + w > canvas.Right()) x = sel.x - gap - w;
        if (x < canvas.x) {
            HideSelectionToolbar(win);
            return false;
        }
    }
#endif

    int maxX = canvas.x + canvas.dx - w;
    x = std::min(x, maxX);
    x = std::max(x, canvas.x);
    int maxY = canvas.y + canvas.dy - h;
    y = std::min(y, maxY);
    y = std::max(y, canvas.y);

    SetBarShadow(win, &tb->shadow, Rect(x, y, w, h), kCornerRadius);
    Point p = HwndClientToScreen(win->hwndCanvas, Point(x, y));
    Rect placed(p.x, p.y, w, h);
    if (placed == tb->lastPlaced) {
        return false;
    }
    // the region is window-relative, so a pure move (frame drag) must not
    // SetWindowRgn — that is what jittered the bar on frequent updates
    bool sizeChanged = tb->lastPlaced.dx != w || tb->lastPlaced.dy != h;
    tb->lastPlaced = placed;
    tb->host->SetBounds(placed);
    if (sizeChanged) {
        tb->host->ClipToRoundedRect(kCornerRadius, {w, h});
    }
    return true;
}

#ifdef SOLOKPDF_PDFIUM
enum SelectionToolbarAction {
    kSelectionToolbarShow = 1,
    kSelectionToolbarButtons
};

static void SelectionToolbarMenu(MainWindow* win, VirtHostNativeMsg* ev) {
    if (ev->msg != WM_CONTEXTMENU || !HasPermission(Perm::SavePreferences)) return;
    Point pt{GET_X_LPARAM(ev->lp), GET_Y_LPARAM(ev->lp)};
    if (!HwndWindowRect(ev->host->native).Contains(pt)) return;
    HMENU popup = CreatePopupMenu();
    UINT shown = gSettings->selectionToolbar ? MF_CHECKED : MF_UNCHECKED;
    AppendMenuW(popup, MF_STRING | shown, kSelectionToolbarShow, CWStrTemp(Tr("Show Selection Toolbar")));
    AppendMenuW(popup, MF_STRING, kSelectionToolbarButtons, CWStrTemp(Tr("Configure Selection Toolbar Buttons...")));
    ev->didHandle = true;
    int cmd = TrackPopupMenu(popup, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, win->hwndFrame, nullptr);
    DestroyMenu(popup);
    if (!IsMainWindowValidAndNotClosing(win)) return;
    if (cmd == kSelectionToolbarShow) {
        SetSettingsValueFromStr(StrL("SelectionToolbar"), gSettings->selectionToolbar ? StrL("false") : StrL("true"));
    } else if (cmd == kSelectionToolbarButtons) {
        RunCommandPalette(win, StrL("=SelectionToolbarLayout"), 0);
    }
}
#endif

static SelectionToolbar* GetOrCreateToolbar(MainWindow* win) {
    if (win->selectionToolbar) {
        return win->selectionToolbar;
    }
    auto* tb = new SelectionToolbar();
    tb->win = win;

    VirtHost::CreateArgs args;
    args.parent = win->hwndFrame;
    args.className = WStr(kSelectionToolbarClassName);
    args.isPopup = true;
    args.visible = false;
    // don't steal the focus from the canvas, so keyboard shortcuts keep working
    args.noActivate = true;
    args.userData = tb;

    tb->host = VirtHost::Create(args);
    if (!tb->host) {
        delete tb;
        return nullptr;
    }
    tb->host->onPaintBackground = MkFunc1(PaintToolbar, tb);
#ifdef SOLOKPDF_PDFIUM
    tb->host->onNativeMsg = MkFunc1(SelectionToolbarMenu, win);
#endif
    WatchWindowTheme(tb->host->native, MkFunc0(RefreshSelectionToolbarIcons, win));
    tb->font = GetScaledPlatformFont(GetAppFont(), kToolbarFontPct);
    win->selectionToolbar = tb;
    return tb;
}

// Parsed and laid-out selection toolbar state for -dbg-control tests.
TempStr SelectionToolbarLayoutDumpTemp() {
    Vec<int> ids;
    CollectBuiltInSelectionToolbarCmds(ids);
    str::Builder out;
    out.Append(fmt("n=%d\n", len(ids)));
    int nSvgIcons = 0;
    for (int i = 0; i < len(ids); i++) {
        out.Append(fmt("cmd=%d\n", ids[i]));
        const SelectionToolbarButton* b = FindCandidateButton(ids[i]);
        if (b && b->svgIcon) {
            nSvgIcons++;
        }
    }
    out.Append(fmt("svgIcons=%d\n", nSvgIcons));

    MainWindow* win = len(gWindows) > 0 ? gWindows[0] : nullptr;
    SelectionToolbar* tb = win ? GetOrCreateToolbar(win) : nullptr;
    bool visible = tb && tb->host && HwndIsOnScreen(tb->host->native);
    out.Append(fmt("visible=%d\n", visible ? 1 : 0));
    NotificationWnd* notif = win ? GetNotificationForGroup(win, kNotifCopiedToClipboard) : nullptr;
    out.Append(fmt("notif=%s\n", notif ? NotificationGetMessageTemp(notif) : TempStr(StrL(""))));
    if (visible) {
        Rect r = tb->host->ScreenRect();
        out.Append(fmt("placed=%d,%d,%d,%d\n", r.x, r.y, r.dx, r.dy));
        Color bg = SelBarBg();
        out.Append(fmt("bg=%d,%d,%d\n", (int)GetRed(bg), (int)GetGreen(bg), (int)GetBlue(bg)));
    }
    if (!tb) {
        out.Append(StrL("buttons=0\n"));
        return ToStrTemp(out);
    }
    InitButtons(tb->buttons, win);
    LayoutToolbar(tb);
    int nSeparators = 0;
    for (const SelectionToolbarButton& b : tb->buttons) {
        if (b.cmdId == 0) {
            nSeparators++;
        }
    }
    out.Append(fmt("buttons=%d separators=%d toolbarSize=%d,%d mainIconSize=%d\n", len(tb->buttons), nSeparators,
                   tb->size.dx, tb->size.dy, ToolbarIconSize()));
    out.Append(fmt("highlightColor=%s\n", SerializeColorTemp(AnnotColorForCmd(CmdCreateAnnotHighlight))));
    for (int i = 0; i < len(tb->buttons); i++) {
        const SelectionToolbarButton& b = tb->buttons[i];
        Str kind = b.cmdId == 0 ? StrL("separator") : (b.svgIcon ? StrL("icon") : StrL("text"));
        if (b.color != kColorUnset) {
            kind = StrL("color");
        }
        int iconDx = b.icon ? b.icon->width : 0;
        int iconDy = b.icon ? b.icon->height : 0;
        out.Append(
            fmt("button=%d cmd=%d kind=%s icon=%d,%d tooltip=%s\n", i, b.cmdId, kind, iconDx, iconDy, ButtonLabel(b)));
        // where it is: on the bar (client rect) or in the ⌄ menu
        VirtCtrl* w = i < len(tb->ctrls) ? tb->ctrls[i] : nullptr;
        Rect r = w ? w->bounds : Rect();
        out.Append(fmt("buttonAt=%d overflow=%d rect=%d,%d,%d,%d color=%s\n", i, b.overflow ? 1 : 0, r.x, r.y, r.dx,
                       r.dy, b.color != kColorUnset ? SerializeColorTemp(b.color) : TempStr(StrL(""))));
    }
    if (tb->overflowBtn) {
        Rect r = tb->overflowBtn->bounds;
        out.Append(fmt("overflowButton rect=%d,%d,%d,%d\n", r.x, r.y, r.dx, r.dy));
    }
    return ToStrTemp(out);
}

// Show the floating selection toolbar for the current text selection. Does
// nothing if the feature is disabled (Annotations.SelectionToolbar) or there
// is no on-screen text selection in a fixed-page document.
static void ShowSelectionToolbarNow(MainWindow* win) {
    if (!win || !gSettings->selectionToolbar) {
        return;
    }
    // Do not check IsActivelySelecting here: OnSelectionStop schedules the show
    // while mouseAction is still SelectingText (cleared only after it returns);
    // by the time the debounce timer runs it is clear, and that is where a drag
    // that is still going gets filtered out. Hide-during-drag is handled in
    // UpdateSelectionToolbarPosition.
    DisplayModel* dm = win->AsFixed();
    if (!dm) {
        return;
    }
    if (IsPlacingHighlighterAnnotation(win)) {
        return;
    }
    if (len(dm->textSelection->result) <= 0 && !IsDrawnRectSelection(win)) {
        return;
    }
    Rect sel;
    if (!GetSelectionBounds(win, sel)) {
        return;
    }
    SelectionToolbar* tb = GetOrCreateToolbar(win);
    if (!tb) {
        return;
    }
    tb->tab = win->CurrentTab();
    tb->lastPositionUpdateTick = GetTickCount();
    tb->lastSelBounds = sel;
    InitButtons(tb->buttons, win);
    if (len(tb->buttons) == 0) {
        return;
    }
    LayoutToolbar(tb);
    // Force SetWindowPos + region even if lastPlaced matched (e.g. after hide).
    tb->lastPlaced = Rect();
    if (!PositionToolbar(tb, sel)) return;
    tb->host->Show(true);
    AnchorArgs anchorArgs;
    anchorArgs.anchor = win->hwndCanvas;
    anchorArgs.dismiss = MkFunc0(HideSelectionToolbar, win);
    anchorArgs.place = MkFunc0(RepositionSelectionToolbar, win);
    anchorArgs.content = win->CanvasContent();
    AnchorPopup(tb->host->native, anchorArgs);
    tb->host->Invalidate(false);
}

// cancel a pending debounced show (the selection went away or is being redone)
static void CancelPendingShow(MainWindow* win) {
    if (!win || !win->selectionToolbarShowPending) {
        return;
    }
    win->selectionToolbarShowPending = false;
    if (win->hwndCanvas) {
        KillTimer(win->hwndCanvas, kSelectionToolbarShowTimerID);
    }
}

// A released mouse button is a finished selection: show at once (#6239). The
// toolbar pops up over the document, right where the user is reading, so for
// a selection still changing (keyboard nudges, repaints) wait for it to settle
// first. Repeated requests during the wait keep the original deadline instead
// of pushing it back, so a stream of canvas repaints (UpdateSelectionToolbarPosition
// asks on every one) can't starve the timer.
void ShowSelectionToolbar(MainWindow* win, SelToolbarShow when) {
    if (!win || !win->hwndCanvas || !gSettings->selectionToolbar) {
        return;
    }
    if (win->selectionToolbar && win->selectionToolbarDismissed) {
        return;
    }
    if (when == SelToolbarShow::Now) {
        CancelPendingShow(win);
        ShowSelectionToolbarNow(win);
        return;
    }
    if (win->selectionToolbarShowPending) {
        return;
    }
    win->selectionToolbarShowPending = true;
    SetTimer(win->hwndCanvas, kSelectionToolbarShowTimerID, kSelectionToolbarShowDelayInMs, nullptr);
}

// fired by kSelectionToolbarShowTimerID
void SelectionToolbarOnShowTimer(MainWindow* win) {
    if (!win || !win->hwndCanvas) {
        return;
    }
    KillTimer(win->hwndCanvas, kSelectionToolbarShowTimerID);
    win->selectionToolbarShowPending = false;
    // the selection may be gone or still being dragged by now; both self-guard
    if (IsActivelySelecting(win)) {
        return;
    }
    ShowSelectionToolbarNow(win);
}

// Reposition the toolbar so it keeps following the selection (called from the
// canvas paint routine). Hides it if the selection scrolled out of view or the
// current tab changed; re-shows it after e.g. a repaint restored the selection.
void UpdateSelectionToolbarPosition(MainWindow* win) {
    if (!win) {
        return;
    }
    // Hide during drag so the bar does not chase the rubber-band selection.
    if (IsActivelySelecting(win) || IsPlacingHighlighterAnnotation(win)) {
        SelectionToolbar* activeTb = win->selectionToolbar;
        if (activeTb && activeTb->host && activeTb->host->IsVisible()) {
            HideSelectionToolbar(win);
        }
        return;
    }
    SelectionToolbar* tb = win->selectionToolbar;
    if (!tb || !tb->host || !tb->host->IsVisible()) {
        if (win->showSelection) {
            ShowSelectionToolbar(win, SelToolbarShow::Settled);
        }
        return;
    }
    if (!IsCurrentTab(win, tb->tab)) {
        HideSelectionToolbar(win);
        if (win->showSelection) {
            ShowSelectionToolbar(win, SelToolbarShow::Settled);
        }
        return;
    }
    Rect sel;
    if (!GetSelectionBounds(win, sel)) {
        HideSelectionToolbar(win);
        return;
    }
    // Canvas-space bounds are unchanged on a frame move (and on many canvas
    // paints, e.g. read-aloud). Still recompute screen placement — cheap when
    // lastPlaced already matches — so a sidebar resize that shifted hwndCanvas
    // does not leave the popup behind. Skip InitButtons/LayoutToolbar/Invalidate
    // on this path; those are what jittered the bar (plus 3229c8b2c).
    int slack = SelectionBoundsSlack();
    if (!SelectionBoundsChanged(sel, tb->lastSelBounds, slack)) {
        PositionToolbar(tb, sel);
        return;
    }
    DWORD now = GetTickCount();
    if (tb->lastPositionUpdateTick != 0 && now - tb->lastPositionUpdateTick < kSelTbPositionUpdateMinMs) {
        return;
    }
    tb->lastPositionUpdateTick = now;
    tb->lastSelBounds = sel;

    InitButtons(tb->buttons, win);
    LayoutToolbar(tb);
    if (PositionToolbar(tb, sel)) {
        tb->host->Invalidate(false);
    }
}

// Keep the popup on the selection when the canvas moves or resizes. A move
// typically does not paint the canvas, so the paint-path update never runs.
static void RepositionSelectionToolbar(MainWindow* win) {
    if (!win) {
        return;
    }
    SelectionToolbar* tb = win->selectionToolbar;
    if (!tb || !tb->host || !tb->host->IsVisible()) {
        return;
    }
    Rect sel;
    if (!GetSelectionBounds(win, sel)) {
        return;
    }
    PositionToolbar(tb, sel);
}

void RefreshSelectionToolbarIcons(MainWindow* win) {
    SelectionToolbar* tb = win ? win->selectionToolbar : nullptr;
    if (!tb || !tb->host || !tb->host->IsVisible()) {
        return;
    }
    LayoutToolbar(tb);
    tb->host->Invalidate(false);
}

// Hide the toolbar but keep the window around for reuse.
void HideSelectionToolbar(MainWindow* win) {
    CancelPendingShow(win);
    SelectionToolbar* tb = win ? win->selectionToolbar : nullptr;
    if (!tb || !tb->host) {
        return;
    }
    // also while hidden with its minimized frame
    tb->host->Show(false);
    if (tb->host->vroot) {
        // the mouse can't leave a hidden window, so drop the hover ourselves
        tb->host->vroot->ClearHover();
        tb->host->vroot->ClearPressed();
    }
    tb->tab = nullptr;
    tb->lastPlaced = Rect();
    tb->lastSelBounds = Rect();
    SetBarShadow(win, &tb->shadow, Rect(), kCornerRadius);
}

// Destroy the toolbar window and free its state.
void DeleteSelectionToolbar(MainWindow* win) {
    CancelPendingShow(win);
    SelectionToolbar* tb = win ? win->selectionToolbar : nullptr;
    if (!tb) {
        return;
    }
    SetBarShadow(win, &tb->shadow, Rect(), kCornerRadius);
    FreeBarShadow(&tb->shadow);
    // ~VirtHost deletes the layout first: the buttons report their
    // destruction to the root
    delete tb->host;
    delete tb;
    win->selectionToolbar = nullptr;
    win->selectionToolbarDismissed = false;
}

Vec<SelectionToolbarButton>* SelectionToolbarButtons(MainWindow* win) {
    return &win->selectionToolbar->buttons;
}
