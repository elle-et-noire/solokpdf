/* Copyright 2024 the SumatraPDF project authors (see AUTHORS file).
   License: Simplified BSD (see COPYING.BSD) */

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
#include "gui/win/WebView.h"

#include "Settings.h"
#include "EngineBase.h"
#include "AppTools.h"
#include "SumatraConfig.h"
#include "SumatraPDF.h"
#include "Translations.h"
#include "Theme.h"

#include "SimpleBrowserWindow.h"

constexpr int kNavRowPadding = 6;
constexpr int kNavBtnGap = 4;

static void SetCurrentUrl(SimpleBrowserWindow* w, Str url) {
    if (!w || !w->urlText) {
        return;
    }
    w->urlText->SetText(url);
    w->urlText->Invalidate();
}

static void UpdateNavButtons(SimpleBrowserWindow* w) {
    if (!w || !w->webView) {
        return;
    }
    if (w->btnBack) {
        w->btnBack->SetIsEnabled(w->webView->CanGoBack());
    }
    if (w->btnForward) {
        w->btnForward->SetIsEnabled(w->webView->CanGoForward());
    }
}

static void LayoutControls(SimpleBrowserWindow* w) {
    if (!w || !w->hwnd || !w->layout) {
        return;
    }

    Rect rc = HwndClientRect(w->hwnd);
    // the nav row is as wide as the window and as tall as its tallest child
    Size navSize = w->layout->Layout(ExpandHeight(rc.dx));
    w->layout->SetBounds({0, 0, rc.dx, navSize.dy});
    // the row's controls are virtual: pick them up so we paint them and they
    // get their input. The root covers the client area, which is what the
    // window coordinates in the tree are relative to
    RefreshVirtTops(w->hwnd, w->layout, rc, &w->vroot);

    int pad = DpiScaleByDpi(DpiGetForHwnd(w->hwnd), kNavRowPadding);
    int webDy = rc.dy - navSize.dy - pad;
    webDy = std::max(webDy, 0);
    int webDx = rc.dx - (2 * pad);
    webDx = std::max(webDx, 0);
    if (w->webView) {
        Rect webRc = {pad, navSize.dy, webDx, webDy};
        w->webView->SetPos(&webRc);
        w->webView->UpdateWebviewSize();
    }
}

void SimpleBrowserWindow::OnBack(VirtMouseEvent*) {
    if (webView) {
        webView->GoBack();
    }
}

void SimpleBrowserWindow::OnForward(VirtMouseEvent*) {
    if (webView) {
        webView->GoForward();
    }
}

static bool NavigationStarting(void* ctx, Str url, bool newWindow) {
    auto* w = (SimpleBrowserWindow*)ctx;
    if (!w) {
        return true;
    }
    // When we host internal content (the manual) from a virtual host, its
    // non-internal links are rendered with target="_blank", which arrives here as
    // a new-window request. Open those (and any external in-window navigation) in
    // the user's default browser instead of the in-app webview. A plain browser
    // window (no virtual host) keeps normal in-window navigation.
    bool servesInternalContent = w->webView && len(w->webView->resourceUriPrefix) > 0;
    if (newWindow || (servesInternalContent && IsExternalUrl(url))) {
        SumatraLaunchBrowser(url);
        return false;
    }
    SetCurrentUrl(w, url);
    return true;
}

static void NavigationCompleted(void* ctx, Str url, bool success) {
    auto* w = (SimpleBrowserWindow*)ctx;
    if (!w || !success) {
        return;
    }
    SetCurrentUrl(w, url);
    UpdateNavButtons(w);
    if (!w->webViewFocusSet && w->webView) {
        w->webView->Focus();
        w->webViewFocusSet = true;
    }
}

static void HistoryChanged(void* ctx, bool canGoBack, bool canGoForward) {
    auto* w = (SimpleBrowserWindow*)ctx;
    if (!w) {
        return;
    }
    if (w->btnBack) {
        w->btnBack->SetIsEnabled(canGoBack);
    }
    if (w->btnForward) {
        w->btnForward->SetIsEnabled(canGoForward);
    }
}

SimpleBrowserWindow::~SimpleBrowserWindow() {
    // ~WindowBase deletes `layout`, which owns the buttons and the url label
    delete webView;
}

void SimpleBrowserWindow::OnFocus(WindowBase::FocusEvent*) {
    if (webView) {
        webView->Focus();
    }
}

void SimpleBrowserWindow::OnSize(WindowBase::SizeEvent* ev) {
    if (ev->msg == WM_EXITSIZEMOVE) {
        onPosChanged.Call();
        return;
    }
    if (ev->msg != WM_SIZE) {
        return;
    }
    LayoutControls(this);
}

// the nav row's font, buttons and spacing follow the window's DPI (WM_DPICHANGED
// has made it the current one)
void SimpleBrowserWindow::UpdateDpi(int dpi) {
    font = GetDefaultGuiFont();
    VirtButton* buttons[] = {btnBack, btnForward};
    for (VirtButton* b : buttons) {
        b->font = font;
        ApplyCtrlStyle(b, CtrlSurface::Chrome, font, dpi);
    }
    urlText->font = font;

    int pad = DpiScaleByDpi(dpi, kNavRowPadding);
    rowPadding->insets = Insets{pad, pad, pad, pad};
    Insets gap = Insets{0, 0, 0, DpiScaleByDpi(dpi, kNavBtnGap)};
    forwardGap->insets = gap;
    urlGap->insets = gap;
    LayoutControls(this);
    HwndInvalidate(hwnd, true);
}

HWND SimpleBrowserWindow::Create(const SimpleBrowserCreateArgs& args) {
    // LayoutControls sizes the nav row to its natural height and the webview
    // into the leftover client area, not a full-client DoLayout
    autoLayout = false;
    // the page's surface: the main window's background
    surface = WinSurface::Main;
    Color backgroundColor = ThemeWindowBackgroundColor();
    // Set the colors before creating the HWND so its first paint cannot fall
    // back to the white class brush while the WebView initializes.
    SetColors(ThemeWindowTextColor(), backgroundColor);
    // Ctrl+W closes. The manual caller can additionally opt into Esc via EscToExit.
    closeOnCtrlW = true;
    onFocus = MkMethod1<SimpleBrowserWindow, WindowBase::FocusEvent*, &SimpleBrowserWindow::OnFocus>(this);
    onSize = MkMethod1<SimpleBrowserWindow, WindowBase::SizeEvent*, &SimpleBrowserWindow::OnSize>(this);
    onDpiChanged = MkFunc1(HandleDpiChanged<SimpleBrowserWindow>, this);
    HWND frameHwnd = nullptr;
    {
        CreateCustomArgs cargs;
        cargs.pos = args.pos;
        if (cargs.pos.IsZero()) {
            cargs.pos = {CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT};
        }
        cargs.title = args.title;
        if (len(cargs.title) == 0) {
            cargs.title = StrL("Browser Window");
        }
        HMODULE h = GetModuleHandleW(nullptr);
        WCHAR* iconName = MAKEINTRESOURCEW(GetAppIconID());
        cargs.icon = LoadIconW(h, iconName);
        cargs.bgColor = backgroundColor;
        // Build the child host before exposing the frame; otherwise the white
        // window-class brush can be presented before either window paints.
        cargs.visible = false;
        frameHwnd = CreateCustom(cargs);
        ReportIf(!frameHwnd);
    }

    font = GetDefaultGuiFont();

    {
        // Back | Forward | url, the whole row inset by kNavRowPadding. All
        // three are virtual controls, so the window paints them itself
        btnBack = NewCtrlButton(frameHwnd, Tr("Back"), font, CtrlSurface::Chrome);
        btnBack->onClick = MkMethod1<SimpleBrowserWindow, VirtMouseEvent*, &SimpleBrowserWindow::OnBack>(this);
        btnBack->SetIsEnabled(false);
        btnForward = NewCtrlButton(frameHwnd, Tr("Forward"), font, CtrlSurface::Chrome);
        btnForward->onClick = MkMethod1<SimpleBrowserWindow, VirtMouseEvent*, &SimpleBrowserWindow::OnForward>(this);
        btnForward->SetIsEnabled(false);
        urlText = NewVirtText({
            .font = font,
            // keep the file name visible when the url doesn't fit
            .pathEllipsis = true,
        });

        // the spacing is set by UpdateDpi
        auto* row = new HBox();
        row->alignCross = CrossAxisAlign::CrossCenter;
        row->AddChild(btnBack);
        forwardGap = new Padding(btnForward, Insets{});
        row->AddChild(forwardGap);
        urlGap = new Padding(urlText, Insets{});
        row->AddChild(urlGap, 1);
        rowPadding = new Padding(row, Insets{});
        layout = rowPadding;
    }

    {
        webView = new WebviewWnd();
        Str dataDir = args.dataDir;
        if (len(dataDir) == 0) {
            dataDir = GetWebViewDataDirTemp();
        }
        webView->dataDir = str::Dup(dataDir);
        webView->resourceProvider = args.resourceProvider;
        wstr::Free(webView->resourceUriPrefix);
        webView->resourceUriPrefix = wstr::Dup(args.resourceUriPrefix);
        // Match the composition surface to the page background so a resize
        // does not reveal a differently colored host while WebView2 catches up.
        webView->defaultBackgroundColor = backgroundColor;
        webView->events.ctx = this;
        webView->events.navigationStarting = NavigationStarting;
#if defined(SOLOKPDF_PDFIUM)
        SetupWebContextMenu(webView);
#endif
        webView->events.navigationCompleted = NavigationCompleted;
        webView->events.historyChanged = HistoryChanged;
        webView->forwardAppAccelerators = true;
        // in-app manual (virtual host): route downloads to the OS browser
        if (len(args.resourceUriPrefix) > 0) {
            webView->routeDownloadsToOsBrowser = true;
        }

        CreateWebViewArgs cargs;
        cargs.parent = frameHwnd;
        cargs.pos = HwndClientRect(frameHwnd);
        if (!webView->Create(cargs)) {
            return nullptr;
        }
        webView->SetIsVisible(true);
    }

    SetCurrentUrl(this, args.url);
    UpdateDpi(DpiGetForHwnd(frameHwnd));

    // important to call this after hooking up onSize to ensure
    // first layout is triggered
    SetIsVisible(true);
    // Navigating a WebView while its top-level parent is hidden can stall its
    // first load, so show the prepared themed frame before starting navigation.
    webView->Navigate(args.url);
    if (webView) {
        webView->Focus();
    }
    return frameHwnd;
}

SimpleBrowserWindow* SimpleBrowserWindowCreate(const SimpleBrowserCreateArgs& args) {
    if (!HasWebView()) {
        return nullptr;
    }
    auto* res = new SimpleBrowserWindow();
    auto* hwnd = res->Create(args);
    ReportIf(!hwnd);
    if (!hwnd) {
        delete res;
        return nullptr;
    }
    return res;
}
