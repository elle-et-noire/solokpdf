/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

// --- a settings row's geometry and paint (SettingsPage.h has the model) ---
//
//   | Name                                         [ control ] |
//   | Description, muted, wrapped to the text                   |
//   | column                                                    |
//   | Restart required, or Applies to documents opened after... |
//   | Why the typed value was refused                           |
//   |<------------- text column ------------->|gap|<- ctrl ->|
//
// a Hotkeys row: the command, its keys (x on the hovered one), add and reset
//
//   | Command name                [Ctrl + K x] [F3]   (+) (reset) |

struct HotkeyState;

// the parts of a Hotkeys row under the mouse
enum class HotkeyPart {
    None,
    Add,
    Reset,
    // HotkeyHover::chip says which
    Chip,
};

struct HotkeyHover {
    int cmdId = 0;
    Str arg; // the row's, a view
    HotkeyPart part = HotkeyPart::None;
    // Chip: the index in HotkeyState::chips
    int chip = -1;
};

// keys shown on one row at most
constexpr int kMaxRowChips = 8;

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
    // Command rows: the keys, the command recording a key and what the mouse is on
    const HotkeyState* hotkeys = nullptr;
    int recordingCmd = 0;
    Str recordingArg;
    HotkeyHover hover;
};

// a setting row's parts, in window coords
struct PageRowParts {
    Rect name;
    Rect desc;
    // when the setting takes effect, if not at once (SettingNote)
    Rect note;
    Rect error;
    // the click target: switch, field, list or button
    Rect ctrl;
    // Color: the swatch, which opens the palette
    Rect swatch;
    // External: the value's summary before the button
    Rect summary;
    // Command: its keys (the index in HotkeyState::chips, the chip, its x),
    // "Press keys..." while recording, add and reset
    int chipIdx[kMaxRowChips] = {};
    Rect chips[kMaxRowChips];
    Rect chipRemove[kMaxRowChips];
    int nChips = 0;
    Rect recording;
    // while recording a command that takes an argument: its text box
    Rect argBox;
    Rect add;
    Rect reset;
};

PlatformFont* PageValueFont();
int MeasurePageRow(Gfx* gfx, const PageRow& row, const PageRowCtx& ctx, int width);
PageRowParts LayoutPageRow(Gfx* gfx, const PageRow& row, const PageRowCtx& ctx, Rect rc);
HotkeyHover HotkeyHitTest(const PageRow& row, const PageRowParts& p, Point pt);
void DrawPageRow(Gfx* gfx, const PageRow& row, const PageRowCtx& ctx, Rect rc, bool focused, Vec<u8>& highlighted);
