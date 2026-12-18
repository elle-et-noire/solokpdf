/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

// Everything that talks to darkmodelib. The rest of the app calls the functions
// in DarkMode.h and never names DarkMode:: itself, so the conditions that
// used to be repeated at ~40 call sites - is the library compiled in, is it
// enabled, is the current theme the default one - live here instead.

#include "base/Base.h"

#include <commdlg.h>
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
#include "DisplayModel.h"
#include "SumatraPDF.h"
#include "MainWindow.h"
#include "AppTools.h"
#include "Theme.h"
#include "SvgIcons.h"
#include "gui/win/TabsCtrl.h"

#include "DarkModeSubclass.h" // IWYU pragma: keep
#include "DarkMode.h"

// without darkmodelib, dialogs in a dark theme keep light title bars and
// controls (black checkbox labels on a black background)
#if !defined(_DARKMODELIB_NOT_USED)
static bool gUseDarkModeLib = true;
#else
static bool gUseDarkModeLib = false;
#endif

bool DarkModeIsActive() {
    return gUseDarkModeLib && DarkMode::isEnabled();
}

// darkmodelib paints native controls (a combobox ring and button) in the theme
bool DarkModeThemesControls() {
    return gUseDarkModeLib && !IsCurrentThemeDefault();
}

// native scrollbars are drawn with the dark Explorer theme: the same condition
// under which DarkModeApplyToNewFrame() gives the canvas DarkMode_Explorer
// scrollbars, so drawn scrollbars can match them
bool DarkModeScrollBarsAreDark() {
    return gUseDarkModeLib && !IsCurrentThemeDefault() && DarkMode::isExperimentalActive();
}

Color ApplyIconToggleColors(VirtIconButton* button, Color bg) {
    Color fill = ThemeUsesHighContrastColors() ? SysHighlightBgColor() : ThemePressedColorOn(bg);
    button->SetColor(kColIconBtnBgHover, ThemeHoverColorOn(bg));
    button->SetColor(kColIconBtnBgSelected, fill);
    button->SetColor(kColIconBtnFocus, ThemeFocusColorOn(bg));
    button->SetColor(kColIconBtnFocusSelected, ThemeSelectionText(fill, ThemeWindowTextColor()));
    return fill;
}

void StyleReaderIcon(VirtIconButton* button, Str svg, ReaderIconRole role, int dpi, Color bg) {
    ReaderIconMetrics m = GetReaderIconMetrics(role, dpi);
    button->padding = m.padding;
    button->highlightRadius = 2 * DpiScaleByDpi(dpi, kCtrlRadiusDip);
    Color text = ThemeWindowTextColor();
    Color selected = ApplyIconToggleColors(button, bg);
    Color hover = ThemeUsesHighContrastColors() ? SysHighlightTextColor() : text;
    button->pixmap = GetCachedPixmapForSvg(svg, m.glyph, m.glyph, ThemeMutedTextOn(bg));
    button->pixmapHover = GetCachedPixmapForSvg(svg, m.glyph, m.glyph, hover);
    button->pixmapDisabled = GetCachedPixmapForSvg(svg, m.glyph, m.glyph, ThemeWindowTextDisabledColor());
    button->pixmapSelected = GetCachedPixmapForSvg(svg, m.glyph, m.glyph, ThemeSelectionText(selected, text));
}

void DarkModeInit() {
    // WindowBase::UpdateTheme() re-applies dark mode through this hook, so
    // gui/ never names darkmodelib. Installed even when the lib isn't used:
    // DarkModeApplyToWindow() no-ops then
    gWindowBaseApplyDarkMode = DarkModeApplyToWindow;
    if (!gUseDarkModeLib) {
        return;
    }
    DarkMode::initDarkMode();
    DarkMode::setColorizeTitleBarConfig(true);
}

// push the current palette (which may be the system's, in high contrast mode)
// to darkmodelib, which draws the controls we don't draw ourselves
void DarkModeApplyThemeColors() {
    if (!gUseDarkModeLib) {
        return;
    }
    // TODO: we should apply themes to every theme other than 0
    // but in Solarized Light in Find dialog's input field text is invisible i.e. black
    // UINT mode = themeIdx == 0 ? kModeClassic : kModeDark;
    const bool isDarkCol = DarkMode::isColorDark(ThemeWindowControlBackgroundColor());
    DarkMode::DarkModeType modeType = DarkMode::DarkModeType::light;
    if (isDarkCol) {
        modeType = DarkMode::DarkModeType::dark;
    } else if (IsCurrentThemeDefault()) {
        modeType = DarkMode::DarkModeType::classic;
    }
    const UINT mode = static_cast<UINT>(modeType);
    DarkMode::setDarkModeConfigEx(mode);
    DarkMode::setDefaultColors(false);

    DarkMode::setBackgroundColor(ThemeWindowBackgroundColor());
    DarkMode::setCtrlBackgroundColor(ThemeWindowControlBackgroundColor());
    Color ctrlBg = ThemeWindowControlBackgroundColor();
    DarkMode::setHotBackgroundColor(ThemeHotBackgroundColor());
    DarkMode::setTextColor(ThemeWindowTextColor());
    DarkMode::setDarkerTextColor(ThemeWindowDarkerTextColor());
    DarkMode::setDisabledTextColor(ThemeWindowTextDisabledColor());
    DarkMode::setDlgBackgroundColor(ctrlBg);
    DarkMode::setLinkTextColor(ThemeWindowLinkColor());
    DarkMode::setEdgeColor(ThemeEdgeColor());
    DarkMode::setHotEdgeColor(ThemeHotEdgeColor());
    DarkMode::setDisabledEdgeColor(ThemeDisabledEdgeColor());
    DarkMode::setErrorBackgroundColor(ThemeErrorBackgroundColor());
    DarkMode::updateThemeBrushesAndPens();
    DarkMode::updateCommonDlgsBrushes();

    DarkMode::setViewTextColor(ThemeWindowTextColor());
    DarkMode::setViewBackgroundColor(ThemeWindowControlBackgroundColor());
    DarkMode::calculateTreeViewStyle();
}

void DarkModeRememberTreeViewStyle() {
    if (!gUseDarkModeLib) {
        return;
    }
    DarkMode::setPrevTreeViewStyle();
}

void ThemeStartPlatformColors() {
    DarkModeApplyThemeColors();
}

// a check mark against the accent fill (WCAG non-text contrast)
constexpr float kMinMarkContrast = 3.0f;

static void SetCtrlPalette(Color* cols, Color surface, Color fill, Color edge) {
    cols[kColCtrlText] = ThemeWindowTextColor();
    cols[kColCtrlTextDisabled] = ThemeWindowTextDisabledColor();
    cols[kColCtrlSurface] = surface;
    cols[kColCtrlFill] = fill;
    cols[kColCtrlHover] = ThemeHoverColorOn(fill);
    cols[kColCtrlPressed] = ThemePressedColorOn(fill);
    cols[kColCtrlEdge] = edge;
    cols[kColCtrlEdgeHover] = ThemeHoverEdgeOn(fill);
    cols[kColCtrlEdgeDisabled] = ThemeDisabledEdgeColor();
    Color accent = ThemeFocusColorOn(fill);
    cols[kColCtrlFocus] = accent;
    // a check mark in the field's color, as Windows', while it stands out
    Color best = ContrastRatio(kColBlack, accent) > ContrastRatio(kColWhite, accent) ? kColBlack : kColWhite;
    cols[kColCtrlOnAccent] = ContrastRatio(fill, accent) >= kMinMarkContrast ? fill : best;
    cols[kColCtrlSel] = ThemeSelectionBg(fill);
    cols[kColCtrlSelText] = ThemeSelectionText(cols[kColCtrlSel], cols[kColCtrlText]);
    cols[kColCtrlThumb] = ThemeScrollbarThumbColorOn(fill);
}

void ThemeApplyPlatformColors() {
    SetGfxLetterSpacing(ThemeLetterSpacing());
    GuiColorsInitIfNeeded();
    gGuiColorsFromSystem = false;

    Color text = ThemeWindowTextColor();
    Color disabled = ThemeWindowTextDisabledColor();
    Color link = ThemeWindowLinkColor();
    Color ctlBg = ThemeWindowControlBackgroundColor();
    Color edge = ThemeEdgeColor();
    Color hotEdge = ThemeHotEdgeColor();

    gColsText[kColText] = text;
    gColsLink[kColText] = link;

    // both neutral: the accent marks selections (ADR-026)
    Color btnPressed = ThemePressedColorOn(ctlBg);
    gColsBtn[kColBtnText] = text;
    gColsBtn[kColBtnBg] = ThemeHoverColorOn(ctlBg);
    gColsBtn[kColBtnBgHover] = btnPressed;
    gColsBtn[kColBtnBorder] = edge;
    gColsBtn[kColBtnTextDisabled] = disabled;

    gColsBtnDefault[kColBtnText] = text;
    gColsBtnDefault[kColBtnBg] = btnPressed;
    gColsBtnDefault[kColBtnBgHover] = ThemePressedColorOn(btnPressed);
    gColsBtnDefault[kColBtnBorder] = hotEdge;
    gColsBtnDefault[kColBtnTextDisabled] = disabled;

    gColsIconBtn[kColIconBtnBgHover] = ThemeHoverColorOn(ctlBg);
    gColsIconBtn[kColIconBtnBgSelected] = ThemeSelectedColorOn(ctlBg);
    gColsIconBtn[kColIconBtnChevron] = text;
    gColsIconBtn[kColIconBtnChevronDisabled] = disabled;

    gColsListBox[kColListText] = text;
    gColsListBox[kColListBg] = ctlBg;
    gColsListBox[kColListSel] = ThemeSelectionBg(ctlBg);
    gColsListBox[kColListSelFocused] = ThemeSelectionBg(ctlBg);
    gColsListBox[kColListSelText] = ThemeSelectionText(gColsListBox[kColListSel], text);
    gColsListBox[kColListScrollbar] = ThemeScrollbarThumbColor();

    gColsSplitter[kColSplitterBg] = ctlBg;
    gColsSplitter[kColSplitterBgHover] = ThemeHoverColorOn(ctlBg);
    gColsFill[kColFillBg] = ctlBg;
    gColsLine[kColLineFg] = edge;

    gColsSlider[kColSliderTrack] = edge;
    gColsSlider[kColSliderFill] = text;
    gColsSlider[kColSliderThumb] = text;
    gColsSlider[kColSliderThumbHover] = AccentColor(text, 20);

    gColsRichText[kColRichText] = text;
    gColsRichText[kColRichLink] = link;
    gColsRichText[kColRichBg] = ctlBg;

    gColsTab[kColTabText] = text;
    gColsTab[kColTabBg] = ThemeActiveTabBackgroundColor();
    gColsTab[kColTabInactiveBg] = ThemeTabStripColor();
    gColsTab[kColTabInactiveText] = text;
#if defined(SOLOKPDF_PDFIUM)
    gColsCloseBtn[kColCloseX] = ThemeMutedTextOn(ThemeChromeColor());
    gColsCloseBtn[kColCloseXHover] = text;
    gColsCloseBtn[kColCloseCircleHover] = ThemeHoverColorOn(ThemeChromeColor());
    gColsTab[kColTabInactiveText] = ThemeMutedTextOn(ThemeTabStripColor());
#endif

    gColsWin[kColWinText] = text;
    gColsWin[kColWinBg] = ctlBg;
    gColsWin[kColWinRaisedBg] = ThemeRaisedColor();
    gColsWin[kColWinMainBg] = ThemeMainWindowBackgroundColor();
    gColsWin[kColWinChromeBg] = ThemeChromeColor();
    gColsWin[kColWinMutedText] = ThemeWindowDarkerTextColor();
    gColsWin[kColWinSelectedBg] = ThemeSelectedColorOn(ctlBg);
    gColsWin[kColWinRaisedSelectedBg] = ThemeSelectedColorOn(ThemeRaisedColor());
    gColsWin[kColWinMainSelectedBg] = ThemeSelectedColorOn(ThemeMainWindowBackgroundColor());
    // a native combobox paints its ring white unless darkmodelib themes it:
    // its edit stays native then, or the box is two-tone
    bool comboThemed = DarkModeThemesControls();
    gColsWin[kColWinComboText] = comboThemed ? text : kColorUnset;
    gColsWin[kColWinComboBg] = comboThemed ? ctlBg : kColorUnset;
    gColsWin[kColWinFocus] = ThemeFocusColorOn(ctlBg);
    gColsEdit[kColEditBottomBorder] = edge;
    SetCtrlPalette(gColsCtrlChrome, ThemeChromeColor(), ThemeChromeFieldColor(), ThemeChromeEdgeColor());
    Color raised = ThemeRaisedColor();
    SetCtrlPalette(gColsCtrlRaised, raised, raised, ThemeCtrlEdgeOn(raised));
    SetCtrlPalette(gColsCtrlDialog, ctlBg, ctlBg, ThemeCtrlEdgeOn(ctlBg));
    GuiDeriveRolePalettes();
}

void ThemeFinishPlatformColors() {
    DarkModeRememberTreeViewStyle();
    RepaintListScrollbars();
}

static BOOL CALLBACK ReleaseCtrlDropDown(HWND hwnd, LPARAM) {
    ControlBase* c = ControlFromHwnd(hwnd);
    if (c && c->ctrlSurface != CtrlSurface::None) {
        DarkMode::removeComboBoxCtrlSubclass(hwnd);
        DarkMode::removeCheckboxOrRadioBtnCtrlSubclass(hwnd);
    }
    return TRUE;
}

// The chrome's drop-downs and check boxes paint themselves (ChromeCtrl.h);
// darkmodelib's subclass, added after theirs, would paint over them
static void ReleaseCtrlDropDowns(HWND hwnd) {
    EnumChildWindows(hwnd, ReleaseCtrlDropDown, 0);
}

void DarkModeApplyToWindow(HWND hwnd) {
    if (!gUseDarkModeLib) {
        return;
    }
    DarkMode::setDarkWndSafe(hwnd);
    ReleaseCtrlDropDowns(hwnd);
}

void DarkModeApplyToWindowAndEraseBg(HWND hwnd) {
    if (!gUseDarkModeLib) {
        return;
    }
    DarkMode::setDarkWndSafe(hwnd);
    DarkMode::setWindowEraseBgSubclass(hwnd);
    ReleaseCtrlDropDowns(hwnd);
}

void DarkModeApplyToTitleBar(HWND hwnd) {
    if (!gUseDarkModeLib) {
        return;
    }
    DarkMode::setDarkTitleBarEx(hwnd, true);
}

// Some of our popup windows create their children after the window itself, and
// darkmodelib only themes the children that exist when it is called - so they
// call this once the children are there (issues #5894, #5895).
void DarkModeApplyToPopupWindow(HWND hwnd) {
    if (!gUseDarkModeLib) {
        return;
    }
    DarkMode::setDarkTitleBarEx(hwnd, true);
    if (IsCurrentThemeDefault()) {
        return;
    }
    // darkmodelib answers WM_CTLCOLORLISTBOX for a combo's drop-down here (the
    // combo forwards it to us); without this subclass the list keeps the
    // system colors and is white in a dark theme (issue #6083)
    DarkMode::setWindowCtlColorSubclass(hwnd);
    DarkMode::setChildCtrlsSubclassAndTheme(hwnd);
    DarkMode::setWindowNotifyCustomDrawSubclass(hwnd);
    ReleaseCtrlDropDowns(hwnd);
}

// DarkModeApplyToPopupWindow() after a theme switch: a classic theme also has
// to drop the dark visual styles a themed one gave the children
void DarkModeReapplyToPopupWindow(HWND hwnd) {
    DarkModeApplyToPopupWindow(hwnd);
    if (gUseDarkModeLib && IsCurrentThemeDefault()) {
        DarkMode::setChildCtrlsTheme(hwnd);
    }
}

void DarkModeApplyToMenuWindow(HWND hwnd) {
    if (!DarkModeIsActive() || !hwnd) {
        return;
    }
    DarkMode::setDarkTitleBarEx(hwnd, false);
}

void DarkModeApplyToMenuBar(HWND hwndRebar) {
    if (!gUseDarkModeLib) {
        return;
    }
    // no notify subclass: MenuBarReBarWndProc draws the menu bar in the title
    // bar's colors, darkmodelib's would draw it as a dialog
    DarkMode::setChildCtrlsSubclassAndTheme(hwndRebar);
}

void DarkModeApplyToChildControls(HWND hwnd) {
    if (!gUseDarkModeLib || IsCurrentThemeDefault()) {
        return;
    }
    DarkMode::setChildCtrlsSubclassAndTheme(hwnd);
    ReleaseCtrlDropDowns(hwnd);
}

// Infotip colors come from TooltipApplyColors (unthemed TTM_SETTIP*).
// DarkMode_Explorer would ignore those colors and, with Windows in light
// mode, leave a white bubble (issue #6000).
static void ApplyToInfotip(MainWindow* win) {
    if (!win || !win->infotip || !win->infotip->hwnd) {
        return;
    }
    win->infotip->SetFont(GetAppFont());
}

void DarkModeApplyToNewFrame(MainWindow* win) {
    if (!gUseDarkModeLib || IsCurrentThemeDefault()) {
        return;
    }
    DarkMode::setDarkTitleBarEx(win->hwndFrame, true);
    DarkMode::setChildCtrlsSubclassAndTheme(win->hwndFrame);
    DarkMode::removeTabCtrlSubclass(win->tabsCtrl->hwnd);
    DarkMode::setDarkScrollBar(win->hwndCanvas);
    ReleaseCtrlDropDowns(win->hwndFrame);
    ApplyToInfotip(win);
}

// ChooseColorW with darkmodelib's hook so the system color dialog follows the
// current theme (darkmodelib 0.76).
bool DarkModeChooseColor(tagCHOOSECOLORW* cc) {
    if (!cc) {
        return false;
    }
    if (gUseDarkModeLib) {
        return DarkMode::darkChooseColorW(cc);
    }
    return ChooseColorW(cc);
}

void DarkModeApplyToFrameAfterThemeChange(MainWindow* win) {
    if (!gUseDarkModeLib) {
        return;
    }
    DarkMode::setDarkTitleBarEx(win->hwndFrame, true);
    DarkMode::setChildCtrlsTheme(win->hwndFrame);
    if (win->tabsCtrl) {
        DarkMode::removeTabCtrlSubclass(win->tabsCtrl->hwnd);
    }
    DarkMode::setDarkScrollBar(win->hwndCanvas);
    ApplyToInfotip(win);
}
