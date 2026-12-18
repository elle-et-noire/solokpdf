/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: Simplified BSD (see COPYING.BSD) */

#include "base/Base.h"

#include "base/GdiPlusUtil.h"
#include "base/Pixmap.h"
#include "base/AutoWin.h"
#include "base/Win.h"

#include "gui/Dpi.h"
#include "gui/UIModels.h"
#include "gui/Layout.h"
#include "gui/win/WinGui.h"
#include "gui/PlatformFont.h"
#include "gui/Gfx.h"

static float gLetterSpacingDip = 0;

void SetGfxLetterSpacing(float dip) {
    gLetterSpacingDip = dip;
}

float GfxLetterSpacingPx(float dip) {
    return dip * ((float)dpiX / USER_DEFAULT_SCREEN_DPI);
}

float GfxCurrentLetterSpacing() {
    return GfxLetterSpacingPx(gLetterSpacingDip);
}

Gfx::Gfx() : letterSpacingPx(GfxCurrentLetterSpacing()) {}

// A buffered Gfx must finish its backend drawing before copying pixels to the
// target. Derived destructors run first, so this base destructor is late enough
// for Direct2D's EndDraw() and GDI+'s Graphics teardown to have completed.
Gfx::~Gfx() {
    if (doubleBufferTarget && doubleBufferSource && !doubleBufferSize.IsEmpty()) {
        // BitBlt onto LAYOUT_RTL mirrors glyphs; the buffer is LTR (issue #6113).
        DWORD layout = GetLayout(doubleBufferTarget);
        bool mirrored = layout != GDI_ERROR && (layout & LAYOUT_RTL);
        if (mirrored) {
            SetLayout(doubleBufferTarget, 0);
        }
        BitBlt(doubleBufferTarget, 0, 0, doubleBufferSize.dx, doubleBufferSize.dy, doubleBufferSource, 0, 0, SRCCOPY);
        if (mirrored) {
            SetLayout(doubleBufferTarget, layout);
        }
    }
}

void DrawSelectionOutline(Gfx* gfx, const Rect& r, int radius, int thickness, Color color) {
    Rect line = r;
    for (int i = 0; i < thickness && !line.IsEmpty(); i++) {
        gfx->FillRoundedRect(line, std::max(radius - (2 * i), 1), kColorTransparent, color);
        line.Inflate(-1, -1);
    }
}

// three box blurs of radius blur/2 come close to CSS's gaussian (sigma blur/2)
constexpr int kShadowBlurPasses = 3;

static int ShadowSpread(int blur) {
    return kShadowBlurPasses * (blur / 2);
}

Rect DropShadowBounds(const Rect& card, const DropShadow& s) {
    int ambient = ShadowSpread(s.ambientBlur);
    int key = ShadowSpread(s.keyBlur);
    int side = std::max(ambient, key);
    int top = std::max(ambient, key - s.keyOffsetY);
    int bottom = std::max(ambient, key + s.keyOffsetY);
    return {card.x - side, card.y - top, card.dx + (2 * side), card.dy + top + bottom};
}

// box blur of n values `step` apart, in place; outside counts as 0
static void BoxBlurLine(float* v, int n, int step, int r, float* tmp) {
    for (int i = 0; i < n; i++) {
        tmp[i] = v[i * step];
    }
    float sum = 0;
    for (int i = 0; i < std::min(r, n); i++) {
        sum += tmp[i];
    }
    float scale = 1.0f / (float)((2 * r) + 1);
    for (int i = 0; i < n; i++) {
        if (i + r < n) {
            sum += tmp[i + r];
        }
        v[i * step] = sum * scale;
        if (i - r >= 0) {
            sum -= tmp[i - r];
        }
    }
}

static float* BlurredCardMask(int w, int h, Rect card, int cornerRadius, int blur) {
    float* m = AllocArray<float>(w * h);
    // FillRoundedRect's radius is the corner's diameter
    float cr = (float)cornerRadius / 2.0f;
    for (int y = card.y; y < card.Bottom(); y++) {
        for (int x = card.x; x < card.Right(); x++) {
            float px = (float)x + 0.5f;
            float py = (float)y + 0.5f;
            float cx = std::clamp(px, (float)card.x + cr, (float)card.Right() - cr);
            float cy = std::clamp(py, (float)card.y + cr, (float)card.Bottom() - cr);
            float dx = px - cx;
            float dy = py - cy;
            if ((dx * dx) + (dy * dy) <= cr * cr) {
                m[(y * w) + x] = 1.0f;
            }
        }
    }
    int r = blur / 2;
    if (r <= 0) {
        return m;
    }
    float* tmp = AllocArray<float>(std::max(w, h));
    for (int pass = 0; pass < kShadowBlurPasses; pass++) {
        for (int y = 0; y < h; y++) {
            BoxBlurLine(m + (y * w), w, 1, r, tmp);
        }
        for (int x = 0; x < w; x++) {
            BoxBlurLine(m + x, h, w, r, tmp);
        }
    }
    free(tmp);
    return m;
}

// black with the shadow's alpha, premultiplied, the size of DropShadowBounds()
Pixmap* NewDropShadowPixmap(Size card, const DropShadow& s) {
    Rect b = DropShadowBounds(Rect(0, 0, card.dx, card.dy), s);
    int w = b.dx;
    int h = b.dy;
    Pixmap* p = AllocPixmap(w, h, PixmapFormat::BGRA8, true);
    if (!p) {
        return nullptr;
    }
    p->hasAlpha = true;
    Rect ambientCard(-b.x, -b.y, card.dx, card.dy);
    Rect keyCard = ambientCard;
    keyCard.y += s.keyOffsetY;
    float* ambient = BlurredCardMask(w, h, ambientCard, s.cornerRadius, s.ambientBlur);
    float* key = BlurredCardMask(w, h, keyCard, s.cornerRadius, s.keyBlur);
    float aa = (float)s.ambientAlpha / 255.0f;
    float ka = (float)s.keyAlpha / 255.0f;
    for (int y = 0; y < h; y++) {
        u8* d = p->data + ((size_t)y * p->stride);
        for (int x = 0; x < w; x++, d += 4) {
            int i = (y * w) + x;
            float a = 1.0f - ((1.0f - (aa * ambient[i])) * (1.0f - (ka * key[i])));
            d[0] = 0;
            d[1] = 0;
            d[2] = 0;
            d[3] = (u8)std::clamp((int)((a * 255.0f) + 0.5f), 0, 255);
        }
    }
    free(ambient);
    free(key);
    return p;
}

GfxHdc::GfxHdc(HDC hdc) {
    this->hdc = hdc;
}

void GfxHdc::FillRect(const Rect& r, Color col) {
    if (ColorSkipsPaint(col) || r.IsEmpty()) {
        return;
    }
    HdcFillRect(hdc, r, col);
}

void GfxHdc::DrawRect(const Rect& r, Color col, int thickness) {
    if (ColorSkipsPaint(col) || r.IsEmpty() || thickness < 1) {
        return;
    }
    int t = std::min({thickness, r.dx, r.dy});
    HdcFillRect(hdc, {r.x, r.y, r.dx, t}, col);
    HdcFillRect(hdc, {r.x, r.Bottom() - t, r.dx, t}, col);
    int sideDy = r.dy - (2 * t);
    if (sideDy > 0) {
        HdcFillRect(hdc, {r.x, r.y + t, t, sideDy}, col);
        HdcFillRect(hdc, {r.Right() - t, r.y + t, t, sideDy}, col);
    }
}

void GfxHdc::DrawDashedRect(const Rect& r, Color col) {
    if (ColorSkipsPaint(col) || r.IsEmpty()) {
        return;
    }
    AutoDeletePen pen(CreatePen(PS_DASH, 1, col));
    AutoRestoreGdiObject restorePen(hdc, pen);
    AutoRestoreGdiObject restoreBrush(hdc, GetStockObject(HOLLOW_BRUSH));
    Rectangle(hdc, r.x, r.y, r.Right() + 1, r.Bottom() + 1);
}

// how wide the thing the DC draws into is, for mirroring
static int HdcSurfaceDx(HDC hdc) {
    HWND hwnd = WindowFromDC(hdc);
    if (hwnd) {
        return HwndClientRect(hwnd).dx;
    }
    auto bmp = (HBITMAP)GetCurrentObject(hdc, OBJ_BITMAP);
    BITMAP bi{};
    if (bmp && GetObjectW(bmp, sizeof(bi), &bi) != 0) {
        return bi.bmWidth;
    }
    return GetDeviceCaps(hdc, HORZRES);
}

// The shapes that have to be anti-aliased (rounded rects, circles, diagonals)
// are drawn with gdiplus even here — gdi has nothing that does it. gdiplus
// draws straight through a mirrored (LAYOUT_RTL) DC instead of picking up its
// orientation, so the mirroring is applied by hand to keep those shapes in the
// same place as everything gdi draws.
struct GdiplusOnHdc {
    Gdiplus::Graphics g;

    explicit GdiplusOnHdc(HDC hdc) : g(hdc) {
        // deliberately not CompositingQualityHighQuality: that blends alpha in
        // linear space, which makes every translucent overlay far more opaque
        // than the alpha says (the selection's 0x5f over red came out at 0xa4
        // instead of 0x5f). The alphas in the app are all picked against the
        // default sRGB blending, which is also what GfxGdiplus uses, so the
        // same overlay looks the same in both backends
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetPageUnit(Gdiplus::UnitPixel);
        DWORD layout = GetLayout(hdc);
        if (layout != GDI_ERROR && (layout & LAYOUT_RTL)) {
            g.ScaleTransform(-1, 1);
            g.TranslateTransform((float)HdcSurfaceDx(hdc), 0, Gdiplus::MatrixOrderAppend);
        }
    }
};

void GfxHdc::FillRects(const Rect* rects, int count, Color col, u8 alpha, int outlineWidth) {
    if (ColorSkipsPaint(col) || count <= 0) {
        return;
    }
    GdiplusOnHdc gh(hdc);
    Gdiplus::GraphicsPath path(Gdiplus::FillModeWinding);
    for (int i = 0; i < count; i++) {
        if (!rects[i].IsEmpty()) {
            path.AddRectangle(ToGdipRect(rects[i]));
        }
    }
    u8 r, g, b;
    UnpackColor(col, r, g, b);
    Gdiplus::SolidBrush brush(Gdiplus::Color(alpha, r, g, b));
    gh.g.FillPath(&brush, &path);
    if (outlineWidth > 0) {
        path.Outline(nullptr, 0.2f);
        Gdiplus::Pen pen(Gdiplus::Color(alpha, 0, 0, 0), (float)outlineWidth);
        gh.g.DrawPath(&pen, &path);
    }
}

void GfxHdc::FillQuads(const Point* pts, int nQuads, Color col, u8 alpha, int outlineWidth) {
    if (ColorSkipsPaint(col) || nQuads <= 0 || !pts) {
        return;
    }
    GdiplusOnHdc gh(hdc);
    Gdiplus::GraphicsPath path(Gdiplus::FillModeWinding);
    for (int i = 0; i < nQuads; i++) {
        const Point* p = pts + ((ptrdiff_t)i * 4);
        Gdiplus::Point gp[4] = {{p[0].x, p[0].y}, {p[1].x, p[1].y}, {p[2].x, p[2].y}, {p[3].x, p[3].y}};
        path.AddPolygon(gp, 4);
    }
    u8 r, g, b;
    UnpackColor(col, r, g, b);
    Gdiplus::SolidBrush brush(Gdiplus::Color(alpha, r, g, b));
    gh.g.FillPath(&brush, &path);
    if (outlineWidth > 0) {
        path.Outline(nullptr, 0.2f);
        Gdiplus::Pen pen(Gdiplus::Color(alpha, 0, 0, 0), (float)outlineWidth);
        gh.g.DrawPath(&pen, &path);
    }
}

// `d` is the diameter of the corner circles, so it is the radius doubled; the
// callers pass a value tuned to look right rather than a true radius
void AddRoundedRectPath(Gdiplus::GraphicsPath& path, const Rect& rc, int d) {
    path.AddArc(rc.x, rc.y, d, d, 180, 90);
    path.AddArc(rc.x + rc.dx - d - 1, rc.y, d, d, 270, 90);
    path.AddArc(rc.x + rc.dx - d - 1, rc.y + rc.dy - d - 1, d, d, 0, 90);
    path.AddArc(rc.x, rc.y + rc.dy - d - 1, d, d, 90, 90);
    path.CloseFigure();
}

// gdiplus rather than gdi's RoundRect() because the corners have to be
// anti-aliased to look like anything
void GfxHdc::FillRoundedRect(const Rect& r, int radius, Color fill, Color border) {
    if (r.IsEmpty()) {
        return;
    }
    if (radius <= 0) {
        FillRect(r, fill);
        DrawRect(r, border);
        return;
    }
    GdiplusOnHdc gp(hdc);
    Gdiplus::GraphicsPath path;
    AddRoundedRectPath(path, r, radius);
    if (!ColorSkipsPaint(fill)) {
        Gdiplus::SolidBrush br(GdiRgbFromColor(fill));
        gp.g.FillPath(&br, &path);
    }
    if (!ColorSkipsPaint(border)) {
        Gdiplus::Pen pen(GdiRgbFromColor(border), 1);
        gp.g.DrawPath(&pen, &path);
    }
}

// A rounded rect whose straight edges lie on r's pixel edges: gdiplus puts
// pixel centers on integer coordinates, so the path runs half a pixel out
void AddRoundShapePath(Gdiplus::GraphicsPath& path, const Rect& r, float rad) {
    float x = (float)r.x - 0.5f;
    float y = (float)r.y - 0.5f;
    float dx = (float)r.dx;
    float dy = (float)r.dy;
    rad = std::min({rad, dx / 2.0f, dy / 2.0f});
    if (rad <= 0.0f) {
        path.AddRectangle(Gdiplus::RectF(x, y, dx, dy));
        return;
    }
    float d = rad * 2.0f;
    path.AddArc(x, y, d, d, 180, 90);
    path.AddArc(x + dx - d, y, d, d, 270, 90);
    path.AddArc(x + dx - d, y + dy - d, d, d, 0, 90);
    path.AddArc(x, y + dy - d, d, d, 90, 90);
    path.CloseFigure();
}

void GfxHdc::FillRoundShape(const Rect& r, float radius, Color col) {
    if (r.IsEmpty() || ColorSkipsPaint(col)) {
        return;
    }
    GdiplusOnHdc gp(hdc);
    Gdiplus::GraphicsPath path;
    AddRoundShapePath(path, r, radius);
    Gdiplus::SolidBrush br(GdiRgbFromColor(col));
    gp.g.FillPath(&br, &path);
}

void GfxHdc::FillEllipse(const Rect& r, Color col, u8 alpha) {
    if (ColorSkipsPaint(col) || r.IsEmpty()) {
        return;
    }
    GdiplusOnHdc gp(hdc);
    Gdiplus::SolidBrush br(Gdiplus::Color(alpha, GetRValue(col), GetGValue(col), GetBValue(col)));
    gp.g.FillEllipse(&br, r.x, r.y, r.dx - 1, r.dy - 1);
}

// a horizontal / vertical line is a thin rect: drawn as a fill it lands on
// whole pixels instead of being smeared over two rows
void GfxThinLine(Gfx* gfx, const Rect& r, Color col, int thickness) {
    Rect r2 = r;
    if (r2.dy == 0) {
        r2.dy = thickness;
    } else if (r2.dx == 0) {
        r2.dx = thickness;
    }
    gfx->FillRect(r2, col);
}

// kColorUnset draws in the surface's current text color, which is how the
// underline under a VirtText picks up the color the text was drawn in
void GfxHdc::DrawLine(const Rect& r, Color col, int thickness) {
    if (col == kColorUnset) {
        col = GetTextColor(hdc);
    }
    Rect r2 = r;
    if (r2.dy == 0) {
        r2.dy = thickness;
    } else if (r2.dx == 0) {
        r2.dx = thickness;
    }
    HdcFillRect(hdc, r2, col);
}

void GfxHdc::DrawLineAA(Point p1, Point p2, Color col, float thickness, u8 alpha) {
    if (col == kColorUnset) {
        col = GetTextColor(hdc);
    }
    GdiplusOnHdc gp(hdc);
    Gdiplus::Pen pen(Gdiplus::Color(alpha, GetRValue(col), GetGValue(col), GetBValue(col)), thickness);
    gp.g.DrawLine(&pen, p1.x, p1.y, p2.x, p2.y);
}

void GfxHdc::DrawFocusRect(const Rect& r) {
    RECT rr = ToRECT(r);
    ::DrawFocusRect(hdc, &rr);
}

static uint ToDrawTextFormat(u32 flags) {
    uint fmt = DT_NOPREFIX;
    bool wrap = (flags & gfxTextWrap) != 0;
    bool ellipsis = (flags & (gfxTextEllipsis | gfxTextPathEllipsis)) != 0;
    if (wrap) {
        fmt |= DT_WORDBREAK;
    }
    if (flags & gfxTextPathEllipsis) {
        fmt |= DT_PATH_ELLIPSIS;
    } else if (flags & gfxTextEllipsis) {
        fmt |= wrap ? DT_WORD_ELLIPSIS : DT_END_ELLIPSIS;
    }
    if (!wrap && (ellipsis || (flags & (gfxTextSingleLine | gfxTextVCenter)))) {
        fmt |= DT_SINGLELINE;
    }
    if (flags & gfxTextVCenter) {
        fmt |= DT_VCENTER;
    }
    // text that can't be ellipsized isn't clipped either: that's what the
    // callers of the original DrawText() got
    if ((!ellipsis && !wrap) || (flags & gfxTextNoClip)) {
        fmt |= DT_NOCLIP;
    }
    if (flags & gfxTextRtl) {
        fmt |= DT_RTLREADING;
    }
    if (flags & gfxTextCenter) {
        fmt |= DT_CENTER;
    } else if (flags & gfxTextRight) {
        fmt |= DT_RIGHT;
    }
    return fmt;
}

int MeasureWrappedTextHeight(PlatformFont* font, Str text, int width) {
    if (len(text) == 0) return 0;
    // measure with the backend GfxCreate draws with: gdiplus wraps sooner
    // than DirectWrite, so a DirectWrite height clipped the last lines
    HDC dc = GetDC(nullptr);
    if (!dc) return 0;
    Gfx* gfx = GfxCreate(dc);
    int height = gfx->MeasureWrappedHeight(text, font, width);
    delete gfx;
    if (height <= 0) {
        GfxHdc gdi(dc);
        height = gdi.MeasureWrappedHeight(text, font, width);
    }
    ReleaseDC(nullptr, dc);
    return height;
}

// sets the color / background mode DrawText needs and puts back what it found,
// so a caller that paints many items into one DC doesn't have to
struct AutoRestoreTextState {
    HDC hdc;
    Color prevCol = kColorUnset;
    int prevBkMode = 0;
    bool setCol = false;

    AutoRestoreTextState(HDC hdc, Color col) {
        this->hdc = hdc;
        setCol = (col != kColorUnset);
        if (setCol) {
            prevCol = SetTextColor(hdc, col);
        }
        prevBkMode = SetBkMode(hdc, TRANSPARENT);
    }
    ~AutoRestoreTextState() {
        if (setCol) {
            SetTextColor(hdc, prevCol);
        }
        if (prevBkMode != 0) {
            SetBkMode(hdc, prevBkMode);
        }
    }
};

void GfxHdc::DrawText(Str s, const Rect& r, u32 flags, PlatformFont* font, Color col) {
    if (r.IsEmpty() || len(s) == 0) {
        return;
    }
    AutoRestoreTextState st(hdc, col);
    HdcDrawText(hdc, s, r, ToDrawTextFormat(flags), font ? font->GetHFont() : nullptr);
}

void GfxHdc::DrawTextAt(Str s, Point pos, u32 flags, PlatformFont* font, Color col) {
    if (len(s) == 0) {
        return;
    }
    AutoRestoreTextState st(hdc, col);
    HdcDrawText(hdc, s, pos, ToDrawTextFormat(flags), font ? font->GetHFont() : nullptr);
}

Size GfxHdc::MeasureText(Str s, PlatformFont* font) {
    if (len(s) == 0) {
        return {};
    }
    HFONT hf = font ? font->GetHFont() : nullptr;
    if (!hf) {
        // no font given: measure with whatever the surface has selected
        return HdcGetTextExtentPoint32(hdc, s);
    }
    AutoRestoreFont prev(hdc, hf);
    return HdcGetTextExtentPoint32(hdc, s);
}

int GfxHdc::MeasureWrappedHeight(Str s, PlatformFont* font, int width) {
    if (len(s) == 0) {
        return 0;
    }
    HFONT hf = font ? font->GetHFont() : nullptr;
    AutoRestoreFont prev(hdc, hf);
    RECT rc{0, 0, width, 0};
    WStr wide = ToWStrTemp(s);
    DrawTextW(hdc, wide.s, len(wide), &rc, ToDrawTextFormat(gfxTextWrap) | DT_CALCRECT);
    return rc.bottom;
}

void GfxHdc::DrawPixmap(Pixmap* px, const Rect& r) {
    if (!px) {
        return;
    }
    BlitPixmapAlpha(px, hdc, r);
}

void GfxHdc::PushClip(const Rect& r) {
    int saved = SaveDC(hdc);
    VecAppend(savedDCs, saved);
    IntersectClipRect(hdc, r.x, r.y, r.Right(), r.Bottom());
}

void GfxHdc::PopClip() {
    int n = len(savedDCs);
    if (n == 0) {
        ReportIf(true);
        return;
    }
    int saved = VecPop(savedDCs);
    RestoreDC(hdc, saved);
}

bool GfxHdc::SetMirrored(bool mirror) {
    DWORD prev = ::SetLayout(hdc, mirror ? LAYOUT_RTL : 0);
    if (prev == GDI_ERROR) {
        return false;
    }
    return (prev & LAYOUT_RTL) != 0;
}

#if defined(SOLOKPDF_PDFIUM)
bool gUseDirect2D = false;
#else
bool gUseDirect2D = true;
#endif

// The two implementations that draw the same way (anti-aliased shapes, their
// own text layout), so that flipping gUseDirect2D swaps the backend under
// whatever is painting and the two can be compared. Direct2D only when the OS
// actually has it. The caller owns the result.
Gfx* GfxCreate(HDC hdc) {
    if (gUseDirect2D && Direct2DAvailable()) {
        auto* d2d = new GfxDirect2D(hdc);
        // BindDC fails on a 24-bit DDB memory DC; don't return a no-op painter
        if (d2d->target) {
            return d2d;
        }
        delete d2d;
    }
    return new GfxGdiplus(hdc);
}

// Text laid out word by word (VirtRichText) must be measured by the engine that
// will draw it: gdi metrics run up to 4px wider than DirectWrite for a word of
// digits and narrower for one of letters, which shows up as uneven word gaps.
// TextMeasure::Advance leaves out the fit slack, which widens every gap.
Size GfxMeasureText(PlatformFont* font, Str s, TextMeasure m) {
    if (len(s) == 0) {
        return {};
    }
    if (gUseDirect2D && Direct2DAvailable()) {
        Size sz = D2DMeasureText(font, s, 0, m, GfxCurrentLetterSpacing());
        if (!sz.IsEmpty()) {
            return sz;
        }
    }
    Size sz = GdiplusMeasureText(font, s, m);
    if (!sz.IsEmpty()) {
        return sz;
    }
    return PlatformFontMeasureText(font, s);
}

// the drawn widths of recent labels: layout measures the same ones on every pass
struct DrawnDxEntry {
    PlatformFont* font = nullptr;
    u32 hash = 0;
    int len = -1;
    bool d2d = false;
    float spacing = 0;
    int dx = 0;
};
static DrawnDxEntry gDrawnDx[512];
static Mutex gDrawnDxMutex;

static int DrawnTextDx(PlatformFont* font, Str s) {
    u32 hash = MurmurHash2(s);
    bool d2d = gUseDirect2D;
    float spacing = GfxCurrentLetterSpacing();
    DrawnDxEntry* e = &gDrawnDx[(hash ^ (u32)((uintptr_t)font >> 4)) % dimof(gDrawnDx)];
    {
        ScopedMutex lock(&gDrawnDxMutex);
        if (e->font == font && e->hash == hash && e->len == len(s) && e->d2d == d2d && e->spacing == spacing) {
            return e->dx;
        }
    }
    int dx = GfxMeasureText(font, s).dx;
    ScopedMutex lock(&gDrawnDxMutex);
    *e = {font, hash, len(s), d2d, spacing, dx};
    return dx;
}

// A one-line label's size for layout: gdi's line height, and the width the
// GfxCreate() backend lays it out in. gdiplus runs wider than gdi at some
// sizes, and a rect sized by gdi then gets an "…" (see GfxGdiplus.cpp). Never
// narrower than gdi, so a layout only grows.
Size MeasureLabel(PlatformFont* font, Str s) {
    Size sz = PlatformFontMeasureText(font, s);
    if (!font || len(s) == 0) {
        return sz;
    }
    sz.dx = std::max(sz.dx, DrawnTextDx(font, s));
    return sz;
}

void GfxDestroyDoubleBuffer(GfxDoubleBuffer* b) {
    if (!b) {
        return;
    }
    if (b->hdc && b->prevBitmap) {
        SelectObject(b->hdc, b->prevBitmap);
    }
    DeleteObject(b->bitmap);
    DeleteDC(b->hdc);
    b->hdc = nullptr;
    b->bitmap = nullptr;
    b->prevBitmap = nullptr;
    b->dx = 0;
    b->dy = 0;
}

void GfxDestroyDoubleBuffer(HwndBase* w) {
    if (!w) {
        return;
    }
    if (!w->gfxDoubleBuffer) {
        return;
    }
    GfxDestroyDoubleBuffer(w->gfxDoubleBuffer);
    delete w->gfxDoubleBuffer;
    w->gfxDoubleBuffer = nullptr;
}

// Keep one bitmap. A repaint at the same client size reuses it; resizing
// replaces it, and a failed allocation falls back to drawing on hdc.
Gfx* GfxCreateWithDoubleBuffer(HWND hwnd, HDC hdc, GfxDoubleBuffer* b) {
    if (!hwnd || !hdc || !b) {
        return GfxCreate(hdc);
    }

    Size size = HwndClientRect(hwnd).Size();
    if (size.dx != b->dx || size.dy != b->dy) {
        GfxDestroyDoubleBuffer(b);
        b->dx = size.dx;
        b->dy = size.dy;
        if (!size.IsEmpty()) {
            b->hdc = CreateCompatibleDC(hdc);
            // CreateCompatibleDC copies LAYOUT_RTL; keep the DIB LTR (issue #6113)
            SetLayout(b->hdc, 0);
            // 32-bit DIB: Direct2D BindDC rejects a 24-bit DDB from CreateCompatibleBitmap
            b->bitmap = CreateMemoryBitmap(size);
            if (b->hdc && b->bitmap) {
                b->prevBitmap = SelectObject(b->hdc, b->bitmap);
            }
            if (!b->hdc || !b->bitmap || !b->prevBitmap) {
                GfxDestroyDoubleBuffer(b);
                b->dx = size.dx;
                b->dy = size.dy;
            }
        }
    }

    if (!b->hdc) {
        return GfxCreate(hdc);
    }
    SetLayout(b->hdc, 0);
    SetBkMode(b->hdc, TRANSPARENT);
    Gfx* gfx = GfxCreate(b->hdc);
    gfx->doubleBufferTarget = hdc;
    gfx->doubleBufferSource = b->hdc;
    gfx->doubleBufferSize = size;
    return gfx;
}

Gfx* GfxCreateWithDoubleBuffer(HwndBase* w, HDC hdc) {
    if (!w || !w->hwnd) {
        return GfxCreate(hdc);
    }
    if (!w->gfxDoubleBuffer) {
        w->gfxDoubleBuffer = new GfxDoubleBuffer();
    }
    return GfxCreateWithDoubleBuffer(w->hwnd, hdc, w->gfxDoubleBuffer);
}
