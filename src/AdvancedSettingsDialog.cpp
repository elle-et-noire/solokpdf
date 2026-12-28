/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

// The settings window, laid out like Obsidian's settings: categories under a
// search box on the left, the category's settings on the right, one row each
// with its control. Every committed change is applied and saved at once.
//
//   +--------------------+------------------------------------------+
//   | [Search settings ] | Commonly used                            |
//   | > Commonly used    |  Default layout             [Automatic v]|
//   |   Appearance       |  muted description                       |
//   |   ...              |------------------------------------------|
//   |                    |  Use tabs                          (  o) |
//   | [Open Settings File]                                          |
//   +--------------------+------------------------------------------+
//
// SettingsPage.cpp has the model (categories, rows, values), SettingsPageDraw.cpp
// draws a row; this file is the window, its editors and its keys. The Hotkeys
// category lists commands instead, under its own search box (Hotkeys.h).

#include "base/Base.h"
#include "base/File.h"
#include "base/GuessFileType.h"
#include "base/Win.h"
#include "gui/Dpi.h"
#include "base/UITask.h"
#include "base/SettingsUtil.h"

#include "gui/UIModels.h"
#include "gui/Layout.h"
#include "gui/win/WinGui.h"
#include "gui/PlatformFont.h"
#include "gui/Gfx.h"
#include "gui/GuiColors.h"
#include "gui/VirtCtrl.h"
#include "gui/win/ChromeCtrl.h"
#include "gui/win/TabsCtrl.h"

#include "Settings.h"
#include "AppSettings.h"
#include "AppTools.h"
#include "DisplayMode.h"
#include "DocController.h"
#include "EngineBase.h"
#include "EngineAll.h"
#include "MainWindow.h"
#include "Theme.h"
#include "ThemeEditor.h"
#include "DarkMode.h"
#include "Version.h"
#include "SumatraConfig.h"
#include "SumatraPDF.h"
#include "Translations.h"
#include "FilterUtil.h"
#include "SumatraDialogs.h"
#include "shared/PdfToolsCommon.h"
#include "Toolbar.h"
#include "RestrictedUseConfig.h"
#include "AdvancedSettingsDialogCommon.h"
#include "Commands.h"
#include "CommandAvailability.h"
#include "Accelerators.h"
#include "Hotkeys.h"
#include "KeyboardHelp.h"
#include "SvgIcons.h"
#include "SettingsPage.h"
#include "SettingsPageDraw.h"
#include "VirtUia.h"

// the left pane (DIP)
constexpr int kSideFontPx = 13;
constexpr int kSideDx = 220;
constexpr int kSidePadDx = 12;
constexpr int kSidePadDy = 12;
constexpr int kSideGapDy = 8;
constexpr int kCatRowDy = 30;
// the settings pane (DIP)
#ifdef SOLOKPDF_PDFIUM
constexpr int kPagePadDx = 20;
#else
constexpr int kPagePadDx = 32;
#endif
constexpr int kPagePadDy = 8;
constexpr int kScrollStripDx = 6;
// how far the wheel scrolls per notch step
constexpr int kLineStepDy = 24;
constexpr int kMinClientDx = 640;
constexpr int kMinClientDy = 400;

struct AdvancedSettingsWnd;

struct ListBoxModelPage : ListBoxModel {
    Vec<SettingItem*>* items = nullptr; // not owned
    Vec<PageRow> rows;

    int ItemsCount() override { return len(rows); }
    Str Item(int i) override {
        const PageRow& row = rows[i];
        if (row.kind == PageRowKind::Title) {
            return SettingCategoryName(row.category);
        }
        if (row.kind == PageRowKind::Group) {
            return SettingGroupTemp(row.group);
        }
        if (row.IsButton() || row.kind == PageRowKind::Message) {
            return row.group;
        }
        if (row.kind == PageRowKind::Command) {
            return HotkeyRowLabelTemp(row.cmdId, row.arg);
        }
        return SettingLabelTemp((*items)[row.itemIdx]->name, row.category);
    }
    // null for a heading
    SettingItem* ItemAt(int i) {
        if (i < 0 || i >= len(rows) || rows[i].kind != PageRowKind::Setting) {
            return nullptr;
        }
        return (*items)[rows[i].itemIdx];
    }
    bool IsStatic(int i) { return i >= 0 && i < len(rows) && !rows[i].IsSelectable(); }
    bool IsButton(int i) { return i >= 0 && i < len(rows) && rows[i].IsButton(); }
    bool IsMore(int i) { return i >= 0 && i < len(rows) && rows[i].kind == PageRowKind::More; }
    // 0 unless a Hotkeys row
    int CmdAt(int i) { return i >= 0 && i < len(rows) && rows[i].kind == PageRowKind::Command ? rows[i].cmdId : 0; }
    // "4" of a "Scroll Down 4" row, copied: the rows go when the keys change
    TempStr ArgAt(int i) { return CmdAt(i) ? str::DupTemp(rows[i].arg) : TempStr{}; }
};

// a click on a row's control changes it; headings take no click
struct PageListBox : VirtListBox {
    AdvancedSettingsWnd* wnd = nullptr;
    void OnPageMouseDown(VirtMouseEvent* ev);
    void OnPageMouseMove(VirtMouseEvent* ev);
    void OnPageMouseLeave();
    void OnPageTooltip(VirtTooltipEvent* ev);
};

struct AdvancedSettingsWnd : WindowBase {
    ~AdvancedSettingsWnd() override;

    MainWindow* win = nullptr;

    Edit* editSearch = nullptr;
    VirtListBox* catList = nullptr;
    PageListBox* rowList = nullptr;
    ListBoxModelPage* model = nullptr; // owned by rowList
    VirtButton* btnOpenSettingsFile = nullptr;
    VirtButton* btnRestricted = nullptr;
    VirtButton* btnHelp = nullptr;

    Vec<SettingItem*> items;
    Vec<SettingSection*> sections;
    StrVec detectedEditors;
    int category = kCatCommon;
#ifdef SOLOKPDF_PDFIUM
    CommonView commonView = CommonView::Collapsed;
#else
    CommonView commonView = CommonView::All;
#endif
    StrVec words;
    Vec<u8> highlighted; // scratch for DrawMaybeHighlightedText
    // the width the rows were measured for
    int rowsDx = 0;
    // where the row selection came from, to step over a heading
    int prevSel = -1;

    // the in-place editors over a row's control, created on demand
    Edit* editValue = nullptr;
    DropDown* dropDownValue = nullptr;
    SettingChoiceList choices;
    int editItemIdx = -1;
    // Creating an editor pumps messages that can re-enter CancelEditValue; while
    // set, it only marks pendingCancelEdit (freeing the editor mid-creation was a UAF)
    bool editCreating = false;
    bool pendingCancelEdit = false;
    // our own apply reaches SyncAdvancedSettingsDialog() too
    bool applying = false;

    // why the last typed value was refused, shown under its row
    int errorItemIdx = -1;
    Str error;         // owned
    Str colorPickName; // owned: the setting whose palette is open

    // the Hotkeys page: its search row, the keys, the command recording a key
    ILayout* hotkeyBar = nullptr;
    Edit* editHotkeySearch = nullptr;
    VirtIconButton* btnKeySearch = nullptr;
    VirtButton* btnHotkeyFilter = nullptr;
    VirtButton* btnHotkeyUndo = nullptr;
    HotkeySnapshot* hotkeyUndo = nullptr;
    bool hotkeysDirty = true;
    HotkeyState hotkeys;
    StrVec hotkeyWords;
    HotkeyFilter hotkeyFilter = HotkeyFilter::All;
    KeyShortcut searchedKey;
    bool capturingSearchKey = false;
    int recordingCmd = 0;
    Str recordingArg;              // owned: the argument row being recorded
    Edit* editHotkeyArg = nullptr; // the argument typed before the key
    HotkeyHover hover;

    bool Create(MainWindow* win);
    void OnKeyDown(KeyEvent* ev);
    void OnSize(WindowBase::SizeEvent* ev);
    void OnGetMinMaxInfo(WindowBase::GetMinMaxInfoEvent* ev);

    int Dip(int v);
    PageRowCtx RowCtx();
    Rect RowRect(Rect itemRect);
    PageRowParts PartsOf(int lbIdx);
    void MeasureRows();
    void RebuildRows(ListViewport vp);
    void SelectFirstSetting();
    int SelectedItemIdx();
    void QueryChanged();
    void OnCategoryChanged();
    void ShowCategory(int cat);
    void OnRowSelectionChanged();
    void DrawRow(VirtListBox::DrawItemEvent* ev);
    void OnRowClicked(int lbIdx, Point pt);
    void OnRowDoubleClicked();
    void ActivateRow(int lbIdx);
    bool RestoreSelectedDefault();
    void SetError(int idx, Str reason);
    void ClearError();
    void ApplyPending();
    void SyncFromSettings();
    void ApplyFonts();
    void OpenColorPicker(int lbIdx);
    void ApplyPickedColor(Color col);
#ifdef SOLOKPDF_PDFIUM
    void OnRowMenu(VirtMouseEvent*);
    void ShowRowMenu(int idx, Point pt);
#endif

    Rect EditorRect(int idx);
    void BeginEditValue(int idx);
    bool CommitEditValue();
    void CancelEditValue();
    void BeginEditEnum(int idx);
    void EditFontList(int idx);
    void OnEnumSelectionChanged();
    void OnEnumDropDownClosed();
    void CheckDropDownClosed();
    void CloseEnumEdit(bool keepValue);
    void FilterChoices();
    bool KeepFocus();
    void PostedKeepFocus();
    void RelayoutInPlaceEditor();
    void OnEditValueKillFocus();
    void PostedRefocusEditValue();
    void FocusRows();
    void CommitEditors();

    bool HandleEscapeKey(bool isEditingValue, bool isEditingEnum);
    bool HandleTabKey(bool backwards);
    bool HandleEnterKey(HWND from, bool isEditingValue, bool isEditingEnum);
    bool HandleUpDownKey(const KeyEvent& ev);

    bool IsHotkeyPage();
    int SelectedCmd();
    void ShowHotkeyBar();
    void HotkeyQueryChanged();
    void OnKeySearch(VirtMouseEvent*);
    void StopKeySearch();
    bool HandleKeySearch(KeyEvent*);
    void SearchHotkey(const KeyShortcut&);
    void UpdateKeySearchIcon();
    void OnHotkeyFilter(VirtMouseEvent*);
    void SetHotkeyFilter(HotkeyFilter);
    void UndoHotkeyEdit(VirtMouseEvent*);
    void BeginRecording(int cmdId, Str arg = {});
    void StopRecording();
    bool IsRecording(int cmdId, Str arg);
    void RelayoutArgBox();
    bool RecordKey(const KeyShortcut& key, HotkeyBinding binding);
    bool HandleRecordingKey(KeyEvent* ev);
    void OnCommandRowClicked(int lbIdx, Point pt);
    void SetHover(HotkeyHover h);
    bool KeepsFocus();
    template <typename Fn>
    bool ChangeHotkeys(Fn change);
#ifdef SOLOKPDF_PDFIUM
    void ShowCommandMenu(int idx, Point pt);
#endif

    void OnOpenSettingsFile(VirtMouseEvent* ev = nullptr);
    void OnRestrictedUse(VirtMouseEvent* ev);
    void OnHelp(VirtMouseEvent* ev = nullptr);
};

static SingleWindow<AdvancedSettingsWnd> gAdvancedSettingsWnd;

// UI Automation: a row is a list item named "<label>, <value>"; its switch,
// list or text box is a child named by the label, with its state
struct SettingsUia : VirtUiaSource {
    AdvancedSettingsWnd* wnd = nullptr;
    explicit SettingsUia(AdvancedSettingsWnd* wnd) : wnd(wnd) {}
    void ListItems(VirtListBox* list, int parent, Vec<VirtUiaNode>& out) override;
    void Activate(const VirtUiaNode& node) override;
};

// a Hotkeys row: "<command>, <keys>"; its keys, add and reset are buttons
static void AppendCommandUia(AdvancedSettingsWnd* wnd, Gfx* gfx, const PageRowCtx& ctx, VirtUiaNode row,
                             Vec<VirtUiaNode>& out) {
    int cmdId = wnd->model->CmdAt(row.item);
    TempStr arg = wnd->model->ArgAt(row.item);
    TempStr keys = HotkeyKeysTemp(wnd->hotkeys, cmdId, arg);
    Str label = HotkeyRowLabelTemp(cmdId, arg);
    row.role = VirtUiaRole::ListItem;
    row.name = fmt("%s, %s", label, len(keys) > 0 ? keys : Tr("No shortcut"));
    int rowIdx = len(out);
    VecAppend(out, row);

    PageRowParts p;
    if (!row.rect.IsEmpty()) {
        p = LayoutPageRow(gfx, wnd->model->rows[row.item], ctx, wnd->RowRect(row.rect));
    }
    VirtUiaNode b = row;
    b.role = VirtUiaRole::Button;
    b.parent = rowIdx;
    b.on = false;
    b.focused = false;
    // part 1: add, 2: reset, 3 + n: remove the n-th key
    for (int i = 0; i < p.nChips; i++) {
        b.part = 3 + p.chipIdx[i];
        const HotkeyChip& chip = wnd->hotkeys.chips[p.chipIdx[i]];
        Str removeLabel = chip.isPending ? Tr("Remove pending shortcut %s") : Tr("Remove %s");
        b.name = fmt(removeLabel.s, HotkeyChipLabelTemp(chip));
        b.rect = p.chips[i];
        VecAppend(out, b);
    }
    if (wnd->IsRecording(cmdId, arg)) {
        VirtUiaNode rec = b;
        rec.role = VirtUiaRole::Text;
        rec.name = Tr("Press keys...");
        rec.rect = p.recording;
        VecAppend(out, rec);
    }
    b.part = 1;
    b.name = fmt(Tr("Add shortcut to %s").s, label);
    b.rect = p.add;
    VecAppend(out, b);
    if (len(arg) == 0 && HotkeyCustomized(wnd->hotkeys, cmdId)) {
        b.part = 2;
        b.name = fmt(Tr("Restore default shortcuts of %s").s, label);
        b.rect = p.reset;
        VecAppend(out, b);
    }
}

static VirtUiaRole SettingUiaRole(SettingItem* item) {
    switch (SettingCtrlFor(item)) {
        case SettingCtrl::Switch:
            return VirtUiaRole::Toggle;
        case SettingCtrl::Choice:
        case SettingCtrl::EditableChoice:
            return VirtUiaRole::ComboBox;
        case SettingCtrl::External:
        case SettingCtrl::ToolbarLayout:
        case SettingCtrl::ThemeEditor:
            return VirtUiaRole::Button;
        default:
            return VirtUiaRole::Edit;
    }
}

static TempStr SettingUiaValueTemp(AdvancedSettingsWnd* wnd, SettingItem* item) {
    SettingCtrl ctrl = SettingCtrlFor(item);
    if (ctrl == SettingCtrl::Switch) {
        return str::DupTemp(item->boolVal ? Tr("On") : Tr("Off"));
    }
    if (ctrl == SettingCtrl::External) {
        return SettingSummaryTemp(item);
    }
    if (Str action = SettingActionLabel(ctrl)) {
        return str::DupTemp(action);
    }
    Str detected = len(wnd->detectedEditors) > 0 ? wnd->detectedEditors[0] : Str();
    return SettingValueLabelTemp(item, detected);
}

void SettingsUia::ListItems(VirtListBox* list, int parent, Vec<VirtUiaNode>& out) {
    if (list != wnd->rowList) {
        VirtUiaSource::ListItems(list, parent, out);
        return;
    }
    HDC dc = GetDC(wnd->hwnd);
    Gfx* gfx = GfxCreate(dc);
    PageRowCtx ctx = wnd->RowCtx();
    int sel = list->GetCurrentSelection();
    bool listFocused = out[parent].focused;
    int n = list->ItemsCount();
    for (int i = 0; i < n; i++) {
        VirtUiaNode row;
        row.ctrl = list;
        row.item = i;
        row.parent = parent;
        row.rect = list->ItemRect(i);
        SettingItem* item = wnd->model->ItemAt(i);
        if (wnd->model->CmdAt(i)) {
            row.on = i == sel;
            row.focused = row.on && listFocused;
            AppendCommandUia(wnd, gfx, ctx, row, out);
            continue;
        }
        if (!item) {
            row.role = VirtUiaRole::Text;
            if (wnd->model->IsButton(i)) {
                row.role = VirtUiaRole::Button;
                row.part = 1;
                row.focused = i == sel && listFocused;
            }
            row.name = wnd->model->Item(i);
            VecAppend(out, row);
            continue;
        }
        Str label = SettingLabelTemp(item->name, wnd->model->rows[i].category);
        Str value = SettingUiaValueTemp(wnd, item);
        row.role = VirtUiaRole::ListItem;
        row.name = fmt("%s, %s", label, value);
        row.on = i == sel;
        row.focused = row.on && listFocused;
        row.enabled = SettingEnabled(item, wnd->items);
        int rowIdx = len(out);
        VecAppend(out, row);

        // the row's control
        VirtUiaNode ctrl = row;
        ctrl.role = SettingUiaRole(item);
        ctrl.part = 1;
        ctrl.parent = rowIdx;
        ctrl.name = label;
        ctrl.value = value;
        ctrl.on = ctrl.role == VirtUiaRole::Toggle && item->boolVal;
        ctrl.focused = false;
        if (!row.rect.IsEmpty()) {
            ctrl.rect = LayoutPageRow(gfx, wnd->model->rows[i], ctx, wnd->RowRect(row.rect)).ctrl;
        }
        VecAppend(out, ctrl);
    }
    delete gfx;
    ReleaseDC(wnd->hwnd, dc);
}

// a row: select it; its control: change it as a click does
void SettingsUia::Activate(const VirtUiaNode& node) {
    if (node.ctrl != wnd->rowList || node.item < 0) {
        VirtUiaSource::Activate(node);
        return;
    }
    if (node.part == 0) {
        wnd->rowList->SetCurrentSelection(node.item);
        wnd->rowList->EnsureVisible(node.item);
        wnd->OnRowSelectionChanged();
        return;
    }
    int cmdId = wnd->model->CmdAt(node.item);
    if (cmdId && node.part == 1) {
        wnd->BeginRecording(cmdId, wnd->model->ArgAt(node.item));
        return;
    }
    if (cmdId && node.part == 2 && len(wnd->model->ArgAt(node.item)) == 0) {
        wnd->ChangeHotkeys([cmdId] { return ResetHotkeys(cmdId); });
        return;
    }
    if (cmdId && node.part >= 3 && node.part - 3 < len(wnd->hotkeys.chips)) {
        HotkeyChip chip = wnd->hotkeys.chips[node.part - 3];
        chip.arg = str::DupTemp(chip.arg);
        wnd->ChangeHotkeys([&chip] { return RemoveHotkey(chip); });
        return;
    }
    wnd->ActivateRow(node.item);
}
static void ShowRestrictedUseDialog(HWND owner);

AdvancedSettingsWnd::~AdvancedSettingsWnd() {
    // the layout owns the lists, the search box and the buttons; the in-place
    // editors are not part of it
    delete editValue;
    delete dropDownValue;
    delete editHotkeyArg;
    delete hotkeyUndo;
    str::Free(recordingArg);
    DeleteVecMembers(items);
    DeleteVecMembers(sections);
    str::Free(error);
    str::Free(colorPickName);
}

void PageListBox::OnPageMouseDown(VirtMouseEvent* ev) {
    int idx = ItemFromPoint(ev->pt);
    if (wnd->model->IsStatic(idx)) {
        ev->didHandle = true;
        return;
    }
    VirtListBox::OnMouseDown(ev);
    if (ev->button == 0 && idx >= 0) {
        wnd->OnRowClicked(idx, ev->ptWindow);
    }
}

// what the mouse is on in a Hotkeys row: its key shows its x, a button its hover
void PageListBox::OnPageMouseMove(VirtMouseEvent* ev) {
    VirtListBox::OnMouseMove(ev);
    HotkeyHover h;
    int idx = ItemFromPoint(ev->pt);
    if (wnd->model->CmdAt(idx)) {
        h = HotkeyHitTest(wnd->model->rows[idx], wnd->PartsOf(idx), ev->ptWindow);
    }
    wnd->SetHover(h);
}

void PageListBox::OnPageMouseLeave() {
    wnd->SetHover({});
}

void PageListBox::OnPageTooltip(VirtTooltipEvent* ev) {
    Point origin = OriginInWindow();
    Point pt = {ev->ptLocal.x + origin.x, ev->ptLocal.y + origin.y};
    int idx = ItemFromPoint(ev->ptLocal);
    if (!wnd->model->CmdAt(idx)) {
        return;
    }
    HotkeyHover h = HotkeyHitTest(wnd->model->rows[idx], wnd->PartsOf(idx), pt);
    if (h.part == HotkeyPart::Add) {
        ev->tip = str::DupTemp(Tr("Add shortcut"));
    } else if (h.part == HotkeyPart::Reset && HotkeyCustomized(wnd->hotkeys, h.cmdId)) {
        ev->tip = str::DupTemp(Tr("Restore default shortcuts"));
    } else if (h.part == HotkeyPart::Chip) {
        PageRowParts parts = wnd->PartsOf(idx);
        const HotkeyChip& chip = wnd->hotkeys.chips[h.chip];
        for (int i = 0; i < parts.nChips; i++) {
            if (parts.chipIdx[i] != h.chip) continue;
            if (parts.chipRemove[i].Contains(pt)) {
                ev->tip = fmt(Tr("Remove %s").s, HotkeyChipLabelTemp(chip));
            } else if (chip.hasConflict) {
                ev->tip = chip.isPending ? Tr("Waiting for the current assignment to be removed")
                                         : Tr("Show conflicting shortcuts");
            }
            break;
        }
    }
}

int AdvancedSettingsWnd::Dip(int v) {
    return DpiScaleByDpi(GetDpi(), v);
}

PageRowCtx AdvancedSettingsWnd::RowCtx() {
    PageRowCtx ctx;
    ctx.items = &items;
    ctx.dpi = GetDpi();
    ctx.rtl = IsUIRtl();
    ctx.bg = ThemeWindowControlBackgroundColor();
    ctx.text = ThemeWindowTextColor();
    ctx.muted = ThemeMutedTextOn(ctx.bg);
    ctx.errorBg = ThemeErrorBackgroundColor();
    ctx.detected = len(detectedEditors) > 0 ? detectedEditors[0] : Str();
    ctx.editItemIdx = editItemIdx;
    ctx.errorItemIdx = errorItemIdx;
    ctx.error = error;
    ctx.words = IsHotkeyPage() ? &hotkeyWords : &words;
    ctx.hotkeys = &hotkeys;
    ctx.recordingCmd = recordingCmd;
    ctx.recordingArg = recordingArg;
    ctx.hover = hover;
    return ctx;
}

// a row as measured: the list's row minus the strip kept for its scrollbar
Rect AdvancedSettingsWnd::RowRect(Rect itemRect) {
    Rect r = itemRect;
    r.dx = std::min(r.dx, rowsDx);
    return r;
}

PageRowParts AdvancedSettingsWnd::PartsOf(int lbIdx) {
    Rect rc = rowList->ItemRect(lbIdx);
    if (rc.IsEmpty() || (!model->ItemAt(lbIdx) && !model->CmdAt(lbIdx))) {
        return {};
    }
    HDC dc = GetDC(hwnd);
    Gfx* gfx = GfxCreate(dc);
    PageRowParts parts = LayoutPageRow(gfx, model->rows[lbIdx], RowCtx(), RowRect(rc));
    delete gfx;
    ReleaseDC(hwnd, dc);
    return parts;
}

// Measure at the same width with or without a scrollbar.
void AdvancedSettingsWnd::MeasureRows() {
    Rect content = rowList->ContentRectInWindow();
    if (content.dx <= 0) {
        return;
    }
    int reserve = std::max(Dip(kPagePadDx - kScrollStripDx), DpiGetSystemMetrics(SM_CXVSCROLL, GetDpi()));
    rowsDx = std::max(content.dx - reserve, 1);
    HDC dc = GetDC(hwnd);
    Gfx* gfx = GfxCreate(dc);
    PageRowCtx ctx = RowCtx();
    Vec<int> heights;
    for (const PageRow& row : model->rows) {
        VecAppend(heights, MeasurePageRow(gfx, row, ctx, rowsDx));
    }
    delete gfx;
    ReleaseDC(hwnd, dc);
    int scrollY = rowList->scrollY;
    rowList->SetRowHeights(heights);
    rowList->ScrollTo(scrollY);
}

int AdvancedSettingsWnd::SelectedItemIdx() {
    int sel = rowList->GetCurrentSelection();
    return model->ItemAt(sel) ? model->rows[sel].itemIdx : -1;
}

// the rows of the category, or of every category matching the search
void AdvancedSettingsWnd::RebuildRows(ListViewport vp) {
    int prevMore = rowList->GetCurrentSelection();
    if (!model->IsMore(prevMore)) {
        prevMore = -1;
    }
    int selItem = SelectedItemIdx();
    int selCmd = SelectedCmd();
    TempStr selArg = str::DupTemp(model->ArgAt(rowList->GetCurrentSelection()));
    int scrollY = rowList->scrollY;
    ShowHotkeyBar();
    if (IsHotkeyPage()) {
        // the hover's argument is a view of the chips about to go
        hover = HotkeyHover{};
        if (hotkeysDirty) {
            CollectHotkeyState(hotkeys);
            hotkeysDirty = false;
        }
        BuildHotkeyRows(hotkeys, hotkeyWords, hotkeyFilter, searchedKey, model->rows);
    } else if (len(words) > 0) {
        BuildSearchRows(items, words, model->rows);
    } else {
        BuildCategoryRows(items, category, model->rows, commonView);
    }
    rowList->SetModel(model, vp);
    MeasureRows();
    if (vp == ListViewport::Keep) {
        rowList->ScrollTo(scrollY);
    }
    int sel = selItem >= 0 ? FindPageRow(model->rows, selItem) : -1;
    if (model->IsMore(prevMore)) {
        sel = prevMore;
    }
    if (selCmd) {
        sel = FindCommandRow(model->rows, selCmd, selArg);
        sel = sel < 0 ? FindCommandRow(model->rows, selCmd) : sel;
    }
    rowList->SetCurrentSelection(sel);
    prevSel = sel;
    RelayoutInPlaceEditor();
    rowList->Invalidate();
}

void AdvancedSettingsWnd::SelectFirstSetting() {
    int sel = NextPageSettingRow(model->rows, -1, 1);
    rowList->SetCurrentSelection(sel);
    prevSel = sel;
}

void AdvancedSettingsWnd::QueryChanged() {
    CommitEditors();
    words.Reset();
    SplitFilterToWords(editSearch->GetTextTemp(), words);
    // the results span the categories: none is selected
    bool searching = len(words) > 0;
    catList->showFocusRing = searching;
    catList->SetCurrentSelection(searching ? -1 : category);
    RebuildRows(ListViewport::Reset);
    SelectFirstSetting();
}

void AdvancedSettingsWnd::ShowCategory(int cat) {
    CommitEditors();
    StopRecording();
    StopKeySearch();
    category = cat;
    catList->showFocusRing = false;
    catList->SetCurrentSelection(cat);
    // picking a category leaves the search
    if (len(words) > 0) {
        words.Reset();
        editSearch->SetText({});
    }
    rowList->SetCurrentSelection(-1);
    RebuildRows(ListViewport::Reset);
    SelectFirstSetting();
}

void AdvancedSettingsWnd::OnCategoryChanged() {
    int sel = catList->GetCurrentSelection();
    if (sel < 0 || (sel == category && len(words) == 0)) {
        return;
    }
    ShowCategory(sel);
}

void AdvancedSettingsWnd::OnRowSelectionChanged() {
    int sel = rowList->GetCurrentSelection();
    // a heading is not a row to land on: step over it the way the selection was going
    if (model->IsStatic(sel)) {
        int dir = sel >= prevSel ? 1 : -1;
        int next = NextPageSettingRow(model->rows, sel, dir);
        if (next < 0) {
            next = NextPageSettingRow(model->rows, sel, -dir);
        }
        rowList->SetCurrentSelection(next);
        if (next >= 0) {
            rowList->EnsureVisible(next);
        }
        // scrolled to the top: show the category title with its first row
        if (next >= 0 && dir < 0 && NextPageSettingRow(model->rows, next, -1) < 0) {
            rowList->ScrollTo(0);
        }
        sel = next;
    }
    prevSel = sel;
    // an editor of another setting commits; creating one can re-enter here with
    // the selection still on its row, which must not close it
    int selItem = SelectedItemIdx();
    if (editItemIdx >= 0 && editItemIdx != selItem) {
        CommitEditors();
    }
    rowList->Invalidate();
}

void AdvancedSettingsWnd::DrawRow(VirtListBox::DrawItemEvent* ev) {
    int i = ev->itemIndex;
    if (i < 0 || i >= len(model->rows)) {
        return;
    }
    // the selected row's control shows the keyboard focus while the keys are ours
    bool keys = rowList->HasFlag(vwfFocused) || (editSearch && HwndThreadFocus() == editSearch->hwnd);
    bool focused = ev->selected && keys && editItemIdx < 0;
    DrawPageRow(ev->gfx, model->rows[i], RowCtx(), RowRect(ev->itemRect), focused, highlighted);
}

void AdvancedSettingsWnd::FocusRows() {
    if (hwnd && rowList) {
        SetFocusTo(rowList);
        rowList->Invalidate();
    }
}

void AdvancedSettingsWnd::OnRowClicked(int lbIdx, Point pt) {
    if (gAdvancedSettingsWnd.Get() != this || lbIdx >= len(model->rows)) {
        return;
    }
    if (model->IsButton(lbIdx)) {
        ActivateRow(lbIdx);
        return;
    }
    if (model->CmdAt(lbIdx)) {
        OnCommandRowClicked(lbIdx, pt);
        return;
    }
    if (!model->ItemAt(lbIdx)) {
        return;
    }
    // a click on the row being typed in goes back to its text box
    if (editValue && model->rows[lbIdx].itemIdx == editItemIdx) {
        EditSetFocus(editValue);
        return;
    }
    FocusRows();
    PageRowParts parts = PartsOf(lbIdx);
    if (parts.swatch.Contains(pt)) {
        OpenColorPicker(lbIdx);
        return;
    }
    if (parts.ctrl.Contains(pt)) {
        ActivateRow(lbIdx);
    }
}

static void SettingColorPicked(MainWindow*, Color col) {
    if (auto* open = gAdvancedSettingsWnd.Get()) {
        open->ApplyPickedColor(col);
    }
}

// #aarrggbb settings: the description or the default says so
static bool ColorHasAlpha(SettingItem* item) {
    Color c;
    if (ParseColor(&c, item->defStr) && GetAlpha(c) != 0) {
        return true;
    }
    return str::Contains(item->comment, StrL("#aarrggbb"));
}

// the palette under a color's swatch; a pick applies like typed text
void AdvancedSettingsWnd::OpenColorPicker(int lbIdx) {
    SettingItem* item = model->ItemAt(lbIdx);
    if (!item || !SettingEnabled(item, items) || !IsMainWindowValidAndNotClosing(win)) {
        return;
    }
    CancelEditValue();
    Color current = kColorUnset;
    if (!ParseColor(&current, item->strVal)) {
        current = kColorUnset;
    }
    Rect swatch = PartsOf(lbIdx).swatch;
    Point pt = HwndClientToScreen(hwnd, swatch.TL());
    str::ReplaceWithCopy(&colorPickName, item->name);
    Str label = SettingLabelTemp(item->name, SettingCategoryOf(item->name));
    ShowColorSettingPopup(win, hwnd, Rect{pt.x, pt.y, swatch.dx, swatch.dy}, current, label, ColorHasAlpha(item),
                          MkFunc1(SettingColorPicked, win));
}

void AdvancedSettingsWnd::ApplyPickedColor(Color col) {
    int idx = -1;
    for (int i = 0; i < len(items) && len(colorPickName) > 0; i++) {
        if (str::Eq(items[i]->name, colorPickName)) {
            idx = i;
        }
    }
    if (idx < 0 || col == kColorUnset) {
        return;
    }
    SettingItem* item = items[idx];
    if (!ColorHasAlpha(item)) {
        col = MkRgb(GetRed(col), GetGreen(col), GetBlue(col));
    }
    Str reason;
    if (!ParseSettingText(item, SerializeColorTemp(col), SettingChoices::None, &reason)) {
        SetError(idx, reason);
        return;
    }
    ApplyPending();
}

// the second click of a fast double click on a switch
void AdvancedSettingsWnd::OnRowDoubleClicked() {
    int lbIdx = rowList->GetCurrentSelection();
    SettingItem* item = model->ItemAt(lbIdx);
    if (!item || SettingCtrlFor(item) != SettingCtrl::Switch) {
        return;
    }
    Point pt = GetCursorPosition();
    POINT p = {pt.x, pt.y};
    ScreenToClient(hwnd, &p);
    OnRowClicked(lbIdx, {p.x, p.y});
}

// change a setting the way its control does: flip a switch, open a list or a
// text box, or open the settings file
void AdvancedSettingsWnd::ActivateRow(int lbIdx) {
    if (model->IsButton(lbIdx) && model->rows[lbIdx].kind == PageRowKind::OpenHotkeys) {
        ShowHotkeysSettings(win);
        return;
    }
    if (model->IsMore(lbIdx)) {
        rowList->SetCurrentSelection(lbIdx);
        OnRowSelectionChanged();
        FocusRows();
        commonView = commonView == CommonView::Collapsed ? CommonView::Expanded : CommonView::Collapsed;
        RebuildRows(ListViewport::Keep);
        // Reveal the new rows without scrolling their button out of reach.
        rowList->EnsureVisible(len(model->rows) - 1);
        rowList->EnsureVisible(lbIdx);
        return;
    }
    if (model->CmdAt(lbIdx)) {
        BeginRecording(model->CmdAt(lbIdx), model->ArgAt(lbIdx));
        return;
    }
    SettingItem* item = model->ItemAt(lbIdx);
    if (!item || !SettingEnabled(item, items)) {
        return;
    }
    int idx = model->rows[lbIdx].itemIdx;
    switch (SettingCtrlFor(item)) {
        case SettingCtrl::Switch:
            item->boolVal = !item->boolVal;
            SetItemChanged(item);
            ApplyPending();
            return;
        case SettingCtrl::External:
            OpenSettingsFileInEditor();
            return;
        case SettingCtrl::ToolbarLayout:
            CommitEditors();
            ShowToolbarLayoutEditor(hwnd);
            return;
        case SettingCtrl::ThemeEditor:
            CommitEditors();
            ShowThemeEditor(hwnd);
            return;
        case SettingCtrl::Choice:
        case SettingCtrl::EditableChoice:
            if (SettingAllowsFontList(item))
                EditFontList(idx);
            else
                BeginEditEnum(idx);
            return;
        default:
            BeginEditValue(idx);
            return;
    }
}

void AdvancedSettingsWnd::SetError(int idx, Str reason) {
    errorItemIdx = idx;
    str::ReplaceWithCopy(&error, reason);
    MeasureRows();
    RelayoutInPlaceEditor();
    rowList->Invalidate();
}

void AdvancedSettingsWnd::ClearError() {
    if (errorItemIdx < 0) {
        return;
    }
    errorItemIdx = -1;
    str::FreePtr(&error);
    MeasureRows();
    RelayoutInPlaceEditor();
}

// writes the changed values into the settings, applies and saves them
void AdvancedSettingsWnd::ApplyPending() {
    ClearError();
    Color oldBg = ThemeWindowControlBackgroundColor();
    Str oldFonts = str::Dup(UiFontsSnapshotTemp());
    // applying can activate the main window; a focus the user moved there stays
    HWND focus = HwndThreadFocus();
    bool hadFocus = focus && (focus == hwnd || IsChild(hwnd, focus));
    FillDetectedEditor(items, detectedEditors);
    applying = true;
    bool didApply = ApplySettingItems(items);
    applying = false;
    bool fontsChanged = didApply && !str::Eq(oldFonts, UiFontsSnapshotTemp());
    str::Free(oldFonts);
    if (gAdvancedSettingsWnd.Get() != this) {
        return;
    }
    SyncFromSettings();
    if (didApply && ThemeWindowControlBackgroundColor() != oldBg) {
        UpdateTheme();
        MeasureRows();
        HwndInvalidate(hwnd);
    }
    if (fontsChanged) {
        ApplyFonts();
    }
    if (hadFocus) {
        KeepFocus();
    }
}

// UIFontName or UIFontSize changed: the side controls and the rows take the font now
void AdvancedSettingsWnd::ApplyFonts() {
    PlatformFont* side = DlgUiFont(kSideFontPx);
    editSearch->SetFont(side);
    editHotkeySearch->SetFont(side);
    catList->font = side;
    VirtButton* buttons[] = {btnOpenSettingsFile, btnRestricted, btnHelp, btnHotkeyFilter, btnHotkeyUndo};
    for (VirtButton* b : buttons) {
        if (b) {
            b->font = side;
            ApplyCtrlStyle(b, CtrlSurface::Dialog, side, GetDpi());
        }
    }
    rowList->font = PageValueFont();
    DoLayout();
    MeasureRows();
    RelayoutInPlaceEditor();
    HwndInvalidate(hwnd);
}

// the rows show the settings as they are now: after an apply, the command
// palette or the settings file changing them
void AdvancedSettingsWnd::SyncFromSettings() {
    hotkeysDirty = true;
    if (hotkeyUndo) {
        delete hotkeyUndo;
        hotkeyUndo = nullptr;
        btnHotkeyUndo->SetIsVisible(false);
        DoLayout();
    }
    for (int i = 0; i < len(items); i++) {
        if (i != editItemIdx) {
            SyncSettingItem(items[i]);
        }
    }
    RebuildRows(ListViewport::Keep);
}

// Delete puts the selected setting's default back
bool AdvancedSettingsWnd::RestoreSelectedDefault() {
    int lbIdx = rowList->GetCurrentSelection();
    int cmdId = model->CmdAt(lbIdx);
    if (cmdId) {
        // an argument's row has no defaults
        return len(model->ArgAt(lbIdx)) == 0 && ChangeHotkeys([cmdId] { return ResetHotkeys(cmdId); });
    }
    SettingItem* item = model->ItemAt(lbIdx);
    if (!item || !SettingEnabled(item, items)) {
        return false;
    }
    SettingCtrl ctrl = SettingCtrlFor(item);
    if (ctrl == SettingCtrl::External || ctrl == SettingCtrl::ThemeEditor) {
        return false;
    }
    CommitEditors();
    RestoreSettingDefault(item);
    SetItemChanged(item);
    ApplyPending();
    return true;
}

#ifdef SOLOKPDF_PDFIUM
enum SettingMenuAction {
    kCopySetting = 1,
    kEditSetting,
    kResetSetting
};

void AdvancedSettingsWnd::ShowRowMenu(int idx, Point pt) {
    if (model->CmdAt(idx)) {
        ShowCommandMenu(idx, pt);
        return;
    }
    SettingItem* item = model->ItemAt(idx);
    if (!item || editCreating) return;
    SettingCtrl ctrl = SettingCtrlFor(item);
    bool external = ctrl == SettingCtrl::External || ctrl == SettingCtrl::ThemeEditor;
    HWND owner = hwnd;
    HMENU menu = CreatePopupMenu();
    if (!external) {
        AppendMenuW(menu, MF_STRING, kCopySetting, CWStrTemp(Tr("Copy Setting")));
    }
    if (SettingEnabled(item, items)) {
        AppendMenuW(menu, MF_STRING, kEditSetting, CWStrTemp(Tr("Edit Setting")));
        if (!external && SettingDiffersFromDefault(item)) {
            AppendMenuW(menu, MF_STRING, kResetSetting, CWStrTemp(Tr("Restore Default Value")));
        }
    }
    pt = HwndClientToScreen(owner, pt);
    int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, owner, nullptr);
    DestroyMenu(menu);
    if (!cmd || gAdvancedSettingsWnd.Get() != this || hwnd != owner || !IsWindow(owner)) return;
    if (model->ItemAt(idx) != item) return;
    if (cmd == kCopySetting) {
        CopyTextToClipboard(fmt("%s = %s", item->name, FormatSettingValueTemp(item)));
        return;
    }
    rowList->SetCurrentSelection(idx);
    OnRowSelectionChanged();
    if (cmd == kEditSetting) ActivateRow(idx);
    if (cmd == kResetSetting) RestoreSelectedDefault();
}

void AdvancedSettingsWnd::OnRowMenu(VirtMouseEvent* ev) {
    int idx = rowList->ItemFromPoint(ev->pt);
    if (!model->ItemAt(idx) && !model->CmdAt(idx)) return;
    ev->didHandle = true;
    ShowRowMenu(idx, ev->ptWindow);
}

enum CommandMenuAction {
    kCopyShortcuts = 1,
    kAddShortcut,
    kRestoreShortcuts,
    // + the index in HotkeyState::chips
    kRemoveShortcut,
};

// a Hotkeys row: copy, add a key, remove one, restore the defaults
void AdvancedSettingsWnd::ShowCommandMenu(int idx, Point pt) {
    int cmdId = model->CmdAt(idx);
    TempStr arg = model->ArgAt(idx);
    HWND owner = hwnd;
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, kCopyShortcuts, CWStrTemp(Tr("Copy Shortcuts")));
    AppendMenuW(menu, MF_STRING, kAddShortcut, CWStrTemp(Tr("Add Shortcut")));
    for (int i = 0; i < len(hotkeys.chips); i++) {
        if (hotkeys.chips[i].cmdId == cmdId && str::Eq(hotkeys.chips[i].arg, arg)) {
            TempStr label = fmt(Tr("Remove %s").s, HotkeyChipLabelTemp(hotkeys.chips[i]));
            AppendMenuW(menu, MF_STRING, kRemoveShortcut + i, CWStrTemp(ToWStrTemp(label)));
        }
    }
    if (len(arg) == 0 && HotkeyCustomized(hotkeys, cmdId)) {
        AppendMenuW(menu, MF_STRING, kRestoreShortcuts, CWStrTemp(Tr("Restore Default Shortcuts")));
    }
    pt = HwndClientToScreen(owner, pt);
    int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, owner, nullptr);
    DestroyMenu(menu);
    if (!cmd || gAdvancedSettingsWnd.Get() != this || hwnd != owner || !IsWindow(owner)) return;
    if (cmd == kCopyShortcuts) {
        // "CmdFindFirst ctrl-f, f3", as the settings file spells them
        str::Builder b;
        b.Append(len(arg) > 0 ? fmt("[%s %s]", GetCommandName(cmdId), arg) : GetCommandName(cmdId));
        Str sep = StrL(" ");
        for (const HotkeyChip& chip : hotkeys.chips) {
            if (chip.cmdId != cmdId || !str::Eq(chip.arg, arg) || chip.isPending) continue;
            b.Append(sep);
            b.Append(ShortcutToGpuiStroke(chip.key));
            sep = StrL(", ");
        }
        CopyTextToClipboard(ToStrTemp(b));
        return;
    }
    idx = FindCommandRow(model->rows, cmdId, arg);
    if (idx < 0) return;
    rowList->SetCurrentSelection(idx);
    OnRowSelectionChanged();
    if (cmd == kAddShortcut) {
        BeginRecording(cmdId, arg);
    } else if (cmd == kRestoreShortcuts) {
        ChangeHotkeys([cmdId] { return ResetHotkeys(cmdId); });
    } else if (cmd >= kRemoveShortcut && cmd - kRemoveShortcut < len(hotkeys.chips)) {
        HotkeyChip chip = hotkeys.chips[cmd - kRemoveShortcut];
        chip.arg = str::DupTemp(chip.arg);
        ChangeHotkeys([&chip] { return RemoveHotkey(chip); });
    }
}
#endif

//--- the Hotkeys page

bool AdvancedSettingsWnd::IsHotkeyPage() {
    return category == kCatHotkeys && len(words) == 0;
}

int AdvancedSettingsWnd::SelectedCmd() {
    return model->CmdAt(rowList->GetCurrentSelection());
}

// the Hotkeys page's search and filter sit above its rows
void AdvancedSettingsWnd::ShowHotkeyBar() {
    bool show = IsHotkeyPage();
    if (btnHotkeyUndo) btnHotkeyUndo->SetIsVisible(show && hotkeyUndo);
    if (!hotkeyBar || editHotkeySearch->IsVisible() == show) {
        return;
    }
    hotkeyBar->SetVisibility(show ? Visibility::Visible : Visibility::Collapse);
    editHotkeySearch->SetIsVisible(show);
    btnKeySearch->SetIsVisible(show);
    btnHotkeyFilter->SetIsVisible(show);
    if (!show) {
        StopKeySearch();
        SetHover({});
    }
    DoLayout();
    HwndInvalidate(hwnd);
}

void AdvancedSettingsWnd::HotkeyQueryChanged() {
    if (capturingSearchKey) {
        return;
    }
    StopRecording();
    searchedKey = {};
    btnKeySearch->SetSelected(false);
    hotkeyWords.Reset();
    SplitFilterToWords(editHotkeySearch->GetTextTemp(), hotkeyWords);
    RebuildRows(ListViewport::Reset);
    SelectFirstSetting();
}

void AdvancedSettingsWnd::StopKeySearch() {
    if (!capturingSearchKey) {
        return;
    }
    capturingSearchKey = false;
    EditSetCueText(editHotkeySearch, Tr("Search hotkeys"));
    btnKeySearch->SetSelected(searchedKey.vk != 0);
}

void AdvancedSettingsWnd::OnKeySearch(VirtMouseEvent*) {
    if (capturingSearchKey || searchedKey.vk) {
        StopKeySearch();
        editHotkeySearch->SetText({});
        HotkeyQueryChanged();
        SetFocusTo(editHotkeySearch);
        return;
    }
    StopRecording();
    editHotkeySearch->SetText({});
    capturingSearchKey = true;
    EditSetCueText(editHotkeySearch, Tr("Press keys..."));
    btnKeySearch->SetSelected(true);
    SetFocusTo(btnKeySearch);
}

bool AdvancedSettingsWnd::HandleKeySearch(KeyEvent* ev) {
    if (ev->hwnd != hwnd || !vroot || vroot->focused != btnKeySearch) {
        StopKeySearch();
        return false;
    }
    KeyShortcut key;
    if (ev->vkey == VK_ESCAPE) {
        StopKeySearch();
    } else if (HotkeyFromKeyDown(ev->vkey, ev->isCtrl, ev->isShift, ev->isAlt, key)) {
        SearchHotkey(key);
    }
    ev->didHandle = true;
    return true;
}

void AdvancedSettingsWnd::SearchHotkey(const KeyShortcut& key) {
    searchedKey = key;
    hotkeyWords.Reset();
    capturingSearchKey = true;
    editHotkeySearch->SetText(HotkeyKeyLabelTemp(key));
    StopKeySearch();
    RebuildRows(ListViewport::Reset);
    SelectFirstSetting();
}

void AdvancedSettingsWnd::UpdateKeySearchIcon() {
    constexpr char kKeyboardSvg[] =
        R"(<svg width="24" height="24" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round"><rect x="2" y="5" width="20" height="14" rx="2"/><path d="M6 9h.01M10 9h.01M14 9h.01M18 9h.01M6 13h.01M10 13h.01M14 13h.01M18 13h.01M8 16h8"/></svg>)";
    int dpi = GetDpi();
    int px = ChromeIconPx(dpi);
    btnKeySearch->pixmap = GetCachedPixmapForSvg(StrL(kKeyboardSvg), px, px, ThemeWindowTextColor());
    btnKeySearch->padding = IconButtonPadding(dpi);
    ApplyCtrlStyle(btnKeySearch, CtrlSurface::Dialog, dpi);
    btnKeySearch->Invalidate();
}

static Str HotkeyFilterLabel(HotkeyFilter filter) {
    switch (filter) {
        case HotkeyFilter::Assigned:
            return Tr("Assigned");
        case HotkeyFilter::Unassigned:
            return Tr("Unassigned");
        case HotkeyFilter::Customized:
            return Tr("Customized only");
        case HotkeyFilter::Conflicts:
            return Tr("Conflicts");
        default:
            return Tr("All");
    }
}

void AdvancedSettingsWnd::SetHotkeyFilter(HotkeyFilter filter) {
    StopRecording();
    StopKeySearch();
    hotkeyFilter = filter;
    Str label = HotkeyFilterLabel(filter);
    btnHotkeyFilter->SetText(label);
    btnHotkeyFilter->SetUiaName(fmt("%s: %s", Tr("Filter hotkeys"), label));
    RebuildRows(ListViewport::Reset);
    SelectFirstSetting();
    DoLayout();
}

void AdvancedSettingsWnd::OnHotkeyFilter(VirtMouseEvent*) {
    StopKeySearch();
    constexpr HotkeyFilter filters[] = {HotkeyFilter::All, HotkeyFilter::Assigned, HotkeyFilter::Unassigned,
                                        HotkeyFilter::Customized, HotkeyFilter::Conflicts};
    HMENU menu = CreatePopupMenu();
    for (int i = 0; i < dimofi(filters); i++) {
        UINT flags = MF_STRING | (filters[i] == hotkeyFilter ? MF_CHECKED : MF_UNCHECKED);
        AppendMenuW(menu, flags, i + 1, CWStrTemp(HotkeyFilterLabel(filters[i])));
    }
    Rect r = btnHotkeyFilter->bounds;
    Point pt = HwndClientToScreen(hwnd, {r.x, r.Bottom()});
    int id = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, nullptr);
    DestroyMenu(menu);
    if (id > 0 && id <= dimofi(filters) && gAdvancedSettingsWnd.Get() == this) {
        SetHotkeyFilter(filters[id - 1]);
    }
}

// "+": the next key pressed in this window goes to the command. A command that
// takes an argument gets a text box for it: "4" there makes the key run
// "CmdScrollDown 4", which then has a row of its own.
void AdvancedSettingsWnd::BeginRecording(int cmdId, Str arg) {
    CommitEditors();
    if (gAdvancedSettingsWnd.Get() != this || !cmdId) {
        return;
    }
    int idx = FindCommandRow(model->rows, cmdId, arg);
    if (idx < 0) {
        return;
    }
    StopKeySearch();
    StopRecording();
    recordingCmd = cmdId;
    recordingArg = str::Dup(arg);
    rowList->SetCurrentSelection(idx);
    rowList->EnsureVisible(idx);
    OnRowSelectionChanged();
    FocusRows();
    if (len(arg) == 0 && CommandTakesArgs(cmdId)) {
        Edit::CreateArgs args;
        args.parent = hwnd;
        args.font = PageValueFont();
        args.ctrlSurface = CtrlSurface::Dialog;
        args.isRtl = IsUIRtl();
        auto* c = new Edit();
        if (c->Create(args)) {
            EditSetCueText(c, Tr("Argument"));
            HwndSetUiaName(c->hwnd, fmt(Tr("Argument of %s").s, HotkeyCmdLabel(cmdId)));
            editHotkeyArg = c;
        } else {
            delete c;
        }
        RelayoutArgBox();
    }
    rowList->Invalidate();
}

bool AdvancedSettingsWnd::IsRecording(int cmdId, Str arg) {
    return recordingCmd && recordingCmd == cmdId && str::Eq(recordingArg, arg);
}

void AdvancedSettingsWnd::RelayoutArgBox() {
    if (!editHotkeyArg) {
        return;
    }
    int idx = FindCommandRow(model->rows, recordingCmd, recordingArg);
    Rect r = idx >= 0 ? PartsOf(idx).argBox : Rect();
    if (r.IsEmpty()) {
        ShowWindow(editHotkeyArg->hwnd, SW_HIDE);
        return;
    }
    SetWindowPos(editHotkeyArg->hwnd, HWND_TOP, r.x, r.y, r.dx, r.dy, SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

void AdvancedSettingsWnd::StopRecording() {
    if (!recordingCmd) {
        return;
    }
    recordingCmd = 0;
    str::FreePtr(&recordingArg);
    if (editHotkeyArg) {
        bool hadFocus = GetFocus() == editHotkeyArg->hwnd;
        delete editHotkeyArg;
        editHotkeyArg = nullptr;
        if (hadFocus) {
            FocusRows();
        }
    }
    rowList->Invalidate();
}

bool AdvancedSettingsWnd::RecordKey(const KeyShortcut& key, HotkeyBinding binding) {
    int cmdId = recordingCmd;
    if (!cmdId) {
        return false;
    }
    TempStr arg = str::DupTemp(recordingArg);
    if (editHotkeyArg) {
        arg = editHotkeyArg->GetTextTemp();
        str::TrimWsBoth(arg);
    }
    StopRecording();
    return ChangeHotkeys([cmdId, &key, arg, binding] { return AddHotkey(cmdId, key, arg, binding); });
}

// While recording, a key is the shortcut; Esc cancels. Focus gone elsewhere
// (the search box) cancels too, so typing there doesn't record.
bool AdvancedSettingsWnd::HandleRecordingKey(KeyEvent* ev) {
    // typing the argument; Enter goes back to record the key
    if (editHotkeyArg && ev->hwnd == editHotkeyArg->hwnd) {
        if (ev->vkey == VK_ESCAPE) {
            ev->didHandle = true;
            StopRecording();
        } else if (ev->vkey == VK_RETURN) {
            ev->didHandle = true;
            FocusRows();
        }
        return ev->didHandle;
    }
    if (ev->hwnd != hwnd) {
        StopRecording();
        return false;
    }
    ev->didHandle = true;
    if (ev->vkey == VK_ESCAPE) {
        StopRecording();
        return true;
    }
    KeyShortcut key;
    if (HotkeyFromKeyDown(ev->vkey, ev->isCtrl, ev->isShift, ev->isAlt, key)) {
        RecordKey(key, HotkeyBinding::DeferConflict);
    }
    return true;
}

// x removes its key, + records one, the reset icon restores the defaults
void AdvancedSettingsWnd::OnCommandRowClicked(int lbIdx, Point pt) {
    FocusRows();
    int cmdId = model->CmdAt(lbIdx);
    TempStr arg = model->ArgAt(lbIdx);
    PageRowParts p = PartsOf(lbIdx);
    for (int i = 0; i < p.nChips; i++) {
        HotkeyChip chip = hotkeys.chips[p.chipIdx[i]];
        if (!p.chipRemove[i].Contains(pt)) {
            if (chip.hasConflict && p.chips[i].Contains(pt)) {
                StopRecording();
                SetHotkeyFilter(HotkeyFilter::All);
                SearchHotkey(chip.key);
                return;
            }
            continue;
        }
        StopRecording();
        chip.arg = str::DupTemp(chip.arg);
        ChangeHotkeys([&chip] { return RemoveHotkey(chip); });
        return;
    }
    if (p.add.Contains(pt)) {
        if (IsRecording(cmdId, arg)) {
            StopRecording();
        } else {
            BeginRecording(cmdId, arg);
        }
        return;
    }
    if (p.reset.Contains(pt) && len(arg) == 0 && HotkeyCustomized(hotkeys, cmdId)) {
        StopRecording();
        ChangeHotkeys([cmdId] { return ResetHotkeys(cmdId); });
        return;
    }
    if (!p.recording.Contains(pt)) {
        StopRecording();
    }
}

void AdvancedSettingsWnd::SetHover(HotkeyHover h) {
    if (h.cmdId == hover.cmdId && str::Eq(h.arg, hover.arg) && h.part == hover.part && h.chip == hover.chip) {
        return;
    }
    hover = h;
    rowList->Invalidate();
}

// whether the keyboard is in this window
bool AdvancedSettingsWnd::KeepsFocus() {
    HWND focus = HwndThreadFocus();
    return focus && (focus == hwnd || IsChild(hwnd, focus));
}

// An add, remove or reset applies and saves at once (Hotkeys.cpp); the rows
// show the new keys and the keyboard stays here.
template <typename Fn>
bool AdvancedSettingsWnd::ChangeHotkeys(Fn change) {
    bool hadFocus = KeepsFocus();
    auto* before = new HotkeySnapshot();
    applying = true;
    bool changed = change();
    if (gAdvancedSettingsWnd.Get() != this) {
        delete before;
        return changed;
    }
    applying = false;
    if (changed) {
        hotkeysDirty = true;
        delete hotkeyUndo;
        hotkeyUndo = before;
        btnHotkeyUndo->SetIsVisible(true);
        DoLayout();
    } else {
        delete before;
    }
    RebuildRows(ListViewport::Keep);
    if (hadFocus && KeepFocus()) {
        FocusRows();
    }
    return changed;
}

void AdvancedSettingsWnd::UndoHotkeyEdit(VirtMouseEvent*) {
    if (!hotkeyUndo) return;
    HotkeySnapshot* previous = hotkeyUndo;
    hotkeyUndo = nullptr;
    StopRecording();
    StopKeySearch();
    applying = true;
    previous->Restore();
    delete previous;
    if (gAdvancedSettingsWnd.Get() != this) return;
    applying = false;
    hotkeysDirty = true;
    btnHotkeyUndo->SetIsVisible(false);
    RebuildRows(ListViewport::Keep);
    DoLayout();
    FocusRows();
}

//--- in-place editors

// where an editor covers the setting's control, in window coords
Rect AdvancedSettingsWnd::EditorRect(int idx) {
    int lbIdx = FindPageRow(model->rows, idx);
    int selected = rowList->GetCurrentSelection();
    if (selected >= 0 && model->rows[selected].itemIdx == idx) {
        lbIdx = selected;
    }
    if (lbIdx < 0) {
        return {};
    }
    rowList->EnsureVisible(lbIdx);
    return PartsOf(lbIdx).ctrl;
}

void AdvancedSettingsWnd::BeginEditValue(int idx) {
    CancelEditValue();
    SettingItem* item = items[idx];
    Rect r = EditorRect(idx);
    if (r.IsEmpty()) {
        return;
    }
    Edit::CreateArgs args;
    args.parent = hwnd;
    args.font = PageValueFont();
    args.ctrlSurface = CtrlSurface::Dialog;
    args.isRtl = IsUIRtl();
    args.text = FormatSettingValueTemp(item);
    auto* c = new Edit();
    editCreating = true;
    pendingCancelEdit = false;
    HWND ok = c->Create(args);
    if (!ok) {
        editCreating = false;
        delete c;
        if (pendingCancelEdit) {
            pendingCancelEdit = false;
            CancelEditValue();
        }
        return;
    }
    editValue = c;
    editItemIdx = idx;
    c->onKillFocus = MkMethod0<AdvancedSettingsWnd, &AdvancedSettingsWnd::OnEditValueKillFocus>(this);
    HwndSetUiaName(c->hwnd, SettingLabelTemp(item->name, SettingCategoryOf(item->name)));
    SetWindowPos(c->hwnd, HWND_TOP, r.x, r.y, r.dx, r.dy, SWP_SHOWWINDOW);
    EditSelectAll(c);
    EditSetFocus(c);
    rowList->Invalidate();
    editCreating = false;
    if (pendingCancelEdit) {
        pendingCancelEdit = false;
        CancelEditValue();
    }
}

// closes the text box without changing the setting
void AdvancedSettingsWnd::CancelEditValue() {
    if (editCreating) {
        pendingCancelEdit = true;
        return;
    }
    CloseEnumEdit(true);
    if (!editValue) {
        return;
    }
    auto* tmp = editValue;
    editValue = nullptr;
    editItemIdx = -1;
    // the focus in the edit goes to the rows; one a click gave to another window stays
    if (HwndMoveFocus(hwnd, hwnd)) {
        FocusRows();
    }
    delete tmp;
    rowList->Invalidate();
}

// The typed text becomes the setting. A refused one keeps the old value, says
// why under the row and returns false
bool AdvancedSettingsWnd::CommitEditValue() {
    if (!editValue || editCreating) {
        return true;
    }
    int idx = editItemIdx;
    SettingItem* item = items[idx];
    TempStr text = editValue->GetTextTemp();
    Str reason;
    bool ok = ParseSettingText(item, text, SettingChoices::None, &reason);
    CancelEditValue();
    if (!ok) {
        SetError(idx, reason);
        return false;
    }
    ApplyPending();
    return true;
}

static Rect CenterDropDownIn(DropDown* dd, Rect r) {
    int dy = HwndWindowRect(dd->hwnd).dy;
    r.y += (r.dy - dy) / 2;
    return r;
}

struct FontListWnd : WindowBase {
    ListBoxModelStrings* model = nullptr;
    VirtListBox* list = nullptr;
    DropDown* picker = nullptr;
    VirtButton* add = nullptr;
    VirtButton* remove = nullptr;
    VirtButton* up = nullptr;
    VirtButton* down = nullptr;
    StrVec fonts;
    Str* result = nullptr;
    bool* accepted = nullptr;

    bool Create(HWND owner, Str title, Str value);
    void UpdateButtons();
    void FilterFonts();
    void Select(int idx);
    void Move(int offset);
    void Add(VirtMouseEvent*);
    void Remove(VirtMouseEvent*);
    void Up(VirtMouseEvent*) { Move(-1); }
    void Down(VirtMouseEvent*) { Move(1); }
    void Cancel(VirtMouseEvent*) { ScheduleDelete(); }
    void Apply(VirtMouseEvent*);
};

void FontListWnd::UpdateButtons() {
    int idx = list->GetCurrentSelection();
    remove->SetIsEnabled(idx >= 0);
    up->SetIsEnabled(idx > 0);
    down->SetIsEnabled(idx >= 0 && idx + 1 < len(model->strings));
    add->SetIsEnabled(len(picker->items) > 0 && (CbGetCurrentSelection(picker) >= 0 || len(picker->GetTextTemp()) > 0));
}

void FontListWnd::FilterFonts() {
    Str text = picker->GetTextTemp();
    StrVec shown;
    for (Str font : fonts) {
        if (IsSafeEbookFontName(font) && model->strings.FindI(font) < 0 && (!len(text) || str::ContainsI(font, text))) {
            shown.Append(font);
        }
    }
    picker->SetItemsKeepText(shown);
    UpdateButtons();
    if (len(text) > 0 && picker->IsFocused() && !CbIsDropped(picker)) {
        SendMessageW(picker->hwnd, CB_SHOWDROPDOWN, TRUE, 0);
    }
}

void FontListWnd::Select(int idx) {
    list->SetModel(model, ListViewport::Keep);
    list->SetCurrentSelection(idx);
    if (idx >= 0) list->EnsureVisible(idx);
    UpdateButtons();
}

void FontListWnd::Move(int offset) {
    int idx = list->GetCurrentSelection();
    int next = idx + offset;
    if (idx < 0 || next < 0 || next >= len(model->strings)) return;
    Str name = str::DupTemp(model->strings[idx]);
    model->strings.RemoveAt(idx);
    model->strings.InsertAt(next, name);
    Select(next);
}

void FontListWnd::Add(VirtMouseEvent*) {
    int idx = CbGetCurrentSelection(picker);
    if (idx < 0) idx = picker->items.FindI(picker->GetTextTemp());
    if (idx < 0 && len(picker->items) > 0) idx = 0;
    if (idx < 0 || model->strings.FindI(picker->items[idx]) >= 0) return;
    model->strings.Append(picker->items[idx]);
    picker->SetText({});
    FilterFonts();
    Select(len(model->strings) - 1);
}

void FontListWnd::Remove(VirtMouseEvent*) {
    int idx = list->GetCurrentSelection();
    if (idx < 0) return;
    model->strings.RemoveAt(idx);
    FilterFonts();
    Select(std::min(idx, len(model->strings) - 1));
}

void FontListWnd::Apply(VirtMouseEvent*) {
    if (deleteScheduled) return;
    *result = Join(&model->strings, StrL(", "));
    *accepted = true;
    ScheduleDelete();
}

bool FontListWnd::Create(HWND owner, Str title, Str value) {
    PlatformFont* font = DlgUiFont(kToolDlgTextFontPx);
    if (!CreateToolDialog(this, owner, title, font, ThemeWindowTextColor(), ThemeWindowControlBackgroundColor())) {
        return false;
    }
    auto* box = new VBox();
    box->alignCross = CrossAxisAlign::Stretch;
    box->AddChild(NewDlgSection(
        NewDlgLabel(Tr("Fonts in priority order. Empty uses Default."), font, TextRole::Muted, kToolDlgLineDy)));
    list = NewDlgList(GetDpi(), font);
    list->idealSizeLines = 5;
    list->SetUiaName(Tr("Font priority"));
    model = new ListBoxModelStrings();
    if (!str::EqI(value, StrL("automatic"))) SplitFontNames(model->strings, value);
    list->SetModel(model);
    box->AddChild(NewDlgListBox(list));

    auto* order = NewDlgRow();
    up = NewDlgButton(hwnd, Tr("Move Up"), font, CtrlButton::Secondary);
    down = NewDlgButton(hwnd, Tr("Move Down"), font, CtrlButton::Secondary);
    remove = NewDlgButton(hwnd, Tr("Remove"), font, CtrlButton::Secondary);
    up->onClick = MkMethod1<FontListWnd, VirtMouseEvent*, &FontListWnd::Up>(this);
    down->onClick = MkMethod1<FontListWnd, VirtMouseEvent*, &FontListWnd::Down>(this);
    remove->onClick = MkMethod1<FontListWnd, VirtMouseEvent*, &FontListWnd::Remove>(this);
    order->AddChild(up);
    order->AddChild(down);
    order->AddChild(remove);
    box->AddChild(NewDlgSection(order));

    auto* row = NewDlgRow();
    DropDown::CreateArgs args;
    args.parent = hwnd;
    args.font = font;
    args.ctrlSurface = CtrlSurface::Dialog;
    args.isEditable = true;
    picker = new DropDown();
    picker->Create(args);
    HwndSetUiaName(picker->hwnd, Tr("Installed fonts"));
    CollectInstalledFonts(fonts);
    picker->onTextChanged = MkMethod0<FontListWnd, &FontListWnd::FilterFonts>(this);
    picker->onSelectionChanged = MkMethod0<FontListWnd, &FontListWnd::UpdateButtons>(this);
    add = NewDlgButton(hwnd, Tr("Add"), font, CtrlButton::Secondary);
    add->onClick = MkMethod1<FontListWnd, VirtMouseEvent*, &FontListWnd::Add>(this);
    row->AddChild(picker, 1);
    row->AddChild(add);
    box->AddChild(NewDlgSection(row));

    auto* cancel = NewDlgButton(hwnd, Tr("Cancel"), font, CtrlButton::Secondary);
    auto* apply = NewDlgButton(hwnd, Tr("Apply"), font, CtrlButton::Primary);
    cancel->onClick = MkMethod1<FontListWnd, VirtMouseEvent*, &FontListWnd::Cancel>(this);
    apply->onClick = MkMethod1<FontListWnd, VirtMouseEvent*, &FontListWnd::Apply>(this);
    box->AddChild(NewDlgFooter(cancel, apply));
    list->onSelectionChanged = MkMethod0<FontListWnd, &FontListWnd::UpdateButtons>(this);
    layout = box;
    FilterFonts();
    Select(len(model->strings) ? 0 : -1);
    SizeToLayout(this, layout, DpiScale(420), 0, owner);
    UpdateTheme();
    SetIsVisible(true);
    HwndSetFocus(picker->hwnd);
    return true;
}

void AdvancedSettingsWnd::EditFontList(int idx) {
    CommitEditors();
    SettingItem* item = items[idx];
    Str name = str::Dup(item->name);
    defer {
        str::Free(name);
    };
    Str result;
    bool accepted = false;
    auto* dlg = new FontListWnd();
    dlg->result = &result;
    dlg->accepted = &accepted;
    dlg->closeOnEsc = true;
    dlg->onClose = MkFunc1Void<WindowBase::CloseEvent*>(
        [](WindowBase::CloseEvent* ev) { ((WindowBase*)ev->e->self)->ScheduleDelete(); });
    if (!dlg->Create(hwnd, SettingLabelTemp(name, SettingCategoryOf(name)), item->strVal)) {
        delete dlg;
        return;
    }
    RunModalWindow(dlg->hwnd, hwnd);
    defer {
        str::Free(result);
    };
    if (!accepted || gAdvancedSettingsWnd.Get() != this) return;
    for (SettingItem* current : items) {
        if (!str::Eq(current->name, name)) continue;
        Str value = result;
        if (!len(value) && str::Eq(name, StrL("TreeFontName"))) value = StrL("automatic");
        str::ReplaceWithCopy(&current->strVal, value);
        SetItemChanged(current);
        ApplyPending();
        break;
    }
}

void AdvancedSettingsWnd::BeginEditEnum(int idx) {
    CancelEditValue();
    SettingItem* item = items[idx];
    Rect r = EditorRect(idx);
    if (r.IsEmpty()) {
        return;
    }
    CollectSettingChoices(item, detectedEditors, choices);
    DropDown::CreateArgs args;
    args.parent = hwnd;
    args.font = PageValueFont();
    args.isEditable = SettingCtrlFor(item) == SettingCtrl::EditableChoice;
    args.ctrlSurface = CtrlSurface::Dialog;
    auto* c = new DropDown();
    // Create and CB_SHOWDROPDOWN pump messages that can re-enter CancelEditValue
    editCreating = true;
    pendingCancelEdit = false;
    HWND ok = c->Create(args);
    if (!ok) {
        editCreating = false;
        delete c;
        if (pendingCancelEdit) {
            pendingCancelEdit = false;
            CancelEditValue();
        }
        return;
    }
    c->SetItems(choices.labels);
    if (choices.sel >= 0) {
        CbSetCurrentSelection(c, choices.sel);
    } else if (args.isEditable) {
        c->SetText(SettingValueLabelTemp(item, len(detectedEditors) > 0 ? detectedEditors[0] : Str()));
    }
    c->onSelectionChanged = MkMethod0<AdvancedSettingsWnd, &AdvancedSettingsWnd::OnEnumSelectionChanged>(this);
    if (choices.kind == SettingChoices::Font) {
        c->onTextChanged = MkMethod0<AdvancedSettingsWnd, &AdvancedSettingsWnd::FilterChoices>(this);
    }
    c->onCloseUp = MkMethod0<AdvancedSettingsWnd, &AdvancedSettingsWnd::OnEnumDropDownClosed>(this);
    dropDownValue = c;
    editItemIdx = idx;
    r = CenterDropDownIn(c, r);
    HwndSetUiaName(c->hwnd, SettingLabelTemp(item->name, SettingCategoryOf(item->name)));
    SetWindowPos(c->hwnd, HWND_TOP, r.x, r.y, r.dx, r.dy, SWP_SHOWWINDOW);
    HwndSetFocus(c->hwnd);
    SendMessageW(c->hwnd, CB_SHOWDROPDOWN, TRUE, 0);
    rowList->Invalidate();
    editCreating = false;
    if (pendingCancelEdit) {
        pendingCancelEdit = false;
        CancelEditValue();
    }
}

// Closing the combo's list can activate the main window, or leave no focus. Put
// the user back in this dialog, on an open editor; another app's focus stays
bool AdvancedSettingsWnd::KeepFocus() {
    if (gAdvancedSettingsWnd.Get() != this || !hwnd || !IsMainWindowValid(win)) {
        return false;
    }
    HWND to = hwnd;
    if (dropDownValue && dropDownValue->hwnd) {
        to = dropDownValue->hwnd;
    } else if (editValue && editValue->hwnd) {
        to = editValue->hwnd;
    }
    if (HwndThreadFocus() == to || (!HwndMoveFocus(win->hwndFrame, to) && !HwndMoveFocus(nullptr, to))) {
        return false;
    }
    RaiseAppWindow(hwnd, WindowRaise::RestoreForeground);
    return true;
}

void AdvancedSettingsWnd::RelayoutInPlaceEditor() {
    RelayoutArgBox();
    if (editItemIdx < 0 || editCreating) {
        return;
    }
    int lbIdx = FindPageRow(model->rows, editItemIdx);
    Rect r = lbIdx >= 0 ? PartsOf(lbIdx).ctrl : Rect();
    HWND h = editValue ? editValue->hwnd : (dropDownValue ? dropDownValue->hwnd : nullptr);
    if (!h) {
        return;
    }
    // scrolled out of view: hidden until it's back
    if (r.IsEmpty()) {
        ShowWindow(h, SW_HIDE);
        return;
    }
    if (dropDownValue) {
        r = CenterDropDownIn(dropDownValue, r);
    }
    SetWindowPos(h, HWND_TOP, r.x, r.y, r.dx, r.dy, SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

void AdvancedSettingsWnd::PostedRefocusEditValue() {
    if (gAdvancedSettingsWnd.Get() != this || !editValue || !editValue->hwnd) {
        return;
    }
    // the on-screen keyboard or another app took the focus; a window of ours that took it keeps it
    HwndRefocusWhenActive(editValue->hwnd);
}

// destroying the combo can activate the main window after we return
void AdvancedSettingsWnd::PostedKeepFocus() {
    if (KeepFocus()) {
        FocusRows();
    }
}

// leaving the text box for another window commits it, like Enter; the
// dialog's own controls commit it when they act (a row, a category, Tab)
void AdvancedSettingsWnd::OnEditValueKillFocus() {
    if (!editValue || editCreating) {
        return;
    }
    HWND next = GetFocus();
    if (next == editValue->hwnd) {
        return;
    }
    if (!next || HwndIsOnScreenKeyboard(next)) {
        auto fn = MkMethod0<AdvancedSettingsWnd, &AdvancedSettingsWnd::PostedRefocusEditValue>(this);
        uitask::Post(fn, "AdvSettingsRefocusEdit");
        return;
    }
    if (hwnd && (next == hwnd || IsChild(hwnd, next))) {
        return;
    }
    CommitEditValue();
}

// a pick with the mouse closes the list; dispose of the combo after its notification
void AdvancedSettingsWnd::OnEnumSelectionChanged() {
    KeepFocus();
    auto fn = MkMethod0<AdvancedSettingsWnd, &AdvancedSettingsWnd::CheckDropDownClosed>(this);
    uitask::Post(fn, "AdvSettingsCheckDropDownClosed");
}

void AdvancedSettingsWnd::OnEnumDropDownClosed() {
    // CBN_CLOSEUP is when Windows hands activation to whoever it thinks owned
    // the list (often the main window). Take it back now
    KeepFocus();
    auto fn = MkMethod0<AdvancedSettingsWnd, &AdvancedSettingsWnd::CheckDropDownClosed>(this);
    uitask::Post(fn, "AdvSettingsCheckDropDownClosed");
}

void AdvancedSettingsWnd::FilterChoices() {
    if (!dropDownValue || editItemIdx < 0 || choices.kind != SettingChoices::Font) {
        return;
    }
    TempStr text = dropDownValue->GetTextTemp();
    Str prefix;
    int comma = SettingAllowsFontList(items[editItemIdx]) ? str::LastIndexOfChar(text, ',') : -1;
    if (comma >= 0) {
        prefix = Str(text.s, comma + 1);
        text = Str(text.s + comma + 1, len(text) - comma - 1);
        str::TrimWsBoth(text);
    }
    StrVec shown;
    // Default is a whole setting value, so offer only fonts after a comma.
    for (int i = comma >= 0 ? 1 : 0; i < len(choices.labels); i++) {
        Str label = choices.labels[i];
        if (len(text) > 0 && !str::ContainsI(label, text)) continue;
        shown.Append(comma >= 0 ? fmt("%s %s", prefix, label) : label);
    }
    dropDownValue->SetItemsKeepText(shown);
    if (!CbIsDropped(dropDownValue)) {
        SendMessageW(dropDownValue->hwnd, CB_SHOWDROPDOWN, TRUE, 0);
    }
}

void AdvancedSettingsWnd::CheckDropDownClosed() {
    if (gAdvancedSettingsWnd.Get() != this || !dropDownValue) {
        return;
    }
    bool droppedDown = SendMessageW(dropDownValue->hwnd, CB_GETDROPPEDSTATE, 0, 0) != 0;
    if (!droppedDown) {
        CloseEnumEdit(true);
    }
}

// keepValue: the picked or typed choice becomes the setting; otherwise nothing changes
void AdvancedSettingsWnd::CloseEnumEdit(bool keepValue) {
    if (editCreating) {
        pendingCancelEdit = true;
        return;
    }
    if (!dropDownValue) {
        return;
    }
    auto* tmp = dropDownValue;
    dropDownValue = nullptr;
    int idx = editItemIdx;
    editItemIdx = -1;
    SettingItem* item = items[idx];
    Str reason;
    bool ok = true;
    if (keepValue) {
        // the list may be filtered (FilterChoices): its items index into choices by label
        int sel = CbGetCurrentSelection(tmp);
        sel = sel >= 0 && sel < len(tmp->items) ? choices.labels.Find(tmp->items[sel]) : -1;
        TempStr text = tmp->GetTextTemp();
        bool named = tmp->items.FindI(text) >= 0 || choices.labels.FindI(text) >= 0;
        if (int comma = SettingAllowsFontList(item) ? str::LastIndexOfChar(text, ',') : -1; comma >= 0) {
            named |= str::IsEmptyOrWhiteSpace(Str(text.s + comma + 1, len(text) - comma - 1));
        }
        // a font typed in part takes the first one the filtered list shows
        if (choices.kind == SettingChoices::Font && sel < 0 && !named && len(tmp->items) > 0) {
            text = str::DupTemp(tmp->items[0]);
        }
        bool typed =
            SettingCtrlFor(item) == SettingCtrl::EditableChoice && (sel < 0 || !str::Eq(text, choices.labels[sel]));
        Str detected = len(detectedEditors) > 0 ? detectedEditors[0] : Str();
        if (typed && !str::Eq(text, SettingValueLabelTemp(item, detected))) {
            ok = ParseSettingText(item, text, choices.kind, &reason);
        } else if (!typed && sel >= 0 && sel != choices.sel) {
            PickSettingChoice(item, choices, sel);
        }
    }
    // the focus in the combo goes to the rows; one elsewhere stays
    if (HwndMoveFocus(hwnd, hwnd)) {
        FocusRows();
    }
    delete tmp;
    if (!ok) {
        SetError(idx, reason);
    } else if (item->changed) {
        ApplyPending();
    }
    rowList->Invalidate();
    if (KeepFocus()) {
        FocusRows();
    }
    auto fn = MkMethod0<AdvancedSettingsWnd, &AdvancedSettingsWnd::PostedKeepFocus>(this);
    uitask::Post(fn, "AdvSettingsKeepFocus");
}

void AdvancedSettingsWnd::CommitEditors() {
    CommitEditValue();
    CloseEnumEdit(true);
}

//--- buttons and keys

// opens the settings file in the editor associated with .txt files
void OpenSettingsFileInEditor() {
    if (!CanAccessDisk()) {
        return;
    }
    TempStr path = GetSettingsPathTemp();
    LaunchFileIfExists(path);
}

void AdvancedSettingsWnd::OnOpenSettingsFile(VirtMouseEvent*) {
    OpenSettingsFileInEditor();
}

// the buttons run their commands, so a key does what the click does
void AdvancedSettingsWnd::OnRestrictedUse(VirtMouseEvent*) {
    if (IsMainWindowValidAndNotClosing(win)) {
        HwndSendCommand(win->hwndFrame, CmdConfigureRestrictedUse);
    }
}

void AdvancedSettingsWnd::OnHelp(VirtMouseEvent*) {
    if (IsMainWindowValidAndNotClosing(win)) {
        HwndSendCommand(win->hwndFrame, CmdSettingsHelp);
    }
}

void OpenSettingsHelp() {
#if defined(SOLOKPDF_PDFIUM)
    LaunchDocumentation(StrL("/Settings"));
#else
    SumatraLaunchBrowser(Str(kSettingsDocsUrl));
#endif
}

// Esc reverts a text box or closes a list; with no editor it closes the window
bool AdvancedSettingsWnd::HandleEscapeKey(bool isEditingValue, bool isEditingEnum) {
    if (isEditingValue) {
        ClearError();
        CancelEditValue();
    } else if (isEditingEnum) {
        CloseEnumEdit(false);
    } else {
        ScheduleDelete();
    }
    return true;
}

// Tab goes categories -> search -> settings -> buttons
bool AdvancedSettingsWnd::HandleTabKey(bool backwards) {
    bool inRows = editValue || dropDownValue;
    CommitEditors();
    if (gAdvancedSettingsWnd.Get() != this) {
        return true;
    }
    // the Hotkeys page's search and filter come before its rows
    bool hk = IsHotkeyPage();
    Edit* hkSearch = hk ? editHotkeySearch : nullptr;
    VirtCtrl* hkKey = hk ? btnKeySearch : nullptr;
    VirtCtrl* hkFilter = hk ? btnHotkeyFilter : nullptr;
    VirtCtrl* hkUndo = hk && hotkeyUndo ? btnHotkeyUndo : nullptr;
    VirtCtrl* rows = NextPageSettingRow(model->rows, -1, 1) >= 0 ? rowList : nullptr;
    Edit* editStops[] = {nullptr, editSearch, hkSearch, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
    VirtCtrl* virtStops[] = {catList,       nullptr, nullptr, hkKey, hkFilter, hkUndo, rows, btnOpenSettingsFile,
                             btnRestricted, btnHelp};
    constexpr int kRowsStop = 6;
    int n = dimofi(virtStops);
    VirtCtrl* focused = vroot ? vroot->focused : nullptr;
    HWND focusHwnd = HwndThreadFocus();
    int cur = inRows ? kRowsStop : -1;
    for (int i = 0; i < n && cur < 0; i++) {
        if (editStops[i] && editStops[i]->hwnd == focusHwnd) cur = i;
    }
    for (int i = 0; i < n && cur < 0; i++) {
        if (virtStops[i] && virtStops[i] == focused) cur = i;
    }
    int next = cur;
    for (int step = 0; step < n; step++) {
        if (next < 0) {
            next = backwards ? n - 1 : 0;
        } else {
            next = (next + (backwards ? -1 : 1) + n) % n;
        }
        if (editStops[next] || virtStops[next]) break;
    }
    if (editStops[next]) {
        if (vroot) vroot->SetFocus(nullptr);
        SetFocusTo(editStops[next]);
        EditSelectAll(editStops[next]);
    } else {
        if (vroot) vroot->SetFocusCue(VirtFocusCue::Keyboard);
        SetFocusTo(virtStops[next]);
    }
    rowList->Invalidate();
    return true;
}

bool AdvancedSettingsWnd::HandleEnterKey(HWND from, bool isEditingValue, bool isEditingEnum) {
    if (isEditingValue) {
        // a refused value keeps the box open with the text to fix
        int idx = editItemIdx;
        TempStr typed = str::DupTemp(editValue->GetTextTemp());
        if (!CommitEditValue()) {
            BeginEditValue(idx);
        }
        if (editValue && editItemIdx == idx && errorItemIdx == idx) {
            editValue->SetText(typed);
            EditSelectAll(editValue);
        }
        return true;
    }
    if (isEditingEnum) {
        CloseEnumEdit(true);
        return true;
    }
    VirtCtrl* focused = vroot ? vroot->focused : nullptr;
    // Enter in a search box changes the selected match
    bool fromSearch = from == editSearch->hwnd || (editHotkeySearch && from == editHotkeySearch->hwnd);
    // a focused button: Enter clicks it
    LRESULT res = 0;
    if (!fromSearch && focused && focused != rowList && focused != catList &&
        VirtTreeOnMessage(hwnd, vroot, WM_KEYDOWN, VK_RETURN, 0, res)) {
        return true;
    }
    if (focused == catList && !fromSearch) {
        FocusRows();
        return true;
    }
    int lbIdx = rowList->GetCurrentSelection();
    if (lbIdx < 0) {
        return false;
    }
    ActivateRow(lbIdx);
    return true;
}

// up / down in the search box move the row selection
bool AdvancedSettingsWnd::HandleUpDownKey(const KeyEvent& ev) {
    int dir = ev.vkey == VK_UP ? -1 : (ev.vkey == VK_DOWN ? 1 : 0);
    bool inSearch = ev.hwnd == editSearch->hwnd || (editHotkeySearch && ev.hwnd == editHotkeySearch->hwnd);
    if (dir == 0 || !inSearch) {
        return false;
    }
    int next = NextPageSettingRow(model->rows, rowList->GetCurrentSelection(), dir);
    if (next >= 0) {
        rowList->SetCurrentSelection(next);
        rowList->EnsureVisible(next);
        OnRowSelectionChanged();
    }
    return true;
}

void AdvancedSettingsWnd::OnKeyDown(KeyEvent* ev) {
    if (capturingSearchKey && HandleKeySearch(ev)) {
        return;
    }
    if (recordingCmd && HandleRecordingKey(ev)) {
        return;
    }
    bool isEditingValue = editValue && ev->hwnd == editValue->hwnd;
    bool isEditingEnum = dropDownValue && (ev->hwnd == dropDownValue->hwnd || IsChild(dropDownValue->hwnd, ev->hwnd));
    bool rowsFocused = ev->hwnd == hwnd && vroot && vroot->focused == rowList;
#ifdef SOLOKPDF_PDFIUM
    if (rowsFocused && !ev->isCtrl && !ev->isAlt && (ev->vkey == VK_APPS || (ev->vkey == VK_F10 && ev->isShift))) {
        int idx = rowList->GetCurrentSelection();
        if (idx >= 0) {
            rowList->EnsureVisible(idx);
            Rect row = rowList->ItemRect(idx);
            ev->didHandle = true;
            ShowRowMenu(idx, {row.x, row.Bottom()});
        }
        return;
    }
#endif
    if (ev->vkey == VK_ESCAPE) {
        ev->didHandle = HandleEscapeKey(isEditingValue, isEditingEnum);
        return;
    }
    if (ev->vkey == VK_TAB && !ev->isCtrl && !ev->isAlt) {
        ev->didHandle = HandleTabKey(ev->isShift);
        return;
    }
    if (ev->vkey == VK_RETURN) {
        ev->didHandle = HandleEnterKey(ev->hwnd, isEditingValue, isEditingEnum);
        return;
    }
    if (rowsFocused && ev->vkey == VK_SPACE) {
        int lbIdx = rowList->GetCurrentSelection();
        if (lbIdx >= 0) {
            ActivateRow(lbIdx);
        }
        ev->didHandle = true;
        return;
    }
    if (rowsFocused && ev->vkey == VK_DELETE) {
        ev->didHandle = RestoreSelectedDefault();
        return;
    }
    if (HandleUpDownKey(*ev)) {
        ev->didHandle = true;
    }
}

// Clicking the window's close box sends WM_CLOSE. We must schedule our own
// teardown: the framework's default WM_CLOSE calls WindowBase::Destroy(), which
// unregisters the WindowBase before DestroyWindow(), so WM_DESTROY never reaches
// onDestroy and gAdvancedSettingsWnd would dangle. CloseEvent::didHandle
// defaults to true, so returning skips that default Destroy()
static void ScheduleAdvDelete(AdvancedSettingsWnd* wnd) {
    if (!wnd || wnd->deleteScheduled) {
        return;
    }
    // a text box being typed in commits, like leaving it
    wnd->CommitEditors();
    wnd->ScheduleDelete();
}

static void OnClose(WindowBase::CloseEvent* ev) {
    ScheduleAdvDelete(static_cast<AdvancedSettingsWnd*>((WindowBase*)ev->e->self));
}

static void OnDestroy(WindowBase::DestroyEvent* ev) {
    ((WindowBase*)ev->e->self)->ScheduleDelete();
}

// the last client size, reused when the window is reopened in the same process
static Size gAdvSettingsLastClient;

void AdvancedSettingsWnd::OnSize(WindowBase::SizeEvent* ev) {
    // WM_SIZE arrives during CreateCustom, before the controls exist
    if (!layout || !rowList) {
        return;
    }
    int dx = ev->size.dx;
    int dy = ev->size.dy;
    if (dx == 0 || dy == 0) {
        return;
    }
    gAdvSettingsLastClient = {dx, dy};
#ifdef SOLOKPDF_PDFIUM
    // Follow the focused row through reflow unless the user scrolled away from it.
    int sel = rowList->GetCurrentSelection();
    bool keepRow = (rowList->HasFlag(vwfFocused) || editItemIdx >= 0) && !rowList->ItemRect(sel).IsEmpty();
#endif
    DoLayout({dx, dy});
    MeasureRows();
#ifdef SOLOKPDF_PDFIUM
    if (keepRow) {
        rowList->EnsureVisible(sel);
    }
#endif
    RelayoutInPlaceEditor();
    HwndInvalidate(hwnd);
}

void AdvancedSettingsWnd::OnGetMinMaxInfo(WindowBase::GetMinMaxInfoEvent* ev) {
    if (!ev->mmi || !hwnd) {
        return;
    }
    Rect wr = HwndWindowRect(hwnd);
    Rect cr = HwndClientRect(hwnd);
    int chromeX = cr.dx > 0 && wr.dx > cr.dx ? wr.dx - cr.dx : 0;
    int chromeY = cr.dy > 0 && wr.dy > cr.dy ? wr.dy - cr.dy : 0;
    Size minimum{Dip(kMinClientDx) + chromeX, Dip(kMinClientDy) + chromeY};
    HWND target = IsWindowVisible(hwnd) ? hwnd : win->hwndFrame;
    minimum = HwndLimitSizeToScreen(target, minimum);
    ev->mmi->ptMinTrackSize = {minimum.dx, minimum.dy};
}

// center the dialog over the main window frame
static void PositionDialog(HWND hwnd, HWND hwndRelative) {
    Rect rRelative = HwndWindowRect(hwndRelative);
    Size size = HwndLimitSizeToScreen(hwndRelative, HwndWindowRect(hwnd).Size());
    int x = rRelative.x + (rRelative.dx / 2) - (size.dx / 2);
    int y = rRelative.y + (rRelative.dy / 2) - (size.dy / 2);
    Rect r = ShiftRectToWorkArea({x, y, size.dx, size.dy}, hwndRelative, true);
    SetWindowPos(hwnd, nullptr, r.x, r.y, r.dx, r.dy, SWP_NOZORDER | SWP_NOACTIVATE);
}

static VirtButton* NewSideButton(AdvancedSettingsWnd* w, Str text, VirtMouseHandler onClick) {
    VirtButton* b = NewDlgButton(w->hwnd, text, DlgUiFont(kSideFontPx), CtrlButton::Secondary);
    b->onClick = onClick;
    return b;
}

bool AdvancedSettingsWnd::Create(MainWindow* mainWin) {
    win = mainWin;
    if (win) RememberOwnerFocus(win->hwndFrame);
    // OnSize measures the rows and moves the editors after DoLayout
    autoLayout = false;
    CollectPageItems(items, sections);
    if (CanAccessDisk()) {
        CollectInverseSearchCommands(detectedEditors, {});
    }

    {
        CreateCustomArgs args;
        args.title = Tr("Settings");
        args.visible = false;
        args.style = WS_POPUPWINDOW | WS_CAPTION | WS_THICKFRAME;
        args.font = GetFont();
        args.icon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(GetAppIconID()));
        CreateCustom(args);
    }
    if (!hwnd) {
        return false;
    }
    SetColors(ThemeWindowTextColor(), ThemeWindowControlBackgroundColor());
    bool isRtl = IsUIRtl();
    int dpi = GetDpi();

    // the left pane: search, categories, the settings file and help
    auto* side = new VBox();
    side->alignMain = MainAxisAlign::MainStart;
    side->alignCross = CrossAxisAlign::Stretch;
    side->gap = Dip(kSideGapDy);
    {
        editSearch = NewDlgBorderedEdit(hwnd, DlgUiFont(kSideFontPx), Tr("Search settings"));
        editSearch->onTextChanged = MkMethod0<AdvancedSettingsWnd, &AdvancedSettingsWnd::QueryChanged>(this);
        side->AddChild(editSearch);

        catList = NewDlgList(dpi, DlgUiFont(kSideFontPx));
        catList->showFocusRing = false;
        catList->itemDy = Dip(kCatRowDy);
        catList->idealSizeDx = Dip(kSideDx);
        auto* cats = new ListBoxModelStrings();
        for (int cat = 0; cat < kCatCount; cat++) {
            cats->strings.Append(SettingCategoryName(cat));
        }
        catList->SetModel(cats);
        catList->SetCurrentSelection(kCatCommon);
        catList->onSelectionChanged = MkMethod0<AdvancedSettingsWnd, &AdvancedSettingsWnd::OnCategoryChanged>(this);
        side->AddChild(catList, 1);

        auto onOpen = MkMethod1<AdvancedSettingsWnd, VirtMouseEvent*, &AdvancedSettingsWnd::OnOpenSettingsFile>(this);
        btnOpenSettingsFile = NewSideButton(this, Tr("Open Settings File"), onOpen);
        side->AddChild(btnOpenSettingsFile);
#ifdef SOLOKPDF_PDFIUM
        auto onRestricted =
            MkMethod1<AdvancedSettingsWnd, VirtMouseEvent*, &AdvancedSettingsWnd::OnRestrictedUse>(this);
        btnRestricted = NewSideButton(this, Tr("Configure Restricted Use..."), onRestricted);
        side->AddChild(btnRestricted);
#endif
        auto onHelp = MkMethod1<AdvancedSettingsWnd, VirtMouseEvent*, &AdvancedSettingsWnd::OnHelp>(this);
        btnHelp = NewSideButton(this, Tr("Help"), onHelp);
        side->AddChild(btnHelp);
    }

    // the settings pane
    {
        auto* c = new PageListBox();
        c->wnd = this;
        c->dpi = dpi;
        c->font = PageValueFont();
        c->itemDy = Dip(kLineStepDy);
        c->wholeRows = false;
        c->showFocusRing = false;
        int padStart = Dip(kPagePadDx);
        int padEnd = Dip(kScrollStripDx);
        c->padding = Insets{Dip(kPagePadDy), isRtl ? padStart : padEnd, Dip(kPagePadDy), isRtl ? padEnd : padStart};
        c->onDrawItem =
            MkMethod1<AdvancedSettingsWnd, VirtListBox::DrawItemEvent*, &AdvancedSettingsWnd::DrawRow>(this);
        c->onMouseDown = MkMethod1<PageListBox, VirtMouseEvent*, &PageListBox::OnPageMouseDown>(c);
        c->onSelectionChanged = MkMethod0<AdvancedSettingsWnd, &AdvancedSettingsWnd::OnRowSelectionChanged>(this);
        c->onDoubleClick = MkMethod0<AdvancedSettingsWnd, &AdvancedSettingsWnd::OnRowDoubleClicked>(this);
#ifdef SOLOKPDF_PDFIUM
        c->onContextMenu = MkMethod1<AdvancedSettingsWnd, VirtMouseEvent*, &AdvancedSettingsWnd::OnRowMenu>(this);
#endif
        c->onMouseMove = MkMethod1<PageListBox, VirtMouseEvent*, &PageListBox::OnPageMouseMove>(c);
        c->onMouseLeave = MkMethod0<PageListBox, &PageListBox::OnPageMouseLeave>(c);
        c->onGetTooltip = MkMethod1<PageListBox, VirtTooltipEvent*, &PageListBox::OnPageTooltip>(c);
        model = new ListBoxModelPage();
        model->items = &items;
        BuildCategoryRows(items, category, model->rows, commonView);
        c->SetModel(model);
        rowList = c;
    }

    // the Hotkeys page's search box and filter, shown on that page only
    {
        Str cue = Tr("Search hotkeys");
        editHotkeySearch = NewDlgBorderedEdit(hwnd, DlgUiFont(kSideFontPx), cue);
        editHotkeySearch->onTextChanged =
            MkMethod0<AdvancedSettingsWnd, &AdvancedSettingsWnd::HotkeyQueryChanged>(this);
        HwndSetUiaName(editHotkeySearch->hwnd, cue);
        btnKeySearch = new VirtIconButton();
        btnKeySearch->isToggle = true;
        btnKeySearch->SetFlag(vwfFocusable, true);
        btnKeySearch->SetTooltip(Tr("Filter by hotkey"));
        btnKeySearch->SetUiaName(Tr("Filter by hotkey"));
        btnKeySearch->onClick =
            MkMethod1<AdvancedSettingsWnd, VirtMouseEvent*, &AdvancedSettingsWnd::OnKeySearch>(this);
        UpdateKeySearchIcon();
        WatchWindowTheme(hwnd, MkMethod0<AdvancedSettingsWnd, &AdvancedSettingsWnd::UpdateKeySearchIcon>(this));
        auto onFilter = MkMethod1<AdvancedSettingsWnd, VirtMouseEvent*, &AdvancedSettingsWnd::OnHotkeyFilter>(this);
        btnHotkeyFilter = NewSideButton(this, HotkeyFilterLabel(hotkeyFilter), onFilter);
        btnHotkeyFilter->SetUiaName(fmt("%s: %s", Tr("Filter hotkeys"), HotkeyFilterLabel(hotkeyFilter)));
        auto onUndo = MkMethod1<AdvancedSettingsWnd, VirtMouseEvent*, &AdvancedSettingsWnd::UndoHotkeyEdit>(this);
        btnHotkeyUndo = NewSideButton(this, Tr("Undo"), onUndo);
        btnHotkeyUndo->SetUiaName(Tr("Undo hotkey change"));
        auto* bar = new HBox();
        bar->alignMain = MainAxisAlign::MainStart;
        bar->alignCross = CrossAxisAlign::CrossCenter;
        bar->gap = Dip(kSideGapDy);
        bar->rtl = isRtl;
        bar->AddChild(editHotkeySearch, 1);
        bar->AddChild(btnKeySearch);
        bar->AddChild(btnHotkeyFilter);
        bar->AddChild(btnHotkeyUndo);
        int padStart = Dip(kPagePadDx);
        int padEnd = Dip(kPagePadDx);
        hotkeyBar = new Padding(bar, Insets{Dip(kSidePadDy), padEnd, 0, padStart});
        hotkeyBar->SetVisibility(Visibility::Collapse);
        editHotkeySearch->SetIsVisible(false);
        btnKeySearch->SetIsVisible(false);
        btnHotkeyFilter->SetIsVisible(false);
        btnHotkeyUndo->SetIsVisible(false);
    }
    auto* page = new VBox();
    page->alignMain = MainAxisAlign::MainStart;
    page->alignCross = CrossAxisAlign::Stretch;
    page->AddChild(hotkeyBar);
    page->AddChild(rowList, 1);

    auto* root = new HBox();
    root->alignMain = MainAxisAlign::MainStart;
    root->alignCross = CrossAxisAlign::Stretch;
    root->rtl = isRtl;
    root->AddChild(new Padding(new MinDxBox(side, Dip(kSideDx)), DpiScaledInsets(kSidePadDy, kSidePadDx)));
    auto* line = new VirtLine();
    line->isVertical = true;
    root->AddChild(line);
    root->AddChild(page, 1);

    DarkModeApplyToPopupWindow(hwnd);
    layout = root;

    if (gAdvSettingsLastClient.IsEmpty()) {
        Rect rc = HwndClientRect(win->hwndFrame);
        int dx = std::max(limitValue(rc.dx - 128, 860, 1100), Dip(kMinClientDx));
        int dy = std::max(limitValue(rc.dy - 72, 520, 900), Dip(kMinClientDy));
        LayoutAndSizeToContent(layout, dx, dy, hwnd);
    } else {
        // Restore the chosen size even when the category list needs to scroll.
        HwndResizeClientSize(hwnd, gAdvSettingsLastClient.dx, gAdvSettingsLastClient.dy);
    }
    PositionDialog(hwnd, win->hwndFrame);
    gAdvSettingsLastClient = HwndClientRect(hwnd).Size();
    // pick up the virtual controls so we paint them and they get their input
    DoLayout();
    EnableVirtUia(vroot, new SettingsUia(this));
    catList->SetUiaName(Tr("Categories"));
    rowList->SetUiaName(Tr("Settings"));
    HwndSetUiaName(editSearch->hwnd, Tr("Search settings"));
    RebuildRows(ListViewport::Reset);
    SelectFirstSetting();

    SetIsVisible(true);
    SetFocusTo(catList);
    return true;
}

// the settings changed outside the window (the command palette, the settings
// file) or by its own apply: the rows show them
void SyncAdvancedSettingsDialog() {
    AdvancedSettingsWnd* wnd = gAdvancedSettingsWnd.Get();
    if (!wnd || !wnd->hwnd || wnd->applying || !wnd->rowList) {
        return;
    }
    wnd->SyncFromSettings();
    SyncToolbarLayoutEditor();
}

void RefreshSettingsTypography() {
    auto* wnd = gAdvancedSettingsWnd.Get();
    if (!wnd || !wnd->hwnd || !wnd->rowList) {
        return;
    }
    DpiScope scope(wnd->hwnd);
    wnd->DoLayout();
    wnd->MeasureRows();
    wnd->RelayoutInPlaceEditor();
}

//--- test hooks

struct AdvSettingsRowRec {
    int idx;
    Rect rect;
};

// set only while the probe below is painting into its scratch bitmap
static Vec<AdvSettingsRowRec>* gAdvSettingsRowRec = nullptr;

static void RecordAdvSettingsRow(VirtListBox::DrawItemEvent* ev) {
    if (gAdvSettingsRowRec) {
        VecAppend(*gAdvSettingsRowRec, {ev->itemIndex, ev->itemRect});
    }
}

// The rects the list hands its row drawer, from painting the real tree into a
// scratch bitmap with the row drawer swapped for a recorder: ItemRect() would
// report what the layout intends, not what the paint does
static void RecordAdvSettingsRows(AdvancedSettingsWnd* wnd, Vec<AdvSettingsRowRec>& out) {
    Rect client = HwndClientRect(wnd->hwnd);
    if (client.IsEmpty() || !wnd->vroot) {
        return;
    }
    HDC hdcWin = GetDC(wnd->hwnd);
    if (!hdcWin) {
        return;
    }
    HDC memDC = CreateCompatibleDC(hdcWin);
    HBITMAP bmp = CreateCompatibleBitmap(hdcWin, client.dx, client.dy);
    if (memDC && bmp) {
        HGDIOBJ oldBmp = SelectObject(memDC, bmp);
        auto prevDrawItem = wnd->rowList->onDrawItem;
        gAdvSettingsRowRec = &out;
        wnd->rowList->onDrawItem = MkFunc1Void<VirtListBox::DrawItemEvent*>(RecordAdvSettingsRow);
        {
            Gfx* gfx = GfxCreate(memDC);
            wnd->vroot->Paint(gfx, client);
            delete gfx;
        }
        wnd->rowList->onDrawItem = prevDrawItem;
        gAdvSettingsRowRec = nullptr;
        SelectObject(memDC, oldBmp);
    }
    if (bmp) {
        DeleteObject(bmp);
    }
    if (memDC) {
        DeleteDC(memDC);
    }
    ReleaseDC(wnd->hwnd, hdcWin);
}

static int FindItemByName(AdvancedSettingsWnd* wnd, Str name) {
    for (int i = 0; i < len(wnd->items); i++) {
        if (str::Eq(wnd->items[i]->name, name)) return i;
    }
    return -1;
}

// the row of a setting in the category that lists it, shown and selected as by a click
static int ShowItemRow(AdvancedSettingsWnd* wnd, int itemIdx, int cat) {
    if (wnd->category != cat || len(wnd->words) > 0) {
        wnd->ShowCategory(cat);
    }
    int lbIdx = FindPageRow(wnd->model->rows, itemIdx);
    if (lbIdx < 0) {
        return -1;
    }
    wnd->rowList->SetCurrentSelection(lbIdx);
    wnd->rowList->EnsureVisible(lbIdx);
    wnd->OnRowSelectionChanged();
    if (!wnd->editValue && !wnd->dropDownValue) {
        wnd->FocusRows();
    }
    return lbIdx;
}

static int ShowCommonRow(AdvancedSettingsWnd* wnd, int arg) {
    if (arg < 0 || arg >= CommonSettingCount()) {
        return -1;
    }
    int itemIdx = FindItemByName(wnd, CommonSettingName(arg));
    if (itemIdx < 0) return -1;
    int row = ShowItemRow(wnd, itemIdx, kCatCommon);
    int last = len(wnd->model->rows) - 1;
    if (row < 0 && wnd->model->IsMore(last)) {
        wnd->ActivateRow(last);
        row = ShowItemRow(wnd, itemIdx, kCatCommon);
    }
    return row;
}

static TempStr ItemValueTemp(AdvancedSettingsWnd* wnd, SettingItem* item) {
    if (SettingCtrlFor(item) == SettingCtrl::External) {
        return SettingSummaryTemp(item);
    }
    (void)wnd;
    return FormatSettingValueTemp(item);
}

// "name=value": what follows the '=' in an action like "search=zoom"
static bool ActionArg(Str action, Str name, Str* argOut) {
    if (!str::StartsWith(action, name) || len(action) <= len(name) || action.s[len(name)] != '=') {
        return false;
    }
    *argOut = Str(action.s + len(name) + 1, len(action) - len(name) - 1);
    return true;
}

static void AppendRows(AdvancedSettingsWnd* wnd, str::Builder& out) {
    for (const PageRow& row : wnd->model->rows) {
        if (row.kind == PageRowKind::Title) {
            out.Append(fmt("# %s\n", SettingCategoryName(row.category)));
        } else if (row.kind == PageRowKind::Group) {
            out.Append(fmt("## %s\n", SettingGroupTemp(row.group)));
        } else if (row.IsButton() || row.kind == PageRowKind::Message) {
            out.Append(fmt("## %s\n", row.group));
        } else if (row.kind == PageRowKind::Command) {
            out.Append(fmt("> %s %s\n", GetCommandName(row.cmdId), HotkeyCmdLabel(row.cmdId)));
        } else {
            SettingItem* item = wnd->items[row.itemIdx];
            out.Append(fmt("%s|%s\n", item->name, SettingLabelTemp(item->name, row.category)));
        }
    }
}

// Drives the window for tests: report its rows and values, change settings the
// way the controls do, probe the drawn geometry
TempStr AdvSettingsRowsResultTemp(Str action, int arg, int* exitCodeOut) {
    str::Builder out;
    auto finish = [&](int code) -> TempStr {
        if (exitCodeOut) {
            *exitCodeOut = code;
        }
        return ToStrTemp(out);
    };

    AdvancedSettingsWnd* wnd = gAdvancedSettingsWnd.Get();
    if (!wnd || !wnd->hwnd || !wnd->rowList || wnd->rowList->bounds.IsEmpty()) {
        out.Append(StrL("NOTREADY no-dialog\n"));
        return finish(2);
    }
    Str detected = len(wnd->detectedEditors) > 0 ? wnd->detectedEditors[0] : Str();
    Str param;
    if (str::Eq(action, StrL("names"))) {
        for (SettingItem* item : wnd->items) {
            out.Append(item->name);
            out.AppendChar('\n');
        }
        return finish(0);
    }
    if (str::Eq(action, StrL("categories"))) {
        for (int cat = 0; cat < kCatCount; cat++) {
            out.Append(fmt("%d|%s\n", cat, SettingCategoryName(cat)));
        }
        return finish(0);
    }
    // the rows shown: "# title", "## group", "Name|label"
    if (str::Eq(action, StrL("visible"))) {
        AppendRows(wnd, out);
        return finish(0);
    }
    if (str::Eq(action, StrL("category"))) {
        if (arg < 0 || arg >= kCatCount) return finish(1);
        wnd->ShowCategory(arg);
        AppendRows(wnd, out);
        return finish(0);
    }
    if (ActionArg(action, StrL("search"), &param)) {
        wnd->editSearch->SetText(param);
        wnd->QueryChanged();
        AppendRows(wnd, out);
        return finish(0);
    }
    // the category a setting is listed in, its row's parts and its value
    if (ActionArg(action, StrL("row"), &param)) {
        int idx = FindItemByName(wnd, param);
        if (idx < 0) return finish(1);
        SettingItem* item = wnd->items[idx];
        int lbIdx = ShowItemRow(wnd, idx, SettingCategoryOf(item->name));
        if (lbIdx < 0) return finish(1);
        HwndRepaintNow(wnd->hwnd);
        PageRowParts p = wnd->PartsOf(lbIdx);
        Rect r = wnd->rowList->ItemRect(lbIdx);
        static const char* kNoteNames[] = {"none", "restart", "reopen"};
        out.Append(fmt("category=%d ctrl=%d value=%s enabled=%d note=%s\n", SettingCategoryOf(item->name),
                       (int)SettingCtrlFor(item), ItemValueTemp(wnd, item), SettingEnabled(item, wnd->items) ? 1 : 0,
                       Str(kNoteNames[(int)SettingNoteFor(item)])));
        Rect rects[] = {r, p.ctrl, p.name, p.desc, p.note};
        const char* rectNames[] = {"rowRect", "ctrlRect", "nameRect", "descRect", "noteRect"};
        for (int i = 0; i < dimofi(rects); i++) {
            Rect rc = rects[i];
            out.Append(fmt("%s=%d,%d,%d,%d ", Str(rectNames[i]), rc.x, rc.y, rc.dx, rc.dy));
        }
        out.AppendChar('\n');
        return finish(0);
    }
    // the pending value of a setting, which mirrors gSettings outside an edit
    if (ActionArg(action, StrL("value"), &param)) {
        int idx = FindItemByName(wnd, param);
        if (idx < 0) return finish(1);
        out.Append(fmt("%s=%s\n", param, ItemValueTemp(wnd, wnd->items[idx])));
        return finish(0);
    }
    // changes a setting the way its control does: a switch flips, a list or a text box opens
    if (ActionArg(action, StrL("activate"), &param)) {
        int idx = FindItemByName(wnd, param);
        if (idx < 0) return finish(1);
        int lbIdx = ShowItemRow(wnd, idx, SettingCategoryOf(param));
        if (lbIdx < 0) return finish(1);
        wnd->ActivateRow(lbIdx);
        out.Append(fmt("%s=%s editing=%d\n", param, ItemValueTemp(wnd, wnd->items[idx]),
                       wnd->editValue || wnd->dropDownValue ? 1 : 0));
        return finish(0);
    }
    // types into a setting's text box and presses Enter: "set=Name=text"
    if (ActionArg(action, StrL("set"), &param)) {
        int eq = str::IndexOfChar(param, '=');
        if (eq < 0) return finish(1);
        Str name(param.s, eq);
        Str text(param.s + eq + 1, len(param) - eq - 1);
        int idx = FindItemByName(wnd, name);
        if (idx < 0) return finish(1);
        if (ShowItemRow(wnd, idx, SettingCategoryOf(name)) < 0) return finish(1);
        wnd->BeginEditValue(idx);
        if (!wnd->editValue) return finish(1);
        wnd->editValue->SetText(text);
        KeyEvent ev;
        ev.hwnd = wnd->editValue->hwnd;
        ev.vkey = VK_RETURN;
        wnd->OnKeyDown(&ev);
        out.Append(fmt("%s=%s editing=%d error=%s\n", name, FormatSettingValueTemp(wnd->items[idx]),
                       wnd->editValue ? 1 : 0, wnd->errorItemIdx == idx ? wnd->error : Str()));
        return finish(0);
    }
    // clicks a color's swatch: "color=Name" gives the palette that opens
    if (ActionArg(action, StrL("color"), &param)) {
        int idx = FindItemByName(wnd, param);
        int lbIdx = idx < 0 ? -1 : ShowItemRow(wnd, idx, SettingCategoryOf(param));
        if (lbIdx < 0) return finish(1);
        Rect sw = wnd->PartsOf(lbIdx).swatch;
        wnd->OnRowClicked(lbIdx, {sw.x + sw.dx / 2, sw.y + sw.dy / 2});
        out.Append(AnnotColorPopupStateTemp());
        return finish(0);
    }
    // picks a list's choice by its stored value: "choose=Name=value"
    if (ActionArg(action, StrL("choose"), &param)) {
        int eq = str::IndexOfChar(param, '=');
        if (eq < 0) return finish(1);
        Str name(param.s, eq);
        Str value(param.s + eq + 1, len(param) - eq - 1);
        int idx = FindItemByName(wnd, name);
        if (idx < 0 || ShowItemRow(wnd, idx, SettingCategoryOf(name)) < 0) return finish(1);
        wnd->BeginEditEnum(idx);
        if (!wnd->dropDownValue) return finish(1);
        int sel = -1;
        for (int i = 0; i < len(wnd->choices.values) && sel < 0; i++) {
            sel = str::EqI(wnd->choices.values[i], value) ? i : -1;
        }
        if (sel < 0) {
            wnd->CloseEnumEdit(false);
            return finish(1);
        }
        CbSetCurrentSelection(wnd->dropDownValue, sel);
        wnd->CloseEnumEdit(true);
        out.Append(fmt("%s=%s\n", name, FormatSettingValueTemp(wnd->items[idx])));
        return finish(0);
    }
    // types into a font list, which filters it, and closes it: "filter=Name=text"
    if (ActionArg(action, StrL("filter"), &param)) {
        int eq = str::IndexOfChar(param, '=');
        if (eq < 0) return finish(1);
        Str name(param.s, eq);
        Str text(param.s + eq + 1, len(param) - eq - 1);
        int idx = FindItemByName(wnd, name);
        if (idx < 0 || ShowItemRow(wnd, idx, SettingCategoryOf(name)) < 0) return finish(1);
        wnd->BeginEditEnum(idx);
        if (!wnd->dropDownValue) return finish(1);
        wnd->dropDownValue->SetText(text);
        wnd->FilterChoices();
        StrVec& shown = wnd->dropDownValue->items;
        out.Append(
            fmt("shown=%d of=%d first=%s\n", len(shown), len(wnd->choices.labels), len(shown) > 0 ? shown[0] : Str()));
        wnd->CloseEnumEdit(true);
        out.Append(fmt("%s=%s error=%s\n", name, FormatSettingValueTemp(wnd->items[idx]),
                       wnd->errorItemIdx == idx ? wnd->error : Str()));
        return finish(0);
    }
    // the fonts the open UI uses: the tabs, the Outline, the settings rows
    if (str::Eq(action, StrL("fonts"))) {
        auto describe = [](PlatformFont* f) -> TempStr {
            HFONT h = f ? f->GetHFont() : nullptr;
            LOGFONTW lf{};
            if (!h || !GetObjectW(h, sizeof(lf), &lf)) return str::DupTemp(StrL("none"));
            return fmt("%s/%d", ToUtf8Temp(WStr(lf.lfFaceName)), (int)std::abs(lf.lfHeight));
        };
        MainWindow* w = wnd->win;
        PlatformFont* tabs = w && w->tabsCtrl ? w->tabsCtrl->font : nullptr;
        PlatformFont* tree = w && w->tocTreeView ? w->tocTreeView->font : nullptr;
        out.Append(fmt("tabs=%s\ntree=%s\nrows=%s\nside=%s\n", describe(tabs), describe(tree),
                       describe(wnd->rowList->font), describe(wnd->catList->font)));
        return finish(0);
    }
    if (str::Eq(action, StrL("common"))) {
        out.Append(fmt("section=%s\n", SettingCategoryName(kCatCommon)));
        Vec<PageRow> rows;
        BuildCategoryRows(wnd->items, kCatCommon, rows);
        for (const PageRow& row : rows) {
            if (row.kind != PageRowKind::Setting) continue;
            SettingItem* item = wnd->items[row.itemIdx];
            out.Append(fmt("%s|%s\n", item->name, SettingLabelTemp(item->name, kCatCommon)));
        }
        return finish(0);
    }
    if (str::Eq(action, StrL("common-values"))) {
        Vec<PageRow> rows;
        BuildCategoryRows(wnd->items, kCatCommon, rows);
        for (const PageRow& row : rows) {
            if (row.kind != PageRowKind::Setting) continue;
            SettingItem* item = wnd->items[row.itemIdx];
            out.Append(fmt("%s=%s\n", item->name, SettingValueLabelTemp(item, detected)));
        }
        return finish(0);
    }
    if (str::Eq(action, StrL("test-editor"))) {
        wnd->detectedEditors.Reset();
        wnd->detectedEditors.Append(StrL("test-detected-editor %f:%l"));
        return finish(0);
    }
    // the label's drawn width against the room its row gives it
    if (str::Eq(action, StrL("common-width"))) {
        wnd->ShowCategory(kCatCommon);
        for (int i = 0; i < len(wnd->model->rows); i++) {
            SettingItem* item = wnd->model->ItemAt(i);
            if (!item) continue;
            wnd->rowList->EnsureVisible(i);
            PageRowParts p = wnd->PartsOf(i);
            TempStr label = SettingLabelTemp(item->name, kCatCommon);
            out.Append(fmt("%s %d %d\n", item->name, GfxMeasureText(DlgUiFont(14), label).dx, p.name.dx));
        }
        return finish(0);
    }
    if (str::Eq(action, StrL("toggle-common"))) {
        int lbIdx = ShowCommonRow(wnd, arg);
        if (lbIdx < 0) return finish(1);
        SettingItem* item = wnd->model->ItemAt(lbIdx);
        wnd->ActivateRow(lbIdx);
        out.Append(fmt("%s=%s\n", item->name, FormatSettingValueTemp(item)));
        return finish(0);
    }
    // a disabled row neither toggles nor restores
    if (str::Eq(action, StrL("disabled-paths"))) {
        if (arg < 0 || arg >= CommonSettingCount()) return finish(1);
        int itemIdx = FindItemByName(wnd, CommonSettingName(arg));
        if (itemIdx < 0) return finish(1);
        SettingItem* item = wnd->items[itemIdx];
        int cats[] = {kCatCommon, SettingCategoryOf(item->name)};
        for (int cat : cats) {
            int lbIdx = ShowItemRow(wnd, itemIdx, cat);
            if (lbIdx < 0) continue;
            wnd->ActivateRow(lbIdx);
            bool restored = wnd->RestoreSelectedDefault();
            out.Append(fmt("%s=%s restored=%d\n", item->name, FormatSettingValueTemp(item), (int)restored));
        }
        return finish(0);
    }
    if (str::Eq(action, StrL("choices"))) {
        int lbIdx = ShowCommonRow(wnd, arg);
        if (lbIdx < 0) return finish(1);
        wnd->BeginEditEnum(wnd->model->rows[lbIdx].itemIdx);
        if (!wnd->dropDownValue) return finish(1);
        for (Str choice : wnd->dropDownValue->items) {
            out.Append(choice);
            out.AppendChar('\n');
        }
        wnd->CloseEnumEdit(false);
        return finish(0);
    }
    if (str::Eq(action, StrL("open-choice"))) {
        int lbIdx = ShowCommonRow(wnd, arg);
        if (lbIdx < 0) return finish(1);
        wnd->BeginEditEnum(wnd->model->rows[lbIdx].itemIdx);
        out.Append(fmt("opened=%d\n", wnd->dropDownValue ? 1 : 0));
        return finish(0);
    }
    // picks a choice: the last layout, the second zoom, a typed inverse search command
    if (str::Eq(action, StrL("choose-common"))) {
        int lbIdx = ShowCommonRow(wnd, arg);
        if (lbIdx < 0) return finish(1);
        SettingItem* item = wnd->model->ItemAt(lbIdx);
        SettingChoices kind = SettingChoicesFor(item);
        if (kind != SettingChoices::Layout && kind != SettingChoices::Zoom && kind != SettingChoices::Inverse) {
            return finish(1);
        }
        wnd->BeginEditEnum(wnd->model->rows[lbIdx].itemIdx);
        if (!wnd->dropDownValue) return finish(1);
        if (kind == SettingChoices::Inverse) {
            wnd->dropDownValue->SetText(StrL("test-editor %f:%l"));
        } else {
            CbSetCurrentSelection(wnd->dropDownValue, kind == SettingChoices::Layout ? 7 : 1);
        }
        wnd->CloseEnumEdit(true);
        out.Append(fmt("%s=%s\n", item->name, FormatSettingValueTemp(item)));
        return finish(0);
    }
    if (str::Eq(action, StrL("type-zoom"))) {
        int itemIdx = FindItemByName(wnd, StrL("DefaultZoom"));
        int lbIdx = itemIdx < 0 ? -1 : ShowItemRow(wnd, itemIdx, kCatCommon);
        if (lbIdx < 0) return finish(1);
        int idx = wnd->model->rows[lbIdx].itemIdx;
        wnd->BeginEditEnum(idx);
        if (!wnd->dropDownValue) return finish(1);
        CbSetCurrentSelection(wnd->dropDownValue, -1);
        wnd->dropDownValue->SetText(arg == 0 ? StrL("invalid") : fmt("%d", arg));
        wnd->CloseEnumEdit(true);
        out.Append(fmt("DefaultZoom=%s error=%s\n", FormatSettingValueTemp(wnd->items[idx]),
                       wnd->errorItemIdx == idx ? wnd->error : Str()));
        return finish(0);
    }
    if (str::Eq(action, StrL("nondefault"))) {
        int n = 0;
        for (SettingItem* item : wnd->items) {
            if (SettingCtrlFor(item) == SettingCtrl::External || !SettingDiffersFromDefault(item)) {
                continue;
            }
            n++;
            out.Append(
                fmt("%s=%s default=%s\n", item->name, FormatSettingValueTemp(item), FormatSettingDefaultTemp(item)));
        }
        out.Append(fmt("count=%d\n", n));
        return finish(0);
    }
    // flips the arg-th bool setting (in metadata order) the way its switch does
    if (str::Eq(action, StrL("toggle")) || str::Eq(action, StrL("restore"))) {
        int nBool = 0;
        int itemIdx = -1;
        for (int i = 0; i < len(wnd->items) && itemIdx < 0; i++) {
            if (wnd->items[i]->type == SettingType::Bool && nBool++ == arg) {
                itemIdx = i;
            }
        }
        if (itemIdx < 0) {
            out.Append(StrL("ERROR no-bool\n"));
            return finish(1);
        }
        SettingItem* item = wnd->items[itemIdx];
        int lbIdx = ShowItemRow(wnd, itemIdx, SettingCategoryOf(item->name));
        if (lbIdx < 0) return finish(1);
        if (str::Eq(action, StrL("toggle"))) {
            wnd->ActivateRow(lbIdx);
            out.Append(fmt("toggled=%s value=%d\n", item->name, item->boolVal ? 1 : 0));
            return finish(0);
        }
        bool restored = wnd->RestoreSelectedDefault();
        out.Append(fmt("restored=%s value=%d\n", restored ? item->name : StrL(""), item->boolVal ? 1 : 0));
        return finish(0);
    }
    if (str::Eq(action, StrL("esc")) || str::Eq(action, StrL("close"))) {
        if (str::Eq(action, StrL("close"))) {
            ScheduleAdvDelete(wnd);
        } else {
            wnd->HandleEscapeKey(wnd->editValue != nullptr, wnd->dropDownValue != nullptr);
        }
        out.Append(fmt("closed=%d\n", gAdvancedSettingsWnd.Get() != wnd ? 1 : 0));
        return finish(0);
    }
    if (str::Eq(action, StrL("state"))) {
        out.Append(fmt("editing=%d category=%d search=%d error=%s\n", wnd->editValue ? 1 : 0, wnd->category,
                       len(wnd->words), wnd->error));
        return finish(0);
    }
    // opens the text box of the first text setting shown
    if (str::Eq(action, StrL("edit"))) {
        for (int cat = 0; cat < kCatCount && !len(wnd->words); cat++) {
            int shown = (wnd->category + cat) % kCatCount;
            Vec<PageRow> rows;
            BuildCategoryRows(wnd->items, shown, rows);
            bool hasText = false;
            for (const PageRow& row : rows) {
                hasText |=
                    row.kind == PageRowKind::Setting && SettingCtrlFor(wnd->items[row.itemIdx]) == SettingCtrl::Text;
            }
            if (hasText) {
                if (shown != wnd->category) wnd->ShowCategory(shown);
                break;
            }
        }
        for (int i = 0; i < len(wnd->model->rows); i++) {
            SettingItem* item = wnd->model->ItemAt(i);
            if (!item || SettingCtrlFor(item) != SettingCtrl::Text) continue;
            wnd->rowList->SetCurrentSelection(i);
            wnd->BeginEditValue(wnd->model->rows[i].itemIdx);
            out.Append(fmt("editing=%d\n", wnd->editValue ? 1 : 0));
            return finish(0);
        }
        out.Append(StrL("ERROR no-edit-item\n"));
        return finish(1);
    }
    // "update-theme": a refresh path that only calls UpdateTheme()
    if (str::Eq(action, StrL("colors")) || str::Eq(action, StrL("update-theme"))) {
        if (str::Eq(action, StrL("update-theme"))) {
            wnd->UpdateTheme();
        }
        Color editBg = wnd->editValue ? wnd->editValue->bgColor : kColorUnset;
        Color field = CtrlPalette(CtrlSurface::Dialog)[kColCtrlFill];
        out.Append(fmt("editBg=%06x field=%06x\n", (unsigned)editBg, (unsigned)field));
        return finish(0);
    }
    // the theme changes under the open window, which follows it
    if (str::Eq(action, StrL("preview-light"))) {
        Color oldBg = ThemeWindowControlBackgroundColor();
        SetTheme(StrL("Light"));
        if (ThemeWindowControlBackgroundColor() != oldBg) {
            wnd->UpdateTheme();
        }
        return finish(0);
    }
    if (str::Eq(action, StrL("label-colors"))) {
        PageRowCtx ctx = wnd->RowCtx();
        out.Append(fmt("text=%06x desc=%06x bg=%06x muted=%06x\n", (unsigned)ctx.text, (unsigned)ctx.muted,
                       (unsigned)ctx.bg, (unsigned)ThemeWindowDarkerTextColor()));
        return finish(0);
    }
    if (str::Eq(action, StrL("killfocus"))) {
        if (wnd->editValue && wnd->editValue->hwnd) {
            HWND edit = wnd->editValue->hwnd;
            int id = GetDlgCtrlID(edit);
            SendMessageW(wnd->hwnd, WM_COMMAND, MAKEWPARAM(id, EN_KILLFOCUS), (LPARAM)edit);
        }
        out.Append(fmt("editing=%d\n", wnd->editValue ? 1 : 0));
        return finish(0);
    }
    if (str::Eq(action, StrL("resize"))) {
        WindowBase::SizeEvent ev;
        ev.size = HwndClientRect(wnd->hwnd).Size();
        wnd->OnSize(&ev);
        out.Append(fmt("editing=%d\n", wnd->editValue ? 1 : 0));
        return finish(0);
    }
    VirtListBox* lb = wnd->rowList;
    if (str::Eq(action, StrL("scroll"))) {
        lb->ScrollBy(arg * lb->GetItemHeight());
        HwndRepaintNow(wnd->hwnd);
    } else if (!str::Eq(action, StrL("geom"))) {
        out.Append(fmt("ERROR unknown-action action=%s\n", action));
        return finish(1);
    }

    // the content rect is where the rows live; rows cut by its edges are drawn
    // clipped to it
    Rect cr = lb->ContentRectInWindow();
    int editRow = wnd->editItemIdx >= 0 ? FindPageRow(wnd->model->rows, wnd->editItemIdx) : -1;
    out.Append(fmt("OK content=%d,%d,%d,%d itemDy=%d usableDy=%d scrollY=%d maxScrollY=%d items=%d editRow=%d\n", cr.x,
                   cr.y, cr.dx, cr.dy, lb->GetItemHeight(), lb->UsableDy(), lb->scrollY, lb->MaxScrollY(),
                   lb->ItemsCount(), editRow));
    Vec<AdvSettingsRowRec> drawn;
    RecordAdvSettingsRows(wnd, drawn);
    for (const AdvSettingsRowRec& rec : drawn) {
        Rect r = rec.rect;
        out.Append(fmt("row=%d rect=%d,%d,%d,%d\n", rec.idx, r.x, r.y, r.dx, r.dy));
    }
    return finish(0);
}

void ShowAdvancedSettingsDialog(MainWindow* win) {
    if (!HasPermission(Perm::SavePreferences)) {
        return;
    }
    if (auto* open = gAdvancedSettingsWnd.Get()) {
        HwndSetFocus(open->hwnd);
        return;
    }
    auto* wnd = new AdvancedSettingsWnd();
    wnd->onClose = MkFunc1Void<WindowBase::CloseEvent*>(OnClose);
    wnd->onDestroy = MkFunc1Void<WindowBase::DestroyEvent*>(OnDestroy);
    wnd->onSize = MkMethod1<AdvancedSettingsWnd, WindowBase::SizeEvent*, &AdvancedSettingsWnd::OnSize>(wnd);
    wnd->onGetMinMaxInfo =
        MkMethod1<AdvancedSettingsWnd, WindowBase::GetMinMaxInfoEvent*, &AdvancedSettingsWnd::OnGetMinMaxInfo>(wnd);
    wnd->onKeyDown = MkMethod1<AdvancedSettingsWnd, KeyEvent*, &AdvancedSettingsWnd::OnKeyDown>(wnd);
    wnd->SetFont(GetAppFont());
    gAdvancedSettingsWnd.Set(wnd);
    bool ok = wnd->Create(win);
    if (!ok) {
        delete wnd;
        return;
    }
}

// Settings at Hotkeys, its search set to `filter`: where Customize Keyboard
// Shortcuts goes (the separate dialog is gone, ADR-033)
void ShowHotkeysSettings(MainWindow* win, Str filter) {
    ShowAdvancedSettingsDialog(win);
    AdvancedSettingsWnd* wnd = gAdvancedSettingsWnd.Get();
    if (!wnd || !wnd->hwnd) {
        return;
    }
    if (!wnd->IsHotkeyPage()) {
        wnd->ShowCategory(kCatHotkeys);
    }
    wnd->editHotkeySearch->SetText(filter);
    wnd->HotkeyQueryChanged();
    wnd->SetFocusTo(wnd->editHotkeySearch);
}

void ShowToolbarSettings(MainWindow* win) {
    ShowAdvancedSettingsDialog(win);
    auto* wnd = gAdvancedSettingsWnd.Get();
    if (!wnd || !wnd->hwnd) {
        return;
    }
    int item = FindItemByName(wnd, StrL("ToolbarCustomLayout"));
    int row = item >= 0 ? ShowItemRow(wnd, item, kCatToolbar) : -1;
    if (row >= 0) {
        wnd->ActivateRow(row);
    }
}

static int CmdOfAccel(int id) {
    CustomCommand* custom = FindCustomCommand(id);
    return custom ? custom->origId : id;
}

// "ctrl-k, f3": a command's keys as the settings file spells them
// all = every key of the command, "f21 (4)" for one with an argument; else the row's
static TempStr HotkeyStrokesTemp(const HotkeyState& state, int cmdId, bool all = true, Str arg = {}) {
    str::Builder b;
    for (const HotkeyChip& chip : state.chips) {
        if (chip.cmdId != cmdId || (!all && !str::Eq(chip.arg, arg))) continue;
        if (len(b) > 0) b.Append(StrL(", "));
        b.Append(ShortcutToGpuiStroke(chip.key));
        if (all && len(chip.arg) > 0) b.Append(fmt(" (%s)", chip.arg));
    }
    return ToStrTemp(b);
}

// Drives the keys for tests: which command a key runs (and running it), and the
// Hotkeys page: open it, record, add, remove, reset, report a row
TempStr HotkeysTestTemp(Str action, Str command, Str key, int* exitCodeOut) {
    auto finish = [&](int c, Str res) -> TempStr {
        if (exitCodeOut) *exitCodeOut = c;
        return str::DupTemp(res);
    };
    // "CmdScrollDown 4": the row of the command with that argument
    Str cmdName;
    Str arg;
    str::CutChar(command, ' ', &cmdName, &arg);
    int cmdId = GetCommandIdByName(len(cmdName) > 0 ? cmdName : command);
    if (str::Eq(action, StrL("help"))) {
        return finish(0, fmt("listed=%d keys=%s", (int)IsHelpListedCmd(cmdId), ShortcutsForCmdTemp(cmdId, 2)));
    }
    KeyShortcut sc;
    bool hasKey = len(key) > 0 && ParseShortcutString(key, sc);
    if (str::Eq(action, StrL("press")) || str::Eq(action, StrL("resolve"))) {
        if (!hasKey || len(gWindows) == 0) return finish(1, StrL("invalid key or window"));
        int n = 0;
        const Accel* accels = GetAcceleratorTable(n);
        for (int i = 0; i < n; i++) {
            if (!accels[i].sc.SameKey(sc)) continue;
            // bound to CmdNone: a default key the user removed
            if (CmdOfAccel(accels[i].cmd) == CmdNone) break;
            if (str::Eq(action, StrL("press"))) {
                SendMessageW(gWindows[0]->hwndFrame, WM_COMMAND, accels[i].cmd, 0);
            }
            return finish(0, GetCommandName(CmdOfAccel(accels[i].cmd)));
        }
        return finish(1, StrL("key unbound"));
    }
    if (str::Eq(action, StrL("open"))) {
        if (len(gWindows) == 0) return finish(1, StrL("no window"));
        ShowHotkeysSettings(gWindows[0], command);
    }
    AdvancedSettingsWnd* wnd = gAdvancedSettingsWnd.Get();
    if (!wnd || !wnd->hwnd || !wnd->IsHotkeyPage()) {
        return finish(1, StrL("no dialog"));
    }
    if (str::Eq(action, StrL("open")) || str::Eq(action, StrL("state"))) {
        int rows = 0;
        for (const PageRow& row : wnd->model->rows) rows += row.kind == PageRowKind::Command ? 1 : 0;
        return finish(0,
                      fmt("hwnd=%d rows=%d recording=%s customizedOnly=%d search=%s", (i64)(uintptr_t)wnd->hwnd, rows,
                          wnd->recordingCmd ? GetCommandName(wnd->recordingCmd) : StrL("none"),
                          (int)(wnd->hotkeyFilter == HotkeyFilter::Customized), wnd->editHotkeySearch->GetTextTemp()));
    }
    // the commands shown, one per line: "CmdName|keys"
    if (str::Eq(action, StrL("rows"))) {
        str::Builder out;
        for (const PageRow& row : wnd->model->rows) {
            if (row.kind != PageRowKind::Command) continue;
            TempStr name = len(row.arg) > 0 ? fmt("%s %s", GetCommandName(row.cmdId), row.arg)
                                            : str::DupTemp(GetCommandName(row.cmdId));
            out.Append(fmt("%s|%s\n", name, HotkeyStrokesTemp(wnd->hotkeys, row.cmdId, false, row.arg)));
        }
        return finish(0, ToStrTemp(out));
    }
    if (str::Eq(action, StrL("search"))) {
        wnd->editHotkeySearch->SetText(command);
        wnd->HotkeyQueryChanged();
        return finish(0, StrL("ok"));
    }
    if (str::Eq(action, StrL("customized"))) {
        bool customized = wnd->hotkeyFilter != HotkeyFilter::Customized;
        wnd->SetHotkeyFilter(customized ? HotkeyFilter::Customized : HotkeyFilter::All);
        return finish(0, fmt("customizedOnly=%d", (int)customized));
    }
    if (FindCommandRow(wnd->model->rows, cmdId) < 0) {
        return finish(1, StrL("command not shown"));
    }
    if (str::Eq(action, StrL("keys"))) {
        return finish(0, fmt("keys=%s custom=%d", HotkeyStrokesTemp(wnd->hotkeys, cmdId),
                             (int)HotkeyCustomized(wnd->hotkeys, cmdId)));
    }
    // the row's parts in window coords, for clicks
    if (str::Eq(action, StrL("row"))) {
        int idx = FindCommandRow(wnd->model->rows, cmdId, arg);
        if (idx < 0) return finish(1, StrL("row not shown"));
        wnd->rowList->EnsureVisible(idx);
        HwndRepaintNow(wnd->hwnd);
        PageRowParts p = wnd->PartsOf(idx);
        str::Builder out;
        out.Append(fmt("add=%d,%d,%d,%d reset=%d,%d,%d,%d recording=%d,%d,%d,%d", p.add.x, p.add.y, p.add.dx, p.add.dy,
                       p.reset.x, p.reset.y, p.reset.dx, p.reset.dy, p.recording.x, p.recording.y, p.recording.dx,
                       p.recording.dy));
        out.Append(fmt(" argBox=%d,%d,%d,%d", p.argBox.x, p.argBox.y, p.argBox.dx, p.argBox.dy));
        for (int i = 0; i < p.nChips; i++) {
            Rect c = p.chips[i];
            Rect x = p.chipRemove[i];
            out.Append(fmt(" chip=%s:%d,%d,%d,%d:%d,%d,%d,%d",
                           ShortcutToGpuiStroke(wnd->hotkeys.chips[p.chipIdx[i]].key), c.x, c.y, c.dx, c.dy, x.x, x.y,
                           x.dx, x.dy));
        }
        return finish(0, ToStrTemp(out));
    }
    // "+": the window then takes the next key
    if (str::Eq(action, StrL("begin"))) {
        wnd->BeginRecording(cmdId);
        return finish(0, fmt("%d", (i64)(uintptr_t)wnd->hwnd));
    }
    // "CmdScrollDown 4": typed into the argument box, unless its row is there
    if (str::Eq(action, StrL("add"))) {
        if (!hasKey) return finish(1, StrL("invalid key"));
        bool argRow = len(arg) > 0 && FindCommandRow(wnd->model->rows, cmdId, arg) >= 0;
        wnd->BeginRecording(cmdId, argRow ? arg : Str{});
        if (len(arg) > 0 && !argRow) {
            if (!wnd->editHotkeyArg) return finish(1, StrL("no argument box"));
            wnd->editHotkeyArg->SetText(arg);
        }
        bool ok = wnd->RecordKey(sc, HotkeyBinding::Replace);
        return finish(ok ? 0 : 1, ok ? StrL("added") : StrL("not added"));
    }
    if (str::Eq(action, StrL("remove"))) {
        for (const HotkeyChip& c : wnd->hotkeys.chips) {
            if (c.cmdId != cmdId || !hasKey || !c.key.SameKey(sc)) continue;
            HotkeyChip chip = c;
            chip.arg = str::DupTemp(chip.arg);
            bool ok = wnd->ChangeHotkeys([&chip] { return RemoveHotkey(chip); });
            return finish(ok ? 0 : 1, ok ? StrL("removed") : StrL("not removed"));
        }
        return finish(1, StrL("key not shown"));
    }
    if (str::Eq(action, StrL("reset"))) {
        bool ok = wnd->ChangeHotkeys([cmdId] { return ResetHotkeys(cmdId); });
        return finish(0, fmt("reset=%d", (int)ok));
    }
    return finish(1, StrL("unknown action"));
}

struct RestrictedUseWnd;

struct RestrictedUseListBox : VirtListBox {
    RestrictedUseWnd* owner = nullptr;
    void OnRestrictedMouseDown(VirtMouseEvent* ev);
};

struct RestrictedUseWnd : WindowBase {
    RestrictedUseConfig config;
    RestrictedUseListBox* listBox = nullptr;
    VirtFixedLinesText* commentText = nullptr;
    VirtButton* btnSave = nullptr;
    ILayout* saveLayout = nullptr;
    ILayout* deleteLayout = nullptr;

    bool Create(HWND owner);
    void ToggleSelected();
    void UpdateSelection();
    void UpdateButtons();
    void DrawItem(VirtListBox::DrawItemEvent* ev);
    void OnKeyDown(KeyEvent* ev);
    void OnCancel(VirtMouseEvent* ev = nullptr);
    void OnSave(VirtMouseEvent* ev = nullptr);
    void OnDelete(VirtMouseEvent* ev = nullptr);
    void OnHelp(VirtMouseEvent* ev = nullptr);
};

static SingleWindow<RestrictedUseWnd> gRestrictedUseWnd;

void RestrictedUseListBox::OnRestrictedMouseDown(VirtMouseEvent* ev) {
    int idx = ItemFromPoint(ev->pt);
    VirtListBox::OnMouseDown(ev);
    if (idx >= 0 && owner) {
        owner->ToggleSelected();
    }
}

void RestrictedUseWnd::UpdateButtons() {
    bool changed = RestrictedUseConfigChanged(config);
    saveLayout->SetVisibility(changed ? Visibility::Visible : Visibility::Collapse);
    btnSave->SetIsVisible(changed);
    deleteLayout->SetVisibility(config.fileExists ? Visibility::Visible : Visibility::Collapse);
    if (vroot) {
        DoLayout();
        HwndInvalidate(hwnd);
    }
}

void RestrictedUseWnd::UpdateSelection() {
    int idx = listBox->GetCurrentSelection();
    commentText->SetText(idx >= 0 ? RestrictedUseFeatureDescription(idx) : Str());
}

void RestrictedUseWnd::ToggleSelected() {
    int idx = listBox->GetCurrentSelection();
    if (idx < 0 || idx >= RestrictedUseFeatureCount()) {
        return;
    }
    config.items[idx].enabled = !config.items[idx].enabled;
    UpdateRestrictedUseChanged(config);
    UpdateButtons();
    listBox->Invalidate();
}

void RestrictedUseWnd::DrawItem(VirtListBox::DrawItemEvent* ev) {
    int idx = ev->itemIndex;
    if (idx < 0 || idx >= RestrictedUseFeatureCount()) {
        return;
    }
    Gfx* gfx = ev->gfx;
    Rect row = ev->itemRect;
    Color bg = listBox->GetColor(kColListBg);
    Color text = listBox->GetColor(kColListText);
    if (IsSpecialColor(bg)) {
        bg = GetSysColor(COLOR_WINDOW);
    }
    if (IsSpecialColor(text)) {
        text = GetSysColor(COLOR_WINDOWTEXT);
    }
    PaintDlgListRow(gfx, row, GetDpi(), ev->selected, bg, text);

    int boxDx = DpiScaleByDpi(GetDpi(), kCtrlCheckDip);
    Rect name = DlgListTextRect(row, GetDpi());
    Rect box{name.Right() - boxDx, row.y + (row.dy - boxDx) / 2, boxDx, boxDx};
    name.SubLR(0, boxDx + DpiScale(kCtrlRowGapDip));
    // from the window's font, which follows DPI changes
    PlatformFont* itemFont = config.items[idx].changed ? GetBoldPlatformFont(GetFont()) : GetFont();
    gfx->DrawText(RestrictedUseFeatureName(idx), name, gfxTextLeft | gfxTextVCenter | gfxTextEllipsis, itemFont, text);
    CtrlMetrics m = GetCtrlMetrics(CtrlRole::Field, GetFont(), GetDpi());
    CtrlCheck check = config.items[idx].enabled ? CtrlCheck::On : CtrlCheck::Off;
    PaintCtrlCheck(gfx, box, CtrlSurface::Dialog, m, CtrlLook{}, check, CtrlMark::Box);
}

void RestrictedUseWnd::OnKeyDown(KeyEvent* ev) {
    if (ev->vkey == VK_RETURN && vroot && vroot->focused == listBox) {
        ToggleSelected();
        ev->didHandle = true;
    }
}

void RestrictedUseWnd::OnCancel(VirtMouseEvent*) {
    ScheduleDelete();
}

void RestrictedUseWnd::OnSave(VirtMouseEvent*) {
    if (!SaveRestrictedUseConfig(config)) {
        MsgBox(hwnd, Tr("Failed to save sumatrapdfrestrict.ini."), Tr("Error"), MB_OK | MB_ICONERROR);
        return;
    }
    ScheduleDelete();
}

void RestrictedUseWnd::OnDelete(VirtMouseEvent*) {
    int res =
        MsgBox(hwnd, Tr("Delete sumatrapdfrestrict.ini?"), Tr("Configure Restricted Use"), MB_YESNO | MB_ICONQUESTION);
    if (res != IDYES) {
        return;
    }
    if (!DeleteRestrictedUseConfig()) {
        MsgBox(hwnd, Tr("Failed to delete sumatrapdfrestrict.ini."), Tr("Error"), MB_OK | MB_ICONERROR);
        return;
    }
    ScheduleDelete();
}

void RestrictedUseWnd::OnHelp(VirtMouseEvent*) {
#if defined(SOLOKPDF_PDFIUM)
    LaunchDocumentation(StrL("/Settings#restrict-what-users-can-do"));
#else
    SumatraLaunchBrowser(Str(kRestrictedUseDocsUrl));
#endif
}

bool RestrictedUseWnd::Create(HWND owner) {
    TempStr path = GetPathInExeDirTemp(Str(kRestrictionsFileName));
    bool exists = file::Exists(path);
    LoadRestrictedUseConfig(config, exists ? file::ReadFile(path) : Str(),
                            exists ? RestrictedUseFile::Exists : RestrictedUseFile::Missing);

    CreateCustomArgs args;
    args.owner = owner;
    args.title = Tr("Configure Restricted Use");
    args.visible = false;
    args.style = WS_POPUPWINDOW | WS_CAPTION;
    args.font = GetFont();
    args.icon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(GetAppIconID()));
    CreateCustom(args);
    if (!hwnd) {
        return false;
    }

    auto* vbox = new VBox();
    vbox->alignCross = CrossAxisAlign::Stretch;
    auto* list = new RestrictedUseListBox();
    list->owner = this;
    list->dpi = GetDpi();
    list->font = GetFont();
    list->showFocusRing = true;
    // a check box per row, the controls' row gap apart
    list->itemDy = std::max(list->GetItemHeight(), DpiScale(kCtrlCheckDip + kCtrlRowGapDip));
    list->idealSizeLines = RestrictedUseFeatureCount();
    auto* model = new ListBoxModelStrings();
    for (int i = 0; i < RestrictedUseFeatureCount(); i++) {
        model->strings.Append(RestrictedUseFeatureName(i));
    }
    list->SetModel(model);
    list->SetCurrentSelection(0);
    list->onMouseDown =
        MkMethod1<RestrictedUseListBox, VirtMouseEvent*, &RestrictedUseListBox::OnRestrictedMouseDown>(list);
    list->onSelectionChanged = MkMethod0<RestrictedUseWnd, &RestrictedUseWnd::UpdateSelection>(this);
    list->onDrawItem = MkMethod1<RestrictedUseWnd, VirtListBox::DrawItemEvent*, &RestrictedUseWnd::DrawItem>(this);
    listBox = list;
    vbox->AddChild(NewDlgListBox(list));

    auto* help = new VirtFixedLinesText();
    help->font = GetFont();
    help->ctrlSurface = CtrlSurface::Dialog;
    commentText = help;
    vbox->AddChild(NewDlgSection(help));
    UpdateSelection();

    auto* buttons = NewDlgRow();
    buttons->alignMain = MainAxisAlign::SpaceBetween;
    buttons->alignCross = CrossAxisAlign::CrossCenter;
    auto* left = NewDlgRow();
    auto pad = Insets{4, 0, 4, 0};
    btnSave = NewCtrlButton(hwnd, Tr("Save"), GetFont(), CtrlSurface::Dialog, CtrlButton::Primary);
    btnSave->onClick = MkMethod1<RestrictedUseWnd, VirtMouseEvent*, &RestrictedUseWnd::OnSave>(this);
    saveLayout = new Padding(btnSave, pad);
    left->AddChild(saveLayout);
    auto* btnDelete = NewCtrlButton(hwnd, Tr("Delete File"), GetFont(), CtrlSurface::Dialog);
    btnDelete->onClick = MkMethod1<RestrictedUseWnd, VirtMouseEvent*, &RestrictedUseWnd::OnDelete>(this);
    deleteLayout = new Padding(btnDelete, pad);
    left->AddChild(deleteLayout);
    auto* btnCancel = NewCtrlButton(hwnd, Tr("Cancel"), GetFont(), CtrlSurface::Dialog);
    btnCancel->onClick = MkMethod1<RestrictedUseWnd, VirtMouseEvent*, &RestrictedUseWnd::OnCancel>(this);
    left->AddChild(new Padding(btnCancel, pad));
    buttons->AddChild(left);
    auto* btnHelp = NewCtrlButton(hwnd, Tr("Help"), GetFont(), CtrlSurface::Dialog);
    btnHelp->onClick = MkMethod1<RestrictedUseWnd, VirtMouseEvent*, &RestrictedUseWnd::OnHelp>(this);
    buttons->AddChild(new Padding(btnHelp, pad));
    vbox->AddChild(NewDlgSection(buttons));

    layout = new Padding(vbox, DpiScaledInsets(4, 8));
    UpdateButtons();
    SizeToLayout(this, layout, DpiScale(520), 0, owner);
    UpdateTheme();
    SetIsVisible(true);
    vroot->SetFocus(list);
    return true;
}

static void CloseRestrictedUseWnd(WindowBase::CloseEvent* ev) {
    ((WindowBase*)ev->e->self)->ScheduleDelete();
}

static void ShowRestrictedUseDialog(HWND owner) {
    if (!CanWriteRestrictedUseConfig()) {
        Str msg = fmt(Tr("%s cannot create files in its installation folder.").s, StrL(kAppName));
        if (!IsProcessRunningElevated()) {
            int res = MsgBox(owner, Tr("Administrator access is required. Restart elevated?"),
                             Tr("Configure Restricted Use"), MB_YESNO | MB_ICONERROR);
            if (res == IDYES) {
                LaunchElevated(GetSelfExePathTemp(), StrL("-configure-restricted-use"));
            }
        } else {
            MsgBox(owner, msg, Tr("Configure Restricted Use"), MB_OK | MB_ICONERROR);
        }
        return;
    }
    if (auto* open = gRestrictedUseWnd.Get()) {
        HwndSetFocus(open->hwnd);
        return;
    }
    auto* wnd = new RestrictedUseWnd();
    wnd->closeOnEsc = true;
    wnd->onClose = MkFunc1Void<WindowBase::CloseEvent*>(CloseRestrictedUseWnd);
    wnd->onKeyDown = MkMethod1<RestrictedUseWnd, KeyEvent*, &RestrictedUseWnd::OnKeyDown>(wnd);
    wnd->SetFont(GetAppFont());
    if (!wnd->Create(owner)) {
        delete wnd;
        return;
    }
    gRestrictedUseWnd.Set(wnd);
    RunModalWindow(wnd->hwnd, owner);
}

// above the Settings window when that is open
void ShowConfigureRestrictedUseDialog(MainWindow* win) {
    auto* settings = gAdvancedSettingsWnd.Get();
    HWND owner = settings ? settings->hwnd : nullptr;
    ShowRestrictedUseDialog(owner ? owner : (win ? win->hwndFrame : nullptr));
}
