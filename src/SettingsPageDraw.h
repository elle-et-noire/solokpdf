/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

// --- a settings row's geometry and paint (SettingsPage.h has the model) ---
//
//   | Name                                         [ control ] |
//   | Description, muted, wrapped to the text                   |
//   | column                                                    |
//   | Restart required (smaller, muted)                         |
//   | Why the typed value was refused                           |
//   |<------------- text column ------------->|gap|<- ctrl ->|

// what painting or measuring a row needs besides the row
struct PageRowCtx {
    Vec<SettingItem*>* items = nullptr;
    int dpi = 96;
    bool rtl = false;
    Color bg = 0;
    Color text = 0;
    Color muted = 0;
    Color errorBg = 0;
    // the inverse search command shown for an empty one
    Str detected;
    // its control is covered by an in-place editor
    int editItemIdx = -1;
    int errorItemIdx = -1;
    Str error;
    const StrVec* words = nullptr;
};

// a setting row's parts, in window coords
struct PageRowParts {
    Rect name;
    Rect desc;
    // "Restart required" for a setting that takes effect after a restart
    Rect restart;
    Rect error;
    // the click target: switch, field, list or button
    Rect ctrl;
    // External: the value's summary before the button
    Rect summary;
};

PlatformFont* PageValueFont();
int MeasurePageRow(Gfx* gfx, const PageRow& row, const PageRowCtx& ctx, int width);
PageRowParts LayoutPageRow(Gfx* gfx, const PageRow& row, const PageRowCtx& ctx, Rect rc);
void DrawPageRow(Gfx* gfx, const PageRow& row, const PageRowCtx& ctx, Rect rc, bool focused, Vec<u8>& highlighted);
