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

#include "Settings.h"
#include "AppSettings.h"
#include "SumatraPDF.h"
#include "SumatraDialogs.h"
#include "Theme.h"
#include "Translations.h"
#include "VirtUia.h"
#include "shared/PdfToolsCommon.h"
#include "ThemeEditorModel.h"
#include "ThemeEditor.h"

struct ThemeSample : VirtCtrl {
    ThemeDraft* draft = nullptr;

    Size GetIdealSize() override { return {DpiScale(540), DpiScale(184)}; }
    void Paint(VirtPaintCtx& ctx) override;
};

static Color SampleAccent(Theme& theme, Color canvas) {
    Color blue = IsLightColor(canvas) ? MkRgb(0x0f, 0x6c, 0xbd) : MkRgb(0x4c, 0x9e, 0xe8);
    return GetParsedColor(theme.accentColor, blue);
}

void ThemeSample::Paint(VirtPaintCtx& ctx) {
    if (!draft) {
        return;
    }
    const auto& display = draft->display;
    Theme& theme = *draft->colors;
    Color canvas = GetParsedColor(theme.backgroundColor, kColWhite);
    Color ink = GetParsedColor(theme.textColor, kColBlack);
    Color accent = SampleAccent(theme, canvas);
    Color panel = GetParsedColor(theme.controlBackgroundColor, canvas);
    Color edge = GetParsedColor(theme.edgeColor, AccentColor(canvas, 32));
    bool rtl = IsUIRtl();
    u32 flags = gfxTextVCenter | gfxTextEllipsis | (rtl ? gfxTextRight | gfxTextRtl : 0);
    int pad = DpiScale(8);
    int fontSize = display.uiSize > 0 ? display.uiSize : DpiScale(13);
    PlatformFont* font = GetUserGuiFont(display.uiFont, fontSize);
    int line = PlatformFontLineHeight(font);
    Gfx* gfx = ctx.gfx;
    Rect r = ctx.bounds;
    int columnDx = r.dx / 3;
    if (columnDx <= 2 * pad || r.dy <= 2 * pad) {
        return;
    }
    auto columnX = [&](int col) { return rtl ? r.Right() - (col + 1) * columnDx : r.x + col * columnDx; };
    float originalSpacing = gfx->letterSpacingPx;
    gfx->letterSpacingPx = GfxLetterSpacingPx(theme.letterSpacing);
    defer {
        gfx->letterSpacingPx = originalSpacing;
    };
    auto text = [&](Str s, Rect col, int y) {
        gfx->DrawText(s, {col.x + pad, y, col.dx - 2 * pad, line}, flags, font, ink);
    };

    gfx->FillRect(r, canvas);
    Rect outline = {columnX(0), r.y, columnDx, r.dy};
    gfx->PushClip(outline);
    gfx->FillRect(outline, panel);
    text(Tr("Outline"), outline, r.y + pad);
    int rowDy = line + (display.compactLists ? pad / 2 : pad);
    int y = r.y + 2 * pad + line;
    gfx->FillRect({outline.x, y, outline.dx, rowDy}, accent);
    Color selectedText = IsLightColor(accent) ? kColBlack : kColWhite;
    gfx->DrawText(Tr("Introduction"), {outline.x + pad, y, outline.dx - 2 * pad, rowDy}, flags, font, selectedText);
    text(Tr("Results"), outline, y + rowDy);
    text(Tr("References"), outline, y + 2 * rowDy);
    gfx->PopClip();

    Rect page = {columnX(1) + pad, r.y + pad, columnDx - 2 * pad, r.dy - 2 * pad};
    gfx->FillRect(page, panel);
    gfx->FillRect({page.x, page.y, page.dx, 1}, edge);
    gfx->PushClip(page);
    text(Tr("Annotation"), page, page.y + pad);
    text(Tr("Selected text"), page, page.y + pad + line);
    if (!display.compactCards) {
        text(Tr("on this page"), page, page.y + pad + 2 * line);
    }
    text(Tr("Review note"), page, page.y + 2 * pad + (display.compactCards ? 2 : 3) * line);
    gfx->PopClip();

    Rect chat = {columnX(2), r.y, columnDx, r.dy};
    gfx->PushClip(chat);
    gfx->FillRect(chat, panel);
    text(Tr("AI Chat"), chat, r.y + pad);
    int spacing = (int)roundf(line * (display.chatSpacing > 0 ? display.chatSpacing : 1.5f));
    y = r.y + line + pad * 2;
    text(Tr("What is the topic?"), chat, y);
    text(Tr("See the introduction"), chat, y + spacing);
    text(Tr("and results."), chat, y + 2 * spacing);
    gfx->PopClip();
}

enum ThemeEditField {
    kThemeName,
    kThemeAccent,
    kThemeCanvas,
    kThemeText,
    kThemeLetterSpacing,
    kThemeFont,
    kThemeSize,
    kThemeSpacing,
    kThemeFieldCount,
};

struct ThemeEditorWnd : WindowBase {
    ~ThemeEditorWnd() override { delete draft; }

    ThemeDraft* draft = nullptr;
    Edit* edits[kThemeFieldCount]{};
    Checkbox* compactLists = nullptr;
    Checkbox* compactCards = nullptr;
    Checkbox* applyColors = nullptr;
    Checkbox* applyDisplay = nullptr;
    VirtButton* apply = nullptr;
    VirtText* status = nullptr;
    ThemeSample* preview = nullptr;
    bool filling = false;

    bool Create(HWND owner);
    void FillFields();
    void Changed();
    ThemeParts Parts() const;
    Str ReadColors();
    Str ReadDisplay();
    bool Validate(ThemeParts parts);
    void Message(Str text);
    void Import(VirtMouseEvent*);
    void Export(VirtMouseEvent*);
    void Apply(VirtMouseEvent*);
    void Dismiss(VirtMouseEvent*);
    void OnClose(WindowBase::CloseEvent*);
    void OnDestroy(WindowBase::DestroyEvent*);
};

static SingleWindow<ThemeEditorWnd> gThemeEditor;

static TempStr ColorText(Color color) {
    return SerializeColorTemp(MkRgb(GetRed(color), GetGreen(color), GetBlue(color)));
}

void ThemeEditorWnd::FillFields() {
    filling = true;
    Theme& colors = *draft->colors;
    Color canvas = GetParsedColor(colors.backgroundColor, kColWhite);
    edits[kThemeName]->SetText(colors.name);
    edits[kThemeAccent]->SetText(ColorText(SampleAccent(colors, canvas)));
    edits[kThemeCanvas]->SetText(ColorText(canvas));
    edits[kThemeText]->SetText(ColorText(GetParsedColor(colors.textColor, kColBlack)));
    edits[kThemeLetterSpacing]->SetText(fmt("%g", colors.letterSpacing));
    edits[kThemeFont]->SetText(draft->display.uiFont);
    edits[kThemeSize]->SetText(fmt("%d", draft->display.uiSize));
    edits[kThemeSpacing]->SetText(fmt("%g", draft->display.chatSpacing));
    compactLists->SetIsChecked(draft->display.compactLists);
    compactCards->SetIsChecked(draft->display.compactCards);
    preview->draft = draft;
    preview->Invalidate();
    filling = false;
}

Str ThemeEditorWnd::ReadColors() {
    Str name = edits[kThemeName]->GetTextTemp();
    str::TrimWSInPlace(name, str::TrimOpt::Both);
    Str error;
    if (len(name) == 0 || !IsThemeEditorText(name)) {
        error = Tr("Enter a valid theme name.");
    } else {
        str::ReplaceWithCopy(&draft->colors->name, name);
    }

    ParsedColor* colors[] = {&draft->colors->accentColor, &draft->colors->backgroundColor, &draft->colors->textColor};
    static_assert(dimof(colors) == kThemeText - kThemeAccent + 1);
    for (int i = 0; i < dimofi(colors); i++) {
        Str text = edits[kThemeAccent + i]->GetTextTemp();
        if (IsThemeEditorRgb(text)) {
            SetColorText(*colors[i], text);
        } else if (len(error) == 0) {
            error = Tr("Enter colors as #RRGGBB.");
        }
    }
    if (!ParseThemeLetterSpacing(edits[kThemeLetterSpacing]->GetTextTemp(), draft->colors->letterSpacing) &&
        len(error) == 0) {
        error = fmt(Tr("Enter letter spacing from 0 to %g.").s, kMaxThemeLetterSpacing);
    }
    return error;
}

Str ThemeEditorWnd::ReadDisplay() {
    auto& display = draft->display;
    Str error;
    Str font = edits[kThemeFont]->GetTextTemp();
    str::TrimWSInPlace(font, str::TrimOpt::Both);
    if (IsThemeEditorText(font)) {
        str::ReplaceWithCopy(&display.uiFont, font);
    } else {
        error = Tr("Enter a valid UI font name.");
    }
    if (!ParseThemeUiSize(edits[kThemeSize]->GetTextTemp(), display.uiSize) && len(error) == 0) {
        error =
            fmt(Tr("Enter 0 for the default font size, or a size from %d to %d.").s, kThemeUiSizeMin, kThemeUiSizeMax);
    }
    if (!ParseThemeChatSpacing(edits[kThemeSpacing]->GetTextTemp(), display.chatSpacing) && len(error) == 0) {
        error = Tr("Enter 0 for default chat spacing, or a value from 1 to 3.");
    }
    display.compactLists = compactLists->IsChecked();
    display.compactCards = compactCards->IsChecked();
    return error;
}

ThemeParts ThemeEditorWnd::Parts() const {
    if (applyColors->IsChecked()) {
        return applyDisplay->IsChecked() ? ThemeParts::Both : ThemeParts::Colors;
    }
    return applyDisplay->IsChecked() ? ThemeParts::Display : ThemeParts::None;
}

void ThemeEditorWnd::Changed() {
    if (filling || !preview) {
        return;
    }
    Str colors = ReadColors();
    Str display = ReadDisplay();
    preview->Invalidate();
    apply->SetIsEnabled(Parts() != ThemeParts::None);
    status->SetText(colors ? colors : display);
}

void ThemeEditorWnd::Message(Str text) {
    status->SetText(text);
    status->Invalidate();
    AnnounceWindowStatus(vroot, text, Tr("Theme editor"));
}

bool ThemeEditorWnd::Validate(ThemeParts parts) {
    Str colors = ReadColors();
    Str display = ReadDisplay();
    if (HasThemePart(parts, ThemeParts::Colors) && colors) {
        Message(colors);
        return false;
    }
    if (HasThemePart(parts, ThemeParts::Display) && display) {
        Message(display);
        return false;
    }
    return parts != ThemeParts::None;
}

enum class ThemeFileMode {
    Open,
    Save
};

static TempStr PickThemeFile(HWND owner, ThemeFileMode mode) {
    WCHAR path[MAX_PATH]{};
    OPENFILENAMEW args{};
    args.lStructSize = sizeof(args);
    args.hwndOwner = owner;
    args.lpstrFilter = L"SolokPDF Theme Files\0*.soloktheme\0";
    args.lpstrDefExt = L"soloktheme";
    args.lpstrFile = path;
    args.nMaxFile = dimof(path);
    args.Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST;
    args.Flags |= mode == ThemeFileMode::Save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST;
    bool picked = TakeTestSaveFileName(&args);
    if (!picked) {
        picked = mode == ThemeFileMode::Save ? GetSaveFileNameW(&args) : GetOpenFileNameW(&args);
    }
    return picked ? ToUtf8Temp(WStr(path)) : TempStr{};
}

void ThemeEditorWnd::Import(VirtMouseEvent*) {
    if (!CanAccessDisk()) {
        return;
    }
    HWND owner = hwnd;
    Str path = PickThemeFile(owner, ThemeFileMode::Open);
    if (len(path) == 0 || gThemeEditor.Get() != this || !IsWindow(owner)) {
        return;
    }
    Str error;
    ThemeDraft* imported = LoadThemeDraft(path, error);
    if (!imported) {
        Message(error);
        return;
    }
    preview->draft = nullptr;
    delete draft;
    draft = imported;
    FillFields();
    Message(ThemeNameExists(draft->colors->name)
                ? Tr("A theme with this name already exists. Rename it to apply its colors.")
                : Tr("Theme loaded. Choose what to apply."));
}

void ThemeEditorWnd::Export(VirtMouseEvent*) {
    if (!CanAccessDisk() || !Validate(ThemeParts::Both)) {
        return;
    }
    HWND owner = hwnd;
    Str path = PickThemeFile(owner, ThemeFileMode::Save);
    if (len(path) == 0 || gThemeEditor.Get() != this || !IsWindow(owner)) {
        return;
    }
    Message(SaveThemeDraft(path, *draft) ? Tr("Theme file saved.") : Tr("Could not save the theme file."));
}

void ThemeEditorWnd::Apply(VirtMouseEvent*) {
    ThemeParts parts = Parts();
    if (!Validate(parts)) {
        return;
    }
    Str error;
    bool applied = ApplyThemeDraft(*draft, parts, error);
    if (gThemeEditor.Get() != this || !hwnd) {
        return;
    }
    if (!applied) {
        Message(error);
        return;
    }
    ScheduleDelete();
}

void ThemeEditorWnd::Dismiss(VirtMouseEvent*) {
    ScheduleDelete();
}

void ThemeEditorWnd::OnClose(WindowBase::CloseEvent*) {
    ScheduleDelete();
}

void ThemeEditorWnd::OnDestroy(WindowBase::DestroyEvent*) {
    ScheduleDelete();
}

bool ThemeEditorWnd::Create(HWND owner) {
    PlatformFont* font = DlgUiFont(kToolDlgTextFontPx);
    if (!CreateToolDialog(this, owner, Tr("Theme Editor"), font, ThemeWindowTextColor(),
                          ThemeWindowControlBackgroundColor())) {
        return false;
    }
    SetFont(font);
    draft = NewThemeDraft();
    auto* vbox = new VBox();
    vbox->alignCross = CrossAxisAlign::Stretch;
    auto* groups = NewDlgRow();
    groups->alignCross = CrossAxisAlign::CrossStart;
    auto* colors = new VBox();
    auto* display = new VBox();
    groups->AddChild(colors, 1);
    groups->AddChild(display, 1);
    for (auto* group : {colors, display}) {
        group->alignCross = CrossAxisAlign::Stretch;
    }
    auto onChange = MkMethod0<ThemeEditorWnd, &ThemeEditorWnd::Changed>(this);
    auto field = [&](VBox* group, ThemeEditField index, Str label, Str cue = {}) {
        auto* row = NewDlgRow();
        row->AddChild(new MinDxBox(NewDlgLabel(label, font, TextRole::Normal, kToolDlgLineDy), DpiScale(112)));
        auto* edit = NewDlgBorderedEdit(hwnd, font, cue);
        edit->idealDx = DpiScale(134);
        HwndSetUiaName(edit->hwnd, label);
        edit->onTextChanged = onChange;
        edits[index] = edit;
        row->AddChild(edit, 1);
        group->AddChild(row);
    };
    auto check = [&](VBox* group, Str label, Checkbox::State state) {
        auto* c = NewDlgCheckbox(hwnd, label, font, state == Checkbox::State::Checked);
        c->onStateChanged = onChange;
        group->AddChild(c);
        return c;
    };
    auto checked = Checkbox::State::Checked;
    auto unchecked = Checkbox::State::Unchecked;
    applyColors = check(colors, Tr("Apply Theme Colors"), checked);
    field(colors, kThemeName, Tr("Theme Name"));
    field(colors, kThemeAccent, Tr("Accent Color"));
    field(colors, kThemeCanvas, Tr("Page Surround"));
    field(colors, kThemeText, Tr("Text Color"));
    field(colors, kThemeLetterSpacing, Tr("Letter Spacing"));
    applyDisplay = check(display, Tr("Apply Display Settings"), unchecked);
    field(display, kThemeFont, Tr("UI Font"), Tr("Default"));
    field(display, kThemeSize, Tr("UI Font Size"));
    field(display, kThemeSpacing, Tr("Chat Line Spacing"));
    compactLists = check(display, Tr("Compact Reader Lists"), unchecked);
    compactCards = check(display, Tr("Compact Annotation Cards"), unchecked);
    vbox->AddChild(new Padding(groups, DpiScaledInsets(kToolDlgPadDx, kToolDlgPadDx)));

    vbox->AddChild(NewDlgCaption(Tr("Preview"), font, TextRole::Muted));
    preview = new ThemeSample();
    preview->kind = "virtThemeSample";
    vbox->AddChild(new Padding(preview, DpiScaledInsets(4, kToolDlgPadDx)));
    status = NewDlgLabel({}, font, TextRole::Muted, kToolDlgLineDy);
    status->ellipsis = true;
    vbox->AddChild(new Padding(status, DpiScaledInsets(0, kToolDlgPadDx)));

    auto* actions = NewDlgRow();
    auto button = [&](Str label, CtrlButton role, VirtMouseHandler onClick) {
        auto* b = NewDlgButton(hwnd, label, font, role);
        b->onClick = onClick;
        actions->AddChild(b);
        return b;
    };
    if (CanAccessDisk()) {
        button(Tr("Import..."), CtrlButton::Secondary,
               MkMethod1<ThemeEditorWnd, VirtMouseEvent*, &ThemeEditorWnd::Import>(this));
        button(Tr("Export..."), CtrlButton::Secondary,
               MkMethod1<ThemeEditorWnd, VirtMouseEvent*, &ThemeEditorWnd::Export>(this));
    }
    actions->AddChild(new Spacer(0, 0), 1);
    button(Tr("Cancel"), CtrlButton::Secondary,
           MkMethod1<ThemeEditorWnd, VirtMouseEvent*, &ThemeEditorWnd::Dismiss>(this));
    apply = button(Tr("Apply"), CtrlButton::Primary,
                   MkMethod1<ThemeEditorWnd, VirtMouseEvent*, &ThemeEditorWnd::Apply>(this));
    vbox->AddChild(new Padding(actions, DpiScaledInsets(kToolDlgFootPadDy, kToolDlgPadDx)));
    layout = vbox;
    FillFields();
    SizeToLayout(this, layout, DpiScale(570), 0, owner);
    UpdateTheme();
    SetIsVisible(true);
    EditSetFocus(edits[kThemeName]);
    return true;
}

void ShowThemeEditor(HWND owner) {
    if (!HasPermission(Perm::SavePreferences)) {
        return;
    }
    auto* open = gThemeEditor.Get();
    if (open && open->hwnd) {
        HwndSetFocus(open->hwnd);
        return;
    }
    auto* wnd = new ThemeEditorWnd();
    wnd->closeOnEsc = true;
    wnd->onClose = MkMethod1<ThemeEditorWnd, WindowBase::CloseEvent*, &ThemeEditorWnd::OnClose>(wnd);
    wnd->onDestroy = MkMethod1<ThemeEditorWnd, WindowBase::DestroyEvent*, &ThemeEditorWnd::OnDestroy>(wnd);
    gThemeEditor.Set(wnd);
    if (!wnd->Create(owner)) {
        delete wnd;
    }
}
