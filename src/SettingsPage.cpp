/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

#include "base/Base.h"
#include "base/SettingsUtil.h"
#include "gui/PlatformFont.h"

#include "Settings.h"
#include "AppSettings.h"
#include "AppTools.h"
#include "DisplayMode.h"
#include "gui/UIModels.h"
#include "EngineBase.h"
#include "base/GuessFileType.h"
#include "EngineAll.h"
#include "FileHistory.h"
#include "FileThumbnails.h"
#include "Theme.h"
#include "SumatraPDF.h"
#include "Translations.h"
#include "FilterUtil.h"
#include "UpdateCheck.h"
#include "AdvancedSettingsDialogCommon.h"
#include "Commands.h"
#include "CommandAvailability.h"
#include "Accelerators.h"
#include "Hotkeys.h"
#include "SettingsPage.h"

//--- categories

// The commonly used settings, in order, with their own labels
static const char* kCommonNames[] = {
#ifdef SOLOKPDF_PDFIUM
    "Theme",
#endif
    "DefaultDisplayMode",
    "DefaultZoom",
    "ShowToc",
    "UseTabs",
    "RememberOpenedFiles",
    "RestoreSession",
    "RememberStatePerDocument",
};

static const char* kMoreNames[] = {
#ifdef SOLOKPDF_PDFIUM
    "VimKeys",
    "FilePicker",
#endif
    "CheckForUpdates",
    "EnableTeXEnhancements",
    "InverseSearchCmdLine",
};

struct CatEntry {
    int cat;
    const char* name;
};

// Where each setting is listed, in the order shown. A name ending in '.' takes
// every setting of that struct; whatever no entry names goes to Advanced.
static const CatEntry kCatEntries[] = {
    {kCatAppearance, "Theme"},
    {kCatAppearance, "UIFontName"},
    {kCatAppearance, "UIFontSize"},
    {kCatAppearance, "DocumentColorsFollowTheme"},
    {kCatAppearance, "ShowCaption"},
    {kCatAppearance, "FullPathInTitle"},
    {kCatAppearance, "Scrollbars"},
    {kCatAppearance, "ScrollbarInSinglePage"},
    {kCatAppearance, "ShowLinks"},
    {kCatAppearance, "HighlightFormFields"},
    {kCatAppearance, "TreeFontName"},
    {kCatAppearance, "TreeFontSize"},
    {kCatAppearance, "ShowDocumentFocusIndicator"},
    {kCatAppearance, "HelpTheme"},
    {kCatAppearance, "DisableAntiAlias"},
    {kCatAppearance, "EngineeringDrawingEnhance"},
    {kCatAppearance, "CustomScreenDPI"},
    {kCatAppearance, "Themes"},

    {kCatWindow, "UseTabs"},
    {kCatWindow, "ShowMenubar"},
    {kCatWindow, "ShowMenubarWithTabs"},
    {kCatWindow, "TabWidth"},
    {kCatWindow, "TabsEqualWidth"},
    {kCatWindow, "UsePdfTitleInTabs"},
    {kCatWindow, "ShowPageNumberInTabs"},
    {kCatWindow, "ReuseInstance"},
    {kCatWindow, "PreventSleepInFullscreen"},
    {kCatWindow, "WindowState"},
    {kCatWindow, "Fullscreen."},

    {kCatToolbar, "Toolbar"},
    {kCatToolbar, "ToolbarPosition"},
    {kCatToolbar, "ToolbarSize"},
    {kCatToolbar, "ToolbarShowReadAloud"},
    {kCatToolbar, "ToolbarCustomLayout"},
    {kCatToolbar, "PageInfoLocation"},
    {kCatToolbar, "SearchUIFloating"},
    {kCatToolbar, "SelectionToolbar"},
    {kCatToolbar, "SelectionToolbarLayout"},
    {kCatToolbar, "ShowToc"},
    {kCatToolbar, "AlwaysShowSidebar"},
    {kCatToolbar, "ShowThumbnailsIfNoToc"},
    {kCatToolbar, "SidebarOnRight"},
    {kCatToolbar, "SidebarAutoHide"},
    {kCatToolbar, "SidebarWindowSize"},
    {kCatToolbar, "ShowTocPageNumbers"},
    {kCatToolbar, "TocWrapText"},
    {kCatToolbar, "CompactReaderLists"},
    {kCatToolbar, "CompactAnnotationCards"},
    {kCatToolbar, "TocHighlightAllMatches"},
    {kCatToolbar, "AutoGenerateTOC"},
    {kCatToolbar, "SortFavoritesByName"},
    {kCatToolbar, "FavoritesManualOrder"},

    {kCatReading, "DefaultDisplayMode"},
    {kCatReading, "DefaultZoom"},
    {kCatReading, "SmoothScroll"},
    {kCatReading, "MouseWheelTurnsPage"},
    {kCatReading, "InvertMouseWheel"},
    {kCatReading, "ScrollLineAmount"},
    {kCatReading, "ScrollEdgeTurnsPage"},
    {kCatReading, "ClickEdgeToTurnPage"},
    {kCatReading, "FullScreenClickTurnsPage"},
    {kCatReading, "RememberViewOffsetOnPageTurn"},
    {kCatReading, "ZoomIncrement"},
    {kCatReading, "ZoomLevels"},
    {kCatReading, "FitWidthPercent"},
    {kCatReading, "FastScrollOverScrollbar"},
    {kCatReading, "PaddingAfterLastPage"},
    {kCatReading, "ContinuousScrollFollowsRotation"},
    {kCatReading, "DisableLinks"},
    {kCatReading, "DisableAutoLinks"},
    {kCatReading, "DisableLeftDragPan"},
    {kCatReading, "IgnoreDestinationZoom"},
    {kCatReading, "HighlightLinkDestination"},
    {kCatReading, "CitationHoverDelay"},
    {kCatReading, "ShowAnnotationAuthorInTooltip"},
    {kCatReading, "ShowFileNavigateHint"},
    {kCatReading, "ReadAloudVoiceId"},
    {kCatReading, "ReadAloudSpeed"},
    {kCatReading, "ReadingAutoScrollSpeed"},
    {kCatReading, "ReadingAutoScrollMinutes"},
    {kCatReading, "ReadingBar."},

    {kCatKeyboard, "VimKeys"},
    {kCatKeyboard, "Shortcuts"},
    {kCatKeyboard, "EscToExit"},
    {kCatKeyboard, "KeyScrollLineAmount"},
    {kCatKeyboard, "TabsMru"},
    {kCatKeyboard, "CtrlTabSimple"},

    {kCatFiles, "RememberOpenedFiles"},
    {kCatFiles, "RestoreSession"},
    {kCatFiles, "RememberStatePerDocument"},
    {kCatFiles, "ReloadModifiedDocuments"},
    {kCatFiles, "FilePicker"},
    {kCatFiles, "CheckForUpdates"},
    {kCatFiles, "ShowStartPage"},
    {kCatFiles, "HomePageViewMode"},
    {kCatFiles, "HomePageSortByFrequentlyRead"},
    {kCatFiles, "ShowHomePageReadingProgress"},
    {kCatFiles, "ShowTips"},
    {kCatFiles, "ThumbnailsType"},
    {kCatFiles, "ShowChaptersInEbooks"},
    {kCatFiles, "KeepMissingSessionTabs"},
    {kCatFiles, "LazyLoading"},
    {kCatFiles, "DownloadDirectory"},
    {kCatFiles, "TemporaryFileShowNotification"},
    {kCatFiles, "TemporaryFileDestDir"},
    {kCatFiles, "TemporaryFileAutoMove"},
    {kCatFiles, "ExplorerQuickLook"},
    {kCatFiles, "NoCaj2pdfConverterDownload"},
    {kCatFiles, "DefaultPasswords"},
    {kCatFiles, "SaveMemory"},

    {kCatDocTypes, "FixedPageUI."},
    {kCatDocTypes, "EBookUI."},
    {kCatDocTypes, "ComicBookUI."},
    {kCatDocTypes, "ImageUI."},
    {kCatDocTypes, "ChmUI."},
    {kCatDocTypes, "MarkdownUI."},
    {kCatDocTypes, "HtmlUI."},

    {kCatAnnotations, "TextSnippets"},
    {kCatAnnotations, "Annotations."},

    {kCatPrinting, "PrinterUI"},
    {kCatPrinting, "PrinterDefaults."},

    {kCatLatex, "EnableTeXEnhancements"},
    {kCatLatex, "InverseSearchCmdLine"},
    {kCatLatex, "ForwardSearch."},

    {kCatAIChat, "AIChat."},
    {kCatAIChat, "ClaudeCode."},
    {kCatAIChat, "CodexBuild."},
    {kCatAIChat, "GrokBuild."},
    {kCatAIChat, "AntiGravity."},
    {kCatAIChat, "CustomAI."},

    {kCatAdvanced, "DisableJavaScript"},
    {kCatAdvanced, "AllowExternalImages"},
    {kCatAdvanced, "ShowSignatureStatus"},
    {kCatAdvanced, "OfdTrustedCertificates"},
    {kCatAdvanced, "ExternalViewers"},
    {kCatAdvanced, "SelectionHandlers"},
};

// arrays only the settings file edits that are app state, not settings
static const char* kHiddenArrays[] = {"FileStates", "SessionData", "TabGroups", "ReopenOnce", "ZoomLevelsCmdIds"};

Str SettingCategoryName(int cat) {
    switch (cat) {
        case kCatCommon:
            return Tr("Commonly used");
        case kCatAppearance:
            return Tr("Appearance");
        case kCatWindow:
            return Tr("Windows and tabs");
        case kCatToolbar:
            return Tr("Toolbar and sidebar");
        case kCatReading:
            return Tr("Reading and navigation");
        case kCatKeyboard:
            return Tr("Keyboard");
        case kCatHotkeys:
            return Tr("Hotkeys");
        case kCatFiles:
            return Tr("Files and history");
        case kCatDocTypes:
            return Tr("Document types");
        case kCatAnnotations:
            return Tr("Annotations");
        case kCatPrinting:
            return Tr("Printing");
        case kCatLatex:
            return Tr("LaTeX");
        case kCatAIChat:
            return Tr("AI chat");
        default:
            return Tr("Advanced");
    }
}

static bool EntryMatches(const CatEntry& e, Str name) {
    Str entry(e.name);
    if (str::EndsWith(entry, StrL("."))) {
        return str::StartsWith(name, entry);
    }
    return str::Eq(name, entry);
}

int SettingCategoryOf(Str name) {
    for (const CatEntry& e : kCatEntries) {
        if (EntryMatches(e, name)) {
            return e.cat;
        }
    }
    return kCatAdvanced;
}

int CommonSettingCount() {
    return dimofi(kCommonNames) + dimofi(kMoreNames);
}

Str CommonSettingName(int i) {
    return Str(i < dimofi(kCommonNames) ? kCommonNames[i] : kMoreNames[i - dimofi(kCommonNames)]);
}

//--- labels

static Str CommonLabel(Str name) {
    if (str::Eq(name, StrL("DefaultDisplayMode"))) return Tr("Default &Layout:");
    if (str::Eq(name, StrL("DefaultZoom"))) return Tr("Default &Zoom:");
    if (str::Eq(name, StrL("ShowToc"))) return Tr("Show the outline &sidebar when available");
    if (str::Eq(name, StrL("RememberStatePerDocument"))) return Tr("&Remember these settings for each document");
    if (str::Eq(name, StrL("UseTabs"))) return Tr("Use &tabs");
    if (str::Eq(name, StrL("CheckForUpdates"))) return Tr("Automatically check for &updates");
    if (str::Eq(name, StrL("RememberOpenedFiles"))) return Tr("Remember &opened files");
    if (str::Eq(name, StrL("RestoreSession"))) return Tr("Reopen last &documents at startup");
    if (str::Eq(name, StrL("InverseSearchCmdLine"))) return Tr("Set inverse search command line");
    if (str::Eq(name, StrL("EnableTeXEnhancements"))) return Tr("Enable TeX enhancements");
#ifdef SOLOKPDF_PDFIUM
    if (str::Eq(name, StrL("Theme"))) return Tr("Theme");
    if (str::Eq(name, StrL("FilePicker"))) return Tr("File picker");
    if (str::Eq(name, StrL("VimKeys"))) return Tr("Vim-style keyboard shortcuts");
#endif
    return {};
}

// words of a setting name kept upper case, or spelled out
static Str WordOverride(Str w) {
    static const char* kWords[] = {
        "toc",   "TOC", "ui",    "UI",  "dpi",    "DPI",  "css",    "CSS",        "url",       "URL",        "id",
        "ID",    "pdf", "PDF",   "chm", "CHM",    "html", "HTML",   "mru",        "MRU",       "cbx",        "CBX",
        "ofd",   "OFD", "ai",    "AI",  "api",    "API",  "tex",    "TeX",        "bg",        "background", "col",
        "color", "dx",  "width", "dy",  "height", "sys",  "system", "javascript", "JavaScript"};
    for (int i = 0; i + 1 < dimofi(kWords); i += 2) {
        if (str::EqI(w, Str(kWords[i]))) {
            return Str(kWords[i + 1]);
        }
    }
    return {};
}

static bool IsUpper(char c) {
    return c >= 'A' && c <= 'Z';
}

static bool IsLower(char c) {
    return (c >= 'a' && c <= 'z') || str::IsDigit(c);
}

// "ShowTocPageNumbers" => "Show TOC page numbers"
static TempStr HumanizeTemp(Str name) {
    TempStr s = str::ReplaceTemp(name, StrL("TeX"), StrL("Tex"));
    s = str::ReplaceTemp(s, StrL("JavaScript"), StrL("Javascript"));
    str::Builder out;
    int n = len(s);
    int start = 0;
    auto flush = [&](int end) {
        if (end <= start) {
            return;
        }
        Str w(s.s + start, end - start);
        Str over = WordOverride(w);
        if (len(out) > 0) {
            out.AppendChar(' ');
        }
        if (over) {
            out.Append(over);
        } else if (len(w) > 1 && IsUpper(w.s[1])) {
            out.Append(w); // an acronym
        } else {
            for (int i = 0; i < len(w); i++) {
                char c = w.s[i];
                out.AppendChar(i == 0 && len(out) > 0 && IsUpper(c) ? (char)(c - 'A' + 'a') : c);
            }
        }
        start = end;
    };
    for (int i = 1; i < n; i++) {
        char prev = s.s[i - 1];
        char c = s.s[i];
        bool next = i + 1 < n && IsLower(s.s[i + 1]) && !str::IsDigit(s.s[i + 1]);
        if (IsUpper(c) && (IsLower(prev) || (IsUpper(prev) && next))) {
            flush(i);
        }
    }
    flush(n);
    TempStr res = ToStrTemp(out);
    if (len(res) > 0 && res.s[0] >= 'a' && res.s[0] <= 'z') {
        res.s[0] = (char)(res.s[0] - 'a' + 'A');
    }
    return res;
}

// the label of a setting row: the common label there, the leaf name in words elsewhere
TempStr SettingLabelTemp(Str name, int category) {
    if (category == kCatCommon) {
        TempStr label = str::ReplaceTemp(CommonLabel(name), StrL("&"), StrL(""));
        if (str::EndsWith(label, StrL(":"))) {
            label.len--;
        }
        if (len(label) > 0) {
            return label;
        }
    }
    return HumanizeTemp(SettingLeafName(name));
}

// the description under a setting's name, written for this screen in cmd/gen-settings.ts
Str SettingDescription(SettingItem* item) {
    return item->comment;
}

static bool IsListed(const char** names, Str name) {
    for (int i = 0; names[i]; i++) {
        if (str::Eq(name, Str(names[i]))) {
            return true;
        }
    }
    return false;
}

// after a restart or for documents opened later: cmd/gen-settings.ts .restart() / .reopen()
SettingNote SettingNoteFor(SettingItem* item) {
    if (IsListed(gSettingsNeedingRestart, item->name)) {
        return SettingNote::Restart;
    }
    if (IsListed(gSettingsNeedingReopen, item->name)) {
        return SettingNote::Reopen;
    }
    return SettingNote::None;
}

// the heading of the settings of one struct
TempStr SettingGroupTemp(Str group) {
    static const char* kGroups[] = {
        "FixedPageUI",
        "PDF and other fixed-page documents",
        "FixedPageUI.PageGrid",
        "Page grid",
        "EBookUI",
        "Ebooks",
        "ComicBookUI",
        "Comic books",
        "ImageUI",
        "Images",
        "ChmUI",
        "CHM help files",
        "MarkdownUI",
        "Markdown",
        "HtmlUI",
        "HTML",
        "Annotations",
        "Defaults for new annotations",
        "PrinterDefaults",
        "Print dialog defaults",
        "ForwardSearch",
        "Forward search",
        "ReadingBar",
        "Reading bar",
        "Fullscreen",
        "Fullscreen",
        "AIChat",
        "Chat panel",
        "ClaudeCode",
        "Claude Code",
        "CodexBuild",
        "OpenAI Codex",
        "GrokBuild",
        "Grok Build",
        "AntiGravity",
        "Antigravity",
        "CustomAI",
        "Custom provider",
    };
    for (int i = 0; i + 1 < dimofi(kGroups); i += 2) {
        if (str::Eq(group, Str(kGroups[i]))) {
            return str::DupTemp(Tr(Str(kGroups[i + 1])));
        }
    }
    return HumanizeTemp(SettingLeafName(group));
}

//--- values

static bool IsExternalType(SettingType t) {
    switch (t) {
        case SettingType::Array:
        case SettingType::StringArray:
        case SettingType::FloatArray:
        case SettingType::IntArray:
        case SettingType::ColorArray:
            return true;
        default:
            return false;
    }
}

// the font settings: a list of the installed fonts, typed text filtering it
static const char* kFontSettings[] = {"UIFontName",       "TreeFontName",   "AIChat.FontName",
                                      "EBookUI.FontName", "ChmUI.FontName", nullptr};

bool SettingAllowsFontList(SettingItem* item) {
    return str::Eq(item->name, StrL("UIFontName")) || str::Eq(item->name, StrL("TreeFontName")) ||
           str::Eq(item->name, StrL("AIChat.FontName"));
}

// what Default stores: TreeFontName says automatic, the others are empty
static Str FontDefaultValue(SettingItem* item) {
    return str::Eq(item->name, StrL("TreeFontName")) ? StrL("automatic") : Str();
}

static bool IsFontDefault(Str value) {
    return len(value) == 0 || str::EqI(value, StrL("automatic"));
}

SettingChoices SettingChoicesFor(SettingItem* item) {
    Str name = item->name;
    if (IsListed(kFontSettings, name)) return SettingChoices::Font;
    if (str::Eq(name, StrL("DefaultDisplayMode"))) return SettingChoices::Layout;
    if (str::Eq(name, StrL("DefaultZoom"))) return SettingChoices::Zoom;
    if (str::Eq(name, StrL("InverseSearchCmdLine"))) return SettingChoices::Inverse;
#ifdef SOLOKPDF_PDFIUM
    if (str::Eq(name, StrL("Theme"))) return SettingChoices::Theme;
#endif
    return item->enumValues ? SettingChoices::Enum : SettingChoices::None;
}

SettingCtrl SettingCtrlFor(SettingItem* item) {
#ifdef SOLOKPDF_PDFIUM
    if (str::Eq(item->name, StrL("ToolbarCustomLayout"))) {
        return SettingCtrl::ToolbarLayout;
    }
    if (str::Eq(item->name, StrL("Themes"))) {
        return SettingCtrl::ThemeEditor;
    }
#endif
    if (IsExternalType(item->type)) {
        return SettingCtrl::External;
    }
    if (item->type == SettingType::Bool) {
        return SettingCtrl::Switch;
    }
    switch (SettingChoicesFor(item)) {
        case SettingChoices::Zoom:
        case SettingChoices::Inverse:
        case SettingChoices::Font:
            return SettingCtrl::EditableChoice;
        case SettingChoices::None:
            break;
        default:
            return SettingCtrl::Choice;
    }
    return item->type == SettingType::Color ? SettingCtrl::Color : SettingCtrl::Text;
}

Str SettingActionLabel(SettingCtrl ctrl) {
    switch (ctrl) {
        case SettingCtrl::External:
            return Tr("Edit in settings file");
        case SettingCtrl::ToolbarLayout:
            return Tr("Edit Buttons...");
        case SettingCtrl::ThemeEditor:
            return Tr("Edit Themes...");
        default:
            return {};
    }
}

static Str LayoutLabel(int i) {
    Str labels[] = {
        Tr("Automatic"),         Tr("Single Page"),          Tr("Facing"),     Tr("Book View"), Tr("Continuous"),
        Tr("Continuous Facing"), Tr("Continuous Book View"), Tr("Page Aspect")};
    return labels[i];
}

constexpr int kLayoutCount = 8;

static Str LayoutValue(int i) {
    return i == kLayoutCount - 1 ? StrL("page aspect") : DisplayModeToString((DisplayMode)i);
}

static Str ChoiceLabel([[maybe_unused]] Str name, Str value) {
#ifdef SOLOKPDF_PDFIUM
    if (str::Eq(name, StrL("Theme")) && str::EqI(value, StrL("System"))) return Tr("Follow Windows");
    if (str::Eq(name, StrL("FilePicker"))) {
        return str::EqI(value, StrL("sumatrapdf")) ? Tr("Built-in file picker") : Tr("Windows file picker");
    }
#endif
    return value;
}

// what a row's control shows for the current value
TempStr SettingValueLabelTemp(SettingItem* item, Str detected) {
    SettingChoices kind = SettingChoicesFor(item);
    if (kind == SettingChoices::Layout) {
        for (int i = 0; i < kLayoutCount; i++) {
            if (str::EqI(item->strVal, LayoutValue(i))) return str::DupTemp(LayoutLabel(i));
        }
    }
    if (kind == SettingChoices::Zoom) {
        return ZoomLevelStrExact(ZoomFromString(item->strVal, kZoomActualSize));
    }
    if (kind == SettingChoices::Inverse && len(item->strVal) == 0) {
        return str::DupTemp(detected);
    }
    if (kind == SettingChoices::Enum && len(item->strVal) == 0 && !str::Eq(item->name, StrL("FilePicker"))) {
        return str::DupTemp(Tr("Default"));
    }
    if (kind == SettingChoices::Font && IsFontDefault(item->strVal)) {
        return str::DupTemp(Tr("Default"));
    }
    if (item->type == SettingType::String) {
        return str::DupTemp(ChoiceLabel(item->name, item->strVal));
    }
    return FormatSettingValueTemp(item);
}

// "3 entries" for a value only the settings file edits
TempStr SettingSummaryTemp(SettingItem* item) {
    auto* v = *(VecNonTemplated**)SettingFieldPtr(item->fieldOffset);
    int n = v ? v->len : 0;
    if (n == 0) {
        return str::DupTemp(Tr("None"));
    }
    if (n == 1) {
        return str::DupTemp(Tr("1 entry"));
    }
    return fmt(Tr("%d entries").s, n);
}

static SettingItem* FindItem(const Vec<SettingItem*>& items, Str name) {
    for (SettingItem* item : items) {
        if (str::Eq(item->name, name)) return item;
    }
    return nullptr;
}

// the per-document state and the session need the history
bool SettingEnabled(SettingItem* item, const Vec<SettingItem*>& items) {
    if (IsExternalType(item->type)) {
        return true;
    }
    Str name = item->name;
    if (str::Eq(name, StrL("CheckForUpdates"))) {
        return kUpdateCheckEnabled && HasPermission(Perm::InternetAccess);
    }
    if (!str::Eq(name, StrL("RememberStatePerDocument")) && !str::Eq(name, StrL("RestoreSession"))) {
        return true;
    }
    SettingItem* history = FindItem(items, StrL("RememberOpenedFiles"));
    return !history || history->boolVal;
}

// the inverse search command matters only with the TeX enhancements on
static bool SettingVisible(SettingItem* item, const Vec<SettingItem*>& items) {
    if (!str::Eq(item->name, StrL("InverseSearchCmdLine"))) {
        return true;
    }
    SettingItem* tex = FindItem(items, StrL("EnableTeXEnhancements"));
    bool texEnabled = tex ? tex->boolVal : gSettings->enableTeXEnhancements;
    return texEnabled && CanAccessDisk();
}

//--- the items

// the arrays and other values the settings file edits, shown with a summary
static void CollectExternalIn(Vec<SettingItem*>& items, const StructInfo* info, int baseOffset, Str prefix) {
    const char* fieldName = info->fieldNames;
    const char* fieldComment = info->fieldComments;
    for (u16 i = 0; i < info->fieldCount; i++) {
        const FieldInfo& field = info->fields[i];
        Str fname(fieldName);
        fieldName += len(fname) + 1;
        Str comment;
        if (fieldComment) {
            comment = Str(fieldComment);
            fieldComment += len(comment) + 1;
        }
        if (field.internal || field.secret || field.offset == (size_t)-1) {
            continue;
        }
        int offset = baseOffset + (int)field.offset;
        TempStr path = len(prefix) > 0 ? fmt("%s.%s", prefix, fname) : str::DupTemp(fname);
        if (field.type == SettingType::Struct) {
            CollectExternalIn(items, (const StructInfo*)field.value, offset, path);
            continue;
        }
        if (!IsExternalType(field.type)) {
            continue;
        }
        bool hidden = false;
        for (const char* h : kHiddenArrays) {
            hidden |= str::Eq(path, Str(h));
        }
        if (hidden) {
            continue;
        }
        auto* item = new SettingItem();
        item->name = str::Dup(path);
        item->comment = str::Dup(comment);
        item->type = field.type;
        item->fieldOffset = offset;
        VecAppend(items, item);
    }
}

void CollectPageItems(Vec<SettingItem*>& items, Vec<SettingSection*>& sections) {
    CollectSettings(items, sections);
    if (kUpdateCheckEnabled) {
        auto* updates = new SettingItem();
        updates->name = str::Dup(StrL("CheckForUpdates"));
        updates->type = SettingType::Bool;
        updates->fieldOffset = offsetof(Settings, checkForUpdates);
        updates->boolVal = gSettings->checkForUpdates;
        updates->defBool = true;
        updates->comment = str::Dup(Tr("Check for a new version of the app when it starts."));
        VecAppend(items, updates);
    }
    CollectExternalIn(items, &gSettingsInfo, 0, {});
}

//--- rows

// "FixedPageUI.PageGrid.Width" => "FixedPageUI.PageGrid", empty at the top level
static Str GroupOf(Str name) {
    int dot = str::LastIndexOfChar(name, '.');
    return dot < 0 ? Str() : Str(name.s, dot);
}

static void AppendRow(Vec<PageRow>& rows, PageRowKind kind, int cat, int itemIdx, Str group = {}) {
    PageRow row;
    row.kind = kind;
    row.category = cat;
    row.itemIdx = itemIdx;
    row.group = group;
    row.lineAbove = kind == PageRowKind::Setting && len(rows) > 0 && VecLast(rows).kind == PageRowKind::Setting;
    VecAppend(rows, row);
}

static void AppendSetting(Vec<PageRow>& rows, Vec<SettingItem*>& items, int cat, int idx, Str& lastGroup) {
    Str group = GroupOf(items[idx]->name);
    if (len(group) > 0 && !str::Eq(group, lastGroup)) {
        AppendRow(rows, PageRowKind::Group, cat, -1, group);
    }
    lastGroup = group;
    AppendRow(rows, PageRowKind::Setting, cat, idx);
}

static int FindItemIdx(Vec<SettingItem*>& items, Str name) {
    for (int i = 0; i < len(items); i++) {
        if (str::Eq(items[i]->name, name)) return i;
    }
    return -1;
}

// the title, then the category's settings in the order kCatEntries lists them
void BuildCategoryRows(Vec<SettingItem*>& items, int cat, Vec<PageRow>& rows, CommonView view) {
    VecReset(rows);
    AppendRow(rows, PageRowKind::Title, cat, -1);
    Str lastGroup;
    if (cat == kCatCommon) {
        for (int i = 0; i < CommonSettingCount(); i++) {
            int idx = FindItemIdx(items, CommonSettingName(i));
            if (idx < 0 || !SettingVisible(items[idx], items)) {
                continue;
            }
            // Search and enumeration always use the full list.
            if (i >= dimofi(kCommonNames) && view != CommonView::All) {
                Str label = view == CommonView::Collapsed ? StrL("Show Vim, file picker and LaTeX settings")
                                                          : StrL("Hide Vim, file picker and LaTeX settings");
                AppendRow(rows, PageRowKind::More, cat, -1, label);
                if (view == CommonView::Collapsed) {
                    break;
                }
                view = CommonView::All;
            }
            AppendRow(rows, PageRowKind::Setting, cat, idx);
        }
        return;
    }
    Vec<u8> listed;
    for (int i = 0; i < len(items); i++) {
        VecAppend(listed, (u8)0);
    }
    for (const CatEntry& e : kCatEntries) {
        if (e.cat != cat) {
            continue;
        }
        Vec<int> matched;
        for (int i = 0; i < len(items); i++) {
            SettingItem* item = items[i];
            if (listed[i] || !EntryMatches(e, item->name) || SettingCategoryOf(item->name) != cat) {
                continue;
            }
            listed[i] = 1;
            if (SettingVisible(item, items)) {
                VecAppend(matched, i);
            }
        }
        // a struct's settings stay under one heading: the arrays come after the others
        for (int i = 0; i < len(matched); i++) {
            if (matched[i] < 0) {
                continue;
            }
            Str group = GroupOf(items[matched[i]]->name);
            for (int j = i; j < len(matched); j++) {
                if (matched[j] >= 0 && str::Eq(GroupOf(items[matched[j]]->name), group)) {
                    AppendSetting(rows, items, cat, matched[j], lastGroup);
                    matched[j] = -1;
                }
            }
        }
    }
    if (cat != kCatAdvanced) {
        return;
    }
    for (int i = 0; i < len(items); i++) {
        if (!listed[i] && SettingCategoryOf(items[i]->name) == kCatAdvanced && SettingVisible(items[i], items)) {
            AppendSetting(rows, items, cat, i, lastGroup);
        }
    }
}

static bool MatchesLabel(Str label, const StrVec& words) {
    for (Str word : words) {
        if (!str::EqI(str::NextWord(label), word)) return false;
    }
    return len(str::NextWord(label)) == 0;
}

static bool MatchesHotkeys(const StrVec& words) {
    // Keep the action first while typing "keyboard sh", without claiming every "s".
    constexpr int kMinPrefix = 3;
    if (len(words) == 0 || (len(words) == 1 && len(words[0]) < kMinPrefix)) {
        return false;
    }
    for (Str word : words) {
        if (!str::StartsWithI(SettingCategoryName(kCatHotkeys), word) && !str::StartsWithI(StrL("keyboard"), word) &&
            !str::StartsWithI(StrL("shortcuts"), word) && !str::StartsWithI(StrL("keys"), word)) {
            return false;
        }
    }
    return true;
}

static bool RowMatches(SettingItem* item, int cat, const StrVec& words) {
    TempStr text = str::JoinTemp(item->name, StrL(" "), SettingLabelTemp(item->name, cat), StrL(" "), item->comment);
    if (FilterMatches(text, words)) return true;
    if (cat != kCatCommon) return false;

    // Match whole choices such as "Dark" and "Fit Width" without adding a row per choice.
    SettingChoices kind = SettingChoicesFor(item);
    if (kind != SettingChoices::Theme && kind != SettingChoices::Layout && kind != SettingChoices::Zoom) return false;
    SettingChoiceList choices;
    CollectSettingChoices(item, {}, choices);
    for (Str label : choices.labels) {
        if (MatchesLabel(label, words)) return true;
    }
    return false;
}

// every category's matching settings under its title, and their struct headings
void BuildSearchRows(Vec<SettingItem*>& items, const StrVec& words, Vec<PageRow>& rows) {
    VecReset(rows);
    if (MatchesHotkeys(words)) {
        AppendRow(rows, PageRowKind::OpenHotkeys, kCatHotkeys, -1, StrL("Open Hotkeys"));
    }
    Vec<PageRow> catRows;
    Vec<int> commonMatches;
    for (int cat = 0; cat < kCatCount; cat++) {
        BuildCategoryRows(items, cat, catRows);
        Vec<PageRow> kept;
        PageRow pendingGroup;
        bool hasPendingGroup = false;
        for (const PageRow& row : catRows) {
            if (row.kind == PageRowKind::Group) {
                pendingGroup = row;
                hasPendingGroup = true;
                continue;
            }
            if (row.kind != PageRowKind::Setting || VecFind(commonMatches, row.itemIdx) >= 0 ||
                !RowMatches(items[row.itemIdx], cat, words)) {
                continue;
            }
            if (cat == kCatCommon) {
                VecAppend(commonMatches, row.itemIdx);
            }
            if (len(kept) == 0) {
                AppendRow(kept, PageRowKind::Title, cat, -1);
            }
            if (hasPendingGroup) {
                AppendRow(kept, PageRowKind::Group, cat, -1, pendingGroup.group);
                hasPendingGroup = false;
            }
            AppendRow(kept, PageRowKind::Setting, cat, row.itemIdx);
        }
        for (const PageRow& row : kept) {
            VecAppend(rows, row);
        }
    }
    if (len(rows) == 0) {
        AppendRow(rows, PageRowKind::Message, -1, -1,
                  StrL("No matching settings. Clear the search or choose a category."));
    }
}

// "Ctrl + K" is also found as "ctrl+k"
static bool CommandMatches(const HotkeyState& state, int cmdId, Str arg, const StrVec& words) {
    TempStr keys = HotkeyKeysTemp(state, cmdId, arg);
    TempStr compact = str::ReplaceTemp(keys, StrL(" "), StrL(""));
    TempStr text = str::JoinTemp(HotkeyRowLabelTemp(cmdId, arg), StrL(" "), GetCommandName(cmdId), StrL(" "), compact);
    return FilterMatches(str::JoinTemp(text, StrL(" "), keys), words);
}

// the arguments the command has keys for, "4" of "CmdScrollDown 4", in order
static void CollectArgs(const HotkeyState& state, int cmdId, StrVec& out) {
    for (const HotkeyChip& chip : state.chips) {
        if (chip.cmdId == cmdId && len(chip.arg) > 0 && !out.Contains(chip.arg)) {
            out.Append(chip.arg);
        }
    }
    SortNatural(&out);
}

// a row's argument points into the chip that has it, which outlives the rows
static Str ArgView(const HotkeyState& state, int cmdId, Str arg) {
    for (const HotkeyChip& chip : state.chips) {
        if (len(arg) > 0 && chip.cmdId == cmdId && str::Eq(chip.arg, arg)) {
            return chip.arg;
        }
    }
    return {};
}

static bool ArgRowMatches(const HotkeyState& state, int cmdId, const StrVec& words) {
    StrVec args;
    CollectArgs(state, cmdId, args);
    for (int i = 0; i < len(args); i++) {
        if (CommandMatches(state, cmdId, args[i], words)) {
            return true;
        }
    }
    return false;
}

static bool MatchesHotkey(const HotkeyState& state, int id, Str arg, HotkeyFilter filter, const KeyShortcut& key) {
    if (filter == HotkeyFilter::All && !key.vk) {
        return true;
    }
    bool assigned = false;
    bool exact = false;
    bool conflict = false;
    for (const HotkeyChip& chip : state.chips) {
        if (chip.cmdId == id && str::Eq(chip.arg, arg)) {
            assigned = true;
            exact |= key.vk && key.SameKey(chip.key);
            conflict |= chip.hasConflict;
        }
    }
    if (key.vk && !exact) {
        return false;
    }
    switch (filter) {
        case HotkeyFilter::Assigned:
            return assigned;
        case HotkeyFilter::Unassigned:
            return !assigned;
        case HotkeyFilter::Customized:
            return HotkeyCustomized(state, id);
        case HotkeyFilter::Conflicts:
            return conflict;
        default:
            return true;
    }
}

// List matching commands and their argument-specific bindings in name order.
void BuildHotkeyRows(const HotkeyState& state, const StrVec& words, HotkeyFilter filter, const KeyShortcut& key,
                     Vec<PageRow>& rows) {
    VecReset(rows);
    AppendRow(rows, PageRowKind::Title, kCatHotkeys, -1);
    Vec<int> ids;
    for (int i = 0; i < gCommandsCount; i++) {
        int id = gCommands[i].id;
        if (HotkeyCommandId(id) != id || !IsHotkeyCmd(id) ||
            (filter == HotkeyFilter::Customized && !HotkeyCustomized(state, id))) {
            continue;
        }
        if (len(words) > 0 && !CommandMatches(state, id, {}, words) && !ArgRowMatches(state, id, words)) {
            continue;
        }
        VecAppend(ids, id);
    }
    VecSort(ids, [](const int* a, const int* b) { return str::CmpNatural(HotkeyCmdLabel(*a), HotkeyCmdLabel(*b)); });
    for (int id : ids) {
        // the command, then a row per argument it has keys for: "Scroll Down 4"
        StrVec args;
        CollectArgs(state, id, args);
        for (int i = -1; i < len(args); i++) {
            Str arg = i < 0 ? Str{} : args[i];
            if (!MatchesHotkey(state, id, arg, filter, key)) {
                continue;
            }
            if (i >= 0 && len(words) > 0 && !CommandMatches(state, id, arg, words)) {
                continue;
            }
            PageRow row;
            row.kind = PageRowKind::Command;
            row.category = kCatHotkeys;
            row.cmdId = id;
            row.arg = ArgView(state, id, arg);
            row.lineAbove = VecLast(rows).kind == PageRowKind::Command;
            VecAppend(rows, row);
        }
    }
    if (len(rows) == 1) {
        AppendRow(rows, PageRowKind::Message, kCatHotkeys, -1,
                  StrL("No matching commands. Check the search and filter."));
    }
}

int FindCommandRow(const Vec<PageRow>& rows, int cmdId, Str arg) {
    for (int i = 0; i < len(rows); i++) {
        const PageRow& row = rows[i];
        if (row.kind == PageRowKind::Command && row.cmdId == cmdId && str::Eq(row.arg, arg)) return i;
    }
    return -1;
}

int FindPageRow(const Vec<PageRow>& rows, int itemIdx) {
    for (int i = 0; i < len(rows); i++) {
        if (rows[i].kind == PageRowKind::Setting && rows[i].itemIdx == itemIdx) return i;
    }
    return -1;
}

// the nearest selectable row in direction `dir`; -1 when there is none
int NextPageSettingRow(const Vec<PageRow>& rows, int row, int dir) {
    for (int i = row + dir; i >= 0 && i < len(rows); i += dir) {
        if (rows[i].IsSelectable()) return i;
    }
    return -1;
}

//--- changing values

void CollectSettingChoices(SettingItem* item, const StrVec& detectedEditors, SettingChoiceList& out) {
    out.kind = SettingChoicesFor(item);
    out.labels.Reset();
    out.values.Reset();
    VecReset(out.zooms);
    out.sel = -1;
    switch (out.kind) {
        case SettingChoices::Layout:
            for (int i = 0; i < kLayoutCount; i++) {
                out.values.Append(LayoutValue(i));
                out.labels.Append(LayoutLabel(i));
                if (str::EqI(item->strVal, LayoutValue(i))) out.sel = i;
            }
            break;
        case SettingChoices::Zoom: {
            CollectZoomLevels(out.zooms, false);
            float start = ZoomFromString(item->strVal, kZoomActualSize);
            for (int i = 0; i < len(out.zooms); i++) {
                out.labels.Append(ZoomLevelStrExact(out.zooms[i]));
                if (out.zooms[i] == start) out.sel = i;
            }
            break;
        }
        case SettingChoices::Inverse:
            for (Str editor : detectedEditors) out.labels.Append(editor);
            if (len(item->strVal) > 0 && out.labels.Find(item->strVal) < 0) out.labels.Append(item->strVal);
            out.sel = len(item->strVal) == 0 ? (len(out.labels) > 0 ? 0 : -1) : out.labels.Find(item->strVal);
            for (Str label : out.labels) out.values.Append(label);
            break;
        case SettingChoices::Theme:
            out.values.Append(StrL("System"));
            for (int i = 0; i < ThemeGetCount(); i++) {
                Str theme = ThemeGetNameAt(i);
                if (!str::EqI(theme, StrL("System"))) out.values.Append(theme);
            }
            for (int i = 0; i < len(out.values); i++) {
                out.labels.Append(ChoiceLabel(item->name, out.values[i]));
                if (str::EqI(item->strVal, out.values[i])) out.sel = i;
            }
            break;
        case SettingChoices::Enum:
            for (int i = 0; item->enumValues[i]; i++) {
                Str value(item->enumValues[i]);
                out.values.Append(value);
                out.labels.Append(ChoiceLabel(item->name, value));
                if (str::EqI(item->strVal, value)) out.sel = i;
            }
#ifdef SOLOKPDF_PDFIUM
            if (str::Eq(item->name, StrL("FilePicker")) && len(item->strVal) == 0) out.sel = 0;
#endif
            break;
        case SettingChoices::Font: {
            out.values.Append(FontDefaultValue(item));
            out.labels.Append(Tr("Default"));
            out.sel = IsFontDefault(item->strVal) ? 0 : -1;
            StrVec fonts;
            CollectInstalledFonts(fonts);
            for (Str font : fonts) {
                if (!IsSafeEbookFontName(font)) continue;
                if (str::EqI(item->strVal, font)) out.sel = len(out.values);
                out.values.Append(font);
                out.labels.Append(font);
            }
            break;
        }
        default:
            break;
    }
}

// the pending value becomes the picked choice
void PickSettingChoice(SettingItem* item, SettingChoiceList& list, int sel) {
    if (sel < 0 || sel >= len(list.labels)) {
        return;
    }
    if (list.kind == SettingChoices::Zoom) {
        ZoomToString(&item->strVal, list.zooms[sel], nullptr);
    } else {
        str::ReplaceWithCopy(&item->strVal, list.values[sel]);
    }
    SetItemChanged(item);
}

static bool ParseIntStrict(Str s, int* out) {
    str::TrimWsBoth(s);
    int i = 0;
    if (i < len(s) && (s.s[i] == '-' || s.s[i] == '+')) i++;
    if (i == len(s)) return false;
    for (int j = i; j < len(s); j++) {
        if (!str::IsDigit(s.s[j])) return false;
    }
    *out = ParseInt(s);
    return true;
}

static bool ParseFloatStrict(Str s, float* out) {
    str::TrimWsBoth(s);
    if (len(s) == 0) return false;
    char* z = CStrTemp(s);
    char* end = nullptr;
    double d = strtod(z, &end);
    if (!end || *end != 0) return false;
    *out = (float)d;
    return true;
}

static bool ParseFontName(SettingItem* item, Str text, Str* reason) {
    str::TrimWsBoth(text);
    Str value = FontDefaultValue(item);
    str::Builder list;
    if (len(text) > 0 && !str::EqI(text, Tr("Default"))) {
        StrVec names;
        if (SettingAllowsFontList(item)) {
            SplitFontNames(names, text);
        } else {
            names.Append(text);
        }
        if (len(names) == 0) {
            *reason = Tr("Pick an installed font.");
            return false;
        }
        StrVec fonts;
        CollectInstalledFonts(fonts);
        for (Str name : names) {
            int i = fonts.FindI(name);
            if (i < 0 || !IsSafeEbookFontName(fonts[i])) {
                *reason = Tr("Pick an installed font.");
                return false;
            }
            if (len(list) > 0) list.Append(StrL(", "));
            list.Append(fonts[i]);
        }
        value = ToStr(list);
    }
    str::ReplaceWithCopy(&item->strVal, value);
    SetItemChanged(item);
    return true;
}

// Typed text into the pending value. On false the value is kept and `reason` says why.
bool ParseSettingText(SettingItem* item, Str text, SettingChoices kind, Str* reason) {
    if (kind == SettingChoices::Font) {
        return ParseFontName(item, text, reason);
    }
    if (kind == SettingChoices::Zoom) {
        float zoom = ZoomFromString(text, 0);
        if (zoom == 0) {
            float typed = 0;
            if (ParseFloatStrict(str::ReplaceTemp(text, StrL("%"), StrL("")), &typed) && typed > 0) {
                zoom = limitValue(typed, kZoomMin, kZoomMax);
            }
        }
        if (zoom == 0 || !IsValidZoom(zoom)) {
            *reason = Tr("Enter a zoom level such as 125% or Fit Width.");
            return false;
        }
        ZoomToString(&item->strVal, zoom, nullptr);
        SetItemChanged(item);
        return true;
    }
    switch (item->type) {
        case SettingType::Int: {
            int v = 0;
            if (!ParseIntStrict(text, &v)) {
                *reason = Tr("Enter a whole number.");
                return false;
            }
            item->intVal = v;
            break;
        }
        case SettingType::Float: {
            float f = 0;
            if (!ParseFloatStrict(text, &f)) {
                *reason = Tr("Enter a number.");
                return false;
            }
            item->floatVal = f;
            break;
        }
        case SettingType::Compact: {
            int n = 0;
            Str rest = text;
            while (Str word = str::NextWord(rest)) {
                int v = 0;
                if (!ParseIntStrict(word, &v)) {
                    n = -1;
                    break;
                }
                n++;
            }
            if (n != (int)item->compactInfo->fieldCount) {
                *reason =
                    Str(fmt(Tr("Enter %d whole numbers separated by spaces.").s, (int)item->compactInfo->fieldCount));
                return false;
            }
            str::ReplaceWithCopy(&item->strVal, text);
            break;
        }
        case SettingType::Color: {
            Color c;
            Str s = text;
            str::TrimWsBoth(s);
            if (len(s) > 0 && !ParseColor(&c, s)) {
                *reason = Tr("Enter a color such as #ff8000.");
                return false;
            }
            str::ReplaceWithCopy(&item->strVal, s);
            break;
        }
        default:
            str::ReplaceWithCopy(&item->strVal, text);
            break;
    }
    SetItemChanged(item);
    return true;
}

// an empty inverse search command takes the detected editor, as shown
void FillDetectedEditor(Vec<SettingItem*>& items, const StrVec& detectedEditors) {
    SettingItem* tex = FindItem(items, StrL("EnableTeXEnhancements"));
    SettingItem* inverse = FindItem(items, StrL("InverseSearchCmdLine"));
    bool texEnabled = tex ? tex->boolVal : gSettings->enableTeXEnhancements;
    if (!inverse || !texEnabled || !CanAccessDisk() || len(inverse->strVal) > 0 || len(detectedEditors) == 0) {
        return;
    }
    str::ReplaceWithCopy(&inverse->strVal, detectedEditors[0]);
    SetItemChanged(inverse);
}

static void WriteSettingItem(SettingItem* item) {
    u8* p = SettingFieldPtr(item->fieldOffset);
    switch (item->type) {
        case SettingType::Bool:
            *(bool*)p = item->boolVal;
            break;
        case SettingType::Int:
            *(int*)p = item->intVal;
            break;
        case SettingType::Float:
            *(float*)p = item->floatVal;
            break;
        case SettingType::Compact:
            ApplyCompactInts(item->compactInfo, p, item->strVal);
            break;
        case SettingType::Color: {
            auto* parsed = (ParsedColor*)p;
            str::ReplaceWithCopy(&parsed->s, item->strVal);
            parsed->wasParsed = false;
            parsed->parsedOk = false;
            break;
        }
        default:
            str::ReplaceWithCopy((Str*)p, item->strVal);
            break;
    }
    // SaveSettings() writes these strings from their parsed form
    if (str::EqI(item->name, StrL("DefaultDisplayMode"))) {
        gSettings->defaultDisplayModeEnum = DisplayModeFromString(item->strVal, DisplayMode::Automatic);
    } else if (str::EqI(item->name, StrL("DefaultZoom"))) {
        gSettings->defaultZoomFloat = ZoomFromString(item->strVal, kZoomActualSize);
    } else if (str::EqI(item->name, StrL("ImageUI.DefaultZoom"))) {
        gSettings->imageUI.defaultZoomFloat = ZoomFromString(item->strVal, 0);
    } else if (str::EqI(item->name, StrL("ComicBookUI.DefaultZoom"))) {
        gSettings->comicBookUI.defaultZoomFloat = ZoomFromString(item->strVal, 0);
    }
}

// Writes the changed values into the settings, applies them to the open windows
// and saves the settings file. False when nothing changed.
bool ApplySettingItems(Vec<SettingItem*>& items) {
    SettingsApplyState before = GetSettingsApplyState();
    bool didChange = false;
    bool historyOff = false;
    Str theme;
    for (SettingItem* item : items) {
        if (!item->changed || IsExternalType(item->type)) {
            continue;
        }
        didChange = true;
        WriteSettingItem(item);
        historyOff |= str::Eq(item->name, StrL("RememberOpenedFiles")) && !item->boolVal;
#ifdef SOLOKPDF_PDFIUM
        if (str::Eq(item->name, StrL("Theme"))) theme = item->strVal;
#endif
    }
    if (!didChange) {
        str::Free(before.thumbnailsType);
        str::Free(before.ebookLayout);
        str::Free(before.aiChatStyle);
        str::Free(before.uiFonts);
        return false;
    }
    if (historyOff) {
        FileHistoryClear(true);
        EmptyThumbnailCacheDirectory();
    }
    if (theme) {
        SetTheme(theme);
    }
    ApplySettingsChanges();
    // what a settings reload doesn't pick up on its own: menu bar, tabs, anti-alias ...
    before.useTabs = gSettings->useTabs;
    ApplyChangedSettingsAndRelayout(before);
    MaybeRedrawHomePage();
    return true;
}

static TempStr CompactIntsTemp(const StructInfo* info, const u8* base) {
    str::Builder b;
    for (int i = 0; i < (int)info->fieldCount; i++) {
        if (i > 0) b.AppendChar(' ');
        b.Append(fmt("%d", *(const int*)(base + info->fields[i].offset)));
    }
    return ToStrTemp(b);
}

// the pending value is the setting's current one again
void SyncSettingItem(SettingItem* item) {
    if (IsExternalType(item->type)) {
        return;
    }
    u8* p = SettingFieldPtr(item->fieldOffset);
    switch (item->type) {
        case SettingType::Bool:
            item->boolVal = *(bool*)p;
            break;
        case SettingType::Int:
            item->intVal = *(int*)p;
            break;
        case SettingType::Float:
            item->floatVal = *(float*)p;
            break;
        case SettingType::Compact:
            str::ReplaceWithCopy(&item->strVal, CompactIntsTemp(item->compactInfo, p));
            break;
        default:
            str::ReplaceWithCopy(&item->strVal, *(Str*)p);
            break;
    }
    item->changed = false;
}
