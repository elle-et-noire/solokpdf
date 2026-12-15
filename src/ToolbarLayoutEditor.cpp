/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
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
#include "Commands.h"
#include "CommandAvailability.h"
#include "SumatraPDF.h"
#include "Translations.h"
#include "Theme.h"
#include "SumatraDialogs.h"
#include "shared/PdfToolsCommon.h"
#include "ToolbarCommon.h"
#include "VirtUia.h"

struct ToolbarEditorRow {
    int token = -1;
    int choice = -1;
    bool included = false;
    bool overLimit = false;
};

struct ToolbarEditorModel : ListBoxModel {
    StrVec tokens;
    StrVec labels;
    Vec<u8> custom;
    Vec<ToolbarEditorRow> rows;
    int pageChoice = -1;

    int ItemsCount() override { return len(rows); }
    Str Item(int i) override;
    void Read(Str layout);
    void CheckLimits();
    bool CanAdd(int choice);
    TempStr LayoutTemp();
};

static TempStr ToolbarLabel(const ToolbarButtonInfo& button) {
    switch (button.cmdId) {
        case 0:
            return Tr("Separator");
        case PageInfoId:
            return Tr("Page Number");
        case ToolbarGroupId:
            return Tr("Space");
        default:
            return ToolbarTipTemp(button.cmdId, button.toolTip, !button.isCustom);
    }
}

Str ToolbarEditorModel::Item(int i) {
    const ToolbarEditorRow& row = rows[i];
    if (row.choice < 0) {
        return fmt(Tr("Unavailable: %s").s, tokens[row.token]);
    }
    Str label = labels[row.choice];
    return row.overLimit ? fmt(Tr("Past toolbar limit: %s").s, label) : label;
}

void ToolbarEditorModel::Read(Str layout) {
    tokens.Reset();
    labels.Reset();
    VecReset(custom);
    VecReset(rows);
    ToolbarChoices choices;
    CollectToolbarChoices(choices);
    pageChoice = choices.ids.Find(StrL("PageInfo"));
    ReadToolbarLayout(layout, choices, tokens);
    for (const auto& button : choices.buttons) {
        labels.Append(ToolbarLabel(button));
        VecAppend(custom, (u8)button.isCustom);
    }
    Vec<u8> listed;
    for (int i = 0; i < len(choices.ids); i++) {
        VecAppend(listed, (u8)0);
    }
    for (int i = 0; i < len(tokens); i++) {
        int choice = FindToolbarChoice(choices, tokens[i]);
        VecAppend(rows, ToolbarEditorRow{i, choice, true});
        if (choice >= 0) {
            listed[choice] = 1;
        }
    }
    for (int i = 0; i < len(choices.ids); i++) {
        Str id = choices.ids[i];
        if (listed[i] || choices.ids.Find(id) != i) {
            continue;
        }
        VecAppend(rows, ToolbarEditorRow{len(tokens), i, false});
        tokens.Append(id);
    }
    CheckLimits();
}

void ToolbarEditorModel::CheckLimits() {
    int builtInCount = 0;
    int customCount = 0;
    for (auto& row : rows) {
        row.overLimit = false;
        if (row.choice < 0 || !row.included) {
            continue;
        }
        bool isCustom = custom[row.choice] != 0;
        row.overLimit = isCustom ? ++customCount > kMaxCustomButtons : ++builtInCount > kMaxLayoutButtons;
    }
}

bool ToolbarEditorModel::CanAdd(int choice) {
    if (choice < 0) {
        return false;
    }
    u8 isCustom = custom[choice];
    int count = 0;
    for (const auto& row : rows) {
        if (row.choice >= 0 && row.included && custom[row.choice] == isCustom) {
            if (choice == pageChoice && row.choice == pageChoice) {
                return false;
            }
            count++;
        }
    }
    return count < (isCustom ? kMaxCustomButtons : kMaxLayoutButtons);
}

TempStr ToolbarEditorModel::LayoutTemp() {
    str::Builder out;
    out.Append(kExplicitToolbarLayout);
    for (const auto& row : rows) {
        if (row.included) {
            out.AppendChar(' ');
            out.Append(tokens[row.token]);
        }
    }
    return ToStrTemp(out);
}

struct ToolbarEditorWnd : WindowBase {
    VirtListBox* list = nullptr;
    ToolbarEditorModel* model = nullptr;
    VirtButton* up = nullptr;
    VirtButton* down = nullptr;
    VirtButton* duplicate = nullptr;
    VirtButton* reset = nullptr;
    int dragFrom = -1;
    int dropAt = -1;
    int dragY = 0;
    bool applying = false;

    bool Create(HWND owner);
    void Reload();
    void UpdateActions();
    void Apply(Str value);
    void Toggle(int i);
    void Move(int from, int to);
    void FinishEdit(int selected);
    void MoveUp(VirtMouseEvent*);
    void MoveDown(VirtMouseEvent*);
    void Duplicate(VirtMouseEvent*);
    void Reset(VirtMouseEvent*);
    void Dismiss(VirtMouseEvent*);
    void DrawRow(VirtListBox::DrawItemEvent*);
    Rect CheckBox(Rect row);
    void MouseDown(VirtMouseEvent*);
    void MouseMove(VirtMouseEvent*);
    void MouseUp(VirtMouseEvent*);
    void CancelDrag();
    void ListKey(VirtKeyEvent*);
    void OnKey(KeyEvent*);
    void OnClose(WindowBase::CloseEvent*);
    void OnDestroy(WindowBase::DestroyEvent*);
    void OnBeforeDelete();
};

static ToolbarEditorWnd* gToolbarEditor = nullptr;

struct ToolbarEditorUia : VirtUiaSource {
    ToolbarEditorWnd* wnd;
    explicit ToolbarEditorUia(ToolbarEditorWnd* w) : wnd(w) {}

    void ListItems(VirtListBox* list, int parent, Vec<VirtUiaNode>& out) override {
        for (int i = 0; i < list->ItemsCount(); i++) {
            const auto& row = wnd->model->rows[i];
            VirtUiaNode node;
            node.role = VirtUiaRole::ListItem;
            node.ctrl = list;
            node.item = i;
            node.parent = parent;
            node.name = wnd->model->Item(i);
            node.rect = list->ItemRect(i);
            node.on = list->IsSelected(i);
            node.focused = node.on && out[parent].focused;
            int idx = len(out);
            VecAppend(out, node);
            if (row.choice >= 0) {
                node.role = VirtUiaRole::Toggle;
                node.name = fmt(Tr("Show %s").s, wnd->model->labels[row.choice]);
                node.parent = idx;
                node.part = 1;
                node.rect = wnd->CheckBox(node.rect);
                node.on = row.included;
                node.enabled = row.included || wnd->model->CanAdd(row.choice);
                node.focused = false;
                VecAppend(out, node);
            }
        }
    }

    void Activate(const VirtUiaNode& node) override {
        if (node.ctrl == wnd->list && node.part == 1) {
            wnd->Toggle(node.item);
            return;
        }
        VirtUiaSource::Activate(node);
    }
};

Rect ToolbarEditorWnd::CheckBox(Rect r) {
    if (r.IsEmpty()) {
        return {};
    }
    int pad = DpiScale(8);
    int dx = DpiScale(kCtrlCheckDip);
    return {IsUIRtl() ? r.Right() - pad - dx : r.x + pad, r.y + (r.dy - dx) / 2, dx, dx};
}

void ToolbarEditorWnd::DrawRow(VirtListBox::DrawItemEvent* ev) {
    const auto& row = model->rows[ev->itemIndex];
    Gfx* gfx = ev->gfx;
    Rect r = ev->itemRect;
    Color normal = ThemeWindowControlBackgroundColor();
    Color bg = ev->selected ? ThemeSelectionBg(normal) : normal;
    Color text = ev->selected ? ThemeSelectionText(bg, ThemeWindowTextColor()) : ThemeWindowTextColor();
    gfx->FillRect(r, bg);
    if (row.choice < 0 || row.overLimit) {
        text = ThemeMutedTextOn(bg);
    }
    Rect box = CheckBox(r);
    if (row.choice >= 0) {
        CtrlMetrics m = GetCtrlMetrics(CtrlRole::Field, list->font, GetDpi());
        CtrlLook look;
        look.disabled = !row.included && !model->CanAdd(row.choice);
        PaintCtrlCheck(gfx, box, CtrlSurface::Dialog, m, look, row.included ? CtrlCheck::On : CtrlCheck::Off,
                       CtrlMark::Box);
    }
    int pad = DpiScale(8);
    r = IsUIRtl() ? Rect{r.x + pad, r.y, box.x - r.x - pad * 2, r.dy}
                  : Rect{box.Right() + pad, r.y, r.Right() - box.Right() - pad * 2, r.dy};
    u32 flags = gfxTextEllipsis | gfxTextVCenter | (IsUIRtl() ? gfxTextRight | gfxTextRtl : 0);
    gfx->DrawText(model->Item(ev->itemIndex), r, flags, list->font, text);
    if (dropAt == ev->itemIndex) {
        Rect target = ev->itemRect;
        if (dropAt > dragFrom) {
            target.y = target.Bottom() - DpiScale(2);
        }
        target.dy = DpiScale(2);
        gfx->FillRect(target, ThemeWindowTextColor());
    }
}

void ToolbarEditorWnd::Reload() {
    if (vroot && vroot->captured == list) {
        vroot->ReleaseCapture();
    }
    CancelDrag();
    int sel = list->GetCurrentSelection();
    model->Read(gSettings->toolbarCustomLayout);
    list->SetModel(model, ListViewport::Keep);
    list->SetCurrentSelection(ClampI(sel, 0, len(model->rows) - 1));
    UpdateActions();
}

void ToolbarEditorWnd::UpdateActions() {
    int sel = list->GetCurrentSelection();
    up->SetIsEnabled(sel > 0);
    down->SetIsEnabled(sel >= 0 && sel + 1 < len(model->rows));
    duplicate->SetIsEnabled(sel >= 0 && model->CanAdd(model->rows[sel].choice));
    reset->SetIsEnabled(!str::IsEmptyOrWhiteSpace(gSettings->toolbarCustomLayout));
}

void ToolbarEditorWnd::Apply(Str value) {
    if (!str::Eq(gSettings->toolbarCustomLayout, value)) {
        applying = true;
        SetSettingsValueFromStr(StrL("ToolbarCustomLayout"), value);
        applying = false;
    }
    UpdateActions();
}

void ToolbarEditorWnd::FinishEdit(int selected) {
    model->CheckLimits();
    list->SetModel(model, ListViewport::Keep);
    list->SetCurrentSelection(selected);
    list->EnsureVisible(selected);
    Apply(model->LayoutTemp());
}

void ToolbarEditorWnd::Toggle(int i) {
    if (i < 0 || i >= len(model->rows)) {
        return;
    }
    auto& row = model->rows[i];
    if (row.choice < 0 || (!row.included && !model->CanAdd(row.choice))) {
        return;
    }
    row.included = !row.included;
    FinishEdit(i);
}

void ToolbarEditorWnd::Move(int from, int to) {
    if (from < 0 || to < 0 || from == to || to >= len(model->rows)) {
        return;
    }
    auto row = model->rows[from];
    VecRemoveAt(model->rows, from);
    VecInsertAt(model->rows, to, row);
    FinishEdit(to);
}

void ToolbarEditorWnd::MoveUp(VirtMouseEvent*) {
    int i = list->GetCurrentSelection();
    Move(i, i - 1);
}

void ToolbarEditorWnd::MoveDown(VirtMouseEvent*) {
    int i = list->GetCurrentSelection();
    Move(i, i + 1);
}

void ToolbarEditorWnd::Duplicate(VirtMouseEvent*) {
    int i = list->GetCurrentSelection();
    if (i < 0 || !model->CanAdd(model->rows[i].choice)) {
        return;
    }
    auto row = model->rows[i];
    row.included = true;
    VecInsertAt(model->rows, i + 1, row);
    FinishEdit(i + 1);
}

void ToolbarEditorWnd::Reset(VirtMouseEvent*) {
    Apply({});
    Reload();
}

void ToolbarEditorWnd::Dismiss(VirtMouseEvent*) {
    ScheduleDelete();
}

void ToolbarEditorWnd::MouseDown(VirtMouseEvent* ev) {
    list->OnMouseDown(ev);
    int i = ev->button == 0 ? list->ItemFromPoint(ev->pt) : -1;
    if (i < 0) {
        return;
    }
    if (CheckBox(list->ItemRect(i)).Contains(ev->ptWindow)) {
        Toggle(i);
        return;
    }
    dragFrom = i;
    dragY = ev->ptWindow.y;
    vroot->SetCapture(list);
}

void ToolbarEditorWnd::MouseMove(VirtMouseEvent* ev) {
    if (dragFrom < 0) {
        list->OnMouseMove(ev);
        return;
    }
    if (dropAt < 0 && abs(ev->ptWindow.y - dragY) < DpiScale(4)) {
        return;
    }
    int localY = ev->ptWindow.y - list->BoundsInWindow().y;
    int y = ClampI(localY, 0, list->UsableDy() - 1);
    if (y != localY) {
        int dy = list->GetItemHeight();
        list->ScrollBy(localY < 0 ? -dy : dy);
    }
    int i = list->ItemFromPoint({DpiScale(1), y});
    if (i != dropAt) {
        dropAt = i;
        list->Invalidate();
    }
    ev->didHandle = true;
}

void ToolbarEditorWnd::MouseUp(VirtMouseEvent* ev) {
    if (ev->button == 0 && dragFrom >= 0) {
        int from = dragFrom;
        int to = dropAt;
        CancelDrag();
        vroot->ReleaseCapture();
        Move(from, to);
    }
    list->OnMouseUp(ev);
}

void ToolbarEditorWnd::CancelDrag() {
    dragFrom = -1;
    dropAt = -1;
    list->Invalidate();
    list->OnCaptureLost();
}

void ToolbarEditorWnd::ListKey(VirtKeyEvent* ev) {
    if (ev->vkey == VK_SPACE && !ev->isAlt && !ev->isCtrl) {
        Toggle(list->GetCurrentSelection());
    } else {
        list->OnKeyDown(ev);
        return;
    }
    ev->didHandle = true;
}

void ToolbarEditorWnd::OnKey(KeyEvent* ev) {
    if (!vroot || vroot->focused != list || !ev->isAlt || ev->isCtrl) {
        return;
    }
    if (ev->vkey == VK_UP || ev->vkey == VK_DOWN) {
        int i = list->GetCurrentSelection();
        Move(i, i + (ev->vkey == VK_DOWN ? 1 : -1));
        ev->didHandle = true;
    }
}

void ToolbarEditorWnd::OnClose(WindowBase::CloseEvent*) {
    ScheduleDelete();
}

void ToolbarEditorWnd::OnDestroy(WindowBase::DestroyEvent*) {
    ScheduleDelete();
}

bool ToolbarEditorWnd::Create(HWND owner) {
    PlatformFont* font = DlgUiFont(kToolDlgTextFontPx);
    if (!CreateToolDialog(this, owner, Tr("Toolbar Buttons"), font, ThemeWindowTextColor(),
                          ThemeWindowControlBackgroundColor())) {
        return false;
    }
    SetFont(font);
    auto* vbox = new VBox();
    vbox->alignCross = CrossAxisAlign::Stretch;
    vbox->AddChild(
        NewDlgCaption(Tr("Drag rows or use Alt+Up and Alt+Down to reorder buttons."), font, TextRole::Muted));
    list = NewDlgList(GetDpi(), font);
    list->idealSizeLines = 12;
    list->SetUiaName(Tr("Toolbar button order"));
    list->showFocusRing = true;
    model = new ToolbarEditorModel();
    list->SetModel(model);
    list->onSelectionChanged = MkMethod0<ToolbarEditorWnd, &ToolbarEditorWnd::UpdateActions>(this);
    list->onDrawItem = MkMethod1<ToolbarEditorWnd, VirtListBox::DrawItemEvent*, &ToolbarEditorWnd::DrawRow>(this);
    list->onMouseDown = MkMethod1<ToolbarEditorWnd, VirtMouseEvent*, &ToolbarEditorWnd::MouseDown>(this);
    list->onMouseMove = MkMethod1<ToolbarEditorWnd, VirtMouseEvent*, &ToolbarEditorWnd::MouseMove>(this);
    list->onMouseUp = MkMethod1<ToolbarEditorWnd, VirtMouseEvent*, &ToolbarEditorWnd::MouseUp>(this);
    list->onCaptureLost = MkMethod0<ToolbarEditorWnd, &ToolbarEditorWnd::CancelDrag>(this);
    list->onKeyDown = MkMethod1<ToolbarEditorWnd, VirtKeyEvent*, &ToolbarEditorWnd::ListKey>(this);
    vbox->AddChild(NewDlgListBox(list), 1);

    auto* actions = NewDlgRow();
    auto addButton = [&](Str label, VirtMouseHandler onClick) {
        auto* button = NewDlgButton(hwnd, label, font, CtrlButton::Secondary);
        button->onClick = onClick;
        actions->AddChild(button);
        return button;
    };
    up = addButton(Tr("Move Up"), MkMethod1<ToolbarEditorWnd, VirtMouseEvent*, &ToolbarEditorWnd::MoveUp>(this));
    down = addButton(Tr("Move Down"), MkMethod1<ToolbarEditorWnd, VirtMouseEvent*, &ToolbarEditorWnd::MoveDown>(this));
    duplicate =
        addButton(Tr("Add Another"), MkMethod1<ToolbarEditorWnd, VirtMouseEvent*, &ToolbarEditorWnd::Duplicate>(this));
    reset =
        addButton(Tr("Restore Default"), MkMethod1<ToolbarEditorWnd, VirtMouseEvent*, &ToolbarEditorWnd::Reset>(this));
    auto* close = NewDlgButton(hwnd, Tr("Close"), font, CtrlButton::Primary);
    close->onClick = MkMethod1<ToolbarEditorWnd, VirtMouseEvent*, &ToolbarEditorWnd::Dismiss>(this);
    vbox->AddChild(new Padding(actions, DpiScaledInsets(0, kToolDlgPadDx)));
    vbox->AddChild(NewDlgFooter(nullptr, close));
    layout = vbox;
    Reload();
    SizeToLayout(this, layout, DpiScale(500), 0, owner);
    UpdateTheme();
    EnableVirtUia(vroot, new ToolbarEditorUia(this));
    SetIsVisible(true);
    SetFocusTo(list);
    return true;
}

void ToolbarEditorWnd::OnBeforeDelete() {
    if (gToolbarEditor == this) {
        gToolbarEditor = nullptr;
    }
}

void ShowToolbarLayoutEditor(HWND owner) {
    if (!HasPermission(Perm::SavePreferences)) {
        return;
    }
    if (gToolbarEditor && gToolbarEditor->hwnd) {
        HwndSetFocus(gToolbarEditor->hwnd);
        return;
    }
    auto* wnd = new ToolbarEditorWnd();
    wnd->closeOnEsc = true;
    wnd->onKeyDown = MkMethod1<ToolbarEditorWnd, KeyEvent*, &ToolbarEditorWnd::OnKey>(wnd);
    wnd->onClose = MkMethod1<ToolbarEditorWnd, WindowBase::CloseEvent*, &ToolbarEditorWnd::OnClose>(wnd);
    wnd->onDestroy = MkMethod1<ToolbarEditorWnd, WindowBase::DestroyEvent*, &ToolbarEditorWnd::OnDestroy>(wnd);
    wnd->onBeforeDelete = MkMethod0<ToolbarEditorWnd, &ToolbarEditorWnd::OnBeforeDelete>(wnd);
    gToolbarEditor = wnd;
    if (!wnd->Create(owner)) {
        delete wnd;
    }
}

void SyncToolbarLayoutEditor() {
    auto* wnd = gToolbarEditor;
    if (wnd && wnd->hwnd && !wnd->applying) {
        wnd->Reload();
    }
}
