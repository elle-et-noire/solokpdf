/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

#include "base/Base.h"
#include "base/SettingsUtil.h"
#include "gui/Dpi.h"
#include "base/Win.h"

#include "gui/UIModels.h"
#include "gui/Layout.h"
#include "gui/win/WinGui.h"
#include "gui/PlatformFont.h"
#include "gui/Gfx.h"
#include "gui/GuiColors.h"
#include "gui/VirtCtrl.h"
#include "gui/win/ChromeCtrl.h"

#include "Settings.h"
#include "Theme.h"
#include "Translations.h"
#include "FilterHighlightDraw.h"
#include "SumatraDialogs.h"
#include "AdvancedSettingsDialogCommon.h"
#include "Accelerators.h"
#include "SvgIcons.h"
#include "Commands.h"
#include "Hotkeys.h"
#include "SettingsPage.h"
#include "SettingsPageDraw.h"

// fonts (px at 96 dpi)
constexpr int kNameFontPx = 14;
constexpr int kDescFontPx = 12;
constexpr int kNoteFontPx = 11;
constexpr int kValueFontPx = 13;
constexpr int kTitleFontPx = 20;
constexpr int kGroupFontPx = 14;

// spacing (DIP), roomy like Obsidian's
constexpr int kRowPadDy = 14;
constexpr int kCommonPadDy = 8;
constexpr int kDescGapDy = 3;
constexpr int kErrorGapDy = 8;
// the tinted band behind the reason a value was refused
constexpr int kErrorPadDx = 6;
constexpr int kErrorPadDy = 3;
constexpr int kCtrlGapDx = 24;
constexpr int kCtrlGapDy = 8;
constexpr int kTitleTopDy = 8;
constexpr int kTitleBottomDy = 10;
constexpr int kGroupTopDy = 22;
constexpr int kGroupBottomDy = 4;
// a field's or list's width: a share of the row between these
#ifdef SOLOKPDF_PDFIUM
constexpr int kFieldMinDx = 160;
#else
constexpr int kFieldMinDx = 140;
#endif
constexpr int kFieldMaxDx = 240;
constexpr int kFieldSharePct = 40;
constexpr int kSummaryMaxDx = 160;
constexpr int kSwatchDx = 14;
// a Hotkeys row (DIP): key chips, their x, and the add / reset buttons
constexpr int kHotkeyPadDy = 10;
constexpr int kChipPadDx = 8;
// the text box for a command's argument while recording
constexpr int kArgBoxDx = 64;
constexpr int kChipGapDx = 6;
constexpr int kChipRemoveDx = 14;
constexpr int kIconBtnDx = 28;
constexpr int kIconPx = 16;
constexpr int kNameMinDx = 120;

static PlatformFont* NameFont() {
    return DlgUiFont(kNameFontPx);
}

static PlatformFont* DescFont() {
    return DlgUiFont(kDescFontPx);
}

PlatformFont* PageValueFont() {
    return DlgUiFont(kValueFontPx);
}

static PlatformFont* NoteFont() {
    return DlgUiFont(kNoteFontPx);
}

static Str NoteLabel(SettingNote note) {
    switch (note) {
        case SettingNote::Restart:
            return Tr("Restart required");
        case SettingNote::Reopen:
            return Tr("Applies to documents opened after the change");
        default:
            return {};
    }
}

static int Dip(const PageRowCtx& ctx, int v) {
    return DpiScaleByDpi(ctx.dpi, v);
}

static SettingItem* RowItem(const PageRow& row, const PageRowCtx& ctx) {
    return row.kind == PageRowKind::Setting ? (*ctx.items)[row.itemIdx] : nullptr;
}

static CtrlRole RoleFor(SettingCtrl c) {
    switch (c) {
        case SettingCtrl::Choice:
        case SettingCtrl::EditableChoice:
            return CtrlRole::DropDown;
        case SettingCtrl::External:
        case SettingCtrl::ToolbarLayout:
        case SettingCtrl::ThemeEditor:
            return CtrlRole::Button;
        default:
            return CtrlRole::Field;
    }
}

// the control column's width and its control's size
static Size CtrlSize(Gfx* gfx, SettingItem* item, const PageRowCtx& ctx, int width, int* columnDx) {
    SettingCtrl c = SettingCtrlFor(item);
    CtrlMetrics m = GetCtrlMetrics(RoleFor(c), PageValueFont(), ctx.dpi);
    Size sz;
    if (c == SettingCtrl::Switch) {
        sz = {Dip(ctx, kCtrlSwitchDxDip), Dip(ctx, kCtrlSwitchDyDip)};
        *columnDx = sz.dx;
        return sz;
    }
    if (c == SettingCtrl::External) {
        sz = {gfx->MeasureText(SettingActionLabel(c), PageValueFont()).dx + 2 * m.padX, m.dy};
        int summaryDx =
            std::min(gfx->MeasureText(SettingSummaryTemp(item), PageValueFont()).dx, Dip(ctx, kSummaryMaxDx));
        *columnDx = sz.dx + Dip(ctx, kCtrlGapDx) / 2 + summaryDx;
        return sz;
    }
    if (c == SettingCtrl::ToolbarLayout || c == SettingCtrl::ThemeEditor) {
        sz = {gfx->MeasureText(SettingActionLabel(c), PageValueFont()).dx + 2 * m.padX, m.dy};
        *columnDx = sz.dx;
        return sz;
    }
    int dx = ClampI(width * kFieldSharePct / 100, Dip(ctx, kFieldMinDx), Dip(ctx, kFieldMaxDx));
    sz = {dx, m.dy};
    *columnDx = dx;
    return sz;
}

struct SettingColumns {
    Size ctrl;
    int columnDx = 0;
    int textDx = 0;
    bool stacked = false;
};

static SettingColumns SettingColumnsFor(Gfx* gfx, const PageRow& row, const PageRowCtx& ctx, int width) {
    SettingItem* item = RowItem(row, ctx);
    SettingColumns cols;
    cols.ctrl = CtrlSize(gfx, item, ctx, width, &cols.columnDx);
    cols.textDx = std::max(width - cols.columnDx - Dip(ctx, kCtrlGapDx), 1);
#ifdef SOLOKPDF_PDFIUM
    // Give long names and application notes the full width above the control.
    Str label = SettingLabelTemp(item->name, row.category);
    Str note = NoteLabel(SettingNoteFor(item));
    if (gfx->MeasureText(label, NameFont()).dx > cols.textDx ||
        (len(note) && gfx->MeasureText(note, NoteFont()).dx > cols.textDx)) {
        cols.textDx = width;
        cols.stacked = true;
    }
#endif
    return cols;
}

static Str ErrorFor(SettingItem* item, const PageRow& row, const PageRowCtx& ctx) {
    return row.itemIdx == ctx.errorItemIdx && item ? ctx.error : Str();
}

static int RowPadding(const PageRow& row, const PageRowCtx& ctx) {
#ifdef SOLOKPDF_PDFIUM
    if (row.category == kCatCommon && (!ctx.words || !len(*ctx.words))) {
        return Dip(ctx, kCommonPadDy);
    }
#endif
    return Dip(ctx, kRowPadDy);
}

int MeasurePageRow(Gfx* gfx, const PageRow& row, const PageRowCtx& ctx, int width) {
    if (row.kind == PageRowKind::Message) {
        return gfx->MeasureWrappedHeight(row.group, NameFont(), width) + 2 * RowPadding(row, ctx);
    }
    if (row.IsButton()) {
        return GetCtrlMetrics(CtrlRole::Button, PageValueFont(), ctx.dpi).dy + 2 * RowPadding(row, ctx);
    }
    if (row.kind == PageRowKind::Title) {
        PlatformFont* font = GetBoldPlatformFont(DlgUiFont(kTitleFontPx));
        return Dip(ctx, kTitleTopDy) + gfx->MeasureText(StrL("Ag"), font).dy + Dip(ctx, kTitleBottomDy);
    }
    if (row.kind == PageRowKind::Group) {
        PlatformFont* font = GetBoldPlatformFont(DlgUiFont(kGroupFontPx));
        return Dip(ctx, kGroupTopDy) + gfx->MeasureText(StrL("Ag"), font).dy + Dip(ctx, kGroupBottomDy);
    }
    if (row.kind == PageRowKind::Command) {
        int nameDy = gfx->MeasureText(StrL("Ag"), NameFont()).dy;
        int chipDy = GetCtrlMetrics(CtrlRole::Button, PageValueFont(), ctx.dpi).dy;
        return std::max({nameDy, chipDy, Dip(ctx, kIconBtnDx)}) + 2 * Dip(ctx, kHotkeyPadDy);
    }
    SettingItem* item = RowItem(row, ctx);
    SettingColumns cols = SettingColumnsFor(gfx, row, ctx, width);
    int textDx = cols.textDx;
    int dy = gfx->MeasureText(StrL("Ag"), NameFont()).dy;
    Str desc = SettingDescription(item);
    if (len(desc) > 0) {
        dy += Dip(ctx, kDescGapDy) + gfx->MeasureWrappedHeight(desc, DescFont(), textDx);
    }
    Str note = NoteLabel(SettingNoteFor(item));
    if (len(note) > 0) {
        dy += Dip(ctx, kDescGapDy) + gfx->MeasureText(note, NoteFont()).dy;
    }
    Str error = ErrorFor(item, row, ctx);
    if (len(error) > 0) {
        dy += Dip(ctx, kErrorGapDy) + gfx->MeasureWrappedHeight(error, DescFont(), textDx);
    }
    dy = cols.stacked ? dy + Dip(ctx, kCtrlGapDy) + cols.ctrl.dy : std::max(dy, cols.ctrl.dy);
    return dy + 2 * RowPadding(row, ctx);
}

// a part `dx` wide at the start (or end) of `r`, in reading order
static Rect AtSide(Rect r, int dx, bool end, bool rtl) {
    bool right = end != rtl;
    return {right ? r.Right() - dx : r.x, r.y, dx, r.dy};
}

// `dx` wide, `off` in from the end of `r` in reading order
static Rect FromEnd(Rect r, int off, int dx, bool rtl) {
    return {rtl ? r.x + off : r.Right() - off - dx, r.y, dx, r.dy};
}

static Str RecordingLabel() {
    return Tr("Press keys...");
}

static int ChipDx(Gfx* gfx, const PageRowCtx& ctx, Str label) {
    return gfx->MeasureText(label, PageValueFont()).dx + 2 * Dip(ctx, kChipPadDx) + Dip(ctx, kChipRemoveDx);
}

static bool IsRecordingRow(const PageRow& row, const PageRowCtx& ctx) {
    return ctx.recordingCmd == row.cmdId && str::Eq(ctx.recordingArg, row.arg);
}

// from the end: reset, add, "Press keys...", then the keys that fit before the name
static PageRowParts LayoutCommandRow(Gfx* gfx, const PageRow& row, const PageRowCtx& ctx, Rect rc) {
    PageRowParts p;
    Rect inner = rc;
    inner.SubTB(Dip(ctx, kHotkeyPadDy), Dip(ctx, kHotkeyPadDy));
    int btn = Dip(ctx, kIconBtnDx);
    int chipDy = GetCtrlMetrics(CtrlRole::Button, PageValueFont(), ctx.dpi).dy;
    int gap = Dip(ctx, kChipGapDx);
    auto centered = [&](Rect r, int dy) { return Rect{r.x, inner.y + (inner.dy - dy) / 2, r.dx, dy}; };

    p.reset = centered(FromEnd(inner, 0, btn, ctx.rtl), btn);
    p.add = centered(FromEnd(inner, btn, btn, ctx.rtl), btn);
    int used = 2 * btn + gap;
    if (IsRecordingRow(row, ctx)) {
        int dx = ChipDx(gfx, ctx, RecordingLabel());
        p.recording = centered(FromEnd(inner, used, dx, ctx.rtl), chipDy);
        used += dx + gap;
        // "Scroll Down" takes "4" here before the key; "Scroll Down 4" has it
        if (len(row.arg) == 0 && CommandTakesArgs(row.cmdId)) {
            int argDx = Dip(ctx, kArgBoxDx);
            p.argBox = centered(FromEnd(inner, used, argDx, ctx.rtl), chipDy);
            used += argDx + gap;
        }
    }
    int room = inner.dx - used - Dip(ctx, kNameMinDx);
    int idx[kMaxRowChips];
    int widths[kMaxRowChips];
    int n = 0;
    int total = 0;
    for (int i = 0; ctx.hotkeys && i < len(ctx.hotkeys->chips) && n < kMaxRowChips; i++) {
        const HotkeyChip& chip = ctx.hotkeys->chips[i];
        if (chip.cmdId != row.cmdId || !str::Eq(chip.arg, row.arg)) {
            continue;
        }
        int dx = ChipDx(gfx, ctx, HotkeyChipLabelTemp(chip));
        if (total + dx > room) {
            break;
        }
        idx[n] = i;
        widths[n] = dx;
        total += dx + gap;
        n++;
    }
    // the first key leftmost (in reading order)
    for (int k = n - 1; k >= 0; k--) {
        Rect chip = centered(FromEnd(inner, used, widths[k], ctx.rtl), chipDy);
        p.chipIdx[k] = idx[k];
        p.chips[k] = chip;
        p.chipRemove[k] = FromEnd(chip, Dip(ctx, kChipPadDx) / 2, Dip(ctx, kChipRemoveDx), ctx.rtl);
        used += widths[k] + gap;
    }
    p.nChips = n;
    int nameDy = gfx->MeasureText(StrL("Ag"), NameFont()).dy;
    Rect text = AtSide(inner, std::max(inner.dx - used - Dip(ctx, kCtrlGapDx), 1), false, ctx.rtl);
    p.name = {text.x, inner.y + (inner.dy - nameDy) / 2, text.dx, nameDy};
    return p;
}

// what a point in a Hotkeys row is on
HotkeyHover HotkeyHitTest(const PageRow& row, const PageRowParts& p, Point pt) {
    HotkeyHover h;
    if (row.kind != PageRowKind::Command) {
        return h;
    }
    h.cmdId = row.cmdId;
    h.arg = row.arg;
    if (p.add.Contains(pt)) {
        h.part = HotkeyPart::Add;
    } else if (p.reset.Contains(pt)) {
        h.part = HotkeyPart::Reset;
    }
    for (int i = 0; i < p.nChips; i++) {
        if (p.chips[i].Contains(pt)) {
            h.part = HotkeyPart::Chip;
            h.chip = p.chipIdx[i];
        }
    }
    return h;
}

// a color's swatch, at the start of its field
static Rect SwatchRect(const PageRowCtx& ctx, Rect field, const CtrlMetrics& m) {
    field.SubLR(m.padX, m.padX);
    int d = Dip(ctx, kSwatchDx);
    Rect box = AtSide(field, d, false, ctx.rtl);
    box.y += (box.dy - d) / 2;
    box.dy = d;
    return box;
}

PageRowParts LayoutPageRow(Gfx* gfx, const PageRow& row, const PageRowCtx& ctx, Rect rc) {
    if (row.kind == PageRowKind::Command) {
        return LayoutCommandRow(gfx, row, ctx, rc);
    }
    PageRowParts p;
    SettingItem* item = RowItem(row, ctx);
    if (!item) {
        return p;
    }
    SettingColumns cols = SettingColumnsFor(gfx, row, ctx, rc.dx);
    int textDx = cols.textDx;
    Rect inner = rc;
    int pad = RowPadding(row, ctx);
    inner.SubTB(pad, pad);

    Rect text = AtSide(inner, textDx, false, ctx.rtl);
    int nameDy = gfx->MeasureText(StrL("Ag"), NameFont()).dy;
    p.name = {text.x, text.y, text.dx, nameDy};
    int y = p.name.Bottom();
    Str desc = SettingDescription(item);
    if (len(desc) > 0) {
        y += Dip(ctx, kDescGapDy);
        int dy = gfx->MeasureWrappedHeight(desc, DescFont(), textDx);
        p.desc = {text.x, y, text.dx, dy};
        y += dy;
    }
    Str note = NoteLabel(SettingNoteFor(item));
    if (len(note) > 0) {
        y += Dip(ctx, kDescGapDy);
        int dy = gfx->MeasureText(note, NoteFont()).dy;
        p.note = {text.x, y, text.dx, dy};
        y += dy;
    }
    Str error = ErrorFor(item, row, ctx);
    if (len(error) > 0) {
        y += Dip(ctx, kErrorGapDy);
        p.error = {text.x, y, text.dx, gfx->MeasureWrappedHeight(error, DescFont(), textDx)};
    }

    Rect column = AtSide(inner, cols.columnDx, true, ctx.rtl);
    p.ctrl = AtSide(column, cols.ctrl.dx, true, ctx.rtl);
    p.ctrl.dy = cols.ctrl.dy;
    p.ctrl.y = cols.stacked ? inner.Bottom() - p.ctrl.dy : inner.y + (inner.dy - p.ctrl.dy) / 2;
    if (SettingCtrlFor(item) == SettingCtrl::Color) {
        p.swatch = SwatchRect(ctx, p.ctrl, GetCtrlMetrics(RoleFor(SettingCtrl::Color), PageValueFont(), ctx.dpi));
    }
    if (SettingCtrlFor(item) == SettingCtrl::External) {
        int summaryDx = cols.columnDx - p.ctrl.dx - Dip(ctx, kCtrlGapDx) / 2;
        p.summary = AtSide(column, summaryDx, false, ctx.rtl);
        p.summary.y = p.ctrl.y;
        p.summary.dy = p.ctrl.dy;
    }
    return p;
}

static u32 TextFlags(const PageRowCtx& ctx, u32 extra) {
    return extra | (ctx.rtl ? (gfxTextRight | gfxTextRtl) : gfxTextLeft);
}

static void DrawHeading(Gfx* gfx, const PageRow& row, const PageRowCtx& ctx, Rect rc) {
    bool title = row.kind == PageRowKind::Title;
    PlatformFont* font = GetBoldPlatformFont(DlgUiFont(title ? kTitleFontPx : kGroupFontPx));
    Str s = title ? SettingCategoryName(row.category) : Str(SettingGroupTemp(row.group));
    Rect r = rc;
    r.SubTB(Dip(ctx, title ? kTitleTopDy : kGroupTopDy), Dip(ctx, title ? kTitleBottomDy : kGroupBottomDy));
    gfx->DrawText(s, r, TextFlags(ctx, gfxTextVCenter | gfxTextEllipsis), font, ctx.text);
}

// the value inside a field or list frame, after a color's swatch
static void DrawFieldValue(Gfx* gfx, SettingItem* item, const PageRowCtx& ctx, Rect r, const CtrlMetrics& m,
                           CtrlLook look) {
    Rect field = r;
    r.SubLR(m.padX, m.padX);
    if (m.chevronDx > 0) {
        Rect chevron = AtSide(r, m.chevronDx, true, ctx.rtl);
        PaintCtrlChevron(gfx, chevron, m, CtrlTextColor(CtrlSurface::Dialog, look));
        r.dx -= m.chevronDx;
        if (ctx.rtl) {
            r.x += m.chevronDx;
        }
    }
    if (SettingCtrlFor(item) == SettingCtrl::Color) {
        // empty, it is only an outline: still the click target for the palette
        Rect box = SwatchRect(ctx, field, m);
        Color swatch;
        if (ParseColor(&swatch, item->strVal)) {
            gfx->FillRect(box, swatch);
        }
        gfx->DrawRect(box, ThemeEdgeColor());
        int used = box.dx + m.padX;
        r.dx -= used;
        if (!ctx.rtl) {
            r.x += used;
        }
    }
    TempStr value = SettingValueLabelTemp(item, ctx.detected);
    gfx->DrawText(value, r, TextFlags(ctx, gfxTextVCenter | gfxTextEllipsis), PageValueFont(),
                  CtrlTextColor(CtrlSurface::Dialog, look));
}

static void DrawCtrl(Gfx* gfx, SettingItem* item, const PageRowCtx& ctx, const PageRowParts& p, CtrlLook look) {
    SettingCtrl c = SettingCtrlFor(item);
    CtrlRole role = RoleFor(c);
    CtrlMetrics m = GetCtrlMetrics(role, PageValueFont(), ctx.dpi);
    switch (c) {
        case SettingCtrl::Switch: {
            CtrlCheck check = item->boolVal ? CtrlCheck::On : CtrlCheck::Off;
            PaintCtrlSwitch(gfx, p.ctrl, CtrlSurface::Dialog, m, look, check, ctx.rtl ? CtrlFlow::Rtl : CtrlFlow::Ltr);
            return;
        }
        case SettingCtrl::ToolbarLayout:
        case SettingCtrl::ThemeEditor:
            PaintCtrlFrame(gfx, p.ctrl, CtrlSurface::Dialog, role, m, look);
            gfx->DrawText(SettingActionLabel(c), p.ctrl, gfxTextCenter | gfxTextVCenter, PageValueFont(),
                          CtrlTextColor(CtrlSurface::Dialog, look, role));
            return;
        case SettingCtrl::External: {
            // the summary sits against the button
            u32 flags = gfxTextVCenter | gfxTextEllipsis | (ctx.rtl ? gfxTextRtl : gfxTextRight);
            gfx->DrawText(SettingSummaryTemp(item), p.summary, flags, PageValueFont(), ctx.muted);
            PaintCtrlFrame(gfx, p.ctrl, CtrlSurface::Dialog, role, m, look);
            gfx->DrawText(SettingActionLabel(c), p.ctrl, gfxTextCenter | gfxTextVCenter, PageValueFont(),
                          CtrlTextColor(CtrlSurface::Dialog, look, role));
            return;
        }
        default:
            // an in-place editor covers it
            if (ctx.editItemIdx >= 0 && (*ctx.items)[ctx.editItemIdx] == item) {
                return;
            }
            PaintCtrlFrame(gfx, p.ctrl, CtrlSurface::Dialog, role, m, look);
            DrawFieldValue(gfx, item, ctx, p.ctrl, m, look);
            return;
    }
}

static void DrawIcon(Gfx* gfx, const char* svg, Rect r, int px, Color fg) {
    Pixmap* icon = GetCachedPixmapForSvg(Str(svg), px, px, fg);
    if (icon) {
        gfx->DrawPixmap(icon, {r.x + (r.dx - px) / 2, r.y + (r.dy - px) / 2, px, px});
    }
}

// an icon button: the hover fill, the focus ring (ADR-026) and the icon
static void DrawIconButton(Gfx* gfx, const PageRowCtx& ctx, Rect r, const char* svg, bool hover, bool focused) {
    int radius = Dip(ctx, kCtrlRadiusDip);
    Color fill = hover ? ThemeHoverColorOn(ctx.bg) : ctx.bg;
    if (focused) {
        gfx->FillRoundShape(r, (float)radius, CtrlPalette(CtrlSurface::Dialog)[kColCtrlFocus]);
        Rect inner = r;
        int ring = Dip(ctx, 2);
        inner.Inflate(-ring, -ring);
        gfx->FillRoundShape(inner, (float)std::max(radius - ring, 1), fill);
    } else if (hover) {
        gfx->FillRoundShape(r, (float)radius, fill);
    }
    DrawIcon(gfx, svg, r, Dip(ctx, kIconPx), hover ? ctx.text : ctx.muted);
}

// The command's name, its keys, add and (when they differ from the defaults) reset
static void DrawCommandRow(Gfx* gfx, const PageRow& row, const PageRowCtx& ctx, Rect rc, bool focused,
                           Vec<u8>& highlighted) {
    if (row.lineAbove) {
        gfx->FillRect({rc.x, rc.y, rc.dx, 1}, gColsLine[kColLineFg]);
    }
    PageRowParts p = LayoutPageRow(gfx, row, ctx, rc);
    Str label = HotkeyRowLabelTemp(row.cmdId, row.arg);
    u32 nameFlags = TextFlags(ctx, gfxTextVCenter | gfxTextEllipsis);
    if (ctx.words && len(*ctx.words) > 0) {
        DrawMaybeHighlightedText(gfx, p.name, label, *ctx.words, highlighted, ctx.bg, ctx.rtl, false, nameFlags,
                                 NameFont(), ctx.text);
    } else {
        gfx->DrawText(label, p.name, nameFlags, NameFont(), ctx.text);
    }

    bool hoverRow = ctx.hover.cmdId == row.cmdId && str::Eq(ctx.hover.arg, row.arg);
    CtrlMetrics m = GetCtrlMetrics(CtrlRole::Button, PageValueFont(), ctx.dpi);
    for (int i = 0; i < p.nChips; i++) {
        const HotkeyChip& chip = ctx.hotkeys->chips[p.chipIdx[i]];
        bool hover = hoverRow && ctx.hover.part == HotkeyPart::Chip && ctx.hover.chip == p.chipIdx[i];
        CtrlLook look;
        look.hover = hover;
        PaintCtrlFrame(gfx, p.chips[i], CtrlSurface::Dialog, CtrlRole::Button, m, look);
        Rect text = p.chips[i];
        text.SubLR(Dip(ctx, kChipPadDx), Dip(ctx, kChipPadDx));
        Color fg = CtrlTextColor(CtrlSurface::Dialog, look, CtrlRole::Button);
        Color chipBg = CtrlFillColor(CtrlSurface::Dialog, CtrlRole::Button, look);
        if (chip.hasConflict) {
            chipBg = ThemeErrorBackgroundColor();
            gfx->FillRoundedRect(p.chips[i], m.radius * 2, chipBg);
            fg = ThemeInkOn(chipBg);
        }
        gfx->DrawText(HotkeyChipLabelTemp(chip), text, TextFlags(ctx, gfxTextVCenter), PageValueFont(), fg);
        if (hover) {
            DrawIcon(gfx, gIconClose, p.chipRemove[i], Dip(ctx, kChipRemoveDx - 2), fg);
        }
    }
    if (!p.recording.IsEmpty()) {
        CtrlMetrics fm = GetCtrlMetrics(CtrlRole::Field, PageValueFont(), ctx.dpi);
        CtrlLook look;
        look.focused = true;
        PaintCtrlFrame(gfx, p.recording, CtrlSurface::Dialog, CtrlRole::Field, fm, look);
        gfx->DrawText(RecordingLabel(), p.recording, gfxTextCenter | gfxTextVCenter, PageValueFont(), ctx.muted);
    }
    bool addFocused = focused && !IsRecordingRow(row, ctx);
    DrawIconButton(gfx, ctx, p.add, gIconPlus, hoverRow && ctx.hover.part == HotkeyPart::Add, addFocused);
    // an argument's row goes with its last key; reset is the command's
    if (ctx.hotkeys && len(row.arg) == 0 && HotkeyCustomized(*ctx.hotkeys, row.cmdId)) {
        DrawIconButton(gfx, ctx, p.reset, gIconRotateLeft, hoverRow && ctx.hover.part == HotkeyPart::Reset, false);
    }
}

void DrawPageRow(Gfx* gfx, const PageRow& row, const PageRowCtx& ctx, Rect rc, bool focused, Vec<u8>& highlighted) {
    gfx->FillRect(rc, ctx.bg);
    if (row.kind == PageRowKind::Message) {
        int pad = RowPadding(row, ctx);
        rc.SubTB(pad, pad);
        gfx->DrawText(row.group, rc, TextFlags(ctx, gfxTextWrap), NameFont(), ctx.text);
        return;
    }
    if (row.IsButton()) {
        int pad = RowPadding(row, ctx);
        rc.SubTB(pad, pad);
        CtrlLook look;
        look.focused = focused;
        CtrlMetrics m = GetCtrlMetrics(CtrlRole::Button, PageValueFont(), ctx.dpi);
        PaintCtrlFrame(gfx, rc, CtrlSurface::Dialog, CtrlRole::Button, m, look);
        gfx->DrawText(row.group, rc, gfxTextCenter | gfxTextVCenter | gfxTextEllipsis, PageValueFont(),
                      CtrlTextColor(CtrlSurface::Dialog, look, CtrlRole::Button));
        return;
    }
    if (row.kind == PageRowKind::Command) {
        DrawCommandRow(gfx, row, ctx, rc, focused, highlighted);
        return;
    }
    if (row.kind != PageRowKind::Setting) {
        DrawHeading(gfx, row, ctx, rc);
        return;
    }
    SettingItem* item = RowItem(row, ctx);
    if (row.lineAbove) {
        gfx->FillRect({rc.x, rc.y, rc.dx, 1}, gColsLine[kColLineFg]);
    }
    PageRowParts p = LayoutPageRow(gfx, row, ctx, rc);
    bool enabled = SettingEnabled(item, *ctx.items);
    Color text = enabled ? ctx.text : ctx.muted;

    TempStr label = SettingLabelTemp(item->name, row.category);
    u32 nameFlags = TextFlags(ctx, gfxTextVCenter | gfxTextEllipsis);
    if (ctx.words && len(*ctx.words) > 0) {
        DrawMaybeHighlightedText(gfx, p.name, label, *ctx.words, highlighted, ctx.bg, ctx.rtl, false, nameFlags,
                                 NameFont(), text);
    } else {
        gfx->DrawText(label, p.name, nameFlags, NameFont(), text);
    }
    if (!p.desc.IsEmpty()) {
        gfx->DrawText(SettingDescription(item), p.desc, TextFlags(ctx, gfxTextWrap), DescFont(), ctx.muted);
    }
    if (!p.note.IsEmpty()) {
        gfx->DrawText(NoteLabel(SettingNoteFor(item)), p.note, TextFlags(ctx, gfxTextEllipsis), NoteFont(), ctx.muted);
    }
    if (!p.error.IsEmpty()) {
        Rect band = p.error;
        band.Inflate(Dip(ctx, kErrorPadDx), Dip(ctx, kErrorPadDy));
        gfx->FillRoundedRect(band, Dip(ctx, kErrorPadDy), ctx.errorBg);
        gfx->DrawText(ctx.error, p.error, TextFlags(ctx, gfxTextWrap), DescFont(), ctx.text);
    }

    CtrlLook look;
    look.focused = focused;
    look.disabled = !enabled;
    DrawCtrl(gfx, item, ctx, p, look);
}
