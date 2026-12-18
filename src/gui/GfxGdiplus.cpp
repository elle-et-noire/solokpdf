/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: Simplified BSD (see COPYING.BSD) */

// The gdiplus implementation of Gfx. Everything is anti-aliased and text is
// laid out by gdiplus, so it looks the same as the parts of the app that
// already drew with gdiplus (tabs, close buttons, the selection toolbar).
//
// It still draws into an HDC, because that is how gdiplus reaches a window, but
// the HDC never leaves this file: no caller does gdi drawing on it.
//
// Caveat: gdiplus lays a string out a little wider than gdi metrics
// (PlatformFontMeasureText -> DrawText) measure it. Layout sizes labels with
// MeasureLabel() (Gfx.cpp), which takes our width; kGdiplusTextSlack covers
// rects still sized by gdi, which can get an "…" the gdi drawing wouldn't add.

#include "base/Base.h"

#include "base/GdiPlusUtil.h"
#include "base/Pixmap.h"
#include "base/AutoWin.h"

#include "gui/PlatformFont.h"
#include "gui/Gfx.h"

using Gdiplus::Graphics;
using Gdiplus::GraphicsPath;
using Gdiplus::Pen;
using Gdiplus::SolidBrush;
using Gdiplus::StringFormat;

GfxGdiplus::GfxGdiplus(HDC hdc) {
    this->hdc = hdc;
    gfx = new Graphics(hdc);
    ownsGfx = true;
    InitGraphicsMode(gfx);
    textColor = GetTextColor(hdc);
}

GfxGdiplus::GfxGdiplus(Graphics* g) {
    gfx = g;
    ownsGfx = false;
}

GfxGdiplus::~GfxGdiplus() {
    FlushText();
    if (ownsGfx) {
        delete gfx;
    }
}

bool GfxGdiplus::UsesDWriteText() {
    if (!WantsDWriteText()) {
        return false;
    }
    if (!checkedDWrite) {
        checkedDWrite = true;
        canDrawDWrite = hdc && GetMapMode(hdc) == MM_TEXT && GetGraphicsMode(hdc) == GM_COMPATIBLE &&
                        !(GetLayout(hdc) & LAYOUT_RTL);
    }
    return canDrawDWrite;
}

bool GfxGdiplus::VisibleClip(Rect& bounds) {
    Gdiplus::Rect visible;
    if (gfx->GetVisibleClipBounds(&visible) != Gdiplus::Ok) {
        return false;
    }
    bounds = {visible.X, visible.Y, visible.Width, visible.Height};
    return true;
}

bool GfxGdiplus::DrawDWrite(IDWriteTextLayout* layout, Str text, Rect rect, Rect clip, u32 flags, PlatformFont* font,
                            Color color) {
    if (!UsesDWriteText()) {
        return false;
    }
    Rect bounds;
    if (!VisibleClip(bounds)) {
        return false;
    }
    if (!clip.IsEmpty()) {
        bounds = bounds.Intersect(clip);
    }
    return QueueDWriteText(textBatch, layout, text, rect, bounds, flags, font,
                           color == kColorUnset ? textColor : color);
}

void GfxGdiplus::FlushText() {
    if (!textBatch) {
        return;
    }
    DWriteTextBatch* batch = textBatch;
    textBatch = nullptr;
    HDC dc = gfx->GetHDC();
    bool drawn = dc && PaintDWriteBatch(batch, dc);
    if (dc) {
        gfx->ReleaseHDC(dc);
    }
    if (drawn) {
        FinishDWriteText(this, batch, true);
        return;
    }
    auto state = gfx->Save();
    gfx->ResetClip();
    FinishDWriteText(this, batch, false);
    gfx->Restore(state);
}

void GfxGdiplus::FlushTextOver(Rect rect) {
    // Leave disjoint text in the batch, but paint it before later shapes cover it.
    if (DWriteTextOverlaps(textBatch, rect)) {
        FlushText();
    }
}

// how much wider than its rect a string may lay out before it is ellipsized;
// covers the gdi-measure / gdiplus-draw mismatch, not a real overflow
constexpr int kGdiplusTextSlack = 4;

constexpr int kMaxTrimmedForTests = 256;
StrVec gGdiplusTrimmed;
static Mutex gTrimmedMutex;

static Gdiplus::Color ToGdipColor(Color col, u8 alpha = 255) {
    return {alpha, GetRValue(col), GetGValue(col), GetBValue(col)};
}

void GfxGdiplus::FillRect(const Rect& r, Color col) {
    if (ColorSkipsPaint(col) || r.IsEmpty()) {
        return;
    }
    FlushTextOver(r);
    SolidBrush br(ToGdipColor(col));
    // a solid fill has nothing to anti-alias and half-covered edge pixels would
    // let the old content show through
    Gdiplus::SmoothingMode prev = gfx->GetSmoothingMode();
    gfx->SetSmoothingMode(Gdiplus::SmoothingModeNone);
    gfx->FillRectangle(&br, ToGdipRect(r));
    gfx->SetSmoothingMode(prev);
}

void GfxGdiplus::FillRects(const Rect* rects, int count, Color col, u8 alpha, int outlineWidth) {
    if (ColorSkipsPaint(col) || count <= 0) {
        return;
    }
    FlushText();
    GraphicsPath path(Gdiplus::FillModeWinding);
    for (int i = 0; i < count; i++) {
        if (!rects[i].IsEmpty()) {
            path.AddRectangle(ToGdipRect(rects[i]));
        }
    }
    SolidBrush brush(ToGdipColor(col, alpha));
    gfx->FillPath(&brush, &path);
    if (outlineWidth > 0) {
        path.Outline(nullptr, 0.2f);
        Pen pen(ToGdipColor(kColBlack, alpha), (float)outlineWidth);
        gfx->DrawPath(&pen, &path);
    }
}

void GfxGdiplus::FillQuads(const Point* pts, int nQuads, Color col, u8 alpha, int outlineWidth) {
    if (ColorSkipsPaint(col) || nQuads <= 0 || !pts) {
        return;
    }
    FlushText();
    GraphicsPath path(Gdiplus::FillModeWinding);
    for (int i = 0; i < nQuads; i++) {
        const Point* p = pts + ((ptrdiff_t)i * 4);
        Gdiplus::Point gp[4] = {{p[0].x, p[0].y}, {p[1].x, p[1].y}, {p[2].x, p[2].y}, {p[3].x, p[3].y}};
        path.AddPolygon(gp, 4);
    }
    SolidBrush brush(ToGdipColor(col, alpha));
    gfx->FillPath(&brush, &path);
    if (outlineWidth > 0) {
        path.Outline(nullptr, 0.2f);
        Pen pen(ToGdipColor(kColBlack, alpha), (float)outlineWidth);
        gfx->DrawPath(&pen, &path);
    }
}

void GfxGdiplus::DrawRect(const Rect& r, Color col, int thickness) {
    if (ColorSkipsPaint(col) || r.IsEmpty() || thickness < 1) {
        return;
    }
    FlushTextOver(r);
    Pen pen(ToGdipColor(col), (float)thickness);
    // gdiplus centers the stroke on the path, so inset by half of it to keep
    // the whole outline inside the rect
    float half = (float)thickness / 2.0f;
    Gdiplus::RectF rf((float)r.x + half, (float)r.y + half, (float)r.dx - (float)thickness,
                      (float)r.dy - (float)thickness);
    Gdiplus::SmoothingMode prev = gfx->GetSmoothingMode();
    gfx->SetSmoothingMode(Gdiplus::SmoothingModeNone);
    gfx->DrawRectangle(&pen, rf);
    gfx->SetSmoothingMode(prev);
}

void GfxGdiplus::DrawDashedRect(const Rect& r, Color col) {
    if (ColorSkipsPaint(col) || r.IsEmpty()) {
        return;
    }
    Rect stroke = r;
    stroke.Inflate(1, 1);
    FlushTextOver(stroke);
    Pen pen(ToGdipColor(col));
    pen.SetDashStyle(Gdiplus::DashStyleDash);
    Gdiplus::SmoothingMode prev = gfx->GetSmoothingMode();
    gfx->SetSmoothingMode(Gdiplus::SmoothingModeNone);
    gfx->DrawRectangle(&pen, r.x, r.y, r.dx, r.dy);
    gfx->SetSmoothingMode(prev);
}

void GfxGdiplus::FillRoundedRect(const Rect& r, int radius, Color fill, Color border) {
    if (r.IsEmpty()) {
        return;
    }
    if (radius <= 0) {
        FillRect(r, fill);
        DrawRect(r, border);
        return;
    }
    FlushTextOver(r);
    gfx->SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    GraphicsPath path;
    AddRoundedRectPath(path, r, radius);
    if (!ColorSkipsPaint(fill)) {
        SolidBrush br(ToGdipColor(fill));
        gfx->FillPath(&br, &path);
    }
    if (!ColorSkipsPaint(border)) {
        Pen pen(ToGdipColor(border), 1);
        gfx->DrawPath(&pen, &path);
    }
}

void GfxGdiplus::FillRoundShape(const Rect& r, float radius, Color col) {
    if (r.IsEmpty() || ColorSkipsPaint(col)) {
        return;
    }
    FlushTextOver(r);
    gfx->SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    GraphicsPath path;
    AddRoundShapePath(path, r, radius);
    SolidBrush br(ToGdipColor(col));
    gfx->FillPath(&br, &path);
}

void GfxGdiplus::FillEllipse(const Rect& r, Color col, u8 alpha) {
    if (ColorSkipsPaint(col) || r.IsEmpty()) {
        return;
    }
    FlushTextOver(r);
    gfx->SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    SolidBrush br(ToGdipColor(col, alpha));
    gfx->FillEllipse(&br, r.x, r.y, r.dx - 1, r.dy - 1);
}

void GfxGdiplus::DrawLine(const Rect& r, Color col, int thickness) {
    GfxThinLine(this, r, col == kColorUnset ? textColor : col, thickness);
}

void GfxGdiplus::DrawLineAA(Point p1, Point p2, Color col, float thickness, u8 alpha) {
    if (col == kColorUnset) {
        col = textColor;
    }
    int pad = (int)ceilf(thickness) + 1;
    Rect stroke{std::min(p1.x, p2.x), std::min(p1.y, p2.y), abs(p1.x - p2.x), abs(p1.y - p2.y)};
    stroke.Inflate(pad, pad);
    FlushTextOver(stroke);
    gfx->SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    Pen pen(ToGdipColor(col, alpha), thickness);
    gfx->DrawLine(&pen, p1.x, p1.y, p2.x, p2.y);
}

void GfxGdiplus::DrawFocusRect(const Rect& r) {
    if (r.IsEmpty()) {
        return;
    }
    FlushTextOver(r);
    Pen pen(ToGdipColor(textColor));
    pen.SetDashStyle(Gdiplus::DashStyleDot);
    Gdiplus::SmoothingMode prev = gfx->GetSmoothingMode();
    gfx->SetSmoothingMode(Gdiplus::SmoothingModeNone);
    gfx->DrawRectangle(&pen, r.x, r.y, r.dx - 1, r.dy - 1);
    gfx->SetSmoothingMode(prev);
}

// Built on GenericTypographic, not GenericDefault: the default format pads the
// layout rect by about a sixth of an em on each side, so a rect measured to fit
// the text (our layout code measures with gdi metrics) came up short and every
// label was clipped or ellipsized.
static void InitStringFormat(StringFormat& sf, u32 flags) {
    int ff = 0;
    bool wrap = (flags & gfxTextWrap) != 0;
    // gdiplus wraps to the layout rect by default; gdi's DrawText only does it
    // when asked, and that is the behavior the flags describe
    if (!wrap) {
        ff |= Gdiplus::StringFormatFlagsNoWrap;
    }
    // text that can't be ellipsized isn't clipped either, same as the gdi side
    bool ellipsis = (flags & (gfxTextEllipsis | gfxTextPathEllipsis)) != 0;
    if ((!ellipsis && !wrap) || (flags & gfxTextNoClip)) {
        ff |= Gdiplus::StringFormatFlagsNoClip;
    }
    if (flags & gfxTextRtl) {
        ff |= Gdiplus::StringFormatFlagsDirectionRightToLeft;
    }
    sf.SetFormatFlags(ff);

    if (flags & gfxTextPathEllipsis) {
        sf.SetTrimming(Gdiplus::StringTrimmingEllipsisPath);
    } else if (flags & gfxTextEllipsis) {
        sf.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
    } else {
        sf.SetTrimming(Gdiplus::StringTrimmingNone);
    }

    if (flags & gfxTextCenter) {
        sf.SetAlignment(Gdiplus::StringAlignmentCenter);
    } else if (GfxTextAlignToReadingStart(flags)) {
        sf.SetAlignment(Gdiplus::StringAlignmentNear);
    } else {
        sf.SetAlignment(Gdiplus::StringAlignmentFar);
    }
    bool vcenter = !wrap && (flags & gfxTextVCenter) != 0;
    sf.SetLineAlignment(vcenter ? Gdiplus::StringAlignmentCenter : Gdiplus::StringAlignmentNear);
}

static Mutex gUiFontMutex;

// Prefer the interned gdiplus font. Adopted HFONTs get one at intern time
// from the family name; Font(hdc, HFONT) is only the last resort (and is
// then cached on the PlatformFont). Sets *owned when the caller must free.
Gdiplus::Font* GfxGdiplus::GetGdiplusFont(PlatformFont* font, bool* owned) {
    ScopedMutex lock(&gUiFontMutex);
    *owned = false;
    if (font && font->uiGdiFont) {
        return font->uiGdiFont;
    }
    Gdiplus::Font* f = font ? font->GetGdiplusFont() : nullptr;
    if (f) {
        // LOGFONT already includes DPI scaling; keep GDI+ from scaling it again.
        LOGFONTW lf{};
        HFONT hf = font->GetHFont();
        Gdiplus::FontFamily family;
        if (hf && GetObjectW(hf, sizeof(lf), &lf) && lf.lfHeight != 0 && f->GetFamily(&family) == Gdiplus::Ok) {
            float size = (float)abs(lf.lfHeight);
            auto* uiFont = new Gdiplus::Font(&family, size, f->GetStyle(), Gdiplus::UnitPixel);
            if (uiFont->GetLastStatus() == Gdiplus::Ok) {
                font->uiGdiFont = uiFont;
                return uiFont;
            }
            delete uiFont;
        }
        return f;
    }
    // no font (or one adopted from an HFONT): fall back to what the dc has
    // selected, which is what the gdi implementation draws with
    HFONT hf = font ? font->GetHFont() : nullptr;
    if (!hf && hdc) {
        hf = (HFONT)GetCurrentObject(hdc, OBJ_FONT);
    }
    if (!hf || !hdc) {
        return nullptr;
    }
    f = new Gdiplus::Font(hdc, hf);
    if (f->GetLastStatus() != Gdiplus::Ok) {
        delete f;
        return nullptr;
    }
    // Font(hdc, HFONT) enumerates the font catalog; keep the result on the
    // interned PlatformFont so tab / UI paints don't pay that on every draw
    if (font) {
        font->gdiFont = f;
        *owned = false;
        return f;
    }
    *owned = true;
    return f;
}

void GfxGdiplus::DrawText(Str s, const Rect& r, u32 flags, PlatformFont* font, Color col) {
    if (r.IsEmpty() || len(s) == 0) {
        return;
    }
    if (UsesDWriteText() && DrawDWriteText(this, s, r, flags, font, col)) {
        return;
    }
    bool ownsFont = false;
    Gdiplus::Font* f = GetGdiplusFont(font, &ownsFont);
    if (!f) {
        return;
    }
    StringFormat sf(StringFormat::GenericTypographic());
    InitStringFormat(sf, flags);
    TempWStr ws = ToWStrTemp(s);

    bool trims = (flags & (gfxTextEllipsis | gfxTextPathEllipsis)) && !(flags & gfxTextWrap);
    if (trims) {
        // the layout that produced `r` measured with gdi metrics, which run a
        // hair narrower than gdiplus lays the same string out. Without the
        // slack a label in a rect measured to fit it exactly gets an "…" anyway
        RectF bbox = MeasureTextAccurate(gfx, f, ws);
        if ((int)bbox.dx <= r.dx + kGdiplusTextSlack) {
            sf.SetTrimming(Gdiplus::StringTrimmingNone);
            sf.SetFormatFlags(sf.GetFormatFlags() | Gdiplus::StringFormatFlagsNoClip);
        } else {
            ScopedMutex lock(&gTrimmedMutex);
            if (len(gGdiplusTrimmed) < kMaxTrimmedForTests) {
                gGdiplusTrimmed.Append(s);
            }
        }
    }

    SolidBrush br(ToGdipColor(col == kColorUnset ? textColor : col));
    if (textBatch) {
        Rect bounds = r;
        if (!(sf.GetFormatFlags() & Gdiplus::StringFormatFlagsNoClip) || VisibleClip(bounds)) {
            FlushTextOver(bounds);
        } else {
            FlushText();
        }
    }
    gfx->DrawString(ws.s, ws.len, f, ToGdipRectF(r), &sf, &br);
    if (ownsFont) {
        delete f;
    }
}

void GfxGdiplus::DrawTextAt(Str s, Point pos, u32 flags, PlatformFont* font, Color col) {
    if (len(s) == 0) {
        return;
    }
    constexpr int kUnbounded = 1 << 16;
    Rect r{pos.x, pos.y, kUnbounded, kUnbounded};
    u32 fl = (flags & gfxTextRtl) | gfxTextSingleLine | gfxTextNoClip;
    if (UsesDWriteText() && DrawDWriteText(this, s, r, fl, font, col)) {
        return;
    }
    FlushText();
    bool ownsFont = false;
    Gdiplus::Font* f = GetGdiplusFont(font, &ownsFont);
    if (!f) {
        return;
    }
    // the typographic format has no side bearing, so the glyphs start exactly
    // at the point (GenericDefault insets them by about a sixth of an em)
    StringFormat sf(StringFormat::GenericTypographic());
    int ff = Gdiplus::StringFormatFlagsNoWrap | Gdiplus::StringFormatFlagsNoClip;
    if (flags & gfxTextRtl) {
        ff |= Gdiplus::StringFormatFlagsDirectionRightToLeft;
    }
    sf.SetFormatFlags(ff);
    SolidBrush br(ToGdipColor(col == kColorUnset ? textColor : col));
    TempWStr ws = ToWStrTemp(s);
    gfx->DrawString(ws.s, ws.len, f, Gdiplus::PointF((float)pos.x, (float)pos.y), &sf, &br);
    if (ownsFont) {
        delete f;
    }
}

// measures on a screen dc, for callers that only lay text out
Size GdiplusMeasureText(PlatformFont* font, Str s, TextMeasure m) {
    AutoReleaseDC dc(nullptr);
    GfxGdiplus gfx(dc);
    return gfx.MeasureText(s, font, m);
}

Size GfxGdiplus::MeasureText(Str s, PlatformFont* font) {
    return MeasureText(s, font, TextMeasure::Fit);
}

Size GfxGdiplus::MeasureText(Str s, PlatformFont* font, TextMeasure m) {
    if (len(s) == 0) {
        return {};
    }
    if (UsesDWriteText()) {
        Size spacing = D2DMeasureText(font, s, 0, m, letterSpacingPx);
        if (!spacing.IsEmpty()) {
            return spacing;
        }
    }
    bool ownsFont = false;
    Gdiplus::Font* f = GetGdiplusFont(font, &ownsFont);
    if (!f) {
        return {};
    }
    TempWStr ws = ToWStrTemp(s);
    RectF bbox = (m == TextMeasure::Advance) ? MeasureTextAdvance(gfx, f, ws) : MeasureTextAccurate(gfx, f, ws);
    if (ownsFont) {
        delete f;
    }
    return {(int)lroundf(bbox.dx), (int)lroundf(bbox.dy)};
}

int GfxGdiplus::MeasureWrappedHeight(Str s, PlatformFont* font, int width) {
    if (len(s) == 0) {
        return 0;
    }
    if (UsesDWriteText()) {
        int height = D2DMeasureText(font, s, width, TextMeasure::Fit, letterSpacingPx).dy;
        if (height > 0) {
            return height;
        }
    }
    bool ownsFont = false;
    Gdiplus::Font* f = GetGdiplusFont(font, &ownsFont);
    if (!f) {
        return 0;
    }
    StringFormat sf(StringFormat::GenericTypographic());
    InitStringFormat(sf, gfxTextWrap);
    TempWStr ws = ToWStrTemp(s);
    Gdiplus::RectF bbox;
    gfx->MeasureString(ws.s, ws.len, f, Gdiplus::RectF(0, 0, (float)width, 1e6f), &sf, &bbox);
    if (ownsFont) {
        delete f;
    }
    return (int)ceilf(bbox.Height);
}

void GfxGdiplus::DrawPixmap(Pixmap* px, const Rect& r) {
    if (!px || r.IsEmpty()) {
        return;
    }
    FlushTextOver(r);
    // GDI+ can't wrap a palette DIB (e.g. a gray page render): draw a 32bpp copy
    Pixmap* owned = nullptr;
    if (px->format == PixmapFormat::Native || !px->data) {
        owned = PixmapCopyAs32bppDIB(px);
        if (!owned) {
            return;
        }
    }
    Pixmap* src = owned ? owned : px;
    Gdiplus::Bitmap* bmp = WrapPixmapGdiplus(src);
    if (bmp) {
        gfx->DrawImage(bmp, ToGdipRect(r), 0, 0, src->width, src->height, Gdiplus::UnitPixel);
        delete bmp;
    }
    FreePixmap(owned);
}

void GfxGdiplus::PushClip(const Rect& r) {
    Gdiplus::GraphicsState st = gfx->Save();
    VecAppend(savedStates, (u32)st);
    gfx->SetClip(ToGdipRect(r), Gdiplus::CombineModeIntersect);
}

void GfxGdiplus::PopClip() {
    int n = len(savedStates);
    if (n == 0) {
        ReportIf(true);
        return;
    }
    u32 st = VecPop(savedStates);
    gfx->Restore((Gdiplus::GraphicsState)st);
}

// gdiplus doesn't pick up the window's orientation from the device context, so
// a gdiplus surface is never mirrored and there is nothing to turn off
bool GfxGdiplus::SetMirrored(bool) {
    return false;
}
