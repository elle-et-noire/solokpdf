/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

#include "base/Base.h"
#include <vssym32.h>
#include "base/Pixmap.h"
#include "gui/Dpi.h"
#include "base/Win.h"
#include "gui/UIModels.h"
#include "gui/Layout.h"
#include "gui/PlatformFont.h"
#include "gui/Gfx.h"
#include "gui/GuiColors.h"
#include "gui/VirtCtrl.h"
#include "gui/win/WinGui.h"

#include "Theme.h"
#include "DarkMode.h"
#include "OverlayScrollbar.h"
#include "OverlayScrollbarCommon.h"

constexpr const WCHAR* kOverlayScrollbarClass = L"SUMATRA_OVERLAY_SCROLLBAR";

static bool gScrollbarClassRegistered = false;

// if true, draw small filled triangles instead of chevrons
static bool gThickArrows = true;

// repaint interval of the hover cross-fade, about the display's refresh
static constexpr UINT kHoverAnimFrameMs = 16;
// how long an auto-hiding smart bar takes to fade out
static constexpr int kAutoHideFadeMs = 500;

// all live overlay scrollbars, for global mouse tracking
static Vec<OverlayScrollbar*> gAllScrollbars;
static UINT_PTR gMouseTrackTimer = 0;
static Point gLastMousePos = {-1, -1};
static constexpr UINT_PTR kMouseTrackTimerID = 100;
static constexpr int kMouseTrackIntervalMs = 50;

// the names ng uses for these, so the code below is the same in both
bool IsAlwaysThickMode(OverlayScrollbar* sb) {
    return sb->mode == OverlayScrollbar::Mode::Thick;
}

int OverlayScrollbarThickness(OverlayScrollbar* sb) {
    return ScaledWidth(sb, true);
}

// the bar itself, without the corner square a themed vertical bar also covers
Rect ClientRect(OverlayScrollbar* sb) {
    Rect rc = HwndClientRect(sb->hwnd);
    rc.dy -= sb->cornerDy;
    return rc;
}

static Rect CornerRect(OverlayScrollbar* sb) {
    Rect rc = HwndClientRect(sb->hwnd);
    return {0, rc.dy - sb->cornerDy, rc.dx, sb->cornerDy};
}

// the owner's client area in screen coordinates: the bar lies along its edge
static Rect OwnerScreenRect(OverlayScrollbar* sb) {
    Rect area = sb->hasArea ? sb->area : HwndClientRect(sb->hwndOwner);
    return HwndMapLtrClientRectToScreen(sb->hwndOwner, area);
}

static bool SharesCorner(OverlayScrollbar* a, OverlayScrollbar* b) {
    return a->hwndOwner == b->hwndOwner && a->type != b->type && a->hasArea == b->hasArea &&
           (!a->hasArea || a->area == b->area);
}

// Native scrollbars put a size grip in their corner when it is the bottom-right
// corner of a resizable, not maximized frame
static bool CornerHasGrip(OverlayScrollbar* sb) {
    HWND root = GetAncestor(sb->hwndOwner, GA_ROOT);
    // smart bars draw no corner box, so no grip either
    if (sb->cornerDy <= 0 || !IsAlwaysThickMode(sb) || !root || IsZoomed(root) ||
        !(GetWindowLongW(root, GWL_STYLE) & WS_THICKFRAME)) {
        return false;
    }
    RECT rc;
    GetClientRect(root, &rc);
    bool rtl = sb->layout == OverlayScrollbar::Layout::RightToLeft;
    POINT corner{rtl ? rc.left : rc.right, rc.bottom};
    ClientToScreen(root, &corner);
    // the frame draws a thin border of its own inside its client area
    int slack = DpiScale(2);
    Rect ownerRc = OwnerScreenRect(sb);
    int dx = rtl ? ownerRc.x - corner.x : corner.x - (ownerRc.x + ownerRc.dx);
    return dx <= slack && corner.y - (ownerRc.y + ownerRc.dy) <= slack;
}

static bool OverCornerGrip(OverlayScrollbar* sb, Point pt) {
    return CornerHasGrip(sb) && CornerRect(sb).Contains(pt);
}

static void SendScrollMsg(OverlayScrollbar* sb, UINT scrollMsg, WPARAM wp) {
    SendMessageW(sb->hwndOwner, scrollMsg, wp, sb->hasArea ? (LPARAM)sb->hwnd : 0);
}

static UINT ScrollMsgForType(OverlayScrollbar* sb) {
    return IsVert(sb) ? WM_VSCROLL : WM_HSCROLL;
}

// The band the scrollbar occupies when thick, in screen coordinates. The mouse
// being in it is what turns a smart scrollbar thick, so it is always the thick
// width, whatever width the scrollbar is drawn at right now
static Rect GetScrollbarScreenRect(OverlayScrollbar* sb) {
    Rect ownerRc = OwnerScreenRect(sb);
    int scrollW = ScaledWidth(sb, true);
    if (IsVert(sb)) {
        bool rtl = sb->layout == OverlayScrollbar::Layout::RightToLeft;
        return {rtl ? ownerRc.x : ownerRc.x + ownerRc.dx - scrollW, ownerRc.y, scrollW, ownerRc.dy - sb->cornerDy};
    }
    return {ownerRc.x, ownerRc.y + ownerRc.dy - scrollW, ownerRc.dx, scrollW};
}

// Check if hwnd is the same as or an ancestor of child
static bool IsOrIsParentOf(HWND hwnd, HWND child) {
    while (child) {
        if (child == hwnd) {
            return true;
        }
        child = GetParent(child);
    }
    return false;
}

// the bar's own WS_VISIBLE: a hidden owner hides it from the screen, not this
static bool BarWindowShown(OverlayScrollbar* sb) {
    return sb->hwnd && (GetWindowLongW(sb->hwnd, GWL_STYLE) & WS_VISIBLE);
}

// over the owner's other children (form fields being edited), as the page is
// under it; the frame's windows floating over the owner stay above it
static void ShowScrollbarHwnd(OverlayScrollbar* sb) {
    SetWindowPos(sb->hwnd, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

// Cursor is over the owner canvas, not over another top-level window covering it
static bool MouseOverOwnerSurface(OverlayScrollbar* sb, Point pt) {
    // a hidden owner (a sidebar tree whose panel is closed) is under nothing
    if (!HwndIsVisible(sb->hwndOwner)) {
        return false;
    }
    Rect ownerRc = OwnerScreenRect(sb);
    if (!ownerRc.Contains(pt)) {
        return false;
    }
    HWND hit = HwndWindowFromPoint(pt);
    if (!hit) {
        return false;
    }
    if (hit == sb->hwnd) {
        return true;
    }
    HWND ownerRoot = GetAncestor(sb->hwndOwner, GA_ROOT);
    HWND hitRoot = GetAncestor(hit, GA_ROOT);
    if (ownerRoot && hitRoot && hitRoot != ownerRoot) {
        return false;
    }
    return true;
}

static void DrawThemePart(HTHEME theme, HDC hdc, int part, int state, Rect r) {
    if (r.dx <= 0 || r.dy <= 0) {
        return;
    }
    RECT rc = ToRECT(r);
    DrawThemeBackground(theme, hdc, part, state, &rc, nullptr);
}

static HTHEME OpenScrollBarTheme(OverlayScrollbar* sb) {
    // the same window theme the canvas gets for its native scrollbars
    bool dark = DarkModeScrollBarsAreDark();
    if (dark != sb->themeDark || !sb->themeSet) {
        SetWindowTheme(sb->hwnd, dark ? L"DarkMode_Explorer" : nullptr, nullptr);
        sb->themeDark = dark;
        sb->themeSet = true;
    }
    return OpenThemeData(sb->hwnd, L"ScrollBar");
}

static HDC CreateDibDC(HDC hdcRef, int w, int h, DWORD** pixelsOut, HBITMAP* bmpOut) {
    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    HDC hdc = CreateCompatibleDC(hdcRef);
    void* bits = nullptr;
    HBITMAP bmp = hdc ? CreateDIBSection(hdc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0) : nullptr;
    if (!bmp || !bits) {
        if (bmp) {
            DeleteObject(bmp);
        }
        if (hdc) {
            DeleteDC(hdc);
        }
        return nullptr;
    }
    SelectObject(hdc, bmp);
    *pixelsOut = (DWORD*)bits;
    *bmpOut = bmp;
    return hdc;
}

static void FreeDibDC(HDC hdc, HBITMAP bmp) {
    DeleteDC(hdc);
    DeleteObject(bmp);
}

// Colors of a themed bar: Windows' track and thin-thumb colors, the two ends of
// the scale a drawn pixel sits on, and the pair the bar is drawn in (the
// theme's when `on`, else Windows' own)
struct ScrollbarTint {
    bool on = false;
    DWORD nativeTrack = 0; // DIB pixels, 0xRRGGBB
    DWORD nativeThumb = 0;
    DWORD track = 0;
    DWORD thumb = 0;
};

static DWORD ColorToPixel(Color c) {
    return ((DWORD)GetRed(c) << 16) | ((DWORD)GetGreen(c) << 8) | (DWORD)GetBlue(c);
}

// the bar's track takes the surface it scrolls, its thumb a color that shows there
static ScrollbarTint GetScrollbarTint(bool vert, HTHEME theme, HDC hdcRef, int w, Color surface) {
    ScrollbarTint tint;
    // draw the plain track, then a thumb on it, and read both colors back
    int barDx = std::max(w, 8);
    Rect rc = vert ? Rect{0, 0, barDx, barDx * 3} : Rect{0, 0, barDx * 3, barDx};
    DWORD* px = nullptr;
    HBITMAP bmp = nullptr;
    HDC hdc = CreateDibDC(hdcRef, rc.dx, rc.dy, &px, &bmp);
    if (!hdc) {
        return tint;
    }
    int midX = rc.dx / 2;
    int midY = rc.dy / 2;
    DrawThemePart(theme, hdc, vert ? SBP_UPPERTRACKVERT : SBP_UPPERTRACKHORZ, SCRBS_NORMAL, rc);
    GdiFlush();
    int trackX = vert ? rc.dx * 3 / 4 : midX;
    int trackY = vert ? midY : rc.dy * 3 / 4;
    tint.nativeTrack = px[trackY * rc.dx + trackX] & 0xffffff;
    DrawThemePart(theme, hdc, vert ? SBP_THUMBBTNVERT : SBP_THUMBBTNHORZ, SCRBS_NORMAL, rc);
    GdiFlush();
    tint.nativeThumb = px[midY * rc.dx + midX] & 0xffffff;
    FreeDibDC(hdc, bmp);

    tint.track = tint.nativeTrack;
    tint.thumb = tint.nativeThumb;
    if (ThemeTintsScrollbars() && tint.nativeTrack != tint.nativeThumb) {
        tint.on = true;
        Color track = ThemeScrollbarColorOn(surface);
        tint.track = ColorToPixel(track);
        tint.thumb = ColorToPixel(ThemeScrollbarThumbColorOn(track));
    }
    return tint;
}

// Repaint an opaque look in the theme's colors. A pixel keeps how far it sits
// from Windows' track color toward its thumb color; past the thumb (hot,
// pressed) it goes on past the theme's thumb color, so those stay darker.
static void RecolorLook(const ScrollbarTint& tint, DWORD* pixels, int n) {
    int trackG = (int)((tint.nativeTrack >> 8) & 0xff);
    int span = (int)((tint.nativeThumb >> 8) & 0xff) - trackG;
    for (int i = 0; i < n; i++) {
        float a = (float)((int)((pixels[i] >> 8) & 0xff) - trackG) / (float)span;
        a = std::clamp(a, 0.0f, 2.0f);
        DWORD res = 0xff000000;
        for (int shift = 0; shift < 24; shift += 8) {
            float from = (float)((tint.track >> shift) & 0xff);
            float to = (float)((tint.thumb >> shift) & 0xff);
            int c = (int)(from + (a * (to - from)) + 0.5f);
            res |= (DWORD)std::clamp(c, 0, 255) << shift;
        }
        pixels[i] = res;
    }
}

// Smart bars have no background: take the track out of an opaque look, leaving
// the thumb and arrows over the page. A pixel's coverage is how far it moved
// from the track color toward the thumb's; its premultiplied color then is
// what it adds on top of the track, so darker hot or pressed thumbs stay so.
// `minAlpha` keeps the empty track clickable (a 0 alpha pixel lets clicks through).
static void LiftOffTrack(const ScrollbarTint& tint, DWORD* pixels, int n, DWORD minAlpha) {
    int trackG = (int)((tint.track >> 8) & 0xff);
    int span = (int)((tint.thumb >> 8) & 0xff) - trackG;
    for (int i = 0; i < n; i++) {
        int moved = (int)((pixels[i] >> 8) & 0xff) - trackG;
        int alpha = span == 0 ? 255 : std::clamp(moved * 255 / span, 0, 255);
        if ((DWORD)alpha <= minAlpha) {
            pixels[i] = minAlpha << 24;
            continue;
        }
        DWORD res = (DWORD)alpha << 24;
        for (int shift = 0; shift < 24; shift += 8) {
            int p = (int)((pixels[i] >> shift) & 0xff);
            int t = (int)((tint.track >> shift) & 0xff);
            int c = p - (t * (255 - alpha) / 255);
            res |= (DWORD)std::clamp(c, 0, alpha) << shift;
        }
        pixels[i] = res;
    }
}

#if defined(SOLOKPDF_PDFIUM)
// At rest the thumb is a rounded pill in the middle of the bar, as Obsidian
// draws it: Windows 11's line at the bar's edge read as a stray divider next
// to a panel (ADR-029). Antialiased by coverage between track and thumb.
static void DrawRestingThumb(const ScrollbarTint& tint, DWORD* pixels, int w, int h, Rect thumb, bool vert) {
    int band = vert ? w : h;
    float half = (float)std::min(DpiScale(6), band) / 2.0f;
    float mid = (float)band / 2.0f;
    float from = (float)(vert ? thumb.y : thumb.x) + half;
    float to = std::max(from, (float)(vert ? thumb.y + thumb.dy : thumb.x + thumb.dx) - half);
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            float across = (vert ? (float)x : (float)y) + 0.5f - mid;
            float along = (vert ? (float)y : (float)x) + 0.5f;
            float past = along < from ? from - along : (along > to ? along - to : 0.0f);
            float dist = sqrtf((across * across) + (past * past));
            float cover = std::clamp(half - dist + 0.5f, 0.0f, 1.0f);
            if (cover <= 0.0f) {
                continue;
            }
            DWORD res = 0xff000000;
            for (int shift = 0; shift < 24; shift += 8) {
                float t = (float)((tint.nativeTrack >> shift) & 0xff);
                float c = (float)((tint.nativeThumb >> shift) & 0xff);
                res |= (DWORD)(t + (cover * (c - t)) + 0.5f) << shift;
            }
            pixels[(y * w) + x] = res;
        }
    }
}
#endif

// track, arrows and thumb of one look: hovered (on Windows 11 wide, with
// arrows) or not, over the track's own color, so whatever no part covers is
// track too
static void DrawLookParts(HTHEME theme, const ScrollbarTint& tint, HDC hdc, DWORD* pixels, int w, int h,
                          const ThemedBarLook& look, bool vert, bool hover) {
    int n = w * h;
    for (int i = 0; i < n; i++) {
        pixels[i] = tint.nativeTrack | 0xff000000;
    }
    int barState = hover ? SCRBS_HOVER : SCRBS_NORMAL;
    int thumbState = barState;
    if (look.pressed) {
        thumbState = SCRBS_PRESSED;
    } else if (hover && look.thumbHot) {
        thumbState = SCRBS_HOT;
    }
    int arrowStart = vert ? (hover ? ABS_UPHOVER : ABS_UPNORMAL) : (hover ? ABS_LEFTHOVER : ABS_LEFTNORMAL);
    int arrowEnd = vert ? (hover ? ABS_DOWNHOVER : ABS_DOWNNORMAL) : (hover ? ABS_RIGHTHOVER : ABS_RIGHTNORMAL);

    DrawThemePart(theme, hdc, vert ? SBP_UPPERTRACKVERT : SBP_UPPERTRACKHORZ, barState, look.track);
    DrawThemePart(theme, hdc, SBP_ARROWBTN, arrowStart, look.arrowStart);
    DrawThemePart(theme, hdc, SBP_ARROWBTN, arrowEnd, look.arrowEnd);
#if defined(SOLOKPDF_PDFIUM)
    if (!hover && !look.pressed) {
        GdiFlush();
        DrawRestingThumb(tint, pixels, w, h, look.thumb, vert);
        return;
    }
#endif
    DrawThemePart(theme, hdc, vert ? SBP_THUMBBTNVERT : SBP_THUMBBTNHORZ, thumbState, look.thumb);
}

// the drawn look in the theme's colors, opaque like a native bar
static void FinishLook(const ScrollbarTint& tint, DWORD* pixels, int n) {
    GdiFlush();
    if (tint.on) {
        RecolorLook(tint, pixels, n);
        return;
    }
    for (int i = 0; i < n; i++) {
        pixels[i] |= 0xff000000;
    }
}

// one look of the bar: hovered (on Windows 11 wide, with arrows) or not
static void DrawThemedLook(OverlayScrollbar* sb, HTHEME theme, const ScrollbarTint& tint, HDC hdc, DWORD* pixels, int w,
                           int h, bool hover) {
    bool overPage = !IsAlwaysThickMode(sb);
    ThemedBarLook look;
    look.track = GetTrackRect(sb);
    look.arrowStart = GetArrowTopRect(sb);
    look.arrowEnd = GetArrowBottomRect(sb);
    look.thumb = GetThumbRect(sb);
    look.thumbHot = sb->mouseOverThumb;
    look.pressed = sb->isDragging;
    DrawLookParts(theme, tint, hdc, pixels, w, h, look, IsVert(sb), hover);
    int barState = hover ? SCRBS_HOVER : SCRBS_NORMAL;
    if (sb->cornerDy > 0 && !overPage) {
        // the theme's corner background has a 1px frame a native corner doesn't
        // show: spread its inner color over the whole square
        Rect corner = CornerRect(sb);
        DrawThemePart(theme, hdc, SBP_SIZEBOXBKGND, barState, corner);
        GdiFlush();
        DWORD cornerBg = pixels[(corner.y + corner.dy / 2) * w + corner.x + corner.dx / 2];
        if (tint.on) {
            // a theme's bars get one background: the corner takes the track's
            cornerBg = tint.nativeTrack | 0xff000000;
        }
        for (int y = corner.y; y < corner.y + corner.dy; y++) {
            for (int x = corner.x; x < corner.x + corner.dx; x++) {
                pixels[y * w + x] = cornerBg;
            }
        }
        if (CornerHasGrip(sb)) {
            int align = sb->layout == OverlayScrollbar::Layout::RightToLeft ? SZB_LEFTALIGN : SZB_RIGHTALIGN;
            DrawThemePart(theme, hdc, SBP_SIZEBOX, align, corner);
        }
    }

    FinishLook(tint, pixels, w * h);
    if (overPage) {
        // hovered, the empty track still takes clicks (page up / down)
        LiftOffTrack(tint, pixels, w * h, hover ? 1 : 0);
    }
}

// 0..255 progress of a hover transition started at `start`, 255 when none is
// running (`ms` 0) or it is over
int EaseOutProgress(u64 start, int ms) {
    if (ms <= 0) {
        return 255;
    }
    u64 elapsed = GetTickCount64() - start;
    if (elapsed >= (u64)ms) {
        return 255;
    }
    // ease-out, like native bars: measured on Windows 11, leaving one is ~65%
    // faded a third of the way into the theme's 1275 ms
    double t = (double)elapsed / (double)ms;
    double rest = 1.0 - t;
    return (int)((1.0 - (rest * rest * rest)) * 255.0);
}

static int HoverAnimProgress(OverlayScrollbar* sb) {
    return EaseOutProgress(sb->hoverAnimStart, sb->hoverAnimMs);
}

// the theme's time for the cross-fade into (`hover`) or out of the hovered look
static int HoverTransitionMs(HTHEME theme, bool vert, bool hover) {
    int part = vert ? SBP_THUMBBTNVERT : SBP_THUMBBTNHORZ;
    int from = hover ? SCRBS_NORMAL : SCRBS_HOVER;
    int to = hover ? SCRBS_HOVER : SCRBS_NORMAL;
    DWORD ms = 0;
    if (FAILED(GetThemeTransitionDuration(theme, part, from, to, TMT_TRANSITIONDURATIONS, &ms))) {
        return 0;
    }
    return (int)ms;
}

// Native bars cross-fade between their looks over the theme's transition time.
// Start that when the mouse enters or leaves the bar.
static void StartHoverAnim(OverlayScrollbar* sb, bool hover) {
    sb->hoverAnimMs = 0;
    HTHEME theme = OpenScrollBarTheme(sb);
    if (theme) {
        sb->hoverAnimMs = HoverTransitionMs(theme, IsVert(sb), hover);
        CloseThemeData(theme);
    }
    sb->hoverAnimStart = GetTickCount64();
    if (sb->hoverAnimMs > 0) {
        SetTimer(sb->hwnd, OverlayScrollbar::kTimerHoverAnim, kHoverAnimFrameMs, nullptr);
    }
}

// mid-transition: blend in the look we are leaving (premultiplied, so all four
// channels blend alike); `t` 0..255 is how far `to` has come
static void CrossFade(DWORD* to, const DWORD* from, int n, int t) {
    for (int i = 0; i < n; i++) {
        DWORD res = 0;
        for (int shift = 0; shift < 32; shift += 8) {
            DWORD ca = (from[i] >> shift) & 0xff;
            DWORD cb = (to[i] >> shift) & 0xff;
            res |= ((ca * (255 - t) + cb * t) / 255) << shift;
        }
        to[i] = res;
    }
}

// Draw the bar with the theme native scrollbars use, so it looks the same (on
// Windows 11 a thin line that widens and shows its arrows while the mouse is
// over it); a smart bar has no background, only the thumb and arrows over the
// page. Returns false without a theme; the caller then draws its own.
static bool PaintThemedScrollbar(OverlayScrollbar* sb, HDC hdc, DWORD* pixels, int w, int h) {
    HTHEME theme = OpenScrollBarTheme(sb);
    if (!theme) {
        return false;
    }
    bool hover = sb->mouseOverBand || sb->isDragging;
    Color surface = kColorUnset;
    sb->onGetSurface.Call(&surface);
    ScrollbarTint tint = GetScrollbarTint(IsVert(sb), theme, hdc, IsVert(sb) ? w : h, surface);
    DrawThemedLook(sb, theme, tint, hdc, pixels, w, h, hover);

    // mid-transition: blend in the look we are leaving (premultiplied, so all
    // four channels blend alike)
    int t = HoverAnimProgress(sb);
    DWORD* from = nullptr;
    HBITMAP bmpFrom = nullptr;
    HDC hdcFrom = t < 255 ? CreateDibDC(hdc, w, h, &from, &bmpFrom) : nullptr;
    if (hdcFrom) {
        DrawThemedLook(sb, theme, tint, hdcFrom, from, w, h, !hover);
        CrossFade(pixels, from, w * h, t);
        FreeDibDC(hdcFrom, bmpFrom);
    }
    CloseThemeData(theme);
    return true;
}

// the theme the canvas's bars use, for a bar without a window of its own
static HTHEME OpenBarTheme() {
    bool dark = DarkModeScrollBarsAreDark();
    return OpenThemeData(nullptr, dark ? L"DarkMode_Explorer::ScrollBar" : L"ScrollBar");
}

int ThemedBarHoverMs(bool hover) {
    HTHEME theme = OpenBarTheme();
    if (!theme) {
        return 0;
    }
    int ms = HoverTransitionMs(theme, true, hover);
    CloseThemeData(theme);
    return ms;
}

// An opaque vertical bar in the look of an always-shown overlay bar, for a list
// that lays out its own (the thumbnails) on `surface`. `progress` (0..255)
// cross-fades from the other look. Null without a theme; the caller then draws its own.
Pixmap* PaintThemedBar(Size size, const ThemedBarLook& look, int progress, Color surface) {
    int w = size.dx;
    int h = size.dy;
    if (w <= 0 || h <= 0) {
        return nullptr;
    }
    HTHEME theme = OpenBarTheme();
    if (!theme) {
        return nullptr;
    }
    Pixmap* px = AllocPixmapDIB(w, h);
    HDC hdc = px ? CreateCompatibleDC(nullptr) : nullptr;
    if (!hdc) {
        FreePixmap(px);
        CloseThemeData(theme);
        return nullptr;
    }
    HGDIOBJ prev = SelectObject(hdc, px->hbmp);
    DWORD* pixels = (DWORD*)px->data;
    ScrollbarTint tint = GetScrollbarTint(true, theme, hdc, w, surface);
    DrawLookParts(theme, tint, hdc, pixels, w, h, look, true, look.hover);
    FinishLook(tint, pixels, w * h);

    DWORD* from = nullptr;
    HBITMAP bmpFrom = nullptr;
    HDC hdcFrom = progress < 255 ? CreateDibDC(hdc, w, h, &from, &bmpFrom) : nullptr;
    if (hdcFrom) {
        DrawLookParts(theme, tint, hdcFrom, from, w, h, look, true, !look.hover);
        FinishLook(tint, from, w * h);
        CrossFade(pixels, from, w * h, progress);
        FreeDibDC(hdcFrom, bmpFrom);
    }
    SelectObject(hdc, prev);
    DeleteDC(hdc);
    CloseThemeData(theme);
    return px;
}

// Our own look: a thin bar, thick with arrows while the mouse is over it
static void PaintCustomScrollbar(OverlayScrollbar* sb, HDC hdcMem, void* bits, int w, int h) {
    bool thick = IsThick(sb);
    u8 alpha = kAlphaThin;
    if (thick) {
        // non-default themes define exact colors, so draw thick scrollbar fully opaque
        alpha = IsCurrentThemeDefault() ? kAlphaThick : 255;
    }

    auto fillRect = [&](Rect r, Color color) {
        DWORD pixel = PremultiplyPixel(color, alpha);
        DWORD* pixels = (DWORD*)bits;
        int x0 = std::max(r.x, 0);
        int y0 = std::max(r.y, 0);
        int x1 = std::min(r.x + r.dx, w);
        int y1 = std::min(r.y + r.dy, h);
        for (int y = y0; y < y1; y++) {
            for (int x = x0; x < x1; x++) {
                pixels[(y * w) + x] = pixel;
            }
        }
    };

    if (IsThick(sb)) {
        fillRect(Rect(0, 0, w, h), ThemeTrackColor());
    }

    Rect thumbRc = GetThumbRect(sb);
    Color thumbCol = sb->mouseOverThumb ? ThemeThumbHoverColor() : ThemeThumbColor();

    if (!IsThick(sb)) {
        int thinW = ScaledWidth(sb, false);
        if (IsVert(sb)) {
            thumbRc.x = (w - thinW) / 2;
            thumbRc.dx = thinW;
        } else {
            thumbRc.y = (h - thinW) / 2;
            thumbRc.dy = thinW;
        }
    }
    fillRect(thumbRc, thumbCol);

    if (IsThick(sb)) {
        Gdiplus::Graphics gfx(hdcMem);
        gfx.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);

        Color arrowCol = ThemeThumbHoverColor();
        u8 ar = (u8)MulDiv(GetRValue(arrowCol), alpha, 255);
        u8 ag = (u8)MulDiv(GetGValue(arrowCol), alpha, 255);
        u8 ab = (u8)MulDiv(GetBValue(arrowCol), alpha, 255);
        Gdiplus::Color gdipArrowCol(alpha, ar, ag, ab);

        Rect arrowTop = GetArrowTopRect(sb);
        Rect arrowBot = GetArrowBottomRect(sb);

        if (gThickArrows) {
            // filled triangles (like Windows Terminal)
            Gdiplus::SolidBrush br(gdipArrowCol);
            if (IsVert(sb)) {
                float sz = (float)arrowTop.dx / 3.0f;
                // up triangle
                float cx = (float)(arrowTop.x + (arrowTop.dx / 2));
                float cy = (float)(arrowTop.y + (arrowTop.dy / 2));
                Gdiplus::PointF upPts[3] = {
                    {cx, cy - (sz * 0.7f)},
                    {cx - sz, cy + (sz * 0.7f)},
                    {cx + sz, cy + (sz * 0.7f)},
                };
                gfx.FillPolygon(&br, upPts, 3);
                // down triangle
                cx = (float)(arrowBot.x + (arrowBot.dx / 2));
                cy = (float)(arrowBot.y + (arrowBot.dy / 2));
                Gdiplus::PointF downPts[3] = {
                    {cx - sz, cy - (sz * 0.7f)},
                    {cx + sz, cy - (sz * 0.7f)},
                    {cx, cy + (sz * 0.7f)},
                };
                gfx.FillPolygon(&br, downPts, 3);
            } else {
                float sz = (float)arrowTop.dy / 3.0f;
                // left triangle
                float cx = (float)(arrowTop.x + (arrowTop.dx / 2));
                float cy = (float)(arrowTop.y + (arrowTop.dy / 2));
                Gdiplus::PointF leftPts[3] = {
                    {cx - (sz * 0.7f), cy},
                    {cx + (sz * 0.7f), cy - sz},
                    {cx + (sz * 0.7f), cy + sz},
                };
                gfx.FillPolygon(&br, leftPts, 3);
                // right triangle
                cx = (float)(arrowBot.x + (arrowBot.dx / 2));
                cy = (float)(arrowBot.y + (arrowBot.dy / 2));
                Gdiplus::PointF rightPts[3] = {
                    {cx - (sz * 0.7f), cy - sz},
                    {cx - (sz * 0.7f), cy + sz},
                    {cx + (sz * 0.7f), cy},
                };
                gfx.FillPolygon(&br, rightPts, 3);
            }
        } else {
            // chevron lines
            Gdiplus::Pen pen(gdipArrowCol, 1.5f);
            pen.SetStartCap(Gdiplus::LineCapRound);
            pen.SetEndCap(Gdiplus::LineCapRound);
            pen.SetLineJoin(Gdiplus::LineJoinRound);
            int inset = IsVert(sb) ? arrowTop.dx / 5 : arrowTop.dy / 5;

            if (IsVert(sb)) {
                int sz = arrowTop.dx / 5;
                float cx = (float)(arrowTop.x + (arrowTop.dx / 2));
                float cy = (float)(arrowTop.y + (arrowTop.dy / 2)) + ((float)inset / 2);
                Gdiplus::PointF upPts[3] = {
                    {cx - (float)sz, cy + ((float)sz / 2.0f)},
                    {cx, cy - ((float)sz / 2.0f)},
                    {cx + (float)sz, cy + ((float)sz / 2.0f)},
                };
                gfx.DrawLines(&pen, upPts, 3);

                cx = (float)(arrowBot.x + (arrowBot.dx / 2));
                cy = (float)(arrowBot.y + (arrowBot.dy / 2)) - ((float)inset / 2);
                Gdiplus::PointF downPts[3] = {
                    {cx - (float)sz, cy - ((float)sz / 2.0f)},
                    {cx, cy + ((float)sz / 2.0f)},
                    {cx + (float)sz, cy - ((float)sz / 2.0f)},
                };
                gfx.DrawLines(&pen, downPts, 3);
            } else {
                int sz = arrowTop.dy / 5;
                float cx = (float)(arrowTop.x + (arrowTop.dx / 2)) + ((float)inset / 2);
                float cy = (float)(arrowTop.y + (arrowTop.dy / 2));
                Gdiplus::PointF leftPts[3] = {
                    {cx + ((float)sz / 2.0f), cy - (float)sz},
                    {cx - ((float)sz / 2.0f), cy},
                    {cx + ((float)sz / 2.0f), cy + (float)sz},
                };
                gfx.DrawLines(&pen, leftPts, 3);

                cx = (float)(arrowBot.x + (arrowBot.dx / 2)) - ((float)inset / 2);
                cy = (float)(arrowBot.y + (arrowBot.dy / 2));
                Gdiplus::PointF rightPts[3] = {
                    {cx - ((float)sz / 2.0f), cy - (float)sz},
                    {cx + ((float)sz / 2.0f), cy},
                    {cx - ((float)sz / 2.0f), cy + (float)sz},
                };
                gfx.DrawLines(&pen, rightPts, 3);
            }
        }
    }
}

// Update the layered window with the current appearance
static void PaintScrollbar(OverlayScrollbar* sb) {
    // an auto-hidden bar keeps its window, made transparent: painting it would
    // bring it back with no timer left to hide it. A hidden owner still gets the
    // bar painted, to be current when it shows again
    if (!BarWindowShown(sb) || !IsVisible(sb)) {
        return;
    }

    Rect wrc = HwndWindowRect(sb->hwnd);
    int w = wrc.dx;
    int h = wrc.dy;
    if (w <= 0 || h <= 0) {
        return;
    }

    HDC hdcScreen = GetDC(nullptr);
    HDC hdcMem = CreateCompatibleDC(hdcScreen);
    if (!hdcMem) {
        ReleaseDC(nullptr, hdcScreen);
        return;
    }

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    HBITMAP hbmp = CreateDIBSection(hdcMem, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!hbmp || !bits) {
        if (hbmp) {
            DeleteObject(hbmp);
        }
        DeleteDC(hdcMem);
        ReleaseDC(nullptr, hdcScreen);
        return;
    }
    HBITMAP hbmpOld = (HBITMAP)SelectObject(hdcMem, hbmp);

    memset(bits, 0, (size_t)w * h * 4);

    bool themedDone = sb->themed && PaintThemedScrollbar(sb, hdcMem, (DWORD*)bits, w, h);
    if (!themedDone) {
        PaintCustomScrollbar(sb, hdcMem, bits, w, h);
    }

    POINT ptSrc = {0, 0};
    SIZE szWnd = {w, h};
    BLENDFUNCTION blend{};
    blend.BlendOp = AC_SRC_OVER;
    blend.SourceConstantAlpha = 255;
    blend.AlphaFormat = AC_SRC_ALPHA;
    // no destination: SetWindowPos places the bar, in its owner's coordinates
    UpdateLayeredWindow(sb->hwnd, hdcScreen, nullptr, &szWnd, hdcMem, &ptSrc, 0, &blend, ULW_ALPHA);

    SelectObject(hdcMem, hbmpOld);
    DeleteObject(hbmp);
    DeleteDC(hdcMem);
    ReleaseDC(nullptr, hdcScreen);
}

// Make the layered window fully transparent without hiding it.
// ShowWindow(SW_HIDE) can steal activation from other windows (e.g. command palette).
static void MakeLayeredWindowTransparent(HWND hwnd) {
    BLENDFUNCTION blend{};
    blend.BlendOp = AC_SRC_OVER;
    blend.SourceConstantAlpha = 0;
    blend.AlphaFormat = AC_SRC_ALPHA;
    UpdateLayeredWindow(hwnd, nullptr, nullptr, nullptr, nullptr, nullptr, 0, &blend, ULW_ALPHA);
}

// One frame of the auto-hide fade: only the window's overall opacity changes,
// the bar drawn last stays. Ease-out, like the hover fade.
static void FadeOutStep(OverlayScrollbar* sb) {
    u64 elapsed = GetTickCount64() - sb->fadeOutStart;
    if (IsVisible(sb) || elapsed >= (u64)kAutoHideFadeMs) {
        KillTimer(sb->hwnd, OverlayScrollbar::kTimerFadeOut);
        if (!IsVisible(sb)) {
            MakeLayeredWindowTransparent(sb->hwnd);
        }
        return;
    }
    double rest = 1.0 - ((double)elapsed / (double)kAutoHideFadeMs);
    BLENDFUNCTION blend{};
    blend.BlendOp = AC_SRC_OVER;
    blend.SourceConstantAlpha = (BYTE)(rest * rest * rest * 255.0);
    blend.AlphaFormat = AC_SRC_ALPHA;
    UpdateLayeredWindow(sb->hwnd, nullptr, nullptr, nullptr, nullptr, nullptr, 0, &blend, ULW_ALPHA);
}

void SetState(OverlayScrollbar* sb, State newState) {
    if (sb->state == newState) {
        return;
    }
    // the owner was destroyed, taking the bar's window with it
    if (!sb->hwnd) {
        sb->state = newState;
        return;
    }
    bool wasVisible = IsVisible(sb);
    bool wasActive = IsActive(sb);
    sb->state = newState;
    bool nowVisible = IsVisible(sb);

    OverlayScrollbarUpdatePos(sb);
    if (nowVisible) {
        // needed again mid-fade: PaintScrollbar() restores full opacity
        KillTimer(sb->hwnd, OverlayScrollbar::kTimerFadeOut);
        if (!wasVisible) {
            ShowScrollbarHwnd(sb);
        }
        PaintScrollbar(sb);
    } else {
        sb->mouseOverThumb = false;
        if (wasVisible && newState == State::SmartInvisible) {
            // auto-hide fades out; the bar is already hidden as far as the
            // rest of the code is concerned (clicks pass through it)
            sb->fadeOutStart = GetTickCount64();
            SetTimer(sb->hwnd, OverlayScrollbar::kTimerFadeOut, kHoverAnimFrameMs, nullptr);
        } else if (newState == State::Hidden) {
            // not needed: no window is left over the owner (a child's hiding
            // doesn't reorder or activate other windows, as a popup's did)
            KillTimer(sb->hwnd, OverlayScrollbar::kTimerFadeOut);
            SetWindowPos(sb->hwnd, nullptr, 0, 0, 0, 0,
                         SWP_HIDEWINDOW | SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER);
        } else {
            KillTimer(sb->hwnd, OverlayScrollbar::kTimerFadeOut);
            MakeLayeredWindowTransparent(sb->hwnd);
        }
    }

    KillTimer(sb->hwnd, OverlayScrollbar::kTimerAutoHide);
    if (newState == State::SmartThin) {
        SetTimer(sb->hwnd, OverlayScrollbar::kTimerAutoHide, sb->showAfterScrollMs, nullptr);
    }

    // themed bars share the corner square, which depends on both being needed
    if (sb->themed && wasActive != IsActive(sb)) {
        for (auto* other : gAllScrollbars) {
            if (SharesCorner(sb, other)) {
                OverlayScrollbarUpdatePos(other);
                PaintScrollbar(other);
            }
        }
    }
}

// Restart the thin-bar auto-hide countdown (showAfterScrollMs). SetState only
// arms the timer on a state transition, so continuous scroll while already
// SmartThin would otherwise let the earlier mouse-stop / first-reveal timer
// fire and hide the bar mid-scroll.
void RestartSmartThinAutoHide(OverlayScrollbar* sb) {
    if (!sb->hwnd || sb->state != State::SmartThin) {
        return;
    }
    KillTimer(sb->hwnd, OverlayScrollbar::kTimerAutoHide);
    SetTimer(sb->hwnd, OverlayScrollbar::kTimerAutoHide, sb->showAfterScrollMs, nullptr);
}

// ---- Global mouse tracking ----

static void CALLBACK MouseTrackTimerProc(HWND /*hwnd*/, UINT /*msg*/, UINT_PTR /*idEvent*/, DWORD /*time*/) {
    // e.g. splitter drag uses SetCapture(); don't react to cursor proximity then
    if (GetCapture()) {
        return;
    }

    Point pt = GetCursorPosition();

    bool mouseMoved = (pt.x != gLastMousePos.x || pt.y != gLastMousePos.y);
    gLastMousePos = pt;

    HWND hwndForeground = HwndGetForeground();

    for (auto* sb : gAllScrollbars) {
        if (!sb->hwnd || !sb->hwndOwner) {
            continue;
        }

        if (!IsActive(sb)) {
            continue;
        }

        // Check if mouse is over the owner window's client area, and not over a
        // different top-level window covering it (edit annotations, etc.)
        bool overOwner = MouseOverOwnerSurface(sb, pt);

        // Is the mouse over the band the thick scrollbar occupies? Being merely
        // near it isn't enough: the thick bar used to pop out while the mouse
        // was still over the page, which is distracting while reading
        Rect sbRect = GetScrollbarScreenRect(sb);
        bool overScrollbar = sbRect.Contains(pt) && overOwner;

        // the native theme draws the whole bar differently while hovered, also
        // in an inactive window
        if (sb->themed && !sb->isDragging && sb->mouseOverBand != overScrollbar) {
            sb->mouseOverBand = overScrollbar;
            StartHoverAnim(sb, overScrollbar);
            PaintScrollbar(sb);
        }

        // Only process scrollbars whose owner is in the active window hierarchy
        bool ownerActive = IsOrIsParentOf(hwndForeground, sb->hwndOwner);
        if (!ownerActive) {
            // If we were showing, hide
            if (IsVisible(sb)) {
                if (!sb->isDragging) {
                    HideScrollbarWindow(sb);
                }
            }
            continue;
        }

        if (sb->isDragging) {
            // Don't change state while dragging
            continue;
        }

        if (gOverlayScrollbarSuppressThick) {
            continue;
        }

        if (overScrollbar) {
            // Mouse is over the scrollbar area - show thick
            if (!IsThick(sb)) {
                ShowScrollbarWindow(sb, true);
            }
            // Update thumb hover state
            Point clientPt = HwndScreenToClient(sb->hwnd, pt);
            Rect thumbRc = GetThumbRect(sb);
            bool wasOver = sb->mouseOverThumb;
            sb->mouseOverThumb = thumbRc.Contains(clientPt);
            if (wasOver != sb->mouseOverThumb) {
                PaintScrollbar(sb);
            }
        } else if (overOwner && mouseMoved) {
            // Mouse is over owner and moving, but not over the scrollbar - show thin
            // IsThick() means transitioning from thick to thin
            if (IsThick(sb) || sb->state != State::SmartThin) {
                ShowScrollbarWindow(sb, false);
            }
            // Reset the auto-hide timer since mouse is moving
            KillTimer(sb->hwnd, OverlayScrollbar::kTimerAutoHide);
            SetTimer(sb->hwnd, OverlayScrollbar::kTimerAutoHide, sb->hideAfterMouseStopMs, nullptr);
        } else if (IsThick(sb) && !overOwner) {
            // Mouse left the owner area while thick - transition to hidden
            HideScrollbarWindow(sb);
        }
        // If mouse is over owner but not moving, the existing auto-hide timer handles it
    }
}

static void StartMouseTracking() {
    if (gMouseTrackTimer) {
        return;
    }
    gLastMousePos = {-1, -1};
    gMouseTrackTimer = SetTimer(nullptr, kMouseTrackTimerID, kMouseTrackIntervalMs, MouseTrackTimerProc);
}

static void StopMouseTracking() {
    if (gMouseTrackTimer) {
        KillTimer(nullptr, gMouseTrackTimer);
        gMouseTrackTimer = 0;
    }
}

// ---- WndProc for scrollbar window (handles clicks, drag, wheel) ----

// the left button is up or the capture is gone: stop auto-repeat, finish a drag
static void EndScrollbarPress(OverlayScrollbar* sb) {
    if (sb->repeatScrollCode != 0) {
        sb->repeatScrollCode = 0;
        KillTimer(sb->hwnd, OverlayScrollbar::kTimerRepeatScroll);
    }
    if (sb->isDragging) {
        sb->isDragging = false;
        sb->nPos = sb->nTrackPos;
        PaintScrollbar(sb);
        SendScrollMsg(sb, ScrollMsgForType(sb), MAKEWPARAM(SB_THUMBPOSITION, sb->nPos));
    }
}

static LRESULT CALLBACK WndProcOverlayScrollbar(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    OverlayScrollbar* sb = (OverlayScrollbar*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (!sb) {
        return DefWindowProcW(hwnd, msg, wp, lp);
    }

    switch (msg) {
        case WM_TIMER:
            if (wp == OverlayScrollbar::kTimerAutoHide) {
                if (!sb->isDragging) {
                    HideScrollbarWindow(sb);
                }
                return 0;
            }
            if (wp == OverlayScrollbar::kTimerFadeOut) {
                FadeOutStep(sb);
                return 0;
            }
            if (wp == OverlayScrollbar::kTimerHoverAnim) {
                if (HoverAnimProgress(sb) >= 255) {
                    KillTimer(hwnd, OverlayScrollbar::kTimerHoverAnim);
                    sb->hoverAnimMs = 0;
                }
                PaintScrollbar(sb);
                return 0;
            }
            if (wp == OverlayScrollbar::kTimerRepeatScroll) {
                if (sb->repeatScrollCode == 0) {
                    KillTimer(hwnd, OverlayScrollbar::kTimerRepeatScroll);
                    return 0;
                }
                SendScrollMsg(sb, ScrollMsgForType(sb), MAKEWPARAM(sb->repeatScrollCode, 0));
                if (sb->repeatIsInitial) {
                    // switch from initial delay to repeat rate
                    sb->repeatIsInitial = false;
                    UINT repeatMs = 0;
                    SystemParametersInfoW(SPI_GETKEYBOARDSPEED, 0, &repeatMs, 0);
                    // SPI_GETKEYBOARDSPEED returns 0-31, map to ~33-500ms (same as OS key repeat)
                    repeatMs = 400 - (repeatMs * 12);
                    SetTimer(hwnd, OverlayScrollbar::kTimerRepeatScroll, repeatMs, nullptr);
                }
                return 0;
            }
            break;

        case WM_MOUSEMOVE: {
            int mx = GET_X_LPARAM(lp);
            int my = GET_Y_LPARAM(lp);

            if (sb->isDragging) {
                int ptInTrack = IsVert(sb) ? my : mx;
                Rect track = GetTrackRect(sb);
                int range = sb->nMax - sb->nMin + 1;
                int trackLen = IsVert(sb) ? track.dy : track.dx;
                int thumbLen = ThumbLen(sb, trackLen);
                int scrollableTrack = trackLen - thumbLen;
                int scrollableRange = range - (int)sb->nPage;

                int dragDelta = ptInTrack - sb->dragStartY;
                if (!IsVert(sb) && sb->layout == OverlayScrollbar::Layout::RightToLeft) {
                    dragDelta = -dragDelta;
                }
                int newPos = sb->dragStartPos;
                if (scrollableTrack > 0 && scrollableRange > 0) {
                    newPos = sb->dragStartPos + MulDiv(dragDelta, scrollableRange, scrollableTrack);
                }
                newPos = setMinMax(newPos, sb->nMin, sb->nMax - (int)sb->nPage + 1);
                sb->nTrackPos = newPos;
                PaintScrollbar(sb);
                SendScrollMsg(sb, ScrollMsgForType(sb), MAKEWPARAM(SB_THUMBTRACK, newPos));
                return 0;
            }

            // Thumb hover is handled by the global tracker, but also handle here
            // for responsiveness when already thick
            if (IsThick(sb)) {
                Rect thumbRc = GetThumbRect(sb);
                bool wasOver = sb->mouseOverThumb;
                sb->mouseOverThumb = thumbRc.Contains(Point(mx, my));
                if (wasOver != sb->mouseOverThumb) {
                    PaintScrollbar(sb);
                }
            }
            return 0;
        }

        case WM_LBUTTONDOWN: {
            int mx = GET_X_LPARAM(lp);
            int my = GET_Y_LPARAM(lp);
            if (OverCornerGrip(sb, Point(mx, my))) {
                // the size grip resizes the frame, as a native one does
                HWND root = GetAncestor(sb->hwndOwner, GA_ROOT);
                int edge = sb->layout == OverlayScrollbar::Layout::RightToLeft ? WMSZ_BOTTOMLEFT : WMSZ_BOTTOMRIGHT;
                PostMessageW(root, WM_SYSCOMMAND, SC_SIZE | edge, 0);
                return 0;
            }
            SetCapture(hwnd);

            if (IsThick(sb)) {
                Rect arrowTop = GetArrowTopRect(sb);
                Rect arrowBot = GetArrowBottomRect(sb);
                Point pt(mx, my);

                if (arrowTop.Contains(pt)) {
                    // SB_LINEUP == SB_LINELEFT, but spell out which axis we mean
                    UINT code = IsVert(sb) ? SB_LINEUP : SB_LINELEFT; // NOLINT(bugprone-branch-clone)
                    SendScrollMsg(sb, ScrollMsgForType(sb), MAKEWPARAM(code, 0));
                    sb->repeatScrollCode = code;
                    sb->repeatIsInitial = true;
                    UINT delayMs = 0;
                    SystemParametersInfoW(SPI_GETKEYBOARDDELAY, 0, &delayMs, 0);
                    delayMs = 250 + (delayMs * 250); // 0-3 maps to 250-1000ms
                    SetTimer(hwnd, OverlayScrollbar::kTimerRepeatScroll, delayMs, nullptr);
                    return 0;
                }
                if (arrowBot.Contains(pt)) {
                    // SB_LINEDOWN == SB_LINERIGHT, but spell out which axis we mean
                    UINT code = IsVert(sb) ? SB_LINEDOWN : SB_LINERIGHT; // NOLINT(bugprone-branch-clone)
                    SendScrollMsg(sb, ScrollMsgForType(sb), MAKEWPARAM(code, 0));
                    sb->repeatScrollCode = code;
                    sb->repeatIsInitial = true;
                    UINT delayMs = 0;
                    SystemParametersInfoW(SPI_GETKEYBOARDDELAY, 0, &delayMs, 0);
                    delayMs = 250 + (delayMs * 250);
                    SetTimer(hwnd, OverlayScrollbar::kTimerRepeatScroll, delayMs, nullptr);
                    return 0;
                }
            }

            // Shift+click: jump thumb center to click position
            if (GetKeyState(VK_SHIFT) & 0x8000) {
                int newPos = PosForThumbCenteredAt(sb, IsVert(sb) ? my : mx);
                sb->nTrackPos = newPos;
                PaintScrollbar(sb);
                SendScrollMsg(sb, ScrollMsgForType(sb), MAKEWPARAM(SB_THUMBTRACK, newPos));
                ReleaseCapture();
                return 0;
            }

            Rect thumbRc = GetThumbRect(sb);
            Point pt(mx, my);
            if (thumbRc.Contains(pt)) {
                sb->isDragging = true;
                sb->dragStartY = IsVert(sb) ? my : mx;
                sb->dragStartPos = sb->nPos;
                sb->nTrackPos = sb->nPos;
                return 0;
            }

            Rect track = GetTrackRect(sb);
            if (track.Contains(pt)) {
                int clickPos = IsVert(sb) ? my : mx;
                int thumbMid = IsVert(sb) ? (thumbRc.y + (thumbRc.dy / 2)) : (thumbRc.x + (thumbRc.dx / 2));
                UINT code;
                if (clickPos < thumbMid) {
                    // SB_PAGEUP == SB_PAGELEFT (same for DOWN/RIGHT); spell out the axis
                    code = IsVert(sb) ? SB_PAGEUP : SB_PAGELEFT; // NOLINT(bugprone-branch-clone)
                } else {
                    code = IsVert(sb) ? SB_PAGEDOWN : SB_PAGERIGHT; // NOLINT(bugprone-branch-clone)
                }
                SendScrollMsg(sb, ScrollMsgForType(sb), MAKEWPARAM(code, 0));
                sb->repeatScrollCode = code;
                sb->repeatIsInitial = true;
                UINT delayMs = 0;
                SystemParametersInfoW(SPI_GETKEYBOARDDELAY, 0, &delayMs, 0);
                delayMs = 250 + (delayMs * 250);
                SetTimer(hwnd, OverlayScrollbar::kTimerRepeatScroll, delayMs, nullptr);
                return 0;
            }
            ReleaseCapture();
            return 0;
        }

        case WM_LBUTTONUP:
            EndScrollbarPress(sb);
            ReleaseCapture();
            return 0;

        // capture taken away (Alt+Tab, a dialog) while an arrow or the thumb is
        // held: no button-up will come, so end the auto-repeat and the drag now
        case WM_CAPTURECHANGED:
            EndScrollbarPress(sb);
            return 0;

        case WM_MOUSEWHEEL:
        case WM_MOUSEHWHEEL:
            SendMessageW(sb->hwndOwner, msg, wp, lp);
            return 0;

        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;

        // a child's default passes these to the owner, which has its own cursor
        // and context menu for the page
        case WM_SETCURSOR: {
            Point pt = HwndScreenToClient(hwnd, GetCursorPosition());
            bool grip = OverCornerGrip(sb, pt);
            auto* cursor = sb->layout == OverlayScrollbar::Layout::RightToLeft ? IDC_SIZENESW : IDC_SIZENWSE;
            SetCursor(GetCachedCursor(grip ? cursor : IDC_ARROW));
            return TRUE;
        }

        case WM_CONTEXTMENU:
            return 0;

        // the bar mirrors itself (`layout`); an RTL frame sets WS_EX_LAYOUTRTL on
        // all its children, which would flip its mouse coordinates
        case WM_STYLECHANGING:
            if (wp == (WPARAM)GWL_EXSTYLE) {
                ((STYLESTRUCT*)lp)->styleNew &= ~WS_EX_LAYOUTRTL;
            }
            break;

        // the owner's destruction took the bar's window
        case WM_NCDESTROY:
            sb->hwnd = nullptr;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            break;

        case WM_NCHITTEST: {
            // hidden: clicks go to the owner
            if (!IsVisible(sb)) {
                return HTTRANSPARENT;
            }
            // pass through rightmost 2px of vertical scrollbar for frame resize
            if (IsVert(sb)) {
                int x = GET_X_LPARAM(lp);
                Rect rc = HwndWindowRect(hwnd);
                if ((rc.x + rc.dx - x) <= 2) {
                    return HTTRANSPARENT;
                }
            }
            LRESULT def = DefWindowProcW(hwnd, msg, wp, lp);
            if (def == HTNOWHERE) {
                return HTCLIENT;
            }
            return def;
        }
    }

    return DefWindowProcW(hwnd, msg, wp, lp);
}

// Runs before the owner's own handling, which may destroy the bar
static LRESULT CALLBACK OwnerSubclassProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR data) {
    auto* sb = (OverlayScrollbar*)data;
    if (msg == WM_SIZE || (msg == WM_STYLECHANGED && wp == (WPARAM)GWL_EXSTYLE)) {
        OverlayScrollbarUpdatePos(sb);
    }
    if (msg == WM_NCDESTROY) {
        RemoveWindowSubclass(hwnd, OwnerSubclassProc, id);
        sb->ownerSubclassId = 0;
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
}

static void RegisterScrollbarClass() {
    if (gScrollbarClassRegistered) {
        return;
    }
    WNDCLASSEXW wcex{};
    wcex.cbSize = sizeof(wcex);
    wcex.style = CS_HREDRAW | CS_VREDRAW;
    wcex.lpfnWndProc = WndProcOverlayScrollbar;
    wcex.hInstance = GetModuleHandleW(nullptr);
    wcex.hCursor = GetCachedCursor(IDC_ARROW);
    wcex.lpszClassName = kOverlayScrollbarClass;
    RegisterClassExW(&wcex);
    gScrollbarClassRegistered = true;
}

OverlayScrollbar* OverlayScrollbarCreate(HWND hwndOwner, OverlayScrollbar::Type type, OverlayScrollbar::Mode mode) {
    RegisterScrollbarClass();

    auto* sb = new OverlayScrollbar();
    sb->hwndOwner = hwndOwner;
    sb->type = type;
    sb->mode = mode;
    sb->thinWidth = DpiScale(4);
    sb->thickWidth = DpiScale(16);
    int sysWidth = DpiGetSystemMetrics(IsVert(sb) ? SM_CXVSCROLL : SM_CYHSCROLL);
    if (sysWidth > 0) {
        sb->thickWidth = sysWidth;
    }
    // with visual styles, look like a native scrollbar: its width in every state
    sb->themed = IsAppThemed() && sysWidth > 0;
    if (sb->themed) {
        sb->thinWidth = sysWidth;
    }
    // A child of the window it scrolls (a layered child needs Windows 8), so it
    // shows, hides, moves and clips with it and its parents by construction
    DWORD exStyle = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOPARENTNOTIFY;
    DWORD style = WS_CHILD | WS_CLIPSIBLINGS;
    sb->hwnd = CreateWindowExW(exStyle, kOverlayScrollbarClass, nullptr, style, 0, 0, 1, 1, hwndOwner, nullptr,
                               GetModuleHandleW(nullptr), nullptr);
    SetWindowLongPtrW(sb->hwnd, GWLP_USERDATA, (LONG_PTR)sb);
    WatchWindowTheme(sb->hwnd, MkFunc0(OverlayScrollbarRepaint, sb));
    // what it can't follow: the owner's size and layout direction place its edge
    sb->ownerSubclassId = NextSubclassId();
    SetWindowSubclass(hwndOwner, OwnerSubclassProc, sb->ownerSubclassId, (DWORD_PTR)sb);

    // Register for global mouse tracking
    VecAppend(gAllScrollbars, sb);
    StartMouseTracking();

    return sb;
}

void OverlayScrollbarDestroy(OverlayScrollbar* sb) {
    if (!sb) {
        return;
    }

    // Unregister from global mouse tracking
    VecRemove(gAllScrollbars, sb);
    if (len(gAllScrollbars) == 0) {
        StopMouseTracking();
    }

    if (sb->ownerSubclassId) {
        RemoveWindowSubclass(sb->hwndOwner, OwnerSubclassProc, sb->ownerSubclassId);
    }
    if (sb->hwnd) {
        KillTimer(sb->hwnd, OverlayScrollbar::kTimerAutoHide);
        DestroyWindow(sb->hwnd);
    }
    delete sb;
}

// Same API as SetScrollInfo / GetScrollInfo
void OverlayScrollbarSetInfo(OverlayScrollbar* sb, const SCROLLINFO* si, bool redraw) {
    if (!sb) {
        return;
    }
    bool changed = false;
    if (si->fMask & SIF_RANGE) {
        if (sb->nMin != si->nMin || sb->nMax != si->nMax) {
            changed = true;
        }
        sb->nMin = si->nMin;
        sb->nMax = si->nMax;
    }
    if (si->fMask & SIF_PAGE) {
        if (sb->nPage != si->nPage) {
            changed = true;
        }
        sb->nPage = si->nPage;
    }
    if (si->fMask & SIF_POS) {
        if (sb->nPos != si->nPos) {
            changed = true;
        }
        sb->nPos = si->nPos;
    }

    if (redraw && changed) {
        // Scroll moved: re-reveal the thin smart bar if auto-hidden, repaint the
        // thumb, and keep the auto-hide timer alive while scrolling continues
        // (wheel / keyboard / smooth-scroll ticks — not only mouse motion).
        if (IsVisible(sb)) {
            PaintScrollbar(sb);
            if (sb->state == State::SmartThin) {
                RestartSmartThinAutoHide(sb);
            }
        } else {
            ShowScrollbarWindow(sb, false);
        }
    }
}

void OverlayScrollbarGetInfo(OverlayScrollbar* sb, SCROLLINFO* si) {
    if (!sb) {
        return;
    }
    if (si->fMask & SIF_RANGE) {
        si->nMin = sb->nMin;
        si->nMax = sb->nMax;
    }
    if (si->fMask & SIF_PAGE) {
        si->nPage = sb->nPage;
    }
    if (si->fMask & SIF_POS) {
        si->nPos = sb->nPos;
    }
    if (si->fMask & SIF_TRACKPOS) {
        si->nTrackPos = sb->nTrackPos;
    }
}

// Place the bar along its owner's edge, in the owner's client coordinates.
// Runs on the owner's resize; its moves need nothing
void OverlayScrollbarUpdatePos(OverlayScrollbar* sb) {
    if (!sb || !sb->hwnd || !sb->hwndOwner) {
        return;
    }

    Rect ownerRc = sb->hasArea ? sb->area : HwndClientRect(sb->hwndOwner);

    int scrollW = ScaledWidth(sb, IsThick(sb));
    int x, y, w, h;

    // Check if the sibling scrollbar (other orientation, same owner) is thick
    bool siblingThick = false;
    for (auto* other : gAllScrollbars) {
        if (SharesCorner(sb, other) && IsThick(other)) {
            siblingThick = true;
            break;
        }
    }
    int siblingInset = 0;
    if (IsThick(sb) && siblingThick) {
        siblingInset = scrollW;
    }
    if (sb->themed) {
        // like native scrollbars: when both are needed, the horizontal bar
        // stops short and the vertical one runs on to draw the corner square.
        // Needed, not shown: an auto-hiding smart bar must not stretch its
        // sibling just before that one hides too
        bool siblingActive = false;
        for (auto* other : gAllScrollbars) {
            if (SharesCorner(sb, other) && IsActive(other)) {
                siblingActive = true;
            }
        }
        bool both = IsActive(sb) && siblingActive;
        sb->cornerDy = (IsVert(sb) && both) ? scrollW : 0;
        siblingInset = (!IsVert(sb) && both) ? scrollW : 0;
    }

    bool rtl = sb->layout == OverlayScrollbar::Layout::RightToLeft;
    if (IsVert(sb)) {
        x = rtl ? ownerRc.x : ownerRc.x + ownerRc.dx - scrollW;
        y = ownerRc.y;
        w = scrollW;
        h = ownerRc.dy - siblingInset;
    } else {
        x = ownerRc.x + (rtl ? siblingInset : 0);
        y = ownerRc.y + ownerRc.dy - scrollW;
        w = ownerRc.dx - siblingInset;
        h = scrollW;
    }

    LONG_PTR exStyle = GetWindowLongPtrW(sb->hwnd, GWL_EXSTYLE);
    if (IsVisible(sb)) {
        exStyle &= ~WS_EX_TRANSPARENT;
    } else {
        exStyle |= WS_EX_TRANSPARENT;
    }
    SetWindowLongPtrW(sb->hwnd, GWL_EXSTYLE, exStyle);

    x = HwndMapChildXForRtlParent(sb->hwndOwner, x, w);
    SetWindowPos(sb->hwnd, nullptr, x, y, w, h, SWP_NOACTIVATE | SWP_NOZORDER);
}

void OverlayScrollbarSetArea(OverlayScrollbar* sb, Rect area) {
    if (sb->hasArea && sb->area == area) {
        return;
    }
    sb->hasArea = true;
    sb->area = area;
    OverlayScrollbarUpdatePos(sb);
    OverlayScrollbarRepaint(sb);
}

// Draw again in the current colors, e.g. after a theme change: the bar is a
// layered window, which a redraw of its owner's window tree doesn't reach
void OverlayScrollbarRepaint(OverlayScrollbar* sb) {
    if (sb) {
        PaintScrollbar(sb);
    }
}

void OverlayScrollbarShow(OverlayScrollbar* sb, bool show) {
    if (!sb) {
        return;
    }
    if (!show) {
        if (!IsActive(sb)) {
            return;
        }
        SetState(sb, State::Hidden);
        return;
    }

    // Already painted thin/thick — nothing to do. SmartInvisible still has a
    // shown layered HWND (fully transparent), so do not treat that as shown:
    // keyboard scroll / UpdateScrollbars must re-reveal it (#5850).
    if (IsVisible(sb)) {
        return;
    }
    ShowScrollbarWindow(sb, false);
}

struct ListScrollbarImpl;
static Vec<ListScrollbarImpl*> gListScrollbars;
static ListScrollbarMode gListScrollbarMode = ListScrollbarMode::Windows;

struct ListScrollbarImpl : VirtListScrollbar {
    VirtListBox* list;
    HWND owner = nullptr;
    UINT_PTR subclass = 0;
    OverlayScrollbar* overlay = nullptr;
    HWND native = nullptr;
    Rect nativeRect;
    int dpi = 0;
    int nativeWidth = 0;

    explicit ListScrollbarImpl(VirtListBox* list);
    ~ListScrollbarImpl() override;
    int Width() override;
    void Update() override;
    void Repaint();
    void Detach();
    void SetMode(int newDpi);
    void OnScroll(WPARAM wp);
    void GetSurface(Color* col);
    static LRESULT CALLBACK OwnerProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
};

ListScrollbarImpl::ListScrollbarImpl(VirtListBox* list) : list(list) {
    VecAppend(gListScrollbars, this);
}

ListScrollbarImpl::~ListScrollbarImpl() {
    VecRemove(gListScrollbars, this);
    Detach();
}

void ListScrollbarImpl::Detach() {
    if (owner) {
        RemoveWindowSubclass(owner, OwnerProc, subclass);
        owner = nullptr;
    }
    OverlayScrollbarDestroy(overlay);
    overlay = nullptr;
    HwndDestroyWindowSafe(&native);
    nativeRect = {};
}

LRESULT CALLBACK ListScrollbarImpl::OwnerProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR data) {
    auto* bar = (ListScrollbarImpl*)data;
    if (msg == WM_NCDESTROY) {
        RemoveWindowSubclass(hwnd, OwnerProc, id);
        bar->owner = nullptr;
        bar->native = nullptr;
    }
    if (msg == WM_VSCROLL && lp && ((HWND)lp == bar->native || (bar->overlay && (HWND)lp == bar->overlay->hwnd))) {
        bar->OnScroll(wp);
        return 0;
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
}

int ListScrollbarImpl::Width() {
    return overlay ? OverlayScrollbarThickness(overlay) : native ? nativeWidth : 0;
}

void ListScrollbarImpl::SetMode(int newDpi) {
    bool useOverlay =
        gListScrollbarMode == ListScrollbarMode::Smart || gListScrollbarMode == ListScrollbarMode::Overlay;
    if (overlay && (!useOverlay || newDpi != dpi)) {
        auto* old = overlay;
        overlay = nullptr;
        OverlayScrollbarDestroy(old);
    }
    if (native && gListScrollbarMode != ListScrollbarMode::Windows) {
        HwndDestroyWindowSafe(&native);
        nativeRect = {};
    }
    if (useOverlay) {
        auto mode = gListScrollbarMode == ListScrollbarMode::Smart ? OverlayScrollbar::Mode::Smart
                                                                   : OverlayScrollbar::Mode::Thick;
        if (!overlay) {
            overlay = OverlayScrollbarCreate(owner, OverlayScrollbar::Type::Vert, mode);
            overlay->onGetSurface = MkMethod1<ListScrollbarImpl, Color*, &ListScrollbarImpl::GetSurface>(this);
        }
        OverlayScrollbarSetMode(overlay, mode);
    } else if (gListScrollbarMode == ListScrollbarMode::Windows && !native) {
        native = CreateWindowExW(WS_EX_NOPARENTNOTIFY, WC_SCROLLBARW, nullptr, WS_CHILD | SBS_VERT, 0, 0, 0, 0, owner,
                                 nullptr, GetModuleHandleW(nullptr), nullptr);
        Repaint();
    }
    if (newDpi != dpi) {
        dpi = newDpi;
        nativeWidth = DpiGetSystemMetrics(SM_CXVSCROLL, dpi);
    }
}

void ListScrollbarImpl::Repaint() {
    if (native) {
        SetWindowTheme(native, DarkModeScrollBarsAreDark() ? L"DarkMode_Explorer" : nullptr, nullptr);
    }
    OverlayScrollbarRepaint(overlay);
}

void ListScrollbarImpl::Update() {
    HWND nextOwner = list->GetHwnd();
    if (nextOwner != owner) {
        Detach();
        subclass = NextSubclassId();
        if (nextOwner && SetWindowSubclass(nextOwner, OwnerProc, subclass, (DWORD_PTR)this)) {
            owner = nextOwner;
        }
    }
    if (!owner) {
        return;
    }

    DpiScope scope(owner);
    SetMode(DpiGet());
    Rect area = list->ContentRectInWindow().Intersect(list->VisibleRectInWindow());
    int page = list->UsableDy();
    int end = list->MaxScrollY();
    int dx = Width();
    if (!list->IsVisible() || dx <= 0 || end <= 0 || page <= 0 || area.dx <= dx || area.dy <= 0) {
        if (native && !nativeRect.IsEmpty()) {
            nativeRect = {};
            ShowWindow(native, SW_HIDE);
        }
        OverlayScrollbarShow(overlay, false);
        return;
    }

    SCROLLINFO si{sizeof(si), SIF_RANGE | SIF_PAGE | SIF_POS, 0, end + page - 1, (UINT)page, list->scrollY};
    if (overlay) {
        OverlayScrollbarSetArea(overlay, area);
        OverlayScrollbarSetInfo(overlay, &si, !overlay->isDragging);
        if (!IsActive(overlay)) {
            OverlayScrollbarShow(overlay, true);
        }
        return;
    }

    SCROLLINFO current{sizeof(current), si.fMask};
    if (!GetScrollInfo(native, SB_CTL, &current) || current.nMax != si.nMax || current.nPage != si.nPage ||
        current.nPos != si.nPos) {
        SetScrollInfo(native, SB_CTL, &si, TRUE);
    }
    int x = HwndMapChildXForRtlParent(owner, area.Right() - dx, dx);
    Rect rect{x, area.y, dx, area.dy};
    if (!(rect == nativeRect)) {
        nativeRect = rect;
        SetWindowPos(native, nullptr, rect.x, rect.y, rect.dx, rect.dy, SWP_NOACTIVATE | SWP_NOZORDER | SWP_SHOWWINDOW);
    }
}

void ListScrollbarImpl::GetSurface(Color* col) {
    *col = list->GetColor(kColListBg);
}

void ListScrollbarImpl::OnScroll(WPARAM wp) {
    switch (LOWORD(wp)) {
        case SB_LINEUP:
            list->ScrollBy(-list->GetItemHeight());
            break;
        case SB_LINEDOWN:
            list->ScrollBy(list->GetItemHeight());
            break;
        case SB_PAGEUP:
            list->ScrollBy(-list->UsableDy());
            break;
        case SB_PAGEDOWN:
            list->ScrollBy(list->UsableDy());
            break;
        case SB_TOP:
            list->ScrollTo(0);
            break;
        case SB_BOTTOM:
            list->ScrollTo(list->MaxScrollY());
            break;
        case SB_THUMBTRACK:
        case SB_THUMBPOSITION: {
            SCROLLINFO si{sizeof(si), SIF_TRACKPOS};
            if (overlay) {
                OverlayScrollbarGetInfo(overlay, &si);
                list->ScrollTo(si.nTrackPos);
            } else if (GetScrollInfo(native, SB_CTL, &si)) {
                list->ScrollTo(si.nTrackPos);
            }
            break;
        }
    }
}

void SetListScrollbarMode(ListScrollbarMode mode) {
    gCreateListScrollbar = [](VirtListBox* list) -> VirtListScrollbar* { return new ListScrollbarImpl(list); };
    if (gListScrollbarMode == mode) {
        return;
    }
    gListScrollbarMode = mode;
    for (auto* bar : gListScrollbars) {
        bar->Update();
        bar->list->Invalidate();
    }
}

void RepaintListScrollbars() {
    for (auto* bar : gListScrollbars) {
        bar->Repaint();
    }
}
