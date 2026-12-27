/* Copyright 2024 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

#include "base/Base.h"
#include "base/WinDynCalls.h"
#include "base/Win.h"
#include "base/Pixmap.h"
#include "base/UITask.h"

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
#include "DocController.h"
#include "EngineBase.h"
#include "ProgressUpdateUI.h"
#include "TextSelection.h"
#include "TextSearch.h"
#include "DisplayModel.h"
#include "SumatraPDF.h"
#include "MainWindow.h"
#include "Commands.h"
#include "Accelerators.h"
#include "SvgIcons.h"
#include "Toolbar.h"
#include "Menu.h"
#include "SearchAndDDE.h"
#include "SearchAndDDECommon.h"
#include "FindWindow.h"
#include "Translations.h"
#include "Theme.h"
#include "DarkMode.h"
#include "AppHelpersCommon.h"
#include "FindWindowCommon.h"
#include "WindowTab.h"
#include "SidebarPanel.h"
#include "FindBar.h"

// the bar's buttons, in order; btns[], the icons and these must line up
constexpr int kFindBarBtnCmds[] = {
    CmdFindPrev,      CmdFindNext,       CmdFindToggleMatchCase, CmdFindToggleMatchWholeWord,
    kFindBarPinCmdId, kFindBarCloseCmdId};
constexpr int kFindBarBtnCount = dimof(kFindBarBtnCmds);
constexpr int kBtnMatchCase = 2;
constexpr int kBtnMatchWholeWord = 3;
// between the toolbar's search button and the find flyout below it
constexpr int kFindFlyoutGapDip = 4;
constexpr int kCompactEditDx = 48;
static_assert(kFindBarBtnCmds[kBtnMatchCase] == CmdFindToggleMatchCase);
static_assert(kFindBarBtnCmds[kBtnMatchWholeWord] == CmdFindToggleMatchWholeWord);

// width of the "n / m" status slot, wide enough for the largest count it will
// show. Shared with the floating find window so both size it the same way.
int FindStatusDx(PlatformFont* font, int totalHits, bool capped) {
    int digits = DecimalDigits(std::max(totalHits, 0));
    int nChars = (2 * digits) + 3; // N, " / ", M
    if (capped) {
        nChars++; // the trailing '+' in e.g. "999 / 999+"
    }
    return nChars * font->averageCharWidth;
}

struct FindBarWnd : WindowBase {
    MainWindow* win = nullptr;
    HWND anchorToolbar = nullptr;
    // the status text and the buttons are virtual controls; the search field is
    // the only HWND child. Owned by `layout` once BuildLayout() runs
    DropDown* edit = nullptr;
    VirtText* status = nullptr;
    MinDxBox* statusBox = nullptr;
    // what statusBox->dx was sized for; the slot is fixed so the search field
    // next to it doesn't resize every time the count changes
    int statusTotalHits = 0;
    bool statusCapped = false;
    Spacer* gapAfterEdit = nullptr;
    Spacer* actionGap = nullptr;
    Padding* padLayout = nullptr;
    int layoutDpi = 96;
    int buttonPadDx = 0;
    // prev / next / match-case / match-whole-word / pop-out / close
    VirtIconButton* btns[kFindBarBtnCount]{};

    int barDx = 0;
    int barDy = 0;
    int preferredDx = 0;
    Rect match;
    // when set, programmatic edits to the text don't kick off a search
    bool suppressTextChanged = false;
    // set while Layout() runs so the WM_SIZE its own SetWindowPos generates
    // doesn't re-enter Layout()
    bool inLayout = false;

    FindBarWnd() = default;
    ~FindBarWnd() override;

    bool Create(MainWindow* win);
    void ApplyDarkMode() override;
    void UpdateTheme() override;
    void CreateButtons();
    void UpdateButtonIcons(int dpi = 0);
    void BuildLayout();
    void UpdateDpi(int dpi);
    // forceBarDx > 0: fit the bar into exactly that window width, giving the
    // slack to the edit box. 0: the default edit width.
    void Layout(int forceBarDx = 0);
    void FitToWidth(int available);
    int MinBarDx() const;

    void OnTextChanged();
    void OnHistoryCommitted();

    void OnSize(WindowBase::SizeEvent* ev);
    void OnGetMinMaxInfo(WindowBase::GetMinMaxInfoEvent* ev);
    void OnNcHitTest(WindowBase::NcHitTestEvent* ev);
    void OnDpiChanged(WindowBase::DpiChangedEvent* ev);
    void OnKeyDown(KeyEvent* ev);
    void OnCommand(WindowBase::CommandEvent* ev);
#ifdef SOLOKPDF_PDFIUM
    void OnContextMenu(WindowBase::WndProcEvent* ev);
#endif

    bool UpdateStatusWidth(int totalHits, bool capped);
};

// tooltip text for the bar's toolbar buttons
static TempStr FindBarButtonTooltip(int cmd) {
    switch (cmd) {
        case kFindBarPinCmdId:
            return Tr("Open in a window");
        case kFindBarCloseCmdId:
            return Tr("Close");
    }
    return FindCommandTip(cmd);
}

FindBarWnd::~FindBarWnd() {
    // edit, status and buttons are owned by `layout` (deleted in ~WindowBase)
}

// the icons come from the shared cache, which renders them for the current
// theme and size
void FindBarWnd::UpdateButtonIcons(int dpi) {
    static const char* icons[] = {gIconChevronUp,      gIconChevronDown,    gIconMatchCase,
                                  gIconMatchWholeWord, gIconArrowsDiagonal, gIconClose};
    if (dpi <= 0) {
        dpi = DpiGetForHwnd(hwnd);
    }
#if !defined(SOLOKPDF_PDFIUM)
    int isz = RoundUp(DpiScaleByDpi(dpi, 16), 4);
#endif
    Color bg = GetColor(kColWinBg);
    static_assert(dimof(icons) == kFindBarBtnCount);
    for (int i = 0; i < kFindBarBtnCount; i++) {
        auto* b = btns[i];
        if (!b) {
            continue;
        }
        b->SetTooltip(FindBarButtonTooltip(b->id));
        Str svg = Str(icons[i]);
#if defined(SOLOKPDF_PDFIUM)
        StyleReaderIcon(b, svg, ReaderIconRole::Action, dpi, bg);
#else
        b->pixmap = GetCachedPixmapForSvg(svg, isz, isz);
        b->padding = IconButtonPadding(dpi);
        if (b->isToggle) {
            Color fill = ApplyIconToggleColors(b, bg);
            b->pixmapSelected = GetCachedPixmapForSvg(svg, isz, isz, ThemeSelectionText(fill, ThemeWindowTextColor()));
        }
#endif
        buttonPadDx = b->padding.left + b->padding.right;
    }
}

static void FindBarButtonClicked(FindBarWnd* bar, VirtMouseEvent* ev) {
    auto* btn = (VirtIconButton*)ev->target;
    WindowBase::CommandEvent ce;
    ce.w = bar;
    ce.wparam = (WPARAM)btn->id;
    bar->OnCommand(&ce);
}

void FindBarWnd::CreateButtons() {
    const int* cmds = kFindBarBtnCmds;
    for (int i = 0; i < kFindBarBtnCount; i++) {
        auto* b = new VirtIconButton();
        b->id = cmds[i];
#if defined(SOLOKPDF_PDFIUM)
        b->SetFlag(vwfFocusable, true);
#endif
        b->onClick = MkFunc1(FindBarButtonClicked, this);
        b->isToggle = cmds[i] == CmdFindToggleMatchCase || cmds[i] == CmdFindToggleMatchWholeWord;
        btns[i] = b;
    }
    UpdateButtonIcons();
}

void FindBarWnd::ApplyDarkMode() {
    DarkModeReapplyToPopupWindow(hwnd);
}

void FindBarWnd::UpdateTheme() {
    WindowBase::UpdateTheme();
    UpdateButtonIcons();
}

bool FindBarWnd::Create(MainWindow* mainWin) {
    win = mainWin;
    // Layout() sizes the HWND to content; don't let WM_SIZE DoLayout first
    autoLayout = false;

    surface = WinSurface::Raised;
    auto colTxt = ThemeWindowTextColor();

    {
        CreateCustomArgs args;
        args.visible = false;
        args.style = WS_POPUP | WS_BORDER;
        // WS_EX_TOOLWINDOW keeps it off the taskbar. Not topmost: we make the
        // frame our owner instead (below) so the bar floats above the frame but
        // not above other apps.
        args.exStyle = WS_EX_TOOLWINDOW;
        args.className = WStrL(L"SumatraFindBar");
        args.floating = true;
        args.isRtl = IsUIRtl();
        CreateCustom(args);
    }
    if (!hwnd) {
        return false;
    }
    // make the frame our owner: an owned window always renders above its owner
    // (so it stays visible when the user clicks into the document) yet drops
    // behind when another application is activated.
    SetWindowLongPtrW(hwnd, GWLP_HWNDPARENT, (LONG_PTR)win->hwndFrame);
    SetColors(colTxt, GetColor(kColWinBg));

    {
        DropDown::CreateArgs args;
        args.parent = hwnd;
        args.font = GetAppFont();
        args.isRtl = IsUIRtl();
        args.isEditable = true;
        args.ctrlSurface = CtrlSurface::Chrome;
        edit = new DropDown();
        edit->Create(args);
        ColorControl(edit);
        CbSetCueBanner(edit, Tr("Find"));
        edit->onTextChanged = MkMethod0<FindBarWnd, &FindBarWnd::OnTextChanged>(this);
        edit->onCloseUp = MkMethod0<FindBarWnd, &FindBarWnd::OnHistoryCommitted>(this);
        ApplyFindHistory(edit);
        if (!win->findEdit) {
            // The floating find window can already own the active edit.
            win->findEdit = edit;
        }
    }

    // ellipsis: single line, vertically centered, so it lines up with the
    // (taller, bordered) edit box's text instead of sitting at the top
    status = NewVirtText({
        .font = GetAppFont(),
        .isRtl = IsUIRtl(),
        .ellipsis = true,
    });

    CreateButtons();

    BuildLayout();

    DarkModeApplyToPopupWindow(hwnd);
    Layout();
    preferredDx = barDx;
    return true;
}

void FindBarWnd::BuildLayout() {
    int p = DpiScale(kFindBarPadding);
    int gap = DpiScale(kFindBarGap);
    // cap preferred width at the min so HBox flex, not the typed text, sets the
    // edit's size (a long query would otherwise blow out the bar)
    int minEditDx = DpiScale(kFindBarMinEditDx);
    edit->idealDx = minEditDx;
    edit->maxDx = minEditDx;

    auto* row = new HBox();
    row->alignCross = CrossAxisAlign::CrossCenter;
    row->AddChild(edit, 1);
    gapAfterEdit = new Spacer(gap, 0);
    row->AddChild(gapAfterEdit);
    statusBox = new MinDxBox(status, FindStatusDx(status->font, statusTotalHits, statusCapped));
    row->AddChild(statusBox);
    actionGap = new Spacer(gap, 0);
#if !defined(SOLOKPDF_PDFIUM)
    row->AddChild(actionGap);
#endif
    for (VirtIconButton* b : btns) {
#if defined(SOLOKPDF_PDFIUM)
        constexpr int kBtnOpenWindow = 4;
        static_assert(kFindBarBtnCmds[kBtnOpenWindow] == kFindBarPinCmdId);
        if (b->id == kFindBarPinCmdId) {
            continue;
        }
        if (b->id == CmdFindToggleMatchCase) {
            row->AddChild(btns[kBtnOpenWindow]);
            row->AddChild(actionGap);
        }
#endif
        row->AddChild(b);
    }
    padLayout = new Padding(row, Insets{p, p, p, p});
    layout = padLayout;
    layoutDpi = DpiGet();
}

int FindBarWnd::MinBarDx() const {
    if (!layout) {
        return 0;
    }
    int client = layout->MinIntrinsicWidth(0);
    Rect wr = HwndWindowRect(hwnd);
    Rect cr = HwndClientRect(hwnd);
    return client + (wr.dx - cr.dx);
}

void FindBarWnd::FitToWidth(int available) {
    // Compress button spacing before shortening the edit below its usual minimum.
    Insets prev = btns[0]->padding;
    int fixed = MinBarDx() - edit->idealDx - kFindBarBtnCount * (prev.left + prev.right);
    int minEdit = DpiScaleByDpi(layoutDpi, kFindBarMinEditDx);
    int pad = (available - fixed - minEdit) / kFindBarBtnCount;
    pad = std::max(buttonPadDx / 2, std::min(pad, buttonPadDx));
    for (auto* btn : btns) {
        btn->padding.left = pad / 2;
        btn->padding.right = pad - btn->padding.left;
    }
    int controls = fixed + kFindBarBtnCount * pad;
    int compact = DpiScaleByDpi(layoutDpi, kCompactEditDx);
    edit->idealDx = edit->maxDx = std::max(compact, std::min(minEdit, available - controls));
    int dx = std::max(controls + edit->idealDx, std::min(preferredDx, available));
    if (dx != barDx || pad != prev.left + prev.right) {
        Layout(dx);
    }
}

void FindBarWnd::Layout(int forceBarDx) {
    // WM_SIZE can arrive from CreateCustom, before the tree exists
    if (!layout) {
        return;
    }
    if (forceBarDx > 0) {
        Rect wr = HwndWindowRect(hwnd);
        Rect cr = HwndClientRect(hwnd);
        int nonClientDx = wr.dx - cr.dx;
        int clientDx = std::max(forceBarDx - nonClientDx, layout->MinIntrinsicWidth(0));
        inLayout = true;
        LayoutAndSizeToContent(layout, clientDx, 0, hwnd);
        DoLayout();
        inLayout = false;
    } else {
        int extra = DpiScale(kFindBarDefaultEditDx - kFindBarMinEditDx);
        int minDx = layout->MinIntrinsicWidth(0) + extra;
        inLayout = true;
        LayoutAndSizeToContent(layout, minDx, 0, hwnd);
        DoLayout();
        inLayout = false;
    }
    Rect wr = HwndWindowRect(hwnd);
    barDx = wr.dx;
    barDy = wr.dy;
    HwndInvalidate(hwnd);
}

void FindBarWnd::OnTextChanged() {
    FindTextChanged(win, suppressTextChanged);
}

void FindTextChanged(MainWindow* win, bool suppressed) {
    if (suppressed) {
        return;
    }
    OnFindBarTextChanged(win);
}

namespace {
struct PickedTermData {
    MainWindow* win = nullptr;
    Str term;
    ~PickedTermData() { str::Free(term); }
};
} // namespace

static void StartPickedFindTask(PickedTermData* d) {
    AutoDelete del(d);
    MainWindow* win = d->win;
    if (!IsMainWindowValidAndNotClosing(win) || !win->findEdit) {
        return;
    }
    if (!str::Eq(win->findEdit->GetTextTemp(), d->term)) {
        win->findEdit->SetText(d->term);
    }
    CbEditSetModified(win->findEdit, false);
    FindTextOnThread(win, TextSearch::Direction::Forward, d->term, true, false);
}

// Run the search after the combo box is done closing its list. Starting it here
// would rebuild the history list from inside the combo's own notification, and
// the combo then finishes the close-up against a selection we just deleted -
// leaving the edit empty while the status still counted the old term.
void StartPickedFindTerm(MainWindow* win, Str term) {
    if (!win || len(term) == 0) {
        return;
    }
    auto* d = new PickedTermData;
    d->win = win;
    d->term = str::Dup(term);
    uitask::Post(MkFunc0<PickedTermData>(StartPickedFindTask, d), "TaskFindHistoryPick");
}

// picking an entry out of the open history list is a search request; walking
// the list with the arrow keys only fills the box, and waits for Enter
void FindHistoryCommitted(MainWindow* win, DropDown* edit, bool suppressed) {
    if (suppressed || !edit) {
        return;
    }
    int idx = CbGetCurrentSelection(edit);
    if (idx < 0 || idx >= len(edit->items)) {
        return;
    }
    // Take the term from the list item, not the edit: a combo box has not
    // necessarily copied the picked item into its edit yet when it says the
    // list closed.
    StartPickedFindTerm(win, edit->items[idx]);
}

void FindBarWnd::OnHistoryCommitted() {
    FindHistoryCommitted(win, edit, suppressTextChanged);
}

void FindBarWnd::OnSize(WindowBase::SizeEvent* ev) {
    if (ev->msg != WM_SIZE) {
        return;
    }
    // ignore the WM_SIZE our own SetWindowPos in Layout() generates
    if (!inLayout) {
        // window size (barDx), not client size from the size event
        Rect wr = HwndWindowRect(hwnd);
        Layout(wr.dx);
        preferredDx = barDx;
    }
}

void FindBarWnd::OnGetMinMaxInfo(WindowBase::GetMinMaxInfoEvent* ev) {
    if (barDy <= 0) {
        return;
    }
    // don't let the edit box be dragged away entirely, and keep the height
    // fixed: it comes from the font metrics, not from the user
    auto* mmi = ev->mmi;
    mmi->ptMinTrackSize.x = MinBarDx();
    if (!inLayout && HwndIsVisible(hwnd)) {
        int available = HwndWindowRect(hwnd).Right() - HwndWindowRect(win->hwndCanvas).x;
        mmi->ptMaxTrackSize.x = std::max(mmi->ptMinTrackSize.x, (LONG)available);
    }
    mmi->ptMinTrackSize.y = barDy;
    mmi->ptMaxTrackSize.y = barDy;
}

// The bar is pinned to the right edge of the frame, so only its left edge
// can be dragged; report that edge as a sizing border and the default
// handling turns a drag there into a resize.
void FindBarWnd::OnNcHitTest(WindowBase::NcHitTestEvent* ev) {
    Rect wr = HwndWindowRect(hwnd);
    if (ev->screenPos.x < wr.x + DpiScale(kFindBarResizeGripDx)) {
        ev->result = HTLEFT;
        ev->didHandle = true;
    }
}

// Keep the HWND. RecreateFindBar on every WM_DPICHANGED double-freed the
// layout tree when a nested DPI change arrived during DestroyWindow
// (DameWare / RDP oscillating 96 vs 120).
void FindBarWnd::UpdateDpi(int dpi) {
    if (dpi <= 0) {
        dpi = GetDpi();
    }
    if (!layout || !edit) {
        return;
    }
    int prevDpi = layoutDpi > 0 ? layoutDpi : 96;
    PlatformFont* appFont = GetAppFontForDpi(dpi);
    edit->SetFont(appFont);
    if (status) {
        status->font = appFont;
    }
    int p = DpiScaleByDpi(dpi, kFindBarPadding);
    int gap = DpiScaleByDpi(dpi, kFindBarGap);
    int minEditDx = DpiScaleByDpi(dpi, kFindBarMinEditDx);
    edit->idealDx = minEditDx;
    edit->maxDx = minEditDx;
    if (gapAfterEdit) {
        gapAfterEdit->dx = gap;
    }
    if (actionGap) {
        actionGap->dx = gap;
    }
    if (padLayout) {
        padLayout->insets = Insets{p, p, p, p};
    }
    if (statusBox && status) {
        statusBox->dx = FindStatusDx(status->font, statusTotalHits, statusCapped);
    }
    preferredDx = MulDiv(preferredDx, dpi, prevDpi);
    layoutDpi = dpi;
    UpdateButtonIcons(dpi);
    Layout(preferredDx);
}

void FindBarWnd::OnDpiChanged(WindowBase::DpiChangedEvent* ev) {
    // Don't apply the suggested rect: we pin ourselves to the frame. A hidden
    // popup is parked on the primary and WM_DPICHANGED would move it (#5998).
    if (!layout) {
        ev->didHandle = true;
        return;
    }
    UpdateDpi((int)ev->dpiX);
    if (win) {
        FindBarReposition(win);
    }
    ev->didHandle = true;
}

void FindBarWnd::OnKeyDown(KeyEvent* ev) {
    if (CbHandleAltArrow(edit, ev)) {
        ev->didHandle = true;
        return;
    }
    // the find edit lives in this owned popup, not as a child of the frame, so
    // the frame's edit accelerator table doesn't reach it; handle the find keys
    // here (Esc, Enter/Shift+Enter, F3/Shift+F3)
    switch (ev->vkey) {
        case 'F':
            if (ev->isCtrl && !ev->isAlt) {
                FocusFindEditSelectAll(win);
                ev->didHandle = true;
            }
            break;
        case VK_ESCAPE:
            if (CbIsDropped(edit)) {
                break;
            }
            DismissFindFromUser(win);
            ev->didHandle = true;
            break;
#if defined(SOLOKPDF_PDFIUM)
        case VK_F6:
            if (!ev->isCtrl && !ev->isAlt) {
                CycleFrameFocus(win, ev->isShift ? -1 : 1);
                ev->didHandle = true;
            }
            break;
#endif
        case VK_RETURN:
            if (ev->hwnd == hwnd && vroot && AsVirtIconButton(vroot->focused)) {
                break;
            }
            [[fallthrough]];
        case VK_F3:
            // Enter forces a pending debounced search to start now (find the
            // first match) instead of advancing to the next one (issue #4626)
            if (ev->vkey == VK_RETURN && FindFlushPendingSearch(win)) {
                ev->didHandle = true;
                break;
            }
            if (ev->isShift) {
                FindPrev(win);
            } else {
                FindNext(win);
            }
            ev->didHandle = true;
            break;
    }
}

void FindBarWnd::OnCommand(WindowBase::CommandEvent* ev) {
    int cmd = LOWORD(ev->wparam);
    switch (cmd) {
        case CmdFindPrev:
            FindPrev(win);
            break;
        case CmdFindNext:
            FindNext(win);
            break;
        case CmdFindToggleMatchCase:
            FindToggleMatchCase(win);
            break;
        case CmdFindToggleMatchWholeWord:
            FindToggleMatchWholeWord(win);
            break;
        case kFindBarPinCmdId:
            HwndSendCommand(win->hwndFrame, CmdToggleFindWindow); // pop out into the floating window
            break;
        case kFindBarCloseCmdId:
            HwndSendCommand(win->hwndFrame, CmdCloseFindBar);
            break;
        default:
            return;
    }
    ev->didHandle = true;
}

//--- public API

#ifdef SOLOKPDF_PDFIUM
static MenuDef findBarMenu[] = {
    {TrN("Find History"), CmdFindHistory},
    {TrN("Match Case"), CmdFindToggleMatchCase},
    {TrN("Match Whole Word"), CmdFindToggleMatchWholeWord},
    {StrL(kMenuSeparator)},
    {TrN("Open Find Window"), kFindBarPinCmdId},
    {},
};

void FindBarWnd::OnContextMenu(WindowBase::WndProcEvent* ev) {
    if (ev->msg != WM_CONTEXTMENU || !edit) return;
    Point pt{GET_X_LPARAM(ev->lparam), GET_Y_LPARAM(ev->lparam)};
    if (HwndWindowRect(edit->hwnd).Contains(pt) || !HwndWindowRect(hwnd).Contains(pt)) return;
    MainWindow* owner = win;
    HMENU popup = BuildMenuFromDef(findBarMenu, CreatePopupMenu(), nullptr);
    MenuSetChecked(popup, CmdFindToggleMatchCase, owner->findMatchCase);
    MenuSetChecked(popup, CmdFindToggleMatchWholeWord, owner->findMatchWholeWord);
    ev->didHandle = true;
    int cmd = TrackPopupMenu(popup, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, nullptr);
    DestroyMenu(popup);
    if (!cmd || !IsMainWindowValidAndNotClosing(owner) || owner->findBar != this) return;
    HwndSendCommand(owner->hwndFrame, cmd == kFindBarPinCmdId ? CmdToggleFindWindow : cmd);
}
#endif

// Chrome-style floating search bar. Created hidden together with the toolbar;
// owns win->findEdit. Shown via Ctrl+F or the toolbar search icon.
FindBarWnd* CreateFindBar(MainWindow* win) {
    auto* bar = new FindBarWnd();
    bar->onCommand = MkMethod1<FindBarWnd, WindowBase::CommandEvent*, &FindBarWnd::OnCommand>(bar);
    bar->onSize = MkMethod1<FindBarWnd, WindowBase::SizeEvent*, &FindBarWnd::OnSize>(bar);
    bar->onGetMinMaxInfo = MkMethod1<FindBarWnd, WindowBase::GetMinMaxInfoEvent*, &FindBarWnd::OnGetMinMaxInfo>(bar);
    bar->onNcHitTest = MkMethod1<FindBarWnd, WindowBase::NcHitTestEvent*, &FindBarWnd::OnNcHitTest>(bar);
    bar->onDpiChanged = MkMethod1<FindBarWnd, WindowBase::DpiChangedEvent*, &FindBarWnd::OnDpiChanged>(bar);
    bar->onKeyDown = MkMethod1<FindBarWnd, KeyEvent*, &FindBarWnd::OnKeyDown>(bar);
#ifdef SOLOKPDF_PDFIUM
    bar->onWndProc = MkMethod1<FindBarWnd, WindowBase::WndProcEvent*, &FindBarWnd::OnContextMenu>(bar);
#endif
    if (!bar->Create(win)) {
        delete bar;
        return nullptr;
    }
    return bar;
}

void DeleteFindBar(MainWindow* win) {
    FindBarWnd* bar = win->findBar;
    if (!bar) {
        return;
    }
    // Null first: DestroyWindow can re-enter RecreateFindBar / DeleteFindBar
    // (nested WM_DPICHANGED) and would otherwise double-free the bar.
    win->findBar = nullptr;
    // only if this bar is the active find UI; the floating find window's edit
    // must survive us (see ShowFindWindow)
    if (win->findEdit == bar->edit) {
        win->findEdit = nullptr;
    }
    if (bar->hwnd) {
        ShowWindow(bar->hwnd, SW_HIDE);
    }
    delete bar;
}

void FindBarUpdateDpi(MainWindow* win) {
    if (!win || !win->findBar) {
        return;
    }
    int dpi = win->frameDpi > 0 ? win->frameDpi : DpiGet();
    win->findBar->UpdateDpi(dpi);
    FindBarReposition(win);
}

int FindBarFontHeight(MainWindow* win) {
    if (!win || !win->findBar || !win->findBar->edit) {
        return 0;
    }
    return PlatformFontLineHeight(win->findBar->edit->GetFont());
}

// Physical height of the compact bar, used by the focused DPI regression test.
int FindBarWindowHeight(MainWindow* win) {
    if (!win || !win->findBar || !win->findBar->hwnd) {
        return 0;
    }
    return HwndWindowRect(win->findBar->hwnd).dy;
}

// Prefer the toolbar button (ADR-029). Leave panel headers and the search hit accessible.
static void PositionFindBar(FindBarWnd* bar) {
    MainWindow* win = bar->win;
    Rect btn = GetToolbarButtonScreenRect(win, CmdFindFirst);
    // the client area, not the outer window rect: HwndWindowRect includes the
    // resize border (and sits off-screen when maximized) (#5762)
    Rect frClient = HwndMapLtrClientRectToScreen(win->hwndFrame, HwndClientRect(win->hwndFrame));
    Rect canvas = HwndWindowRect(win->hwndCanvas).Intersect(frClient);
    if (canvas.IsEmpty()) {
        canvas = frClient;
    }
    bar->FitToWidth(canvas.dx);
    int gap = DpiScaleByDpi(bar->layoutDpi, kFindFlyoutGapDip);
    int right = btn.IsEmpty() ? canvas.Right() : std::min(btn.Right(), canvas.Right());
    int cx = std::max(canvas.x, right - bar->barDx);
    cx = std::max(frClient.x, std::min(cx, frClient.Right() - bar->barDx));
    int cy = btn.IsEmpty() ? HwndWindowRect(win->hwndFrame).y + bar->barDy : btn.Bottom() + gap;
    Rect r{cx, cy, bar->barDx, bar->barDy};
    r = ShiftRectToWorkArea(r, win->hwndFrame, true);
    Rect hit;
    if (!bar->match.IsEmpty()) {
        hit = HwndMapLtrClientRectToScreen(win->hwndCanvas, bar->match);
        hit.Inflate(gap, gap);
    }
    if (bar->barDx > canvas.dx || !r.Intersect(hit).IsEmpty()) {
        Rect bottom{cx, canvas.Bottom() - bar->barDy - gap, bar->barDx, bar->barDy};
        bottom = ShiftRectToWorkArea(bottom, win->hwndFrame, true);
        if (bar->barDx > canvas.dx && !bottom.Intersect(hit).IsEmpty()) {
            bottom.y = hit.y - bar->barDy;
        }
        if (bottom.y > r.y && bottom.Intersect(hit).IsEmpty()) {
            r = bottom;
        }
    }
    if (r != HwndWindowRect(bar->hwnd)) {
        SetWindowPos(bar->hwnd, AppWindowZOrder(bar->hwnd, HWND_TOP), r.x, r.y, r.dx, r.dy, SWP_NOACTIVATE);
    }

    if (bar->surface != WinSurface::Raised) {
        bar->surface = WinSurface::Raised;
        bar->UpdateTheme();
    }
}

void FindBarAvoidMatch(MainWindow* win, const Vec<Rect>& current, Rect preview) {
    FindBarWnd* bar = win->findBar;
    if (!bar || win->findThread || !IsFindBarVisible(win)) {
        return;
    }
    Rect match = len(current) ? Rect{} : preview;
    for (Rect r : current) {
        match = match.Union(r);
    }
    if (bar->match != match) {
        bar->match = match;
        PositionFindBar(bar);
    }
}

static void AnchorFindBar(FindBarWnd* bar) {
    MainWindow* win = bar->win;
    bar->anchorToolbar = win->hwndToolbar;
    AnchorArgs args;
    args.anchor = win->hwndCanvas;
    args.placeWindow = bar->anchorToolbar;
    args.dismiss = MkFunc0(HideFindBar, win);
    args.place = MkFunc0(FindBarReposition, win);
    AnchorPopup(bar->hwnd, args);
}

static void ShowCompactBar(MainWindow* win, const Str* query) {
    // one find UI at a time: SearchUIFloating can change while the window is up
    if (IsFindWindowVisible(win)) {
        HideFindWindow(win, FindWindowDismissal::Switch);
    }
    TempStr term = CurrentFindTermTemp(win);
    if (!win->findBar) {
        win->findBar = CreateFindBar(win);
    }
    if (!win->findBar) {
        return;
    }
    RememberFindFocus(win);
    FindBarWnd* bar = win->findBar;
    win->findEdit = bar->edit;    // make this the active find edit
    win->findPagesEdit = nullptr; // page range is only on the floating window
    if (query || (len(term) > 0 && CbGetTextLen(win->findEdit) == 0)) {
        bar->suppressTextChanged = true;
        win->findEdit->SetText(query ? *query : term);
        bar->suppressTextChanged = false;
    }
    // reflect the current match-case / whole-word state on the toggle buttons
    FindBarSetMatchCaseChecked(win, win->findMatchCase);
    FindBarSetMatchWholeWordChecked(win, win->findMatchWholeWord);
    PositionFindBar(bar);
    ShowAppWindow(bar->hwnd, SW_SHOW);
    AnchorFindBar(bar);
    SetToolbarButtonCheckedState(win, CmdFindFirst, true);
    win->findEdit->SetFocus();
    CbEditSelectAll(win->findEdit);
    // the restored term is only a starting point, not a search request: hitting
    // Ctrl+F must not re-run the last search behind the user's back
}

void ShowCompactBar(MainWindow* win) {
    ShowCompactBar(win, nullptr);
}

static void HideCompactBar(MainWindow* win, FindWindowDismissal dismissal) {
    if (!win->findBar) {
        return;
    }
    MoveFocusAfterFind(win, win->findBar->hwnd, dismissal);
    ShowWindow(win->findBar->hwnd, SW_HIDE);
    win->findBar->match = {};
    SetToolbarButtonCheckedState(win, CmdFindFirst, false);
    ScheduleRepaint(win, 0);
}

void HideFindBar(MainWindow* win) {
    win->searchStartMarked = false;
    // drop the cached results: they belong to this search/document and must not
    // be shown or navigated into after the find UI is reopened (e.g. on another
    // tab, which would carry the previous document's page/glyph coordinates)
    ClearFindMatches(win);
    if (win->ctrl) {
        // remove in-page find highlights in a chm / markdown webview
        // (no-op for other document types and the IE backend)
        win->ctrl->FindClear();
    }
    // drop the active TextSearch hit so closing find clears the highlight;
    // F3 still works (FindNext re-searches) and paints the new hit (#5802)
    if (DisplayModel* dm = win->AsFixed()) {
        if (dm->textSearch) {
            dm->textSearch->Reset();
        }
    }
    if (IsFindWindowVisible(win) || FindDockHwnd(win)) {
        HideFindWindow(win);
        return;
    }
    if (!win->findBar) {
        return;
    }
    AbortFinding(win, true);
    HideCompactBar(win, FindWindowDismissal::Close);
}

// note: the floating window is not anchored to the search icon, so "visible"
// here means specifically the compact bar (used to reposition it on move)
bool IsFindBarVisible(MainWindow* win) {
    return win->findBar && HwndIsVisible(win->findBar->hwnd);
}

// focus the find edit and select all text (Ctrl+F when find UI is already open)
// The find box under the names ng uses for its text field (FindBar.h).
TempStr FindEditTextTemp(MainWindow* win) {
    if (!win || !win->findEdit) {
        return {};
    }
    return win->findEdit->GetTextTemp();
}

int FindEditTextLen(MainWindow* win) {
    if (!win || !win->findEdit) {
        return 0;
    }
    return CbGetTextLen(win->findEdit);
}

void FindEditSetText(MainWindow* win, Str s) {
    if (win && win->findEdit) {
        win->findEdit->SetText(s);
    }
}

bool FindEditIsModified(MainWindow* win) {
    return win && win->findEdit && CbEditIsModified(win->findEdit);
}

void FindEditSetModified(MainWindow* win, bool modified) {
    if (win && win->findEdit) {
        CbEditSetModified(win->findEdit, modified);
    }
}

void FocusFindEditSelectAll(MainWindow* win) {
    if (!win->findEdit) {
        return;
    }
    win->findEdit->SetFocus();
    CbEditSelectAll(win->findEdit);
}

// drops the search field's history list; an empty one has nothing to show
void FindEditShowHistory(MainWindow* win) {
    if (win->findEdit && SendMessageW(win->findEdit->hwnd, CB_GETCOUNT, 0, 0) > 0) {
        SendMessageW(win->findEdit->hwnd, CB_SHOWDROPDOWN, TRUE, 0);
    }
}

bool IsFindHistoryOpen(MainWindow* win) {
    return win->findEdit && CbIsDropped(win->findEdit);
}

void FindBarSyncHistory(MainWindow* win) {
    if (win && win->findBar && win->findBar->edit) {
        ApplyFindHistory(win->findBar->edit);
    }
}

// switch the find UI between the compact toolbar overlay and the floating
// window (persists the choice in gSettings->searchUIFloating)
void ToggleFloatingFindUI(MainWindow* win) {
    gSettings->searchUIFloating = !gSettings->searchUIFloating;
    ScheduleSaveSettings();
    SwitchFindUIKind(win);
}

// Moves every open find UI to the kind SearchUIFloating selects, keeping its text and selection
void SwitchFindUIKind(MainWindow* win) {
    struct FindUiSwitchState {
        MainWindow* win = nullptr;
        Str text;
        int selStart = 0;
        int selEnd = 0;
        bool hasText = false;
    };
    Vec<FindUiSwitchState> states;
    for (MainWindow* w : gWindows) {
        if (!IsFindUIVisible(w)) {
            continue;
        }
        FindUiSwitchState state;
        state.win = w;
        if (w->findEdit) {
            state.hasText = true;
            state.text = str::Dup(w->findEdit->GetTextTemp());
            CbEditGetSelection(w->findEdit, state.selStart, state.selEnd);
        }
        VecAppend(states, state);
    }

    for (FindUiSwitchState& state : states) {
        if (IsFindWindowVisible(state.win)) {
            HideFindWindow(state.win, FindWindowDismissal::Switch);
        } else {
            HideCompactBar(state.win, FindWindowDismissal::Switch);
        }
    }

    auto restore = [](FindUiSwitchState& state) {
        MainWindow* w = state.win;
        const Str* query = state.hasText ? &state.text : nullptr;
        if (gSettings->searchUIFloating) {
            ShowFindWindow(w, query);
        } else {
            ShowCompactBar(w, query);
        }
        if (HasFindCountFor(w, state.text)) {
            ShowMatchCount(w);
        }
        if (w->findEdit) {
            w->findEdit->SetFocus();
            // restore the caret/selection last, after Show/SetText reset it
            CbEditSelectText(w->findEdit, state.selStart, state.selEnd);
        }
    };
    // Restore the initiating window last so switching another window does not
    // steal focus from it.
    for (FindUiSwitchState& state : states) {
        if (state.win != win) {
            restore(state);
        }
    }
    for (FindUiSwitchState& state : states) {
        if (state.win == win) {
            restore(state);
        }
        str::Free(state.text);
    }
}

// reposition over the search toolbar icon (no-op if not visible)
void FindBarReposition(MainWindow* win) {
    if (!IsFindBarVisible(win)) {
        return;
    }
    // the current document may not support find (e.g. switched to an
    // image-only doc / CHM); don't leave an orphaned, inert bar floating
    if (!NeedsFindUI(win)) {
        HideFindBar(win);
        return;
    }
    FindBarWnd* bar = win->findBar;
    PositionFindBar(bar);
    if (bar->anchorToolbar != win->hwndToolbar) {
        AnchorFindBar(bar);
    }
}

// Widen the status slot only when a bigger count needs it. Relaying out on
// every status change resized the search field, and a combo box re-sets its
// edit's text on WM_SIZE - selecting all of it under the typing user (#6068).
bool FindBarWnd::UpdateStatusWidth(int totalHits, bool capped) {
    if (!statusBox || totalHits < 0) {
        return false;
    }
    int dx = FindStatusDx(status->font, totalHits, capped);
    if (statusBox->dx == dx) {
        return false;
    }
    statusBox->dx = dx;
    statusTotalHits = totalHits;
    statusCapped = capped;
    return true;
}

#ifdef _DEBUG
Str FindBarStatus(MainWindow* win) {
    return win->findBar && win->findBar->status ? win->findBar->status->s : Str{};
}
#endif

// show n/m or "No matches" style status in the bar
void FindBarSetStatus(MainWindow* win, Str s, int totalHits) {
    if (gSettings->searchUIFloating) {
        FindWindowSetStatus(win, s, totalHits);
        return;
    }
    FindBarWnd* bar = win->findBar;
    if (!bar || !bar->status) {
        return;
    }
    Str text = s ? s : StrL("");
    bool capped = str::EndsWith(text, StrL("+"));
    bool widthChanged = bar->UpdateStatusWidth(totalHits, capped);
    bar->status->SetText(text);
    if (!widthChanged) {
        bar->status->Invalidate();
        return;
    }
    bar->Layout(bar->barDx);
    if (IsFindBarVisible(win)) {
        PositionFindBar(bar);
    }
}

static void FindBarSetBtnChecked(MainWindow* win, int idx, bool checked) {
    if (!win->findBar) {
        return;
    }
    VirtIconButton* b = win->findBar->btns[idx];
    if (b) {
        b->SetSelected(checked);
    }
}

// reflect match-case toggle state on the bar's button
void FindBarSetMatchCaseChecked(MainWindow* win, bool checked) {
    if (gSettings->searchUIFloating) {
        FindWindowSetMatchCaseChecked(win, checked);
        return;
    }
    FindBarSetBtnChecked(win, kBtnMatchCase, checked);
}

// reflect match-whole-word toggle state on the bar's button
void FindBarSetMatchWholeWordChecked(MainWindow* win, bool checked) {
    if (gSettings->searchUIFloating) {
        FindWindowSetMatchWholeWordChecked(win, checked);
        return;
    }
    FindBarSetBtnChecked(win, kBtnMatchWholeWord, checked);
}
