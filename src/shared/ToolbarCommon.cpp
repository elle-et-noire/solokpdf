/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

#include "base/Base.h"
#include "gui/Dpi.h"
#include "base/Crypto.h"
#include "base/File.h"
#include "base/UITask.h"
#include "gui/UIModels.h"
#include "Accelerators.h"
#include "Settings.h"
#include "AppSettings.h"
#include "DocController.h"
#include "EngineBase.h"
#include "base/GuessFileType.h"
#include "EngineAll.h"
#include "DisplayMode.h"
#include "DisplayModel.h"
#include "ProgressUpdateUI.h"
#include "TextSelection.h"
#include "TextSearch.h"
#include "SumatraPDF.h"
#include "MainWindow.h"
#include "Selection.h"
#include "AnnotPlacement.h"
#include "AIChatTypes.h"
#include "AIChatPanel.h"
#include "WindowTab.h"
#include "Tabs.h"
#include "Commands.h"
#include "CommandAvailability.h"
#include "Menu.h"
#include "SearchAndDDE.h"
#include "AnnotEditToolbar.h"
#include "AnnotFilterToolbar.h"
#include "PagePosition.h"
#include "FindBar.h"
#include "SumatraDialogs.h"
#include "Translations.h"
#include "SvgIcons.h"
#include "Theme.h"
#include "ReadAloud.h"
#include "Toolbar.h"
#include "ToolbarCommon.h"

static Vec<ToolbarButtonInfo> gLayoutButtons;

// the canvas, as the selected tab above it: one surface with the document
Color TbBgColor() {
    return ThemeChromeColor();
}

Color TbTextColor() {
    if (IsCurrentThemeDefault() && !ThemeColorizeControls()) {
        return SysControlTextColor();
    }
    return ThemeWindowTextColor();
}

// An icon at rest: SolokPDF mutes it, and hovered or toggled it takes the
// text color (ADR-029)
Color TbIconColor() {
#if defined(SOLOKPDF_PDFIUM)
    return ThemeMutedTextOn(TbBgColor());
#else
    return TbTextColor();
#endif
}

Color TbDisabledColor() {
    if (IsCurrentThemeDefault() && !ThemeColorizeControls()) {
        return SysDisabledTextColor();
    }
    return ThemeWindowTextDisabledColor();
}

Color TbHoverColor() {
    return ThemeHoverColorOn(TbBgColor());
}

// A ground a shade off the normal one, for telling two areas of a drop-down
// apart. Well short of the hover highlight, which is 20 units off: this is a
// cue, not something lit up.
Color TbSubtleBgColor() {
    return AccentColor(TbBgColor(), 8);
}

Color TbSelectedColor() {
    return ThemeSelectedColorOn(TbBgColor());
}

Color TbEdgeColor() {
    return ThemeEdgeColor();
}

bool HasToolbarButtonContent(const ToolbarButtonInfo& tbi) {
    return tbi.icon || tbi.isText || !str::IsEmptyOrWhiteSpace(tbi.svgIcon);
}

int TotalButtonsCount() {
    return len(gLayoutButtons);
}

int OriginalCommandId(int cmdId) {
    CustomCommand* cmd = FindCustomCommand(cmdId);
    return cmd ? cmd->origId : cmdId;
}

TempStr ToolbarTipTemp(int cmdId, Str tip, bool translate) {
    TempStr s = translate ? SharedCommandLabel(cmdId) : TempStr{};
    if (len(s) == 0) {
        s = translate ? trans::GetTranslation(tip) : TempStr(tip);
    }
    // some tips are menu strings: "Rotate &Left" shows as "Rotate Left" (#6469)
    s = ParseMenuAccelTextTemp(s).display;
    TempStr accelStr = AppendAccelKeyToMenuStringTemp({}, cmdId);
    if (accelStr) {
        Str accel = accelStr.len > 1 ? Str(accelStr.s + 1, accelStr.len - 1) : accelStr;
        s = str::JoinTemp(s, fmt(" (%s)", accel));
    }
    return s;
}

// toolbar mode for this window: Fullscreen.Toolbar in fullscreen, else Toolbar
int ToolbarModeForWindow(MainWindow* win) {
    if (win->IsFullScreen()) {
        return FullscreenToolbarModeFromPrefs();
    }
    return ToolbarModeFromPrefs();
}

// the find UI is now a floating Chrome-style bar (see FindBar.cpp). When the
// toolbar moves/resizes we keep the bar centered over the search icon.
void UpdateToolbarFindText(MainWindow* win) {
    FindBarReposition(win);
}

static TempStr ShortcutToolbarToolTipTemp(Shortcut* shortcut) {
    if (!str::IsEmptyOrWhiteSpace(shortcut->name)) {
        return shortcut->name;
    }
    CustomCommand* cmd = FindCustomCommand(shortcut->cmdId);
    if (cmd && cmd->name) {
        return cmd->name;
    }
    int origId = cmd ? cmd->origId : shortcut->cmdId;
    if (origId > 0 && origId < CmdLast) {
        Str desc = GetCommandDescription(origId);
        if (desc) {
            return desc;
        }
    }
    return shortcut->cmd;
}

static TempStr CustomCommandToolbarToolTipTemp(CustomCommand* cmd, Str fallback) {
    if (cmd && !str::IsEmptyOrWhiteSpace(cmd->name)) {
        return cmd->name;
    }
    if (!str::IsEmptyOrWhiteSpace(fallback)) {
        return fallback;
    }
    return StrL("External Viewer");
}

static void CollectCustomButtons(Vec<ToolbarButtonInfo>& buttons) {
    for (Shortcut* shortcut : *gSettings->shortcuts) {
        if (len(buttons) >= kMaxCustomButtons) {
            break;
        }
        if (shortcut->cmdId <= CmdNone || !FindCustomCommand(shortcut->cmdId)) {
            continue;
        }
        if (!str::IsEmptyOrWhiteSpace(shortcut->toolbarSvgIcon)) {
            ToolbarButtonInfo tbi;
            tbi.cmdId = shortcut->cmdId;
            tbi.svgIcon = shortcut->toolbarSvgIcon;
            tbi.toolTip = ShortcutToolbarToolTipTemp(shortcut);
            VecAppend(buttons, tbi);
            continue;
        }
        if (!str::IsEmptyOrWhiteSpace(shortcut->toolbarText)) {
            ToolbarButtonInfo tbi;
            tbi.cmdId = shortcut->cmdId;
            tbi.toolTip = shortcut->toolbarText;
            tbi.isText = true;
            VecAppend(buttons, tbi);
        }
    }

    // add toolbar buttons from custom commands with toolbar settings (e.g. ExternalViewers).
    // gFirstCustomCommand is a prepend-only list, so walking it directly yields
    // the commands in reverse creation order and the buttons would show up in
    // the reverse of the order the user listed them in (#5869)
    Vec<CustomCommand*> customCmds;
    for (auto* cc = gFirstCustomCommand; cc; cc = cc->next) {
        VecAppend(customCmds, cc);
    }
    VecReverse(customCmds);
    for (CustomCommand* cc : customCmds) {
        if (len(buttons) >= kMaxCustomButtons) {
            break;
        }
        Str svgIcon = GetCommandStringArg(cc, kCmdArgToolbarSvgIcon, {});
        Str tbText = GetCommandStringArg(cc, kCmdArgToolbarText, {});
        if (!str::IsEmptyOrWhiteSpace(svgIcon)) {
            ToolbarButtonInfo tbi;
            tbi.cmdId = cc->id;
            tbi.svgIcon = svgIcon;
            tbi.toolTip = CustomCommandToolbarToolTipTemp(cc, tbText);
            VecAppend(buttons, tbi);
            continue;
        }
        if (str::IsEmptyOrWhiteSpace(tbText)) {
            continue;
        }
        ToolbarButtonInfo tbi;
        tbi.cmdId = cc->id;
        tbi.toolTip = tbText;
        tbi.isText = true;
        VecAppend(buttons, tbi);
    }
}

// The widest row of the pyramid: the smallest w with 1+2+...+w >= n, so the
// rows w, w-1, ... w-k hold every item with only the last one part-full. 26
// items give 7, 6, 5, 4, 3 and a last row of 1.
int HoverPyramidTopRow(int n) {
    int w = 1;
    while (((w * (w + 1)) / 2) < n) {
        w++;
    }
    return w;
}

// What the zoom strip lists: the levels the zoom buttons step through, so a
// click on one of them is the same jump the buttons make in one go, plus the
// two fit modes where 100% is. GetDefaultZoomLevels() is ZoomLevels from the
// settings when it is set, otherwise the built-in list, and GetZoomStepCmdIds()
// has a command for each of them, in the same order.
void ZoomHoverLevels(Vec<ZoomHoverLevel>& out) {
    int n = 0;
    float* levels = GetDefaultZoomLevels(&n);
    Vec<int>* cmdIds = GetZoomStepCmdIds();
    if (!levels || !cmdIds || len(*cmdIds) != n) {
        return;
    }
    bool addedFits = false;
    for (int i = 0; i < n; i++) {
        if (!addedFits && levels[i] > 100) {
            // the fit modes go where their size puts them, i.e. right after
            // 100% in every list that has it
            VecAppend(out, ZoomHoverLevel{kZoomFitPage, CmdZoomFitPage});
            VecAppend(out, ZoomHoverLevel{kZoomFitWidth, CmdZoomFitWidth});
            addedFits = true;
        }
        VecAppend(out, ZoomHoverLevel{levels[i], (*cmdIds)[i]});
    }
    if (!addedFits) {
        VecAppend(out, ZoomHoverLevel{kZoomFitPage, CmdZoomFitPage});
        VecAppend(out, ZoomHoverLevel{kZoomFitWidth, CmdZoomFitWidth});
    }
}

// which of the levels the document is at, exact match only, -1 when it is at
// none of them (a zoom typed into Custom Zoom, or a fit mode not listed)
int ZoomHoverCurrentIdx(MainWindow* win, const Vec<ZoomHoverLevel>& levels) {
    DocController* ctrl = win ? win->ctrl : nullptr;
    if (!ctrl) {
        return -1;
    }
    float current = ctrl->GetZoomVirtual(false);
    // the same fuzz DisplayModel::GetNextZoomStep uses to match a level
    constexpr float kZoomFuzz = 0.01f;
    for (int i = 0; i < len(levels); i++) {
        float zl = levels[i].zoom;
        if (current + kZoomFuzz >= zl && current - kZoomFuzz <= zl) {
            return i;
        }
    }
    return -1;
}

ParsedColor* AnnotPresetColorSetting(int cmdId) {
    if (!gSettings) {
        return nullptr;
    }
    Annotations& a = gSettings->annotations;
    switch (cmdId) {
        // the highlighter makes highlight annotations
        case CmdAnnotationHighlightBrush:
        case CmdCreateAnnotHighlight:
            return &a.highlightColor;
        case CmdCreateAnnotUnderline:
            return &a.underlineColor;
        case CmdCreateAnnotSquiggly:
            return &a.squigglyColor;
        case CmdCreateAnnotStrikeOut:
            return &a.strikeOutColor;
        case CmdCreateAnnotText:
            return &a.textIconColor;
        case CmdCreateAnnotFreeText:
            // the text's color; the box behind it is FreeTextBackgroundColor
            return &a.freeTextColor;
        case CmdCreateAnnotLine:
            return &a.lineColor;
        case CmdCreateAnnotPolyLine:
            return &a.polyLineColor;
        case CmdCreateAnnotSquare:
            return &a.squareColor;
        case CmdCreateAnnotCircle:
            return &a.circleColor;
        case CmdCreateAnnotPolygon:
            return &a.polygonColor;
        case CmdCreateAnnotInk:
            return &a.inkColor;
        case CmdCreateAnnotStamp:
            return &a.stampColor;
        case CmdCreateAnnotCaret:
            return &a.caretColor;
        case CmdCreateAnnotFileAttachment:
            return &a.fileAttachmentColor;
    }
    return nullptr;
}

// What an annotation is made in when its setting is empty: MuPDF's defaults,
// which are also what Acrobat, PDF-XChange and Foxit use
Color AnnotDefaultColor(int cmdId) {
    switch (cmdId) {
        case CmdCreateAnnotText:
        case CmdCreateAnnotFileAttachment:
            return MkRgb(0xff, 0xff, 0);
        case CmdCreateAnnotFreeText:
            return MkRgb(0, 0, 0);
        case CmdCreateAnnotCaret:
            return MkRgb(0, 0, 0xff);
        case CmdCreateAnnotLine:
        case CmdCreateAnnotPolyLine:
        case CmdCreateAnnotSquare:
        case CmdCreateAnnotCircle:
        case CmdCreateAnnotPolygon:
        case CmdCreateAnnotStamp:
            return MkRgb(0xff, 0, 0);
        case CmdCreateAnnotInk:
            // 40% yellow, Annotations.InkColor's default
            return 0x6600ffff;
    }
    return kColorUnset;
}

// The colors a button offers. Ink has its own, translucent ones: they are
// exactly what it paints. cmdId 0 is not a button, and gets the presets
Str* AnnotPresetColorList(int cmdId) {
    if (!gSettings) {
        return nullptr;
    }
    Annotations& a = gSettings->annotations;
    return (cmdId == CmdCreateAnnotInk) ? &a.inkColors : &a.presetColors;
}

// the color the button's next annotation is made in
Color AnnotColorForCmd(int cmdId) {
    ParsedColor* setting = AnnotPresetColorSetting(cmdId);
    Color col = setting ? GetParsedColor(*setting, kColorUnset) : kColorUnset;
    return col != kColorUnset ? col : AnnotDefaultColor(cmdId);
}

void SetAnnotPresetColor(int cmdId, Color col) {
    ParsedColor* setting = AnnotPresetColorSetting(cmdId);
    if (!setting) {
        return;
    }
    SetColorText(*setting, SerializeColorTemp(col));
    ScheduleSaveSettings();
}

// A palette color's name for tooltips and screen readers ("Yellow"), by hue:
// the presets are picked to be told apart that way
TempStr AnnotColorNameTemp(Color col) {
    u8 r, g, b;
    UnpackColor(col, r, g, b);
    int mx = std::max({(int)r, (int)g, (int)b});
    int mn = std::min({(int)r, (int)g, (int)b});
    int chroma = mx - mn;
    if (chroma < 32) {
        if (mx < 64) {
            return str::DupTemp(Tr("Black"));
        }
        return str::DupTemp(mx > 200 ? Tr("White") : Tr("Gray"));
    }
    float h = 0;
    if (mx == r) {
        h = 60.f * ((float)(g - b) / (float)chroma);
    } else if (mx == g) {
        h = 60.f * (2.f + ((float)(b - r) / (float)chroma));
    } else {
        h = 60.f * (4.f + ((float)(r - g) / (float)chroma));
    }
    if (h < 0) {
        h += 360.f;
    }
    struct HueName {
        float below;
        Str name;
    };
    static const HueName names[] = {
        {15, TrN("Red")},   {45, TrN("Orange")}, {70, TrN("Yellow")},  {170, TrN("Green")},
        {190, TrN("Cyan")}, {260, TrN("Blue")},  {290, TrN("Purple")}, {345, TrN("Pink")},
    };
    for (const HueName& n : names) {
        if (h < n.below) {
            return str::DupTemp(trans::GetTranslation(n.name));
        }
    }
    return str::DupTemp(Tr("Red"));
}

// whether the button's annotation can be made out of the text selected right now
bool CanCreateAnnotFromSelection(MainWindow* win, int cmdId) {
    switch (cmdId) {
        case CmdCreateAnnotHighlight:
        case CmdCreateAnnotUnderline:
        case CmdCreateAnnotSquiggly:
        case CmdCreateAnnotStrikeOut:
            break;
        default:
            return false;
    }
    WindowTab* tab = win ? win->CurrentTab() : nullptr;
    if (!tab || !win->showSelection || !tab->selectionOnPage) {
        return false;
    }
    DisplayModel* dm = win->AsFixed();
    if (dm && dm->textSelection && dm->textSelection->result.len > 0) {
        return true;
    }
    return cmdId == CmdCreateAnnotHighlight && IsDrawnRectSelection(win);
}

// alpha 0 and 0xff both mean opaque, so a palette color matches an
// annotation's even when only one of the two spells the alpha out
bool SameColorAndAlpha(Color a, Color b) {
    u8 aa = GetAlpha(a);
    u8 ab = GetAlpha(b);
    if (aa == 0) {
        aa = 0xff;
    }
    if (ab == 0) {
        ab = 0xff;
    }
    return ((a & 0xffffff) == (b & 0xffffff)) && (aa == ab);
}

static ToolbarButtonInfo gToolbarButtons[] = {
    {gIconFileOpen, CmdOpenFile, TrN("Open")},
    {gIconPrint, CmdPrint, TrN("Print")},
    {nullptr, 0, {}},          // separator
    {nullptr, PageInfoId, {}}, // text box for page number + show current page / no of pages
    {gIconPagePrev, CmdGoToPrevPage, TrN("Previous Page")},
    {gIconPageNext, CmdGoToNextPage, TrN("Next Page")},
    {nullptr, 0, {}}, // separator
    {gIconNavigateBack, CmdNavigateBack, TrN("Back")},
    {gIconNavigateForward, CmdNavigateForward, TrN("Forward")},
    {nullptr, 0, {}}, // separator
    {gIconSpeak, CmdToggleReadAloud, TrN("Read Aloud")},
    {nullptr, 0, {}}, // separator
    {gIconLayoutContinuous, CmdZoomFitWidthAndContinuous, TrN("Fit Width and Show Pages Continuously")},
    {gIconLayoutSinglePage, CmdZoomFitPageAndSinglePage, TrN("Fit a Single Page")},
    {gIconRotateLeft, CmdRotateLeft, TrN("Rotate &Left")},
    {gIconRotateRight, CmdRotateRight, TrN("Rotate &Right")},
    {gIconZoomOut, CmdZoomOut, TrN("Zoom Out")},
    {gIconZoomIn, CmdZoomIn, TrN("Zoom In")},
    {nullptr, 0, {}}, // separator
    {gIconSearch, CmdFindFirst, TrN("Find")},
#if defined(SUMATRA_NG)
    {nullptr, 0, {}}, // separator
    {gIconEditAnnotations, CmdToggleEditPDF, TrN("Edit PDF")},
#endif
};

#if defined(SOLOKPDF_PDFIUM)
// SolokPDF's default, as Zotero's reader: a left, a centered and a right group
// (ADR-029). The annotation tools are the center group (ADR-031).
static ToolbarButtonInfo gSolokToolbarButtons[] = {
    {gIconSidebar, CmdToggleSidebar, TrN("Sidebar")},
    {nullptr, 0, {}},
    {gIconZoomOut, CmdZoomOut, TrN("Zoom Out")},
    {nullptr, ZoomFieldId, TrN("Zoom")},
    {gIconZoomIn, CmdZoomIn, TrN("Zoom In")},
    {gIconLayoutSinglePage, CmdZoomFitPage, TrN("Fit Page")},
    {gIconLayoutContinuous, CmdZoomFitWidth, TrN("Fit Width")},
    {nullptr, 0, {}},
    {gIconPageView, PageViewMenuId, TrN("Page View")},
    {gIconTrimMargins, CmdToggleTrimEmptyMargins, TrN("Trim Empty Margins")},
    {gIconSpeak, CmdToggleReadAloud, TrN("Read Aloud")},
    {nullptr, 0, {}},
    {gIconPagePrev, CmdGoToPrevPage, TrN("Previous Page")},
    {gIconPageNext, CmdGoToNextPage, TrN("Next Page")},
    {nullptr, PageInfoId, {}},
    {nullptr, 0, {}},
    {gIconNavigateBack, CmdNavigateBack, TrN("Previous Reading Position")},
    {gIconNavigateForward, CmdNavigateForward, TrN("Next Reading Position")},
    {nullptr, ToolbarGroupId, {}},
    {nullptr, ToolbarGroupId, {}},
    {gIconFileOpen, CmdOpenFile, TrN("Open")},
    {gIconPrint, CmdPrint, TrN("Print")},
    {gIconShowInFolder, CmdShowInFolder, TrN("Show in folder")},
    {gIconProperties, CmdProperties, TrN("Properties")},
    {nullptr, 0, {}},
    {gIconSearch, CmdFindFirst, TrN("Find")},
    {gIconCommandPalette, CmdCommandPalette, TrN("Command Palette")},
    {gIconAIChatPanel, CmdToggleAIChat, TrN("AI Chat")},
};
#endif

// built-in buttons that are only on the toolbar when ToolbarCustomLayout lists them
static ToolbarButtonInfo gOptionalToolbarButtons[] = {
#if defined(SOLOKPDF_PDFIUM)
    {gIconZoomToggle, CmdToggleZoom, TrN("Toggle Zoom")},
#endif
    {gIconChapterPrev, CmdGoToPrevChapter, TrN("Previous Chapter")},
    {gIconChapterNext, CmdGoToNextChapter, TrN("Next Chapter")},
};

bool gUsesDefaultToolbarLayout = false;

static Str BuiltInToolbarId(int cmd) {
    switch (cmd) {
        case 0:
            return StrL("|");
        case PageInfoId:
            return StrL("PageInfo");
        case ToolbarGroupId:
            return StrL("Spacer");
        case PageViewMenuId:
            return StrL("PageView");
        case ZoomFieldId:
            return StrL("ZoomField");
        default:
            return GetCommandName(cmd);
    }
}

// Runtime command IDs change on reload. Identify configured buttons by their
// definition, arguments and label, without copying argument text to the layout.
static TempStr CustomToolbarId(const ToolbarButtonInfo& button) {
    CustomCommand* cmd = FindCustomCommand(button.cmdId);
    str::Builder key;
    auto add = [&key](Str s) {
        key.Append(fmt("%d:", len(s)));
        key.Append(s);
    };
    add(GetCommandName(cmd->origId));
    add(cmd->definition);
    add(cmd->name);
    add(button.toolTip);
    add(button.svgIcon);
    for (CommandArg* arg = cmd->firstArg; arg; arg = arg->next) {
        if (arg->type == CommandArg::Type::String) {
            add(arg->name);
            add(arg->strVal);
        }
    }
    u8 digest[32];
    CalcSHA2Digest(ToStrTemp(key), digest);
    return str::JoinTemp(StrL("Custom/"), str::MemToHexTemp(Str((char*)digest, sizeof(digest))));
}

void CollectToolbarChoices(ToolbarChoices& choices) {
    auto add = [&choices](const ToolbarButtonInfo& button) {
        choices.ids.Append(BuiltInToolbarId(button.cmdId));
        VecAppend(choices.buttons, button);
    };
#if defined(SOLOKPDF_PDFIUM)
    auto& defaults = gSolokToolbarButtons;
#else
    auto& defaults = gToolbarButtons;
#endif
    for (const ToolbarButtonInfo& button : defaults) {
        add(button);
    }
    choices.defaultCount = len(choices.buttons);
    for (const ToolbarButtonInfo& button : gToolbarButtons) {
        if (choices.ids.Find(BuiltInToolbarId(button.cmdId)) < 0) {
            add(button);
        }
    }
    for (const ToolbarButtonInfo& button : gOptionalToolbarButtons) {
        add(button);
    }
    Vec<ToolbarButtonInfo> custom;
    CollectCustomButtons(custom);
    for (ToolbarButtonInfo button : custom) {
        TempStr base = CustomToolbarId(button);
        TempStr id = base;
        for (int n = 2; choices.ids.Find(id) >= 0; n++) {
            id = fmt("%s/%d", base, n);
        }
        button.isCustom = true;
        choices.ids.Append(id);
        VecAppend(choices.buttons, button);
    }
}

int FindToolbarChoice(const ToolbarChoices& choices, Str id) {
    if (str::EqI(id, StrL("Separator"))) {
        id = StrL("|");
    }
    int i = choices.ids.FindI(id);
    if (i >= 0) {
        return i;
    }
    int cmd = GetCommandIdByName(id);
    return cmd > CmdNone ? choices.ids.Find(BuiltInToolbarId(cmd)) : -1;
}

// Unknown tokens stay in the list for the editor. Legacy layouts append
// configured buttons as before. Explicit layouts place only listed buttons.
bool ReadToolbarLayout(Str value, const ToolbarChoices& choices, StrVec& ids) {
    TempStr normalized = str::ReplaceTemp(value, StrL(","), StrL(" "));
    normalized = str::ReplaceTemp(normalized, StrL(";"), StrL(" "));
    StrVec tokens;
    Split(&tokens, normalized, StrL(" "), true);
    bool explicitLayout = false;
    bool first = true;
    bool hasButton = false;
    for (Str id : tokens) {
        str::TrimWSInPlace(id, str::TrimOpt::Both);
        if (len(id) == 0) {
            continue;
        }
        if (first) {
            first = false;
            explicitLayout = str::EqI(id, kExplicitToolbarLayout);
            if (explicitLayout) {
                continue;
            }
        }
        hasButton |= FindToolbarChoice(choices, id) >= 0;
        ids.Append(id);
    }
    if (explicitLayout) {
        return false;
    }
    if (!hasButton) {
        for (int i = 0; i < choices.defaultCount; i++) {
            ids.InsertAt(i, choices.ids[i]);
        }
    }
    for (int i = choices.defaultCount; i < len(choices.buttons); i++) {
        if (choices.buttons[i].isCustom && ids.FindI(choices.ids[i]) < 0) {
            ids.Append(choices.ids[i]);
        }
    }
    return !hasButton;
}

void PopulateToolbarLayout() {
    ToolbarChoices choices;
    CollectToolbarChoices(choices);
    StrVec ids;
    gUsesDefaultToolbarLayout = ReadToolbarLayout(gSettings->toolbarCustomLayout, choices, ids);
    VecReset(gLayoutButtons);
    int builtInCount = 0;
    int customCount = 0;
    for (Str id : ids) {
        int i = FindToolbarChoice(choices, id);
        if (i < 0) {
            continue;
        }
        const ToolbarButtonInfo& button = choices.buttons[i];
        int& count = button.isCustom ? customCount : builtInCount;
        int limit = button.isCustom ? kMaxCustomButtons : kMaxLayoutButtons;
        if (count < limit) {
            VecAppend(gLayoutButtons, button);
            count++;
        }
    }
}

ToolbarButtonInfo& GetToolbarButtonInfoByIdx(int idx) {
    return gLayoutButtons[idx];
}

#if defined(SUMATRA_NG)
void TogglePdfAnnotationsToolbar(MainWindow* win) {
    if (!win) {
        return;
    }
    SetPdfAnnotationsToolbarEnabled(win, !win->pdfAnnotationsToolbarEnabled);
}

void EnablePdfAnnotationsToolbar(MainWindow* win) {
    SetPdfAnnotationsToolbarEnabled(win, true);
}
#endif

bool ShouldShowToolbar(MainWindow* win) {
    if (win->InPresentation() || win->isQuickLook) {
        return false;
    }
#if OS_WASM
    // the tab strip and its menu button replace the toolbar on Home
    if (win->IsCurrentTabAbout() && TabsAreVisible(win)) {
        return false;
    }
#endif
    int mode = ToolbarModeForWindow(win);
    return mode == kToolbarShow;
}

bool ShouldOverlayToolbar(MainWindow* win) {
    if (win->InPresentation() || win->isQuickLook) {
        return false;
    }
    if (ToolbarModeForWindow(win) != kToolbarOverlay) {
        return false;
    }
    // don't float the overlay toolbar over the home / about page (only the
    // pinned "show" mode shows a toolbar there)
    if (win->IsCurrentTabAbout()) {
        return false;
    }
    return true;
}

// the color a button makes annotations in is always one of the presets, so
// its drop-down can show it; one set some other way joins the list
void EnsureAnnotPresetColor(int cmdId, Color col) {
    Str* list = AnnotPresetColorList(cmdId);
    if (!list || col == kColorUnset) {
        return;
    }
    Vec<Color> colors;
    AnnotPresetColors(cmdId, colors);
    for (Color c : colors) {
        if (SameColorAndAlpha(c, col)) {
            return;
        }
    }
    VecAppend(colors, col);
    str::ReplaceWithCopy(list, SerializeColorList(colors));
    ScheduleSaveSettings();
}

ToolbarButtonInfo gPdfAnnotationButtons[] = {
    {gIconAnnotHighlightBrush, CmdAnnotationHighlightBrush, TrN("Highlighter: select text to highlight it")},
#if !defined(SOLOKPDF_PDFIUM)
    {gIconAnnotInk, CmdCreateAnnotInk, TrN("Ink")},
    {gIconAnnotHighlight, CmdCreateAnnotHighlight, TrN("Highlight Selection")},
    {gIconAnnotUnderline, CmdCreateAnnotUnderline, TrN("Underline")},
    {gIconAnnotSquiggly, CmdCreateAnnotSquiggly, TrN("Squiggly")},
    {gIconAnnotStrikeOut, CmdCreateAnnotStrikeOut, TrN("Strike Out")},
#endif
    {nullptr, 0, {}},
    {gIconAnnotText, CmdCreateAnnotText, TrN("Text")},
    {gIconAnnotFreeText, CmdCreateAnnotFreeText, TrN("Free Text")},
#if defined(SOLOKPDF_PDFIUM)
    {gIconAnnotInk, CmdCreateAnnotInk, TrN("Ink")},
    {nullptr, 0, {}},
    // drawn as a swatch of the color in use; the icon only marks it a button
    {gIconChevronDown, AnnotColorMenuId, TrN("Color")},
// no Undo and Redo: Ctrl+Z, Ctrl+Shift+Z and the palette have them (ADR-029)
#else
    {nullptr, 0, {}},
    {gIconAnnotLine, CmdCreateAnnotLine, TrN("Line")},
    {gIconAnnotPolyLine, CmdCreateAnnotPolyLine, TrN("Polyline")},
    {gIconAnnotSquare, CmdCreateAnnotSquare, TrN("Square")},
    {gIconAnnotCircle, CmdCreateAnnotCircle, TrN("Circle")},
    {gIconAnnotPolygon, CmdCreateAnnotPolygon, TrN("Polygon")},
    {nullptr, 0, {}},
    {gIconAnnotRedact, CmdCreateAnnotRedact, TrN("Redact")},
    {gIconApplyRedactions, CmdApplyRedactions, TrN("Apply Redactions")},
    {gIconAnnotStamp, CmdCreateAnnotStamp, TrN("Stamp")},
    {gIconAnnotCaret, CmdCreateAnnotCaret, TrN("Caret")},
    {gIconAnnotFileAttachment, CmdCreateAnnotFileAttachment, TrN("File Attachment")},
    {nullptr, 0, {}},
    {gIconUndo, CmdUndo, TrN("Undo")},
    {gIconRedo, CmdRedo, TrN("Redo")},
    {nullptr, 0, {}},
    {gIconFindAnnotation, CmdFindAnnotation, TrN("Find Annotation")},
#endif
    {nullptr, 0, {}},
    // the tooltip names the file, see ToolbarUpdateStateForWindow. Hovering it
    // opens a drop-down with the other two ways to end an editing session
    {gIconSave, CmdSaveAnnotations, TrN("Save changes to existing PDF")},
};

const int kPdfAnnotationButtonsCount = dimofi(gPdfAnnotationButtons);

// some commands are only avialble in certain contexts
// we remove toolbar buttons for un-availalbe commands
bool IsCmdAvailable(MainWindow* win, int cmdId, AppCommandCtx* ctx) {
    switch (cmdId) {
        case CmdZoomFitWidthAndContinuous:
        case CmdZoomFitPageAndSinglePage:
        case CmdRotateLeft:
        case CmdRotateRight:
            return !IsBrowserDocController(win->ctrl);
        case CmdFindFirst:
            // CHM has its own find bar even though NeedsFindUI() is false for
            // it; show the Search button so it's reachable
            return NeedsFindUI(win) || IsBrowserDocController(win->ctrl);
        case CmdFindNext:
        case CmdFindPrev:
        case CmdFindToggleMatchCase:
        case CmdFindToggleMatchWholeWord:
            return NeedsFindUI(win);
        case CmdToggleReadAloud:
            // opt-in: the button and its drop-down only show if asked for
            return TtsIsAvailable() && gSettings->toolbarShowReadAloud;
        case PageViewMenuId:
            return !IsBrowserDocController(win->ctrl);
        case ZoomFieldId:
        case PageInfoId:
        case ToolbarGroupId:
            return true;
    }
    // Toolbar buttons stay visible (but disabled) when no document is open, so
    // decide visibility as if a document were loaded; otherwise the no-document
    // gate in GetCommandVisibility would remove them.
    bool savedLoaded = ctx->isDocLoaded;
    ctx->isDocLoaded = true;
    bool remove, disable;
    GetCommandIdState(ctx, cmdId, &remove, &disable);
    ctx->isDocLoaded = savedLoaded;
    return !remove;
}

bool IsCmdEnabled(MainWindow* win, int cmdId, AppCommandCtx* ctx) {
    switch (cmdId) {
        case CmdNextTab:
        case CmdPrevTab:
        case CmdNextTabSmart:
        case CmdPrevTabSmart:
            return SettingsUseTabs();
        case PageInfoId:
        case ToolbarGroupId:
            return true;
        case ZoomFieldId:
            return win->IsDocLoaded();
        case PageViewMenuId:
            return win->IsDocLoaded() && !IsBrowserDocController(win->ctrl);
    }

    bool remove, disable;
    GetCommandIdState(ctx, cmdId, &remove, &disable);
    if (remove || disable) {
        return false;
    }
    switch (cmdId) {
        case CmdOpenFile:
        case CmdOpenFileNoHistory:
            if (!CanAccessDisk()) {
                return false;
            }
            break;
        case CmdPrint:
            if (!HasPermission(Perm::PrinterAccess)) {
                return false;
            }
            break;
    }

    // if no file is open, only enable buttons for commands that don't require a document
    // (custom toolbar buttons use a custom command id, the original command decides)
    // https://github.com/sumatrapdfreader/sumatrapdf/issues/5657
    if (!win->IsDocLoaded()) {
        return CmdWorksWithoutDocument(OriginalCommandId(cmdId));
    }

    switch (cmdId) {
        case CmdOpenFile:
        case CmdOpenFileNoHistory:
            // opening different files isn't allowed in plugin mode
            return !gPluginMode;

#ifndef DISABLE_DOCUMENT_RESTRICTIONS
        case CmdPrint:
            return !win->AsFixed() || win->AsFixed()->GetEngine()->AllowsPrinting();
#endif

        case CmdFindFirst:
            return NeedsFindUI(win) || IsBrowserDocController(win->ctrl);

        case CmdFindNext:
        case CmdFindPrev: {
            // Need non-empty find text (findEdit is the active bar or floating window edit).
            if (FindEditTextLen(win) == 0) {
                return false;
            }
            // When we already know there are zero matches, disable next/prev.
            // Unknown count (scan pending / not started) still allows searching.
            if (win->ctrl && win->ctrl->CanFindInPage()) {
                return win->browserFindTotal != 0;
            }
            if (win->findCountValid && len(win->findCountPositions) == 0) {
                return false;
            }
            return true;
        }

        case CmdGoToNextPage:
            return win->ctrl->CurrentPageNo() < win->ctrl->PageCount();
        case CmdGoToPrevPage:
            return win->ctrl->CurrentPageNo() > 1;

        case CmdNavigateBack:
#if !defined(SUMATRA_NG)
            if (CanReturnFromChat(win)) return true;
#endif
            return win->ctrl->CanNavigate(-1);
        case CmdNavigateForward:
            return win->ctrl->CanNavigate(1);

        default:
            return true;
    }
}

void AnnotColorsPicked(AnnotColorsTarget* target, ChangeColorsArgs* args) {
    Str* list = AnnotPresetColorList(target->cmdId);
    if (args->colorsChanged && list) {
        str::ReplaceWithCopy(list, SerializeColorList(args->colors));
        ScheduleSaveSettings();
    }
    if (args->didSelect && args->color != kColorUnset) {
        if (target->onPick.IsValid()) {
            target->onPick.Call(args->color);
        } else {
            SetAnnotPresetColor(target->cmdId, args->color);
        }
    }
    delete target;
}
