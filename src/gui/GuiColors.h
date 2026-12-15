/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
   License: Simplified BSD (see COPYING.BSD) */

// The colors of the gui/ controls, independent of any app's theming.
//
// Every control class has:
//  - an enum naming its colors, used as indices into an array of Color
//  - a global array of defaults for the class (gCols*), which is what every
//    instance of it paints with unless it was given something else
//  - an optional per-instance array of overrides (VirtCtrl::colors), where
//    kColorUnset in a slot means "use the class default"
//
// GetCol() resolves the two; VirtCtrl::GetColor(idx) is the wrapper that fills
// in both arrays for a control, so painting code reads GetColor(kColBtnBg).
//
// The defaults start out as the colors the OS draws its own UI in
// (GuiSetDefaultColorsFromSystem()). An app with a theme of its own overwrites
// them after a theme change - SumatraPDF does that in SumatraUpdateTheme().
// That is the whole of the app -> gui color coupling: gui/ never asks the app
// for a color, the app pushes its palette into these arrays.
//
// A class that derives from another (VirtButton from VirtText) must keep the
// base's slots at the same indices, because the base's painting code uses them.

Color GetCol(const Color* defaults, const Color* overrides, int idx);

//--- VirtText
enum {
    kColText,
    kColTextCount,
};
extern Color gColsText[kColTextCount];

//--- VirtLink: same slots as VirtText, its own defaults
extern Color gColsLink[kColTextCount];

//--- VirtButton
enum {
    kColBtnText = kColText,
    kColBtnBg,
    kColBtnBgHover,
    kColBtnBorder,
    kColBtnTextDisabled,
    kColBtnCount,
};
extern Color gColsBtn[kColBtnCount];
// a default button ("OK") is a shade stronger, like a native one
extern Color gColsBtnDefault[kColBtnCount];

//--- VirtIconButton
enum {
    kColIconBtnBgHover,
    kColIconBtnBgSelected,
    kColIconBtnChevron,
    kColIconBtnChevronDisabled,
    kColIconBtnFocus,
    kColIconBtnFocusSelected,
    kColIconBtnCount,
};
extern Color gColsIconBtn[kColIconBtnCount];

//--- VirtCloseButton
enum {
    kColCloseX,
    kColCloseXHover,
    kColCloseCircle,
    kColCloseCircleHover,
    kColCloseCount,
};
extern Color gColsCloseBtn[kColCloseCount];

//--- VirtListBox
enum {
    kColListText,
    kColListBg,
    // background of the selected row. Derived from kColListBg when unset, and
    // stronger while the list has the keyboard focus, like a win32 listbox
    kColListSel,
    kColListSelFocused,
    kColListSelText,
    // the overlay scrollbar's thumb; derived from kColListBg when unset
    kColListScrollbar,
    kColListCount,
};
extern Color gColsListBox[kColListCount];

//--- VirtSplitter
enum {
    kColSplitterBg,
    kColSplitterBgHover,
    kColSplitterCount,
};
extern Color gColsSplitter[kColSplitterCount];

//--- VirtFill
enum {
    kColFillBg,
    kColFillCount,
};
extern Color gColsFill[kColFillCount];

//--- VirtLine
enum {
    kColLineFg,
    kColLineCount,
};
extern Color gColsLine[kColLineCount];

//--- VirtSlider
enum {
    kColSliderTrack,
    kColSliderFill,
    kColSliderThumb,
    kColSliderThumbHover,
    kColSliderCount,
};
extern Color gColsSlider[kColSliderCount];

//--- VirtRichText
enum {
    kColRichText,
    kColRichLink,
    // the color the text is painted on; the key-caps are derived from it
    kColRichBg,
    kColRichCount,
};
extern Color gColsRichText[kColRichCount];

//--- TabsCtrl / TabCtrl
enum {
    kColTabText,
    // the active tab and the strip behind the tabs
    kColTabBg,
    // the inactive tab; its hovered shade is derived from it
    kColTabInactiveBg,
    // an inactive tab's title and the + glyph
    kColTabInactiveText,
    kColTabCount,
};
extern Color gColsTab[kColTabCount];

//--- win32 WindowBase
// The per-instance overrides are HwndBase::textColor / bgColor (two plain
// fields, not an owned array); WindowBase::GetColor(idx) resolves them
// against these defaults
enum {
    kColWinText,
    kColWinBg,
    // the background of a WinSurface::Raised window (a floating surface)
    kColWinRaisedBg,
    // the background of a WinSurface::Main window (the main window's)
    kColWinMainBg,
    // the background of a WinSurface::Chrome window (the toolbar's)
    kColWinChromeBg,
    // the ControlRole colors (WinGui.h)
    kColWinMutedText,
    kColWinSelectedBg,
    kColWinRaisedSelectedBg,
    kColWinMainSelectedBg,
    kColWinComboText,
    kColWinComboBg,
    // the keyboard focus ring; kColorUnset draws it in the control's text color
    kColWinFocus,
    kColWinCount,
};
extern Color gColsWin[kColWinCount];

//--- role palettes: what a virtual control means on its window's surface, as
// the palette it paints from (its colorDefaults). Derived from the slots above
// by GuiDeriveRolePalettes(), so a control with a role follows every theme and
// holds no color of its own
// secondary text: a count, a default value
extern Color gColsTextMuted[kColTextCount];
// text for what can't be used now: a hint to an inactive field
extern Color gColsTextDisabled[kColTextCount];
// rich text whose links read as the text around them: a doc comment, key hints
extern Color gColsRichTextMuted[kColRichCount];
extern Color gColsRichTextRaised[kColRichCount];
extern Color gColsRichTextRaisedMuted[kColRichCount];
// a list on a WinSurface::Raised window
extern Color gColsListBoxRaised[kColListCount];

//--- win32 Edit
enum {
    // the 1px frame / underline a custom-bordered Edit draws. Same color as
    // every other border and divider
    kColEditBottomBorder,
    kColEditCount,
};
extern Color gColsEdit[kColEditCount];

//--- the controls on the chrome (ChromeCtrl.h): one palette per surface
// what a control sits on; None keeps its own look
enum class CtrlSurface : u8 {
    None,
    Chrome,
    Raised,
    Dialog,
};
// a push button's emphasis: a dialog's default action is filled in the text color
enum class CtrlButton : u8 {
    Secondary,
    Primary,
};

enum {
    kColCtrlText,
    kColCtrlTextDisabled,
    // around the control: it fills the rounded corners
    kColCtrlSurface,
    kColCtrlFill,
    // a drop-down's or button's fill under the mouse and while pressed
    kColCtrlHover,
    kColCtrlPressed,
    kColCtrlEdge,
    kColCtrlEdgeHover,
    kColCtrlEdgeDisabled,
    // the keyboard focus ring, also a check box's fill when on
    kColCtrlFocus,
    // a check mark or radio dot on that fill
    kColCtrlOnAccent,
    // a drop-down's open list: the current item and its text, the scroll thumb
    kColCtrlSel,
    kColCtrlSelText,
    kColCtrlThumb,
    kColCtrlCount,
};
extern Color gColsCtrlChrome[kColCtrlCount];
extern Color gColsCtrlRaised[kColCtrlCount];
extern Color gColsCtrlDialog[kColCtrlCount];

// true while the defaults are the ones the OS draws its own UI in. An app that
// pushes a palette of its own into them clears it, so the default
// WindowBase::OnThemeChange() doesn't overwrite the app's colors with the
// system's the next time the system palette changes
extern bool gGuiColorsFromSystem;

void GuiSetDefaultColorsFromSystem();
void GuiDeriveRolePalettes();
void GuiColorsInitIfNeeded();
