/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
   License: Simplified BSD (see COPYING.BSD) */

// One look for the controls on the chrome (ADR-024): per role, metrics in DIP
// scaled by DPI, and one painter that draws every control's frame.
//
//    .--------------------------------.  edge: 1 DIP; the hover step under the mouse
//    |   text                     v   |  focus: a 2 DIP ring in the accent (ADR-026)
//    '--------------------------------'  corners: kCtrlRadiusDip
//    |<->| padX        chevronDx |<-->|  height: a line of text + 2 * padY

struct VirtButton;
struct VirtIconButton;

enum class CtrlRole {
    Field,
    DropDown,
    Button,
    // a dialog's default action (CtrlButton::Primary)
    PrimaryButton,
    IconButton,
};

// spacing between controls (DIP): side by side, between rows, a label and its field
constexpr int kCtrlGapDip = 4;
constexpr int kCtrlGroupGapDip = 8;
constexpr int kCtrlRowGapDip = 4;
constexpr int kCtrlLabelGapDip = 4;
constexpr int kCtrlRadiusDip = 4;
constexpr int kReaderIconDip = 20;
constexpr int kReaderViewIconDip = 16;
constexpr int kReaderTargetDip = 28;
// a check box's or radio button's side
constexpr int kCtrlCheckDip = 16;
// an on/off switch: a pill track with a round knob
constexpr int kCtrlSwitchDxDip = 36;
constexpr int kCtrlSwitchDyDip = 20;

struct CtrlMetrics {
    int dy = 0;
    int padX = 0;
    int padY = 0;
    int edge = 0;
    int ring = 0;
    int radius = 0;
    int chevronDx = 0;
    int dpi = 0;
};

enum class ReaderIconRole {
    Action,
    View,
};

struct ReaderIconMetrics {
    int glyph = 0;
    Insets padding;
};

// a check box's or radio button's state, and which of the two it is
enum class CtrlCheck {
    Off,
    On,
    Mixed,
};
enum class CtrlMark {
    Box,
    Radio,
};

enum class CtrlFocus : u8 {
    Accent,
    Neutral,
};

struct CtrlLook {
    bool hover = false;
    bool pressed = false;
    bool focused = false;
    bool disabled = false;
    CtrlFocus focusStyle{};
};

CtrlMetrics GetCtrlMetrics(CtrlRole, PlatformFont*, int dpi);
int CtrlWheelTop(int delta, int top, int shown, int range, int& rest);
ReaderIconMetrics GetReaderIconMetrics(ReaderIconRole, int dpi);
const Color* CtrlPalette(CtrlSurface);
Color CtrlFillColor(CtrlSurface, CtrlRole, CtrlLook);
Color CtrlTextColor(CtrlSurface, CtrlLook, CtrlRole = CtrlRole::Field);
void PaintCtrlFrame(Gfx*, Rect, CtrlSurface, CtrlRole, const CtrlMetrics&, CtrlLook, Color fill = kColorUnset);
void PaintCtrlChevron(Gfx*, Rect, const CtrlMetrics&, Color);
void PaintCtrlCheck(Gfx*, Rect box, CtrlSurface, const CtrlMetrics&, CtrlLook, CtrlCheck, CtrlMark);
// which side a switch's "on" is: the end of the reading direction
enum class CtrlFlow {
    Ltr,
    Rtl,
};
void PaintCtrlSwitch(Gfx*, Rect track, CtrlSurface, const CtrlMetrics&, CtrlLook, CtrlCheck, CtrlFlow = CtrlFlow::Ltr);
u32 CtrlFrameKey(CtrlSurface, CtrlRole, const CtrlMetrics&, CtrlLook, Color fill, u32 extra);
HDC CtrlFrameBuffer(ControlBase*, HDC, Size, u32 key, bool* repaint);
// frames painted into a CtrlFrameBuffer so far, for tests
extern int gCtrlFramePaints;
void ApplyCtrlColors(ControlBase*);
void ApplyCtrlStyle(VirtButton*, CtrlSurface, PlatformFont*, int dpi);
VirtButton* NewCtrlButton(HWND hwndForDpi, Str text, PlatformFont*, CtrlSurface, CtrlButton = CtrlButton::Secondary);
void ApplyCtrlStyle(VirtIconButton*, CtrlSurface, int dpi);
