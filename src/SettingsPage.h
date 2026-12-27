/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

// --- the settings screen's model: categories, rows, labels, choices, typed values and applying them ---
//
//   SettingsPage (this)     what is listed where, what a value means, apply and save
//   SettingsPageDraw        a row's geometry and paint
//   AdvancedSettingsDialog  the window, its controls, keys and in-place editors

// the categories of the left list, in order
enum SettingCategory {
    kCatCommon,
    kCatAppearance,
    kCatWindow,
    kCatToolbar,
    kCatReading,
    kCatKeyboard,
    // one row per command with its keys (Hotkeys.h)
    kCatHotkeys,
    kCatFiles,
    kCatDocTypes,
    kCatAnnotations,
    kCatPrinting,
    kCatLatex,
    kCatAIChat,
    kCatAdvanced,
    kCatCount,
};

// how a row's value is changed
enum class SettingCtrl {
    Switch,
    Choice,
    // a list that also takes typed text (zoom, inverse search)
    EditableChoice,
    Text,
    Color,
    // arrays and other values only the settings file edits
    External,
    ToolbarLayout,
    ThemeEditor,
};

// where a choice list's values come from
enum class SettingChoices {
    None,
    Layout,
    Zoom,
    Inverse,
    Theme,
    Enum,
    // the installed fonts, after Default
    Font,
};

enum class PageRowKind {
    Title,
    Group,
    More,
    OpenHotkeys,
    Message,
    Setting,
    // a command and its keys, on the Hotkeys page
    Command,
};

enum class CommonView {
    All,
    Collapsed,
    Expanded,
};

// a row of the right pane
struct PageRow {
    PageRowKind kind = PageRowKind::Setting;
    int category = -1;
    int itemIdx = -1;
    // A struct name ("ComicBookUI"), button label or message.
    Str group;
    // a separator above: a setting under another setting
    bool lineAbove = false;
    // Command: the command it lists, and the argument of "Scroll Down 4"
    // (a view of a HotkeyChip's, rebuilt with them)
    int cmdId = 0;
    Str arg;

    bool IsButton() const { return kind == PageRowKind::More || kind == PageRowKind::OpenHotkeys; }
    bool IsSelectable() const { return IsButton() || kind == PageRowKind::Setting || kind == PageRowKind::Command; }
};

// the values a choice row offers, as shown and as stored
struct SettingChoiceList {
    SettingChoices kind = SettingChoices::None;
    StrVec labels;
    StrVec values;
    Vec<float> zooms;
    int sel = -1;
};

Str SettingCategoryName(int cat);
int SettingCategoryOf(Str name);
int CommonSettingCount();
Str CommonSettingName(int i);
TempStr SettingLabelTemp(Str name, int category);
Str SettingDescription(SettingItem* item);
// when a setting takes effect, if not at once; shown under its description
enum class SettingNote {
    None,
    Restart,
    Reopen,
};
SettingNote SettingNoteFor(SettingItem* item);
TempStr SettingGroupTemp(Str group);
SettingCtrl SettingCtrlFor(SettingItem* item);
Str SettingActionLabel(SettingCtrl ctrl);
SettingChoices SettingChoicesFor(SettingItem* item);
bool SettingAllowsFontList(SettingItem* item);
TempStr SettingValueLabelTemp(SettingItem* item, Str detected);
TempStr SettingSummaryTemp(SettingItem* item);
bool SettingEnabled(SettingItem* item, const Vec<SettingItem*>& items);
void CollectPageItems(Vec<SettingItem*>& items, Vec<SettingSection*>& sections);
void BuildCategoryRows(Vec<SettingItem*>& items, int cat, Vec<PageRow>& rows, CommonView view = CommonView::All);
void BuildSearchRows(Vec<SettingItem*>& items, const StrVec& words, Vec<PageRow>& rows);
struct HotkeyState;
struct KeyShortcut;
enum class HotkeyFilter {
    All,
    Assigned,
    Unassigned,
    Customized,
    Conflicts,
};
void BuildHotkeyRows(const HotkeyState&, const StrVec&, HotkeyFilter, const KeyShortcut&, Vec<PageRow>&);
int FindPageRow(const Vec<PageRow>& rows, int itemIdx);
int FindCommandRow(const Vec<PageRow>& rows, int cmdId, Str arg = {});
int NextPageSettingRow(const Vec<PageRow>& rows, int row, int dir);
void CollectSettingChoices(SettingItem* item, const StrVec& detectedEditors, SettingChoiceList& out);
void PickSettingChoice(SettingItem* item, SettingChoiceList& list, int sel);
bool ParseSettingText(SettingItem* item, Str text, SettingChoices kind, Str* reason);
void FillDetectedEditor(Vec<SettingItem*>& items, const StrVec& detectedEditors);
bool ApplySettingItems(Vec<SettingItem*>& items);
void SyncSettingItem(SettingItem* item);
