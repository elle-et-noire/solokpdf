/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
   License: Simplified BSD (see COPYING.BSD) */

#include "base/Base.h"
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

// the metrics every role shares (DIP)
constexpr int kCtrlEdgeDip = 1;
constexpr int kCtrlRingDip = 2;
// text line to the outer edge, above and below
constexpr int kCtrlPadYDip = 4;
// the drop-down arrow's area
constexpr int kCtrlChevronDxDip = 20;

// text to the outer edge, beside the text (DIP)
static int CtrlPadXDip(CtrlRole role) {
    switch (role) {
        case CtrlRole::Button:
            return 12;
        case CtrlRole::IconButton:
            return kCtrlPadYDip;
        default:
            return 6;
    }
}

// One set of metrics per role, scaled for dpi; the height follows the font,
// which follows Windows and the user's settings
CtrlMetrics GetCtrlMetrics(CtrlRole role, PlatformFont* font, int dpi) {
    if (dpi <= 0) {
        dpi = DpiGet();
    }
    CtrlMetrics m;
    m.dpi = dpi;
    m.edge = std::max(DpiScaleByDpi(dpi, kCtrlEdgeDip), 1);
    m.ring = std::max(DpiScaleByDpi(dpi, kCtrlRingDip), 2);
    m.radius = DpiScaleByDpi(dpi, kCtrlRadiusDip);
    m.padX = DpiScaleByDpi(dpi, CtrlPadXDip(role));
    m.padY = DpiScaleByDpi(dpi, kCtrlPadYDip);
    int lineDy = font ? PlatformFontMeasureText(font, StrL("Minimal")).dy : DpiScaleByDpi(dpi, 16);
    m.dy = lineDy + 2 * m.padY;
    if (role == CtrlRole::DropDown) {
        m.chevronDx = DpiScaleByDpi(dpi, kCtrlChevronDxDip);
    }
    return m;
}

const Color* CtrlPalette(CtrlSurface surface) {
    GuiColorsInitIfNeeded();
    switch (surface) {
        case CtrlSurface::Raised:
            return gColsCtrlRaised;
        case CtrlSurface::Dialog:
            return gColsCtrlDialog;
        default:
            return gColsCtrlChrome;
    }
}

// A field keeps its fill; a drop-down or button takes the hover and pressed
// gray steps, like the toolbar's buttons
Color CtrlFillColor(CtrlSurface surface, CtrlRole role, CtrlLook look) {
    const Color* cols = CtrlPalette(surface);
    if (role == CtrlRole::Field || look.disabled) {
        return cols[kColCtrlFill];
    }
    if (look.pressed) {
        return cols[kColCtrlPressed];
    }
    return look.hover ? cols[kColCtrlHover] : cols[kColCtrlFill];
}

Color CtrlTextColor(CtrlSurface surface, CtrlLook look) {
    const Color* cols = CtrlPalette(surface);
    return cols[look.disabled ? kColCtrlTextDisabled : kColCtrlText];
}

// The surface in the corners, the outline, the fill inside it. Focus turns the
// outline into the accent's ring, twice as wide
void PaintCtrlFrame(Gfx* gfx, Rect r, CtrlSurface surface, CtrlRole role, const CtrlMetrics& m, CtrlLook look,
                    Color fill) {
    if (!gfx || r.IsEmpty()) {
        return;
    }
    const Color* cols = CtrlPalette(surface);
    if (fill == kColorUnset || role != CtrlRole::Field) {
        fill = CtrlFillColor(surface, role, look);
    }
    Color surfaceCol = cols[kColCtrlSurface];
    gfx->FillRect(r, surfaceCol);

    Color edge = cols[kColCtrlEdge];
    int edgeDx = m.edge;
    if (look.disabled) {
        edge = cols[kColCtrlEdgeDisabled];
    } else if (look.focused) {
        edge = cols[kColCtrlFocus];
        edgeDx = m.ring;
    } else if (look.hover && role == CtrlRole::Field) {
        edge = cols[kColCtrlEdgeHover];
    }
    float radius = (float)m.radius;
    gfx->FillRoundShape(r, radius, edge);
    Rect inner = r;
    inner.Inflate(-edgeDx, -edgeDx);
    gfx->FillRoundShape(inner, std::max(radius - (float)edgeDx, 1.0f), fill);
}

// the toolbar's chevron icon centered in the drop-down's arrow area, so its
// stroke matches the other chrome glyphs (ADR-024); drawn lines without icons
void PaintCtrlChevron(Gfx* gfx, Rect area, const CtrlMetrics& m, Color col) {
    if (!gfx || area.IsEmpty()) {
        return;
    }
    int px = std::min({ChromeIconPx(m.dpi), area.dx, area.dy});
    if (Pixmap* icon = px > 0 ? ChromeIconPixmap(ChromeIcon::ChevronDown, px, col) : nullptr) {
        gfx->DrawPixmap(icon, {area.x + (area.dx - px) / 2, area.y + (area.dy - px) / 2, px, px});
        return;
    }
    int arm = m.chevronDx / 5;
    int cx = area.x + area.dx / 2;
    int cy = area.y + area.dy / 2;
    int half = arm / 2;
    float w = (float)m.edge;
    gfx->DrawLineAA({cx - arm, cy - half}, {cx, cy + half}, col, w);
    gfx->DrawLineAA({cx, cy + half}, {cx + arm, cy - half}, col, w);
}

int gCtrlFramePaints = 0;

// What a control's frame shows: its role, metrics, state, fill and the
// surface's palette, plus what the control adds (`extra`, e.g. its text)
u32 CtrlFrameKey(CtrlSurface surface, CtrlRole role, const CtrlMetrics& m, CtrlLook look, Color fill, u32 extra) {
    const Color* cols = CtrlPalette(surface);
    u32 v[] = {(u32)surface,
               (u32)role,
               (u32)m.dy,
               (u32)m.padX,
               (u32)m.padY,
               (u32)m.edge,
               (u32)m.ring,
               (u32)m.radius,
               (u32)m.chevronDx,
               (u32)m.dpi,
               (u32)look.hover | (u32)look.pressed << 1 | (u32)look.focused << 2 | (u32)look.disabled << 3,
               (u32)fill,
               extra};
    u32 h = MurmurHash2(v, (int)sizeof(v));
    return h ^ MurmurHash2(cols, (int)(sizeof(Color) * kColCtrlCount));
}

// A native control's frame is painted once into a bitmap the control keeps:
// a repaint that shows the same (`key`, size) only copies it, since gdiplus
// builds its objects on every paint. Returns the bitmap's DC to paint into when
// *repaint, then to copy from; nullptr if it couldn't be made
HDC CtrlFrameBuffer(ControlBase* c, HDC hdc, Size size, u32 key, bool* repaint) {
    *repaint = false;
    if (!c->ctrlFrame) {
        c->ctrlFrame = new GfxDoubleBuffer();
    }
    GfxDoubleBuffer* b = c->ctrlFrame;
    bool fresh = false;
    if (size.dx != b->dx || size.dy != b->dy) {
        GfxDestroyDoubleBuffer(b);
        b->dx = size.dx;
        b->dy = size.dy;
        fresh = true;
        if (!size.IsEmpty()) {
            b->hdc = CreateCompatibleDC(hdc);
            b->bitmap = CreateMemoryBitmap(size);
            b->prevBitmap = b->hdc && b->bitmap ? SelectObject(b->hdc, b->bitmap) : nullptr;
            if (!b->prevBitmap) {
                GfxDestroyDoubleBuffer(b);
            }
        }
    }
    if (!b->hdc) {
        return nullptr;
    }
    // drawn left to right; the copy into a mirrored DC keeps it so
    SetLayout(b->hdc, 0);
    if (fresh || key != c->ctrlFrameKey) {
        c->ctrlFrameKey = key;
        *repaint = true;
        gCtrlFramePaints++;
    }
    return b->hdc;
}

// a native field or drop-down: its text and fill from the surface's palette
void ApplyCtrlColors(ControlBase* c) {
    if (!c || c->ctrlSurface == CtrlSurface::None) {
        return;
    }
    const Color* cols = CtrlPalette(c->ctrlSurface);
    c->SetColors(cols[kColCtrlText], cols[kColCtrlFill]);
}

// a push button with the field's height, outline and corners
void ApplyCtrlStyle(VirtButton* b, CtrlSurface surface, PlatformFont* font, int dpi) {
    if (!b) {
        return;
    }
    CtrlMetrics m = GetCtrlMetrics(CtrlRole::Button, font, dpi);
    const Color* cols = CtrlPalette(surface);
    b->ctrlSurface = surface;
    b->textPadding = Insets{m.padY, m.padX, m.padY, m.padX};
    b->cornerRadius = m.radius;
    b->SetColor(kColBtnText, cols[kColCtrlText]);
    b->SetColor(kColBtnTextDisabled, cols[kColCtrlTextDisabled]);
    b->SetColor(kColBtnBg, cols[kColCtrlFill]);
    b->SetColor(kColBtnBgHover, cols[kColCtrlHover]);
    b->SetColor(kColBtnBorder, cols[kColCtrlEdge]);
}

// an icon button: the hover and pressed steps in the shared corners
void ApplyCtrlStyle(VirtIconButton* b, CtrlSurface surface, int dpi) {
    if (!b) {
        return;
    }
    const Color* cols = CtrlPalette(surface);
    b->highlightRadius = 2 * DpiScaleByDpi(dpi, kCtrlRadiusDip);
    b->SetColor(kColIconBtnBgHover, cols[kColCtrlHover]);
    b->SetColor(kColIconBtnBgSelected, cols[kColCtrlPressed]);
}
