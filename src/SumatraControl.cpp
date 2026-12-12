/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

#include "base/Base.h"
#include "base/CrashHandler.h"
#include "base/AutoWin.h"
#include "base/UITask.h"
#include "base/Win.h"
#include "base/Pixmap.h"
#include "base/Timer.h"

#include <commdlg.h>
#include <dlgs.h>
#include <psapi.h>

#include "gui/Dpi.h"

#include "gui/UIModels.h"
#include "gui/Layout.h"
#include "gui/PlatformFont.h"
#include "gui/Gfx.h"
#include "gui/GuiColors.h"
#include "gui/VirtCtrl.h"
#include "gui/win/WinGui.h"
#include "gui/win/TabsCtrl.h"
#include "gui/win/BrowserDocView.h"
#include "gui/win/WebView.h"
#include "gui/win/ChromeCtrl.h"

#include "Settings.h"
#include "DisplayMode.h"
#include "DocumentLayout.h"
#include "DocController.h"
#include "DocProperties.h"
#include "DocumentProperties.h"
#include "EngineBase.h"
#include "DisplayModel.h"
#include "RenderCache.h"
#include "Commands.h"
#include "CommandAvailability.h"
#include "AppSettings.h"
#include "Flags.h"
#include "SumatraConfig.h"
#include "Installer.h"
#include "InstallerUtil.h"
#include "SumatraTest.h"
#include "VimKeys.h"
#include "SumatraPDF.h"
#include "MainWindow.h"
#include "AnnotPlacement.h"
#include "Canvas.h"
#include "Tabs.h"
#include "AIChatTypes.h"
#include "WindowTab.h"
#include "TextSelection.h"
#include "ProgressUpdateUI.h"
#include "TextSearch.h"
#include "Selection.h"
#include "SelectionHandlers.h"
#include "FileHistory.h"
#include "Favorites.h"
#include "SidebarPanel.h"
#include "PagePosition.h"
#include "SelectionTranslate.h"
#include "ImageSaveCropResize.h"
#include "SimpleBrowserWindow.h"
#include "base/GuessFileType.h"
#include "FindWindow.h"
#include "FindBar.h"
#include "SearchAndDDE.h"
#include "SearchAndDDECommon.h"
#include "Toolbar.h"
#include "LinkFollow.h"
#include "SelectTextKeyboard.h"
#include "SelectionToolbar.h"
#include "HomePage.h"
#include "Notifications.h"
#include "AIChatCommon.h"
#include "AIChatPanel.h"
#include "SumatraDialogs.h"
#include "Theme.h"
#include "PageGridDialogCommon.h"
#include "AnnotEditToolbar.h"
#include "AnnotTextPopup.h"
#include "AnnotFilterToolbar.h"
#include "Annotation.h"
#include "PdfDate.h"
#include "AnnotFilterToolbarCommon.h"
#include "Menu.h"
#include "EngineAll.h"
#include "EutlTrust.h"
#include "SignatureUI.h"
#include "LayersUI.h"
#include "CommandPalette.h"
#include "PdfTools.h"
#include "Print.h"
#include "MergePdf.h"
#include "KeyboardHelp.h"
#include "ReadAloud.h"
#include "ReadingAutoScroll.h"
#include "ReadingBar.h"
#include "MeasurementToolbar.h"
#include "NavFilesInFolder.h"
#include "PerfLog.h"
#include "BrightnessContrastDialogCommon.h"
#include "OpenFromUrlCommon.h"
#if defined(SOLOKPDF_PDFIUM)
#include "solokpdf/EnginePdfium.h"
#endif
#include "SumatraPDFCommon.h"
#include "SumatraControl.h"
#include "SumatraControlCommon.h"

extern bool gIsStartup;

static constexpr int kActivationTraceSize = 32;
static constexpr int kActivationStackSize = 24;
struct ActivationEntry {
    WCHAR className[128];
    UINT message;
    void* stack[kActivationStackSize];
    USHORT count;
};
static ActivationEntry gActivationTrace[kActivationTraceSize];
static unsigned gActivationCount;
static bool gTestFocusGuard = false;
static bool gTestActivating = false;
// The hidden desktop needs an explicit handoff when the app loses activation.
static bool gAppInBackground = false;

static constexpr unsigned kFocusTraceSize = 128;
struct FocusTraceEntry {
    Str event;
    HWND hwnd;
    HWND foreground;
    DWORD foregroundPid;
    HWND active;
    HWND focus;
    bool background;
    uintptr_t wp;
    uintptr_t lp;
    u64 ticks;
    char url[256];
};
static FocusTraceEntry gFocusTrace[kFocusTraceSize];
static unsigned gFocusTraceCount = 0;
static bool gTraceFocus = false;

static void TraceFocus(Str event, HWND hwnd = nullptr, uintptr_t wp = 0, uintptr_t lp = 0, Str url = {}) {
    if (!gTraceFocus) {
        return;
    }
    HWND foreground = GetForegroundWindow();
    DWORD pid = 0;
    if (foreground) {
        GetWindowThreadProcessId(foreground, &pid);
    }
    auto& entry = gFocusTrace[gFocusTraceCount++ % kFocusTraceSize];
    entry = {
        event, hwnd, foreground, pid, GetActiveWindow(), GetFocus(), gAppInBackground, wp, lp, GetTickCount64(), {},
    };
    str::BufSet(Str(entry.url, dimof(entry.url)), url);
}

void TraceTestPageNav(Str event, HWND hwnd, int value, Str url) {
    TraceFocus(event, hwnd, value, 0, url);
}

void TraceTestMenu(Str event, HWND hwnd, uintptr_t value) {
    TraceFocus(event, hwnd, value);
}

static void TraceFocusMessage(const CWPSTRUCT& msg) {
    if (!gTraceFocus) {
        return;
    }
    switch (msg.message) {
        case WM_ACTIVATEAPP:
            TraceFocus(StrL("WM_ACTIVATEAPP"), msg.hwnd, msg.wParam, msg.lParam);
            break;
        case WM_ACTIVATE:
            TraceFocus(StrL("WM_ACTIVATE"), msg.hwnd, msg.wParam, msg.lParam);
            break;
        case WM_SETFOCUS:
            TraceFocus(StrL("WM_SETFOCUS"), msg.hwnd, msg.wParam);
            break;
        case WM_KILLFOCUS:
            TraceFocus(StrL("WM_KILLFOCUS"), msg.hwnd, msg.wParam);
            break;
        case WM_SHOWWINDOW:
            if (!(GetWindowLongPtrW(msg.hwnd, GWL_STYLE) & WS_CHILD)) {
                TraceFocus(StrL("WM_SHOWWINDOW"), msg.hwnd, msg.wParam, msg.lParam);
            }
            break;
        case WM_WINDOWPOSCHANGED: {
            auto* pos = (WINDOWPOS*)msg.lParam;
            if ((pos->flags & (SWP_SHOWWINDOW | SWP_HIDEWINDOW)) &&
                !(GetWindowLongPtrW(msg.hwnd, GWL_STYLE) & WS_CHILD)) {
                TraceFocus(StrL("WM_WINDOWPOSCHANGED"), msg.hwnd, pos->flags);
            }
            break;
        }
        case WM_SETREDRAW:
            TraceFocus(StrL("WM_SETREDRAW"), msg.hwnd, msg.wParam);
            break;
        case WM_STYLECHANGED: {
            auto* style = (STYLESTRUCT*)msg.lParam;
            if ((int)msg.wParam == GWL_STYLE && !(style->styleNew & WS_CHILD) &&
                ((style->styleOld ^ style->styleNew) & WS_VISIBLE)) {
                TraceFocus(StrL("WM_STYLECHANGED"), msg.hwnd, style->styleOld, style->styleNew);
            }
            break;
        }
    }
}

static TempStr FocusTraceTemp() {
    str::Builder out;
    out.Append(StrL("focus trace\n"));
    DWORD ownPid = GetCurrentProcessId();
    unsigned start = gFocusTraceCount > kFocusTraceSize ? gFocusTraceCount - kFocusTraceSize : 0;
    for (unsigned i = start; i < gFocusTraceCount; i++) {
        const auto& e = gFocusTrace[i % kFocusTraceSize];
        Str foreground = !e.foreground ? StrL("none") : e.foregroundPid == ownPid ? StrL("app") : StrL("other");
        out.Append(
            fmt("%u %s hwnd=0x%llx wp=0x%llx lp=0x%llx foreground=%s/0x%llx/%u active=0x%llx focus=0x%llx "
                "testBackground=%d ms=%llu url=%s\n",
                i, e.event, (u64)(uintptr_t)e.hwnd, (u64)e.wp, (u64)e.lp, foreground, (u64)(uintptr_t)e.foreground,
                (uint)e.foregroundPid, (u64)(uintptr_t)e.active, (u64)(uintptr_t)e.focus, (int)e.background, e.ticks,
                Str(e.url)));
    }
    return ToStrTemp(out);
}

static LRESULT CALLBACK ActivationHook(int code, WPARAM wp, LPARAM lp) {
    if (code >= 0) {
        auto* msg = (CWPSTRUCT*)lp;
        TraceFocusMessage(*msg);
        if (gTestFocusGuard && !gTestActivating && msg->message == WM_WINDOWPOSCHANGING &&
            !(GetWindowLongPtrW(msg->hwnd, GWL_STYLE) & WS_CHILD)) {
            ((WINDOWPOS*)msg->lParam)->flags |= SWP_NOACTIVATE;
        }
        if (((msg->message == WM_ACTIVATE && LOWORD(msg->wParam) != WA_INACTIVE) ||
             (msg->message == WM_NCACTIVATE && msg->wParam)) &&
            !(GetWindowLongPtrW(msg->hwnd, GWL_STYLE) & WS_CHILD)) {
            auto& entry = gActivationTrace[gActivationCount++ % kActivationTraceSize];
            GetClassNameW(msg->hwnd, entry.className, dimof(entry.className));
            entry.message = msg->message;
            entry.count = CaptureStackBackTrace(0, kActivationStackSize, entry.stack, nullptr);
        }
    }
    return CallNextHookEx(nullptr, code, wp, lp);
}

void StartActivationTrace() {
#if defined(SOLOKPDF_PDFIUM) && !defined(SUMATRA_NG)
    WCHAR allow[2];
    gTestFocusGuard =
        !(GetEnvironmentVariableW(L"SOLOKPDF_REAL_WINDOW_ACTIVATION", allow, dimof(allow)) == 1 && allow[0] == L'1');
#endif
    SetWindowsHookExW(WH_CALLWNDPROC, ActivationHook, nullptr, GetCurrentThreadId());
}

using LdrNotifyFn = VOID(CALLBACK*)(ULONG reason, const void* data, void* ctx);
using LdrRegisterNotifyFn = LONG(NTAPI*)(ULONG flags, LdrNotifyFn fn, void* ctx, void** cookie);

static HANDLE gLoaderParked = nullptr;
static DWORD gLoaderParkTid = 0;

// runs inside LoadLibrary on the loading thread; never returns on the park thread
static VOID CALLBACK ParkInLoaderNotify(ULONG, const void*, void*) {
    if (GetCurrentThreadId() != gLoaderParkTid) {
        return;
    }
    SetEvent(gLoaderParked);
    Sleep(INFINITE);
}

static DWORD WINAPI ParkInLoaderThread(void* dll) {
    LoadLibraryW((const WCHAR*)dll);
    return 0;
}

// A thread that stays inside LoadLibrary, so a test can crash with the loader
// busy, as when a crash suspends a thread mid-load.
static Str TestParkInLoader() {
    static const WCHAR* dlls[] = {L"mssign32.dll", L"wtsapi32.dll", L"cabinet.dll", L"dhcpcsvc.dll"};
    const WCHAR* dll = nullptr;
    for (const WCHAR* d : dlls) {
        if (!GetModuleHandleW(d)) {
            dll = d;
            break;
        }
    }
    if (!dll) {
        return StrL("no unloaded dll to park in");
    }
    auto reg = (LdrRegisterNotifyFn)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "LdrRegisterDllNotification");
    void* cookie = nullptr;
    if (!reg || reg(0, ParkInLoaderNotify, nullptr, &cookie) < 0) {
        return StrL("LdrRegisterDllNotification failed");
    }
    gLoaderParked = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    HANDLE t = CreateThread(nullptr, 0, ParkInLoaderThread, (void*)dll, CREATE_SUSPENDED, &gLoaderParkTid);
    if (!t) {
        return StrL("CreateThread failed");
    }
    ResumeThread(t);
    CloseHandle(t);
    bool parked = WaitForSingleObject(gLoaderParked, 10000) == WAIT_OBJECT_0;
    return parked ? StrL("parked") : StrL("did not park");
}

static DWORD WINAPI ParkInHeapThread(void* ready) {
    if (!HeapLock(GetProcessHeap())) {
        CloseHandle((HANDLE)ready);
        return 0;
    }
    if (HeapLock(CrashHandlerTestHeap())) {
        SetEvent((HANDLE)ready);
        CloseHandle((HANDLE)ready);
        Sleep(INFINITE);
    }
    CloseHandle((HANDLE)ready);
    HeapUnlock(GetProcessHeap());
    return 0;
}

static void TestCrashWithHeapLocked() {
    if (!CrashHandlerTestHeap()) {
        return;
    }
    HANDLE ready = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!ready) {
        return;
    }
    HANDLE workerReady = nullptr;
    HANDLE self = GetCurrentProcess();
    if (!DuplicateHandle(self, ready, self, &workerReady, EVENT_MODIFY_STATE, FALSE, 0)) {
        CloseHandle(ready);
        return;
    }
    HANDLE thread = CreateThread(nullptr, 0, ParkInHeapThread, workerReady, 0, nullptr);
    if (!thread) {
        CloseHandle(workerReady);
        CloseHandle(ready);
        return;
    }
    HANDLE waits[] = {ready, thread};
    DWORD res = WaitForMultipleObjects(dimof(waits), waits, FALSE, 5000);
    if (res == WAIT_OBJECT_0) {
        CrashMe();
    }
    CloseHandle(thread);
    CloseHandle(ready);
}

static TempStr ActivationTraceTemp() {
    str::Builder out;
    unsigned start = gActivationCount > kActivationTraceSize ? gActivationCount - kActivationTraceSize : 0;
    for (unsigned i = start; i < gActivationCount; i++) {
        auto& entry = gActivationTrace[i % kActivationTraceSize];
        out.Append(
            fmt("%s %s", WStr(entry.className), entry.message == WM_ACTIVATE ? StrL("activate") : StrL("ncactivate")));
        for (int j = 0; j < entry.count; j++) {
            MEMORY_BASIC_INFORMATION mbi{};
            if (VirtualQuery(entry.stack[j], &mbi, sizeof(mbi))) {
                WCHAR module[MAX_PATH]{};
                GetModuleFileNameW((HMODULE)mbi.AllocationBase, module, dimof(module));
                out.Append(
                    fmt(" %s+0x%llx", WStr(module), (u64)((uintptr_t)entry.stack[j] - (uintptr_t)mbi.AllocationBase)));
            }
        }
        out.Append(StrL("\n"));
    }
    return ToStrTemp(out);
}
TempStr FindHistoryResultTemp(int* exitCodeOut);
TempStr LinkDestHighlightResultTemp(int* exitCodeOut);

static int FontHeight(PlatformFont* font) {
    return font ? PlatformFontLineHeight(font) : 0;
}

static u32* DibBits(HBITMAP bmp) {
    DIBSECTION ds{};
    if (!bmp || GetObjectW(bmp, sizeof(ds), &ds) != sizeof(ds)) {
        return nullptr;
    }
    return (u32*)ds.dsBm.bmBits;
}

static HBITMAP CaptureWindowShown(HWND hwnd, Size size) {
    HDC wdc = GetWindowDC(hwnd);
    HDC mem = CreateCompatibleDC(wdc);
    HBITMAP bmp = CreateMemoryBitmap(size);
    HGDIOBJ prev = SelectObject(mem, bmp);
    BitBlt(mem, 0, 0, size.dx, size.dy, wdc, 0, 0, SRCCOPY);
    GdiFlush();
    SelectObject(mem, prev);
    DeleteDC(mem);
    ReleaseDC(hwnd, wdc);
    return bmp;
}

// Pixels of a control's non-client frame that differ between two window-sized
// images. Off the screen a window DC is clipped; moving there repaints, so
// those pixels don't count
static int CtrlFrameDiff(HWND hwnd, Size size, u32* a, u32* b) {
    if (!a || !b) {
        return 0;
    }
    Rect wr = HwndWindowRect(hwnd);
    Point origin = HwndClientToScreen(hwnd, Point());
    Rect client = HwndClientRect(hwnd);
    client.x = origin.x - wr.x;
    client.y = origin.y - wr.y;
    Rect screen{GetSystemMetrics(SM_XVIRTUALSCREEN), GetSystemMetrics(SM_YVIRTUALSCREEN),
                GetSystemMetrics(SM_CXVIRTUALSCREEN), GetSystemMetrics(SM_CYVIRTUALSCREEN)};
    int diff = 0;
    for (int y = 0; y < size.dy; y++) {
        for (int x = 0; x < size.dx; x++) {
            int i = y * size.dx + x;
            constexpr u32 kRgb = 0xffffff;
            bool frame = !client.Contains(Point{x, y}) && screen.Contains(Point{wr.x + x, wr.y + y});
            if (frame && ((a[i] ^ b[i]) & kRgb)) {
                diff++;
            }
        }
    }
    return diff;
}

// Pixels of a chrome control's frame on screen that differ from the frame it
// painted, e.g. where a resize didn't invalidate it
static int CtrlFrameShownDiff(HWND hwnd, GfxDoubleBuffer* b) {
    Size size{b->dx, b->dy};
    HBITMAP shown = CaptureWindowShown(hwnd, size);
    int diff = CtrlFrameDiff(hwnd, size, DibBits(shown), DibBits(b->bitmap));
    DeleteObject(shown);
    return diff;
}

// Pixels of a control's border or scroll bars on screen that change when
// Windows paints them again: a resize left them unpainted
static int NcFrameStaleDiff(HWND hwnd) {
    Rect r = HwndWindowRect(hwnd);
    Size size{r.dx, r.dy};
    HBITMAP before = CaptureWindowShown(hwnd, size);
    RedrawWindow(hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_FRAME | RDW_UPDATENOW);
    HBITMAP after = CaptureWindowShown(hwnd, size);
    int diff = CtrlFrameDiff(hwnd, size, DibBits(before), DibBits(after));
    DeleteObject(before);
    DeleteObject(after);
    return diff;
}

static BOOL CALLBACK AppendStaleCtrlFrame(HWND hwnd, LPARAM lp) {
    ControlBase* c = ControlFromHwnd(hwnd);
    if (!c || !HwndIsVisible(hwnd)) {
        return TRUE;
    }
    auto out = (str::Builder*)lp;
    Rect r = HwndWindowRect(hwnd);
    // a mirrored window DC reads back flipped
    bool canRead = !HwndIsRtl(hwnd);
    GfxDoubleBuffer* b = c->ctrlFrame;
    if (c->ctrlSurface == CtrlSurface::None || !b || !b->bitmap) {
        Rect client = HwndClientRect(hwnd);
        bool hasFrame = client.dx != r.dx || client.dy != r.dy;
        int diff = hasFrame && canRead ? NcFrameStaleDiff(hwnd) : 0;
        if (diff > 0) {
            out->Append(fmt("stale %s border: %d px repainted\n", Str(c->GetKind()), diff));
        }
        return TRUE;
    }
    if (b->dx != r.dx || b->dy != r.dy) {
        out->Append(fmt("stale %s frame %dx%d, window %dx%d\n", Str(c->GetKind()), b->dx, b->dy, r.dx, r.dy));
        return TRUE;
    }
    int diff = canRead ? CtrlFrameShownDiff(hwnd, b) : 0;
    if (diff > 0) {
        out->Append(fmt("stale %s frame: %d px on screen not as painted\n", Str(c->GetKind()), diff));
    }
    return TRUE;
}

// A window's controls whose frame, once its pending paints are done, is still
// the one painted for another size. Checked before posted messages
// run, as a later repaint could hide it
static void AppendStaleCtrlFrames(HWND hwnd, str::Builder& out) {
    RedrawWindow(hwnd, nullptr, nullptr, RDW_UPDATENOW | RDW_ALLCHILDREN);
    EnumChildWindows(hwnd, AppendStaleCtrlFrame, (LPARAM)&out);
}

// A monitor scale change delivered to one window as Windows does it, on the UI
// thread: every window then reports `dpi` (gDpiOverride) and hwnd gets
// WM_DPICHANGED with its rect scaled by the ratio; "stale" lines name controls
// whose frame wasn't repainted for their new size
static TempStr DpiChangeResultTemp(HWND hwnd, int dpi, int* exitCodeOut) {
    constexpr int kMinDpi = 48;
    if (!IsWindow(hwnd) || dpi < kMinDpi) {
        *exitCodeOut = 1;
        return fmt("ERROR no window %d or dpi %d\n", (i64)(intptr_t)hwnd, dpi);
    }
    int oldDpi = DpiGetForHwnd(hwnd);
    Rect r = HwndWindowRect(hwnd);
    gDpiOverride = MulDiv(dpi, 100, 96);
    int newDpi = DpiGetForHwnd(hwnd);
    RECT suggested{r.x, r.y, r.x + MulDiv(r.dx, newDpi, oldDpi), r.y + MulDiv(r.dy, newDpi, oldDpi)};
    SendMessageW(hwnd, WM_DPICHANGED, MAKEWPARAM(newDpi, newDpi), (LPARAM)&suggested);
    *exitCodeOut = newDpi == dpi ? 0 : 1;
    str::Builder out;
    out.Append(fmt("old=%d new=%d\n", oldDpi, newDpi));
    AppendStaleCtrlFrames(hwnd, out);
    return ToStrTemp(out);
}

static TempStr DpiResultTemp(Str action, int* exitCodeOut) {
    str::Builder out;
    auto finish = [&](int code) -> TempStr {
        if (exitCodeOut) {
            *exitCodeOut = code;
        }
        return ToStrTemp(out);
    };

    if (str::Eq(action, StrL("hidden"))) {
        int prevX = dpiX;
        int prevY = dpiY;
        DpiSet(240, 240);
        WindowBase w;
        CreateCustomArgs args;
        args.visible = false;
        args.title = StrL("DPI test");
        w.CreateCustom(args);
        int layoutDpi = DpiGet();
        int windowDpi = w.GetDpi();
        int fontDy = FontHeight(GetDefaultGuiFont());
        w.Destroy();
        DpiSet(prevX, prevY);
        out.Append(fmt("layout=%d window=%d font=%d\n", layoutDpi, windowDpi, fontDy));
        return finish(layoutDpi == 240 && windowDpi == 240 && fontDy >= 24 ? 0 : 1);
    }

    if (!str::Eq(action, StrL("state")) || len(gWindows) == 0) {
        out.Append(StrL("ERROR TestDpi expects hidden or state\n"));
        return finish(1);
    }
    MainWindow* win = gWindows[0];
    int findH = FindWindowFontHeight(win);
    if (findH <= 0) {
        findH = FindBarFontHeight(win);
    }
    int findBarDy = FindBarWindowHeight(win);
    SidebarPanel* top = win->sidebarPanel;
    SidebarPanel* bottom = win->favoritesTabPanel;
    out.Append(
        fmt("frame=%d current=%d home=%d tocIcon=%d tocEdit=%d tocSearch=%d favHeader=%d aiInput=%d aiAdd=%d "
            "find=%d findBarDy=%d\n",
            win->frameDpi, DpiGet(), FontHeight(win->homeSearch ? win->homeSearch->GetFont() : nullptr),
            top ? top->viewBtns[(int)SidebarView::Bookmarks]->GetIdealSize().dy : 0,
            FontHeight(win->tocFilterEdit ? win->tocFilterEdit->GetFont() : nullptr),
            top ? top->searchBtn->GetIdealSize().dy : 0, bottom ? bottom->headerStrut->dy : 0,
            FontHeight(win->aiChatInput ? win->aiChatInput->GetFont() : nullptr),
            win->aiChatAddSource ? win->aiChatAddSource->GetIdealSize().dy : 0, findH, findBarDy));
    return finish(0);
}

// Silent add for -dbg-control tests (no name dialog, no settings flush).
void AddFavoriteSilent(MainWindow* win, int pageNo) {
    if (!win || !win->IsDocLoaded() || !win->ctrl) {
        return;
    }
    WindowTab* tab = win->CurrentTab();
    if (!tab || len(tab->filePath) == 0 || !win->ctrl->ValidPageNo(pageNo)) {
        return;
    }
    Str path = tab->filePath;
    FileState* fs = FileHistoryFindByPath(path);
    if (!fs) {
        fs = NewFileState(path);
        FileHistoryAppend(fs);
    }
    if (!fs->favorites) {
        return;
    }
    TempStr storedPos = StoredPagePosForPageTemp(win->ctrl, pageNo);
    for (Favorite* fav : *fs->favorites) {
        if (str::Eq(fav->pageNo, storedPos)) {
            return;
        }
    }
    TempStr pageLabel = win->ctrl->GetPageLabeTemp(pageNo);
    TempStr plainLabel = fmt("%d", pageNo);
    bool needsLabel = pageLabel && !str::Eq(plainLabel, pageLabel) && !win->ctrl->HasChapters();
    Str pl = needsLabel ? pageLabel : Str{};
    Favorite* fn = NewFavorite(storedPos, {}, pl);
    DisplayModel* dm = win->AsFixed();
    if (dm && dm->GetScrollState().page == pageNo) {
        ScrollState ss = dm->GetScrollState();
        fn->scrollPos = PointF((float)ss.x, (float)ss.y);
    }
    VecAppend(*fs->favorites, fn);
}

// Drive favorites on the already-open document for tests/issue-3744.ts.
// action: "add" | "goto" | "next" | "prev" | "page". pageNo is used by add/goto.
// orig has no favorites menu ids to report
bool ControlFavoritesMenu(MainWindow*, Str, TempStr*) {
    return false;
}

void ControlTogglePresentation(MainWindow* win) {
    ToggleFullScreen(win, win->AsFixed() != nullptr);
}

void ControlToggleFullScreen(MainWindow* win) {
    ToggleFullScreen(win, false);
}

// Reports sidebar vs canvas client x positions so tests can check SidebarOnRight.
static TempStr SidebarLayoutResultTemp(int* exitCodeOut) {
    str::Builder out;
    auto finish = [&](Str msg, int code) -> TempStr {
        out.Append(msg);
        out.AppendChar('\n');
        if (exitCodeOut) {
            *exitCodeOut = code;
        }
        return ToStrTemp(out);
    };

    if (len(gWindows) == 0) {
        return finish(StrL("NOTREADY no-window"), 2);
    }
    MainWindow* win = gWindows[0];
    if (!win || !win->hwndFrame) {
        return finish(StrL("NOTREADY no-window"), 2);
    }

    auto clientX = [&](HWND hwnd) -> int {
        if (!hwnd || !HwndIsVisible(hwnd)) {
            return -1;
        }
        return HwndScreenToClient(win->hwndFrame, HwndWindowRect(hwnd).TL()).x;
    };

    bool pref = gSettings && gSettings->sidebarOnRight;
    HWND side = win->sidebarPanel ? win->sidebarPanel->hwnd : nullptr;
    bool sideVis = side && HwndIsVisible(side);
    Str sideView = win->sidebarPanel ? SidebarViewToStr(win->sidebarPanel->view) : StrL("none");
    int sideX = clientX(side);
    int canvasX = clientX(win->hwndCanvas);
    return finish(fmt("OK pref=%d topVis=%d topX=%d canvasX=%d topView=%s", pref ? 1 : 0, sideVis ? 1 : 0, sideX,
                      canvasX, sideView),
                  0);
}

static void AppendHwndLayoutRect(str::Builder& out, MainWindow* win, Str name, HWND hwnd) {
    Rect rect;
    if (hwnd) {
        rect = hwnd == win->hwndFrame ? HwndWindowRect(hwnd) : ChildPosWithinParent(hwnd);
    }
    AppendLayoutRect(out, name, hwnd && HwndIsVisible(hwnd), rect);
}

static void AppendLayoutTree(str::Builder& out, Str path, ILayout* layout, int depth = 0) {
    if (!layout || depth > 64) {
        return;
    }
    Rect rect = layout->lastBounds;
    Kind kind = layout->GetKind();
    Str kindName = kind ? Str(kind) : StrL("none");
    out.Append(fmt("layout path=%s kind=%s visibility=%d rect=%d,%d,%d,%d\n", path, kindName,
                   (int)layout->GetVisibility(), rect.x, rect.y, rect.dx, rect.dy));
    int n = layout->LayoutChildCount();
    for (int i = 0; i < n; i++) {
        AppendLayoutTree(out, fmt("%s/%d", path, i), layout->LayoutChildAt(i), depth + 1);
    }
}

static TempStr LayoutInfoResultTemp(Str action, int* exitCodeOut) {
    str::Builder out;
    auto finish = [&](Str msg, int code) -> TempStr {
        out.Append(msg);
        if (exitCodeOut) {
            *exitCodeOut = code;
        }
        return ToStrTemp(out);
    };

    if (len(gWindows) == 0 || !gWindows[0] || !gWindows[0]->hwndFrame) {
        return finish(StrL("NOTREADY no-window\n"), 2);
    }
    MainWindow* win = gWindows[0];
    if (len(action) == 0 || str::EqI(action, StrL("get"))) {
        // report only
    } else if (str::EqI(action, StrL("start")) || str::EqI(action, StrL("reset"))) {
        gLayoutProbe.win = win;
        gLayoutProbe.count = 0;
        gLayoutProbe.active = true;
        gAfterLayout = MkFunc1Void(LayoutProbeNote);
    } else if (str::EqI(action, StrL("stop"))) {
        if (gLayoutProbe.active) {
            gAfterLayout = {};
            gLayoutProbe.active = false;
        }
    } else {
        return finish(fmt("ERROR unknown-action action=%s\n", action), 1);
    }

    bool watching = gLayoutProbe.active && gLayoutProbe.win == win;
    out.Append(fmt("OK count=%d watching=%d\n", gLayoutProbe.count, watching ? 1 : 0));
    AppendHwndLayoutRect(out, win, StrL("frame"), win->hwndFrame);
    AppendHwndLayoutRect(out, win, StrL("canvas"), win->hwndCanvas);
    AppendHwndLayoutRect(out, win, StrL("toolbar"), win->hwndToolbar);
    AppendHwndLayoutRect(out, win, StrL("tabs"), win->tabsCtrl ? win->tabsCtrl->hwnd : nullptr);
    AppendHwndLayoutRect(out, win, StrL("menu"), win->hwndMenuReBar);
    SidebarPanel* panels[] = {win->sidebarPanel, win->favoritesTabPanel};
    Str panelNames[] = {StrL("sidebar"), StrL("favoritesTab")};
    for (int i = 0; i < 2; i++) {
        AppendHwndLayoutRect(out, win, panelNames[i], panels[i] ? panels[i]->hwnd : nullptr);
    }
    AppendHwndLayoutRect(out, win, StrL("aiChat"), win->hwndAiChatBox);

    AppendLayoutTree(out, StrL("chrome"), win->chromeLayout);
    AppendLayoutTree(out, StrL("frameLayout"), win->frameLayout);
    AppendLayoutTree(out, StrL("caption"), win->captionLayout);
    for (int i = 0; i < 2; i++) {
        AppendLayoutTree(out, panelNames[i], panels[i] ? panels[i]->layout : nullptr);
    }
    AppendLayoutTree(out, StrL("aiChat"), win->aiChatLayout);
    AppendLayoutTree(out, StrL("homeSearch"), win->homeSearchLayout);

    DisplayModel* dm = win->AsFixed();
    if (dm) {
        out.Append(fmt("pages count=%d spacing=%d,%d\n", dm->PageCount(), dm->pageSpacing.dx, dm->pageSpacing.dy));
        // the page area: the viewport less windowMargin (overlay scrollbars widen the right one)
        Rect vp = dm->GetViewPort();
        WindowMargin& wm = dm->windowMargin;
        out.Append(
            fmt("viewport dx=%d dy=%d margin=%d,%d,%d,%d\n", vp.dx, vp.dy, wm.left, wm.top, wm.right, wm.bottom));
        int colPage = 0;
        int col = 0;
        if (dm->ReadsColumnsNow() && dm->CurrentColumn(&colPage, &col)) {
            Rect s = dm->CvtToScreen(colPage, dm->ColumnRect(colPage, col));
            out.Append(fmt("column page=%d col=%d screen=%d,%d,%d,%d\n", colPage, col, s.x, s.y, s.dx, s.dy));
        }
        int n = std::min(dm->PageCount(), 8);
        for (int pageNo = 1; pageNo <= n; pageNo++) {
            PageInfo* pi = dm->GetPageInfo(pageNo);
            if (!pi) {
                continue;
            }
            Rect p = pi->pos;
            Rect s = pi->pageOnScreen;
            out.Append(fmt("page n=%d shown=%d pos=%d,%d,%d,%d screen=%d,%d,%d,%d\n", pageNo, pi->isShown ? 1 : 0, p.x,
                           p.y, p.dx, p.dy, s.x, s.y, s.dx, s.dy));
        }
    }
    return finish({}, 0);
}

#if defined(SOLOKPDF_PDFIUM) && !defined(SUMATRA_NG)
static bool TakePrintMemory(PROCESS_MEMORY_COUNTERS_EX& counters) {
    counters.cb = sizeof(counters);
    return GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&counters, counters.cb);
}

// The control command runs on the UI thread. Keep the report outside the timed phases.
static void ProfilePrintPage(ControlRequest* req, EngineBase* engine, int pageNo) {
    bool edited = EngineMupdfPrintSource(engine) != nullptr;
    PROCESS_MEMORY_COUNTERS_EX before{}, copied{}, released{};
    bool memoryOk = TakePrintMemory(before);
    auto copyStart = TimeGet();
    EngineBase* clone = CreatePrintEngine(engine);
    auto copyEnd = TimeGet();
    if (!clone) {
        AppendTestResult(req, 1, StrL("print profile: clone failed"));
        return;
    }
    bool independent = clone != engine;
    memoryOk = TakePrintMemory(copied) && memoryOk;
    RenderPageArgs args(pageNo, 1.f, 0, nullptr, RenderTarget::Print);
    auto renderStart = TimeGet();
    Pixmap* pixmap = clone->RenderPage(args);
    auto renderEnd = TimeGet();
    bool rendered = pixmap != nullptr;
    FreePixmap(pixmap);
    SafeEngineRelease(&clone);
    auto releaseEnd = TimeGet();
    memoryOk = TakePrintMemory(released) && memoryOk;
    if (!memoryOk || !rendered) {
        AppendTestResult(req, 1,
                         memoryOk ? StrL("print profile: render failed") : StrL("print profile: counters failed"));
        return;
    }
    AppendTestResult(req, 0,
                     fmt("{\"pdfium\":%d,\"edited\":%d,\"independent\":%d,\"copyStart\":\"%lld\",\"copyEnd\":\"%lld\","
                         "\"renderStart\":\"%lld\",\"renderEnd\":\"%lld\",\"releaseEnd\":\"%lld\","
                         "\"before\":{\"privateBytes\":\"%llu\",\"workingSetBytes\":\"%llu\"},"
                         "\"copied\":{\"privateBytes\":\"%llu\",\"workingSetBytes\":\"%llu\"},"
                         "\"released\":{\"privateBytes\":\"%llu\",\"workingSetBytes\":\"%llu\"}}",
                         (int)(engine->kind == kindEnginePdfium), (int)edited, (int)independent, copyStart.QuadPart,
                         copyEnd.QuadPart, renderStart.QuadPart, renderEnd.QuadPart, releaseEnd.QuadPart,
                         (u64)before.PrivateUsage, (u64)before.WorkingSetSize, (u64)copied.PrivateUsage,
                         (u64)copied.WorkingSetSize, (u64)released.PrivateUsage, (u64)released.WorkingSetSize));
}
#endif

// QuadPoints of markup annotations on the current document (issue #6023).
static TempStr MarkupAnnotsResultTemp(Str action, int x, int y, int* exitCodeOut) {
    str::Builder out;
    auto finish = [&](Str msg, int code) -> TempStr {
        out.Append(msg);
        if (exitCodeOut) {
            *exitCodeOut = code;
        }
        return ToStrTemp(out);
    };
    if (len(gWindows) == 0 || !gWindows[0]) {
        return finish(StrL("NOTREADY no-window\n"), 2);
    }
    WindowTab* tab = gWindows[0]->CurrentTab();
    DisplayModel* dm = tab ? tab->AsFixed() : nullptr;
    EngineBase* engine = dm ? dm->GetEngine() : nullptr;
    if (!engine) {
        return finish(StrL("NOTREADY no-engine\n"), 2);
    }
    if (engine->HasAnnotationEditor() &&
        (engine->AnnotationEditor(EditorLoad::IfLoaded) || engine->HasPageAnnotations(dm->CurrentPageNo()))) {
        StartLoadingAnnotationsForUi(tab);
    }
    if (str::Eq(action, StrL("erase-ink"))) {
        AnnotationPlacementEraseAt(gWindows[0], Point(x, y));
    }
    if (str::Eq(action, StrL("finish-ink"))) {
        FinishInkAnnotationPlacement(gWindows[0]);
    }
    if (str::Eq(action, StrL("cancel-ink"))) {
        CancelAnnotationPlacement(gWindows[0]);
    }
    if (str::Eq(action, StrL("close-placement-hint"))) {
        CloseAnnotationPlacementHint(gWindows[0]);
    }
    // Follow a FileAttachment dest on the live page (issue #4276).
    if (str::Eq(action, StrL("open-embedded"))) {
        int pageNo = dm->CurrentPageNo();
        Vec<IPageElement*> els = engine->GetElements(pageNo);
        IPageDestination* dest = nullptr;
        for (IPageElement* el : els) {
            if (!el || !el->Is(kindPageElementDest)) {
                continue;
            }
            IPageDestination* d = el->AsLink();
            if (d && d->GetKind() == kindDestinationLaunchEmbedded) {
                dest = d;
                break;
            }
        }
        if (!dest) {
            return finish(StrL("ERROR no-embedded-dest\n"), 1);
        }
        gWindows[0]->ctrl->HandleLink(dest, gWindows[0]->linkHandler);
        return finish(StrL("OK\n"), 0);
    }
    Vec<Annotation*> annots;
    if (engine->HasAnnotationEditor() && engine->AnnotationEditor(EditorLoad::IfLoaded)) {
        EngineGetAnnotations(engine, annots);
    } else {
        EngineMupdfGetLoadedAnnotations(engine, annots);
    }
    int n = 0;
    for (Annotation* a : annots) {
        AnnotationType tp = Type(a);
        bool isMarkup = tp == AnnotationType::Highlight || tp == AnnotationType::Underline ||
                        tp == AnnotationType::Squiggly || tp == AnnotationType::StrikeOut;
        bool isShape = tp == AnnotationType::Square || tp == AnnotationType::Circle || tp == AnnotationType::Polygon ||
                       tp == AnnotationType::PolyLine || tp == AnnotationType::Ink;
        bool isStamp = tp == AnnotationType::Stamp;
        bool isRedact = tp == AnnotationType::Redact;
        bool isFileAttachment = tp == AnnotationType::FileAttachment;
        bool isFreeText = tp == AnnotationType::FreeText;
        if (!isMarkup && !isShape && !isStamp && !isRedact && !isFileAttachment && !isFreeText) {
            continue;
        }
        Str typeName = StrL("other");
        if (tp == AnnotationType::Highlight) {
            typeName = StrL("Highlight");
        } else if (tp == AnnotationType::Underline) {
            typeName = StrL("Underline");
        } else if (tp == AnnotationType::Squiggly) {
            typeName = StrL("Squiggly");
        } else if (tp == AnnotationType::StrikeOut) {
            typeName = StrL("StrikeOut");
        } else if (tp == AnnotationType::Square) {
            typeName = StrL("Square");
        } else if (tp == AnnotationType::Circle) {
            typeName = StrL("Circle");
        } else if (tp == AnnotationType::Polygon) {
            typeName = StrL("Polygon");
        } else if (tp == AnnotationType::PolyLine) {
            typeName = StrL("PolyLine");
        } else if (tp == AnnotationType::Ink) {
            typeName = StrL("Ink");
        } else if (tp == AnnotationType::Stamp) {
            typeName = StrL("Stamp");
        } else if (tp == AnnotationType::Redact) {
            typeName = StrL("Redact");
        } else if (tp == AnnotationType::FileAttachment) {
            typeName = StrL("FileAttachment");
        } else if (tp == AnnotationType::FreeText) {
            typeName = StrL("FreeText");
        }
        if (isRedact) {
            Vec<RectF> quads = GetQuadPointsAsRect(a);
            RectF r = GetRect(a);
            Rect screen = dm->CvtToScreen(PageNo(a), r);
            out.Append(fmt("type=%s page=%d quads=%d rect=%g,%g,%g,%g screen=%d,%d,%d,%d\n", typeName, PageNo(a),
                           len(quads), r.x, r.y, r.dx, r.dy, screen.x, screen.y, screen.dx, screen.dy));
            for (int i = 0; i < len(quads); i++) {
                RectF qr = quads[i];
                out.Append(fmt("rect=%g,%g,%g,%g\n", qr.x, qr.y, qr.dx, qr.dy));
            }
            n++;
            continue;
        }
        if (isShape || isStamp || isFileAttachment || isFreeText) {
            RectF r = GetRect(a);
            Rect screen = dm->CvtToScreen(PageNo(a), r);
            out.Append(fmt("type=%s page=%d rect=%g,%g,%g,%g screen=%d,%d,%d,%d\n", typeName, PageNo(a), r.x, r.y, r.dx,
                           r.dy, screen.x, screen.y, screen.dx, screen.dy));
            if (isFreeText) {
                out.Append(fmt("freeTextContents=%s\n", Contents(a)));
            }
            // the date as the comment card shows it (issue #6288)
            out.Append(fmt("annotDate=%s\n", FormatPdfDateLocalTimeTemp(ModificationDate(a))));
            // A closed polyline repeats its first vertex, so a test can tell an
            // open path from one closed with Ctrl+click (issue #6119). On its
            // own line: readers of the one above anchor at its end.
            if (tp == AnnotationType::PolyLine || tp == AnnotationType::Polygon) {
                Vec<PointF> pts = GetVertices(a);
                bool closed = len(pts) > 2 && pts[0] == VecLast(pts);
                out.Append(fmt("polyline vertices=%d closed=%d pts=", len(pts), closed ? 1 : 0));
                for (int i = 0; i < len(pts); i++) {
                    out.Append(fmt(i == 0 ? "%g,%g" : ";%g,%g", pts[i].x, pts[i].y));
                }
                out.Append(StrL("\n"));
            }
            if (tp == AnnotationType::Ink) {
                Vec<int> strokeCounts;
                Vec<PointF> points;
                GetInkList(a, strokeCounts, points);
                out.Append(fmt("ink strokes=%d points=%d opacity=%d width=%d\n", len(strokeCounts), len(points),
                               Opacity(a), BorderWidth(a)));
                // extent of the stroke points, without line width
                if (len(points) > 0) {
                    PointF lo = points[0];
                    PointF hi = points[0];
                    for (PointF p : points) {
                        lo = {std::min(lo.x, p.x), std::min(lo.y, p.y)};
                        hi = {std::max(hi.x, p.x), std::max(hi.y, p.y)};
                    }
                    out.Append(fmt("inkRect=%g,%g,%g,%g\n", lo.x, lo.y, hi.x - lo.x, hi.y - lo.y));
                }
            }
            n++;
            continue;
        }
        Vec<RectF> quads = GetQuadPointsAsRect(a);
        out.Append(fmt("type=%s page=%d quads=%d\n", typeName, PageNo(a), len(quads)));
        out.Append(StrL("color="));
        SerializePdfColor(GetColor(a), out);
        out.Append(StrL("\n"));
        for (int i = 0; i < len(quads); i++) {
            RectF r = quads[i];
            out.Append(fmt("rect=%g,%g,%g,%g\n", r.x, r.y, r.dx, r.dy));
            Rect screen = dm->CvtToScreen(PageNo(a), r);
            out.Append(fmt("screen=%d,%d,%d,%d\n", screen.x, screen.y, screen.dx, screen.dy));
        }
        n++;
    }
    out.Append(fmt("n=%d\n", n));
    out.Append(fmt("annotations=%d\n", len(annots)));
    {
        int textLen = 0;
        Str pageText = engine->GetTextForPage(1, &textLen);
        str::Builder collapsed;
        bool space = false;
        for (int i = 0; i < len(pageText); i++) {
            char c = pageText.s[i];
            if (c == '\r' || c == '\n' || c == '\t') {
                if (!space && len(collapsed) > 0) {
                    collapsed.AppendChar(' ');
                    space = true;
                }
                continue;
            }
            collapsed.AppendChar(c);
            space = false;
        }
        out.Append(fmt("page1text=%s\n", ToStrTemp(collapsed)));
    }
    int canUndo = EngineCanUndoRedo(engine, UndoDir::Undo, EngineWait::Wait) ? 1 : 0;
    int canRedo = EngineCanUndoRedo(engine, UndoDir::Redo, EngineWait::Wait) ? 1 : 0;
    int modified = EngineHasUnsavedAnnotations(engine) ? 1 : 0;
    out.Append(fmt("undo canUndo=%d canRedo=%d modified=%d\n", canUndo, canRedo, modified));
    out.Append(fmt("userRedact=%d\n", (int)EngineHasUserRedactMarks(engine)));
    NotificationWnd* actionNotif = GetNotificationForGroup(gWindows[0]->hwndCanvas, kNotifActionResponse);
    out.Append(fmt("actionNotification=%s\n", actionNotif ? NotificationGetMessageTemp(actionNotif) : Str{}));
    bool hasNotification = GetNotificationForGroup(gWindows[0]->hwndCanvas, kNotifAnnotation) != nullptr;
    bool selectedHover = tab->selectedAnnotation && tab->selectedAnnotation == gWindows[0]->annotationUnderCursor;
    Annotation* sel = tab->selectedAnnotation;
    Rect selScreen = sel ? dm->CvtToScreen(PageNo(sel), GetRect(sel)) : Rect{};
    out.Append(fmt("state selected=%d hover=%d notification=%d selectedHover=%d selectedScreen=%d,%d,%d,%d\n",
                   sel ? 1 : 0, gWindows[0]->annotationUnderCursor ? 1 : 0, hasNotification ? 1 : 0,
                   selectedHover ? 1 : 0, selScreen.x, selScreen.y, selScreen.dx, selScreen.dy));
    out.Append(AnnotEditToolbarStateTemp(gWindows[0]));
    out.Append(AnnotColorPopupStateTemp());
    out.Append(AnnotFilterToolbarStateTemp(gWindows[0]));
    out.Append(FreeTextInPlaceEditStateTemp(gWindows[0]));
    out.Append(AnnotationPlacementStateTemp(gWindows[0]));
    return finish({}, 0);
}

struct ShownOwnedPopups {
    HWND owner = nullptr;
    Vec<HWND> hwnds;
};

static BOOL CALLBACK CollectShownOwned(HWND hwnd, LPARAM lp) {
    auto* d = (ShownOwnedPopups*)lp;
    if (GetWindow(hwnd, GW_OWNER) == d->owner && HwndIsOnScreen(hwnd)) {
        VecAppend(d->hwnds, hwnd);
    }
    return TRUE;
}

// where the focus goes as the frame's popups hide for its minimize
enum class MinimizeFocus {
    // where it was, as on a desktop without a foreground window
    Kept,
    // out of the app: on an interactive desktop Windows activates another app's window
    Away,
    // where Windows moves it off the active popup it hides on an interactive desktop: to
    // the frame, or out of the app when a modal dialog disabled the frame
    Frame,
};

// Another app's window for MinimizeFocus::Away, never shown. Of a class not the app's,
// so the owned popups layer doesn't count it as one of the app's windows. Activating it
// takes the focus without a SetFocus() (it skips DefWindowProc's on WM_ACTIVATE), as a
// move to another thread's window does, and leaves the UI thread without an active
// window of its own, as on an interactive desktop
static HWND gAwayWnd = nullptr;
static WNDPROC gAwayStaticProc = nullptr;

static LRESULT CALLBACK AwayWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_ACTIVATE) {
        return 0;
    }
    return CallWindowProcW(gAwayStaticProc, hwnd, msg, wp, lp);
}

static HWND AwayWindow() {
    if (gAwayWnd) {
        return gAwayWnd;
    }
    DWORD exStyle = WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;
    gAwayWnd = CreateWindowExW(exStyle, L"STATIC", L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, nullptr, nullptr);
    gAwayStaticProc = (WNDPROC)SetWindowLongPtrW(gAwayWnd, GWLP_WNDPROC, (LONG_PTR)AwayWndProc);
    return gAwayWnd;
}

// A dialog of a class not the app's (a MessageBox, a file dialog) on the UI thread,
// owned by the frame or not. It takes the focus with its activation, as a dialog does
static HWND gDialogWnd = nullptr;

static void CloseDialogForTest() {
    if (gDialogWnd) {
        DestroyWindow(gDialogWnd);
        gDialogWnd = nullptr;
    }
}

static void ShowDialogForTest(HWND owner) {
    CloseDialogForTest();
    gDialogWnd =
        CreateWindowExW(WS_EX_TOOLWINDOW, L"STATIC", L"", WS_POPUP, 0, 0, 1, 1, owner, nullptr, nullptr, nullptr);
    ShowWindow(gDialogWnd, SW_SHOWNA);
    SetFocus(gDialogWnd);
}

static HWND ShownOwnedForTest(HWND frame) {
    ShownOwnedPopups shown;
    shown.owner = frame;
    EnumThreadWindows(GetCurrentThreadId(), CollectShownOwned, (LPARAM)&shown);
    return len(shown.hwnds) > 0 ? shown.hwnds[0] : nullptr;
}

static void FocusOwnedForTest(HWND frame) {
    HWND hwnd = ShownOwnedForTest(frame);
    HWND focus = GetFocus();
    if (hwnd && focus != hwnd && !IsChild(hwnd, focus)) {
        HwndSetFocus(hwnd);
    }
}

// MinimizeFocus::Frame / Away: the frame, how often the focus moved to it and how
// often the activation left the app
static HWND gFocusToFrame = nullptr;
static MinimizeFocus gHideFocus = MinimizeFocus::Kept;
static int gFocusedFrame = 0;
static int gLeftApp = 0;

// Windows activates another app's window: Away's stand-in, else one the app doesn't
// know. Activated and destroyed, it leaves the thread without an active window.
static void ActivationLeavesApp(MinimizeFocus focus) {
    TraceFocus(StrL("handoff-begin"), gFocusToFrame);
    if (focus == MinimizeFocus::Away) {
        SetActiveWindow(AwayWindow());
    } else {
        HWND other =
            CreateWindowExW(WS_EX_TOOLWINDOW, L"STATIC", L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, nullptr, nullptr);
        SetActiveWindow(other);
        DestroyWindow(other);
    }
    gAppInBackground = true;
    gLeftApp++;
    TraceFocus(StrL("handoff-end"), gFocusToFrame);
}

// As Windows hides the frame's popup with the focus, it activates the next window: the
// frame, or another app's when a modal dialog disabled the frame. On an interactive
// desktop Windows does it after the hide (WM_WINDOWPOSCHANGED) but within the popup's
// WM_SHOWWINDOW; the hidden desktop has no foreground and keeps it. The frame isn't
// iconic yet (a minimized window can't take the focus). Away's stand-in takes the
// activation from an enabled frame after the minimize.
static LRESULT CALLBACK HideActivationHook(int code, WPARAM wp, LPARAM lp) {
    auto* m = (CWPRETSTRUCT*)lp;
    bool hidden = code == HC_ACTION && m->message == WM_WINDOWPOSCHANGED &&
                  (((WINDOWPOS*)m->lParam)->flags & SWP_HIDEWINDOW) && GetWindow(m->hwnd, GW_OWNER) == gFocusToFrame;
    HWND focus = GetFocus();
    if (hidden) {
        TraceFocus(StrL("hide-hook"), m->hwnd);
    }
    if (!hidden || !focus || (focus != m->hwnd && !IsChild(m->hwnd, focus))) {
        return CallNextHookEx(nullptr, code, wp, lp);
    }
    if (!IsWindowEnabled(gFocusToFrame)) {
        ActivationLeavesApp(gHideFocus);
    } else if (gHideFocus == MinimizeFocus::Frame) {
        SetFocus(gFocusToFrame);
        gFocusedFrame += GetFocus() == gFocusToFrame ? 1 : 0;
    }
    return CallNextHookEx(nullptr, code, wp, lp);
}

// Minimizes the frame on the UI thread, so the order the anchor layer sees is fixed.
// Windows hides the frame's popups before the frame goes iconic; with "anchor-first"
// they are then shown again while it is minimized, as their owners can when another
// thread's minimize lets this one paint. The anchor layer's syncs run after this.
// Returns how many were shown again, -1 for an unknown order.
static int MinimizeFrameForTest(HWND frame, Str order, MinimizeFocus focus) {
    gFocusedFrame = 0;
    gLeftApp = 0;
    if (str::Eq(order, StrL("restore"))) {
        TraceFocus(StrL("restore-begin"), frame);
        ShowWindow(frame, SW_SHOWNOACTIVATE);
        TraceFocus(StrL("restore-end"), frame);
        return 0;
    }
    bool reshow = str::Eq(order, StrL("anchor-first"));
    if (!reshow && !str::Eq(order, StrL("os-first"))) {
        return -1;
    }
    ShownOwnedPopups shown;
    shown.owner = frame;
    EnumThreadWindows(GetCurrentThreadId(), CollectShownOwned, (LPARAM)&shown);
    HHOOK hook = nullptr;
    if (focus != MinimizeFocus::Kept && !gAppInBackground) {
        gFocusToFrame = frame;
        gHideFocus = focus;
        hook = SetWindowsHookExW(WH_CALLWNDPROCRET, HideActivationHook, nullptr, GetCurrentThreadId());
    }
    TraceFocus(StrL("minimize-begin"), frame);
    ShowWindow(frame, SW_SHOWMINNOACTIVE);
    TraceFocus(StrL("minimize-end"), frame);
    if (hook) {
        UnhookWindowsHookEx(hook);
    }
    // in the background another app has the activation already
    if (focus == MinimizeFocus::Away && !gAppInBackground) {
        TraceFocus(StrL("away-begin"), frame);
        SetActiveWindow(AwayWindow());
        TraceFocus(StrL("away-end"), frame);
    }
    if (!reshow) {
        return 0;
    }
    for (HWND hwnd : shown.hwnds) {
        uint flags = SWP_SHOWWINDOW | SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER;
        TraceFocus(StrL("reshow-begin"), hwnd);
        SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, flags);
        TraceFocus(StrL("reshow-end"), hwnd);
    }
    return len(shown.hwnds);
}

// What the owner of the popup does to hide it, as the user's actions reach it.
static bool HidePopupForTest(MainWindow* win, Str popup) {
    if (str::Eq(popup, StrL("find"))) {
        HideFindBar(win);
    } else if (str::Eq(popup, StrL("autoscroll"))) {
        ReadingAutoScrollStop(win);
    } else if (str::Eq(popup, StrL("readaloud"))) {
        ReadAloudPlaybackBarHide(win);
    } else if (str::Eq(popup, StrL("selection"))) {
        // Esc twice: out of keyboard selection, then the selection goes
        StopSelectTextWithKeyboard(win);
        DeleteOldSelectionInfo(win, true);
    } else if (str::Eq(popup, StrL("card"))) {
        HideAnnotationTextPopup(win);
    } else if (str::Eq(popup, StrL("annotation")) && win->CurrentTab()) {
        SetSelectedAnnotation(win->CurrentTab(), nullptr);
    } else if (str::Eq(popup, StrL("filter"))) {
        HideAnnotFilterWindow(win);
    } else if (str::Eq(popup, StrL("help"))) {
        CloseKeyboardHelp();
    } else {
        return false;
    }
    return true;
}

enum class ControlCmd : u16 {
    Ping = 1,
    Quit = 2,
    TestSynctex = 10,
    TestSearch = 11,
    TestDest = 12,
    TestNamedDest = 13,
    TestChm = 14,
    TestSelectionTranslate = 15,
    TestTripleClickLineSelect = 16,
    TestContextMenuSelection = 17,
    TestGoToFindMatch = 18,
    // IDs 19-21 unused (reserved on the -dbg-control wire protocol; do not renumber).
    // Assign new test commands starting at 23.
    TestInverseSearch = 22,
    TestImageResizeArrowKey = 23,
    TestFindResultPageColumnClip = 24,
    TestScrollToLink = 26,
    TestPageInfoOverlay = 28,
    TestGetToc = 29,
    TestPageLinks = 30,
    TestWindowStateDuringLoad = 31,
    TestTocNavigate = 32,
    TestMarkdownTocNavigate = 33,
    TestFavoriteNav = 34,
    TestToolbarButtons = 35,
    TestKeyboardLinkFollow = 36,
    TestFindResultsOrder = 37,
    TestClickClearsSelection = 38,
    TestRectSelectionDrag = 39,
    TestSelectTextKeyboard = 40,
    TestAIChat = 41,
    TestAIChatReplay = 42,
    TestMarkdownFollowLink = 43,
    TestHomeListRows = 44,
    TestPageComments = 45,
    TestAdvSettingsRows = 46,
    TestDestZoomNav = 47,
    TestAnnotEditorLayout = 48,
    TestDisplayMode = 49,
    TestSidebarLayout = 50,
    TestCadEnhanceColors = 51,
    TestFindPageRange = 52,
    TestDocumentFontList = 53,
    WaitRenderIdle = 54,
    SetNotificationsEnabled = 55,
    TestHomeSelection = 56,
    TestImageRenderEdges = 57,
    TestInsertImage = 58,
    TestRenderPageColors = 59,
    TestListSigningCerts = 60,
    TestSignDocument = 61,
    TestGetPolicies = 62,
    TestPageBoxes = 63,
    TestDocumentSignatures = 64,
    TestCommandPalette = 65,
    TestFindHistory = 66,
    TestImageResizeEdges = 67,
    TestLinkDestHighlight = 68,
    TestConvertToImages = 69,
    TestLayout = 70,
    // "hidden", "state", ["window", hwnd, dpi]: deliver a DPI change to hwnd,
    // "browser": open the manual's window on a blank page
    TestDpi = 71,
    TestSelectionVars = 72,
    TestSelectionToolbar = 73,
    TestMarkupAnnots = 74,
    TestCmykImageSave = 75,
    TestFindWindowContents = 77,
    TestFindUiState = 78,
    TestRenderViewPrint = 79,
    TestReadAloudPlaybackBar = 80,
    TestRotatedTextMouseDrag = 81,
    TestChapterInfo = 82,
    TestGoToLocation = 83,
    TestTocSidebarNav = 84,
    TestSelectionSurvivesRenumber = 85,
    TestConvertToPdf = 86,
    TestInvokeCommand = 87,
    TestCurrentTab = 88,
    TestCommandVisibility = 89,
    TestExtractPages = 90,
    TestAnnotFilter = 91,
    TestCanvasFlags = 92,
    CrashMe = 93,
    TestDocumentProperties = 94,
    TestHiddenTabGoToPage = 95,
    TestSaveSelectionAsImage = 96,
    TestReadingAutoScroll = 97,
    TestReadingBar = 98,
    TestSeedTextSelection = 99,
    TestTtsEngineCrash = 100,
    StopPerfLog = 102,
    WaitSessionRestored = 103,
    TestNavFiles = 104,
    TestSaveFileAs = 105,
    TestImageOrientation = 106,
    TestTtsPumpOnSpeak = 107,
    TestRenderSelections = 108,
    TestToggleFormButton = 109,
    ResolveUnsavedChanges = 110,
    TestRefHover = 111,
    TestPageInfo = 112,
    TestSidebarThumbnails = 113,
    TestFrameNcStrips = 114,
    TestMergePdf = 115,
    TestWheelWhileClosing = 116,
    TestQuitProcess = 130,
    TestRenameFile = 131,
    TestChapterLayoutHold = 133,
    // the path the next Save As takes, without its dialog
    TestSaveFileName = 134,
    // places the signature being placed at a canvas point (pixels), as a click does
    TestPlaceSignature = 135,
    // Run PDF Script's drawn buttons: examples, pick <idx>, add, remove, run
    TestPdfScript = 136,
    // visible virtual controls (kind, name, text, client rect), or the one under a point
    TestVirtTree = 137,
    // [brightness, contrast] applied to the current file as the Brightness /
    // Contrast dialog's OK does; returns the current values
    TestPageAdjust = 138,
    // urls the current markdown document's browser view was served
    TestMarkdownServed = 139,
    // the current document: from a temporary folder?, its notification, its path
    TestTemporaryFile = 140,
    // [x, y] frame client point the auto-hide sidebar takes as the cursor; x < 0 clears
    TestSidebarCursor = 141,
    // [destPath, pageSizeIdx, fontSize]: Convert EPUB to PDF without its dialog
    TestConvertEpubToPdf = 142,
    // [path, pageNo]: image element rects of a page
    TestPageImages = 143,
    // the first window's page and scroll position
    TestScrollState = 144,
    TestDrawRectSelection = 145,
    TestEutlUpdate = 146,
    TestFetchRevocation = 147,
    // [action]: the state of the signature bar, panel, marks and dialog
    TestSignatureStatus = 148,
    // the first window's tab widths, one "dx=<n> text=<title>" line per tab
    TestTabWidths = 149,
    // [url, dir]: Open from URL as the dialog's Download starts it
    TestOpenFromUrl = 150,
    // [srcWin, tabIdx, dstWin]: move a tab as a drag does (-1 = new window);
    // tabIdx < 0 only lists every window's tabs
    TestMigrateTab = 151,
    // [action]: "toggle <row>" or "show", then the Layers view's rows
    TestLayers = 152,
    // [word]: drag-select it from edge to edge, then the selected text
    TestSelectWordEdges = 153,
    // the word count notification's text
    TestWordCount = 154,
    // the page info tip's text
    TestPageInfoText = 155,
    // the page info bar: where it is, the canvas, its text
    TestPageInfoBar = 156,
    // the Show Selected Text notification's text
    TestSelectedText = 157,
    // the bookmarks tree's visible rows and their heights
    TestTocRows = 158,
    // [action, pageNo, x, y, ...]: drives the Measure tool
    TestMeasurement = 159,
    // [action, pageNo, imageIdx, path]: replace / edit an image embedded in the PDF
    TestImageReplace = 160,
    // 161, 162: ng only (TestPerfStats, TestOverlayState); tests/lint-control-ids.ts
    // checks ids mean the same command in both apps and tests/control.ts
    // [timeoutMs]: blocks until the home page painted after startup
    WaitHomePainted = 163,
    // [idx]: select tab idx; idx < 0 only reports the current tab and count
    TestSelectTab = 164,
    // SolokPDF (orig only)
    TestShortcutsDialog = 165,
    TestVimKeys = 166,
    TestSetFormField = 167,
    TestDocumentJsOpen = 168,
    TestCurrentPdf = 169,
    // every command's visibility on a surface, one "CmdName vis" line each
    TestAllCommandVisibility = 170,
    TestCursorPosition = 171,
    TestClipboardText = 172,
    TestFocusState = 173,
    TestClipboardFormat = 174,
    TestActivationTrace = 175,
    TestControllerDelete = 176,
    // parks a thread inside the loader for good, as one suspended mid-LoadLibrary
    TestParkInLoader = 177,
    // open windows' colors against the palette; "set <theme>" first switches theme;
    // "frame-paints": native chrome frames painted so far (ChromeCtrl.h);
    // "text-trims": the texts drawn with an "…" so far, one per line (Gfx.h)
    TestThemeWindows = 178,
    // minimizes ("os-first" / "anchor-first") or restores ("restore") the frame on the UI thread;
    // a second argument "away" takes the focus out of the app as the popups hide, "frame" to the frame.
    // "hide <popup>" has the popup's owner hide it (HidePopupForTest)
    TestMinimizeFrame = 179,
    TestCrashHandler = 180,
    // "open": the manual's window on a test page; "eval <js>": a script's result there
    TestManual = 181,
};

static_assert((u16)ControlCmd::Quit == (u16)ControlFrameCmd::Quit);
static_assert((u16)ControlCmd::WaitRenderIdle == (u16)ControlFrameCmd::WaitRenderIdle);
static_assert((u16)ControlCmd::CrashMe == (u16)ControlFrameCmd::CrashMe);
static_assert((u16)ControlCmd::WaitSessionRestored == (u16)ControlFrameCmd::WaitSessionRestored);

bool ParseArg(PacketReader& r, ControlArg** argOut) {
    u16 typeRaw = 0;
    if (!r.ReadU16(typeRaw)) {
        return false;
    }
    ControlArgType type = (ControlArgType)typeRaw;
    if (type == ControlArgType::End) {
        *argOut = nullptr;
        return true;
    }

    ControlArg* arg = new ControlArg();
    arg->type = type;
    if (type == ControlArgType::Int32) {
        u32 v = 0;
        if (!r.ReadU32(v)) {
            DeleteControlArg(arg);
            return false;
        }
        arg->intVal = (i32)v;
    } else if (type == ControlArgType::Bytes) {
        u32 n = 0;
        if (!r.ReadU32(n)) {
            DeleteControlArg(arg);
            return false;
        }
        arg->bytes = AllocArray<u8>((int)n + 1);
        arg->bytesLen = n;
        if (!r.ReadBytes(arg->bytes, n)) {
            DeleteControlArg(arg);
            return false;
        }
    } else if (type == ControlArgType::String) {
        u32 n = 0;
        if (!r.ReadU32(n)) {
            DeleteControlArg(arg);
            return false;
        }
        char* strBuf = AllocArray<char>((int)n + 1);
        if (!r.ReadBytes((u8*)strBuf, n)) {
            DeleteControlArg(arg);
            return false;
        }
        arg->str = Str(strBuf, (int)n);
        u8 zero = 1;
        if (!r.ReadBytes(&zero, 1) || zero != 0) {
            DeleteControlArg(arg);
            return false;
        }
    } else if (type == ControlArgType::List) {
        u16 count = 0;
        if (!r.ReadU16(count)) {
            DeleteControlArg(arg);
            return false;
        }
        arg->list = new Vec<ControlArg*>();
        if (!ParseArgList(r, arg->list, true, count)) {
            DeleteControlArg(arg);
            return false;
        }
    } else {
        DeleteControlArg(arg);
        return false;
    }
    *argOut = arg;
    return true;
}

static Str FocusWindowName(HWND hwnd, MainWindow* win) {
    if (!hwnd) {
        return StrL("none");
    }
    if (win && hwnd == win->hwndFrame) {
        return StrL("frame");
    }
    if (win && hwnd == win->hwndCanvas) {
        return StrL("canvas");
    }
    if (win && win->pageEdit && hwnd == win->pageEdit->hwnd) {
        return StrL("page-box");
    }
    // a virtual control of the AI chat panel, by its name ("chat:Send")
    VirtCtrl* chatFocus = win && hwnd == win->hwndAiChatBox ? AIChatVirtFocus(win) : nullptr;
    if (chatFocus) {
        return fmt("chat:%s", chatFocus->name);
    }
    HWND root = HwndRootOwner(hwnd);
    if (win && root != win->hwndFrame && FindMainWindowByHwnd(root)) {
        return StrL("other-window");
    }
    if (hwnd == gAwayWnd) {
        return StrL("away");
    }
    if (hwnd == gDialogWnd) {
        return StrL("dialog");
    }
    if (CommandPaletteHwndForAccelerator(hwnd)) {
        return StrL("palette");
    }
    char cls[64]{};
    GetClassNameA(hwnd, cls, dimofi(cls));
    if (str::Eq(Str(cls), StrL("SUMATRA_ABOUT_HOVER"))) {
        return StrL("about");
    }
    GetClassNameA(GetAncestor(hwnd, GA_ROOT), cls, dimofi(cls));
    if (str::Eq(Str(cls), StrL("SumatraAnnotTextPopup"))) {
        return StrL("card");
    }
    if (str::Eq(Str(cls), StrL("SumatraAnnotEditToolbar"))) {
        return StrL("annot-toolbar");
    }
    if (win && IsFindWindowVisible(win) && win->findEdit && IsChild(win->findEdit->hwnd, hwnd)) {
        return StrL("find-window");
    }
    if (win && GetWindow(GetAncestor(hwnd, GA_ROOT), GW_OWNER) == win->hwndFrame) {
        return StrL("owned");
    }
    if (str::Eq(HwndGetClassName(hwnd), StrL("Edit"))) {
        return StrL("other-edit");
    }
    return StrL("other");
}

// Use the file dialog protocol; its child controls differ between Windows versions.
static TempStr AcceptSaveDialog(Str path, int* exitCodeOut) {
    *exitCodeOut = 1;
    MainWindow* win = len(gWindows) > 0 ? gWindows[0] : nullptr;
    if (!gForTesting || !win || len(path) == 0) {
        return StrL("ERROR requires a testing window and target path");
    }
    TempWStr target = ToWStrTemp(path);
    if (len(target) >= MAX_PATH) {
        return StrL("ERROR save-dialog path too long");
    }
    HWND dialog = GetLastActivePopup(win->hwndFrame);
    DWORD pid = 0;
    GetWindowThreadProcessId(dialog, &pid);
    *exitCodeOut = 2;
    if (dialog == win->hwndFrame || pid != GetCurrentProcessId() || !IsWindowVisible(dialog) ||
        !str::Eq(HwndGetClassName(dialog), StrL("#32770"))) {
        return StrL("NOTREADY no-save-dialog");
    }

    SendMessageW(dialog, CDM_SETCONTROLTEXT, edt1, (LPARAM)CWStrTemp(target));
    WCHAR filePath[MAX_PATH]{};
    LRESULT count = SendMessageW(dialog, CDM_GETFILEPATH, dimof(filePath), (LPARAM)filePath);
    if (count < 1 || count > dimofi(filePath)) {
        return fmt("NOTREADY save-dialog result=%d", (int)count);
    }
    WStr selected(filePath, (int)count - 1);
    if (!wstr::EqI(selected, target)) {
        return fmt("NOTREADY save-dialog path='%s'", ToUtf8Temp(selected));
    }

    PostMessageW(dialog, WM_COMMAND, IDOK, 0);
    *exitCodeOut = 0;
    return StrL("accepted");
}

// "kill-moves-focus": an owner that moves the focus to the canvas on WM_KILLFOCUS at
// once; gKillMoved counts the moves that took
static HWND gKillMovesTo = nullptr;
static int gKillMoved = 0;

static LRESULT CALLBACK KillMovesFocusProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR) {
    if (msg != WM_KILLFOCUS) {
        return DefSubclassProc(hwnd, msg, wp, lp);
    }
    RemoveWindowSubclass(hwnd, KillMovesFocusProc, id);
    LRESULT res = DefSubclassProc(hwnd, msg, wp, lp);
    HwndSetFocus(gKillMovesTo);
    gKillMoved += GetFocus() == gKillMovesTo ? 1 : 0;
    return res;
}

static LRESULT CALLBACK CloseOnEditDestroyProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id,
                                               DWORD_PTR editor) {
    if (msg == WM_PARENTNOTIFY && LOWORD(wp) == WM_DESTROY && (DWORD_PTR)lp == editor) {
        RemoveWindowSubclass(hwnd, CloseOnEditDestroyProc, id);
        if (MainWindow* win = FindMainWindowByHwnd(hwnd)) {
            CloseCurrentTab(win, false);
        }
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
}

static Str CaretName(MainWindow* win) {
    GUITHREADINFO gti{};
    gti.cbSize = sizeof(gti);
    GetGUIThreadInfo(GetCurrentThreadId(), &gti);
    if (gti.hwndCaret && gti.hwndCaret == GetFocus()) {
        return StrL("focus");
    }
    return FocusWindowName(gti.hwndCaret, win);
}

enum class TestActivation {
    Focus,
    // the focus is where the activation left it, for the click that activated it
    NoFocus,
};

// Activates the window like a user would, past the foreground lock: the app is in the
// foreground.
static void ActivateForTest(HWND hwndFrame, TestActivation how = TestActivation::Focus) {
    TraceFocus(StrL("activate-begin"), hwndFrame);
    gTestActivating = true;
    gAppInBackground = false;
    HWND fg = GetForegroundWindow();
    DWORD fgThread = fg ? GetWindowThreadProcessId(fg, nullptr) : 0;
    DWORD uiThread = GetCurrentThreadId();
    bool attached = fgThread && fgThread != uiThread && AttachThreadInput(uiThread, fgThread, TRUE);
    SetForegroundWindow(hwndFrame);
    SetActiveWindow(hwndFrame);
    if (how == TestActivation::Focus) {
        SetFocus(hwndFrame);
    }
    if (attached) {
        AttachThreadInput(uiThread, fgThread, FALSE);
    }
    gTestActivating = false;
    TraceFocus(StrL("activate-end"), hwndFrame);
}

static bool PostTestClientClick(HWND target, LPARAM at) {
    if (GetWindowThreadProcessId(target, nullptr) != GetCurrentThreadId()) {
        return false;
    }
    Point pt = HwndClientToScreen(target, {GET_X_LPARAM(at), GET_Y_LPARAM(at)});
    SetTestCursorPosition(pt);
    LRESULT hit = SendMessageW(target, WM_NCHITTEST, 0, MAKELPARAM(pt.x, pt.y));
    if (hit != HTCLIENT) {
        return false;
    }
    HWND root = GetAncestor(target, GA_ROOT);
    LRESULT action = MA_NOACTIVATE;
    if (root != GetActiveWindow()) {
        action = SendMessageW(target, WM_MOUSEACTIVATE, (WPARAM)root, MAKELPARAM(hit, WM_LBUTTONDOWN));
        TraceFocus(StrL("mouse-activate"), target, action);
    }

    // Queue the click before activation handlers post their follow-up work.
    bool eatDown = action == MA_ACTIVATEANDEAT || action == MA_NOACTIVATEANDEAT;
    if (!eatDown && !PostMessageW(target, WM_LBUTTONDOWN, MK_LBUTTON, at)) {
        return false;
    }
    if (!PostMessageW(target, WM_LBUTTONUP, 0, at)) {
        return false;
    }
    TraceFocus(StrL("click-posted"), target, at);
    if (action == MA_ACTIVATE || action == MA_ACTIVATEANDEAT) {
        ActivateForTest(root, TestActivation::NoFocus);
    }
    return true;
}

#if IS_DEBUG || defined(SOLOKPDF_PDFIUM)
static void CompleteChatEval(ControlRequest* req, Str result) {
    AppendTestResult(req, result ? 0 : 1, result ? result : StrL("WebView2 did not evaluate the script"));
    req->done.Set();
}
#endif

static void ExecuteControlRequest(ControlRequest* req) {
    // test commands create engines, which need GDI+ and a few gSettings fields
    AutoGdiPlusShutdown gdiPlus;
    EnsureTestSettings();

    switch ((ControlCmd)req->cmd) {
        case ControlCmd::Ping:
            AppendArgString(req->results, StrL("pong"));
            AppendArgEnd(req->results);
            break;

        // Quit never waits on the "Unsaved changes" prompt: a test that wants
        // its changes kept saves them first (ResolveUnsavedChanges).
        case ControlCmd::Quit:
            DiscardUnsavedChangesInAllTabs();
            AppendArgInt(req->results, 0);
            AppendArgEnd(req->results);
            PostAppExit();
            break;

        case ControlCmd::ResolveUnsavedChanges: {
            Str action = StringArg(req, 0);
            Str path = StringArg(req, 1);
            int exitCode = 0;
            Str res = ResolveUnsavedChangesResultTemp(action, path, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestPageInfo: {
            int exitCode = 0;
            Str res = PageInfoResultTemp(&exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestFrameNcStrips: {
            int exitCode = 0;
            Str res = FrameNcStripsResultTemp(&exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestSidebarThumbnails: {
            int exitCode = 0;
            Str res = SidebarThumbnailsResultTemp(&exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestWheelWhileClosing: {
            int exitCode = 0;
            Str res = WheelWhileClosingResultTemp(&exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestMergePdf: {
            // action, arg, n: see MergePdfResultTemp()
            Str action = StringArg(req, 0);
            Str arg = StringArg(req, 1);
            i32 n = 0;
            IntArg(req, 2, n);
            int exitCode = 0;
            Str res = MergePdfResultTemp(action, arg, n, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestRefHover: {
            // optional: "show", x, y (canvas point of a link)
            Str action = StringArg(req, 0);
            i32 x = 0;
            i32 y = 0;
            IntArg(req, 1, x);
            IntArg(req, 2, y);
            int exitCode = 0;
            Str res = RefHoverResultTemp(action, x, y, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        // A notification covers part of the document for a couple of seconds,
        // so a test that reads pixels either waits it out or turns them off.
        case ControlCmd::SetNotificationsEnabled: {
            i32 enabled = 0;
            if (!IntArg(req, 0, enabled)) {
                AppendError(req, StrL("SetNotificationsEnabled expects int enabled"));
                break;
            }
            SetNotificationsEnabled(enabled != 0);
            AppendTestResult(req, 0, enabled ? StrL("OK enabled") : StrL("OK disabled"));
            break;
        }

        case ControlCmd::TestSynctex: {
            i32 line = 0;
            Str pdf = StringArg(req, 0);
            Str src = StringArg(req, 1);
            if (len(pdf) == 0 || len(src) == 0 || !IntArg(req, 2, line)) {
                AppendError(req, StrL("TestSynctex expects string pdf, string source, int line"));
                break;
            }
            AppendTestResult(req, 0, SynctexResultTemp(pdf, src, line));
            break;
        }

        case ControlCmd::TestInverseSearch: {
            i32 page = 0, x = 0, y = 0;
            Str pdf = StringArg(req, 0);
            if (len(pdf) == 0 || !IntArg(req, 1, page) || !IntArg(req, 2, x) || !IntArg(req, 3, y)) {
                AppendError(req, StrL("TestInverseSearch expects string pdf, int page, int x, int y"));
                break;
            }
            AppendTestResult(req, 0, InverseSearchResultTemp(pdf, page, x, y));
            break;
        }

        case ControlCmd::TestSearch: {
            Str pdf = StringArg(req, 0);
            Str needle = StringArg(req, 1);
            Str password = StringArg(req, 2);
            if (len(pdf) == 0 || len(needle) == 0) {
                AppendError(req, StrL("TestSearch expects string pdf, string needle, optional string password"));
                break;
            }
            if (len(password) == 0 && gCli) {
                password = gCli->password;
            }
            AppendTestResult(req, 0, SearchResultTemp(pdf, needle, password));
            break;
        }

        case ControlCmd::TestDest: {
            i32 destNo = 0;
            Str pdf = StringArg(req, 0);
            if (len(pdf) == 0 || !IntArg(req, 1, destNo)) {
                AppendError(req, StrL("TestDest expects string pdf, int destinationNumber"));
                break;
            }
            AppendTestResult(req, 0, DestResultTemp(pdf, destNo));
            break;
        }

        case ControlCmd::TestNamedDest: {
            Str pdf = StringArg(req, 0);
            Str name = StringArg(req, 1);
            if (len(pdf) == 0 || len(name) == 0) {
                AppendError(req, StrL("TestNamedDest expects string pdf, string name"));
                break;
            }
            AppendTestResult(req, 0, NamedDestResultTemp(pdf, name));
            break;
        }

        case ControlCmd::TestChm: {
            Str chm = StringArg(req, 0);
            if (len(chm) == 0) {
                AppendError(req, StrL("TestChm expects string chmPath"));
                break;
            }
            int exitCode = 0;
            Str res = ChmResultTemp(chm, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestSelectionTranslate: {
            i32 backend = 0;
            Str srcLang = StringArg(req, 1);
            Str dstLang = StringArg(req, 2);
            Str text = StringArg(req, 3);
            if (!IntArg(req, 0, backend) || len(srcLang) == 0 || len(dstLang) == 0 || len(text) == 0) {
                AppendError(
                    req,
                    StrL("TestSelectionTranslate expects int backend, string srcLang, string dstLang, string text"));
                break;
            }
            int exitCode = 0;
            Str res = SelectionTranslateResultTemp(backend, srcLang, dstLang, text, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestTripleClickLineSelect: {
            Str pdf = StringArg(req, 0);
            Str clickWord = StringArg(req, 1);
            Str expectedLine = StringArg(req, 2);
            if (len(pdf) == 0 || len(clickWord) == 0 || len(expectedLine) == 0) {
                AppendError(
                    req, StrL("TestTripleClickLineSelect expects string pdf, string clickWord, string expectedLine"));
                break;
            }
            int exitCode = 0;
            Str res = TripleClickLineSelectResultTemp(pdf, clickWord, expectedLine, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestContextMenuSelection: {
            Str word1 = StringArg(req, 0);
            Str word2 = StringArg(req, 1);
            Str cursorWord = StringArg(req, 2);
            if (len(word1) == 0 || len(word2) == 0 || len(cursorWord) == 0) {
                AppendError(req,
                            StrL("TestContextMenuSelection expects string word1, string word2, string cursorWord"));
                break;
            }
            int exitCode = 0;
            Str res = ContextMenuSelectionResultTemp(word1, word2, cursorWord, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestGoToFindMatch: {
            Str word = StringArg(req, 0);
            Str typed = StringArg(req, 1);
            if (len(word) == 0 || len(typed) == 0) {
                AppendError(req, StrL("TestGoToFindMatch expects string word, string typed"));
                break;
            }
            int exitCode = 0;
            Str res = GoToFindMatchResultTemp(word, typed, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestImageResizeArrowKey: {
            Str imagePath = StringArg(req, 0);
            if (len(imagePath) == 0) {
                AppendError(req, StrL("TestImageResizeArrowKey expects string imagePath"));
                break;
            }
            int exitCode = 0;
            Str res = ImageResizeArrowKeyResultTemp(imagePath, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestImageResizeEdges: {
            Str imagePath = StringArg(req, 0);
            i32 newW = 0;
            i32 newH = 0;
            if (len(imagePath) == 0 || !IntArg(req, 1, newW) || !IntArg(req, 2, newH)) {
                AppendError(req, StrL("TestImageResizeEdges expects string imagePath, int newW, int newH"));
                break;
            }
            int exitCode = 0;
            Str res = ImageResizeEdgesResultTemp(imagePath, newW, newH, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestClickClearsSelection: {
            Str word = StringArg(req, 0);
            if (len(word) == 0) {
                AppendError(req, StrL("TestClickClearsSelection expects string word"));
                break;
            }
            int exitCode = 0;
            Str res = ClickClearsSelectionResultTemp(word, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestOpenFromUrl: {
            MainWindow* win = len(gWindows) > 0 ? gWindows[0] : nullptr;
            bool ok = win && StartOpenFromUrl(win, StringArg(req, 0), StringArg(req, 1));
            AppendTestResult(req, ok ? 0 : 1, ok ? StrL("OK") : StrL("FAIL"));
            break;
        }

        case ControlCmd::TestMigrateTab: {
            i32 srcWin = 0;
            i32 tabIdx = 0;
            i32 dstWin = 0;
            if (!IntArg(req, 0, srcWin) || !IntArg(req, 1, tabIdx) || !IntArg(req, 2, dstWin)) {
                AppendError(req, StrL("TestMigrateTab expects int srcWin, int tabIdx, int dstWin"));
                break;
            }
            int exitCode = 0;
            Str res = MigrateTabResultTemp(srcWin, tabIdx, dstWin, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestTabWidths: {
            MainWindow* win = len(gWindows) > 0 ? gWindows[0] : nullptr;
            TabsCtrl* tabs = win ? win->tabsCtrl : nullptr;
            if (!tabs) {
                AppendTestResult(req, 2, StrL("NOTREADY no-tabs"));
                break;
            }
            str::Builder out;
            for (int i = 0; i < tabs->TabCount(); i++) {
                out.Append(fmt("dx=%d text=%s\n", tabs->TabDx(i), tabs->GetTab(i)->text));
            }
            out.Append(fmt("state hover=%d frozen=%d\n", tabs->tabHighlighted, (int)tabs->tabWidthFrozen));
            AppendTestResult(req, 0, ToStrTemp(out));
            break;
        }

        case ControlCmd::TestSignatureStatus: {
            MainWindow* win = len(gWindows) > 0 ? gWindows[0] : nullptr;
            AppendTestResult(req, 0, win ? SignatureUiStateTemp(win, StringArg(req, 0)) : TempStr{});
            break;
        }

        case ControlCmd::TestLayers: {
            MainWindow* win = len(gWindows) > 0 ? gWindows[0] : nullptr;
            AppendTestResult(req, 0, win ? LayersStateTemp(win, StringArg(req, 0)) : TempStr{});
            break;
        }

        case ControlCmd::TestFetchRevocation: {
            DisplayModel* dm = len(gWindows) > 0 && gWindows[0] ? gWindows[0]->AsFixed() : nullptr;
            if (dm) {
                EngineMupdfFetchRevocation(dm->GetEngine());
            }
            AppendTestResult(req, dm ? 0 : 1, StrL("done"));
            break;
        }

        case ControlCmd::TestEutlUpdate: {
            Str err;
            bool ok = EutlUpdate(&err);
            AppendTestResult(req, ok ? 0 : 1, ok ? EutlCacheInfoTemp() : str::DupTemp(err));
            str::Free(err);
            break;
        }

        case ControlCmd::TestDrawRectSelection: {
            int exitCode = 0;
            Str res = DrawRectSelectionResultTemp(StringArg(req, 0), &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestRectSelectionDrag: {
            Str word = StringArg(req, 0);
            if (len(word) == 0) {
                AppendError(req, StrL("TestRectSelectionDrag expects string word"));
                break;
            }
            int exitCode = 0;
            Str res = RectSelectionDragResultTemp(word, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestFindResultsOrder: {
            Str term = StringArg(req, 0);
            if (len(term) == 0) {
                AppendError(req, StrL("TestFindResultsOrder expects string term, int startPage"));
                break;
            }
            i32 startPage = 0;
            IntArg(req, 1, startPage);
            int exitCode = 0;
            Str res = FindResultsOrderResultTemp(term, startPage, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestFindResultPageColumnClip: {
            int exitCode = 0;
            Str res = FindResultPageColumnClipResultTemp(&exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestScrollToLink: {
            i32 minDelta = 50;
            IntArg(req, 0, minDelta);
            int exitCode = 0;
            Str res = ScrollToLinkResultTemp(minDelta, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestPageInfoOverlay: {
            Str pathTwo = StringArg(req, 0);
            Str pathOne = StringArg(req, 1);
            if (len(pathTwo) == 0 || len(pathOne) == 0) {
                AppendError(req, StrL("TestPageInfoOverlay expects string pathTwoPages, string pathOnePage"));
                break;
            }
            int exitCode = 0;
            Str res = PageInfoOverlayResultTemp(pathTwo, pathOne, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestGetToc: {
            Str path = StringArg(req, 0);
            if (len(path) == 0) {
                AppendError(req, StrL("TestGetToc expects string path"));
                break;
            }
            int exitCode = 0;
            Str res = GetTocResultTemp(path, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestPageImages: {
            Str path = StringArg(req, 0);
            i32 pageNo = 1;
            if (len(path) == 0 || !IntArg(req, 1, pageNo)) {
                AppendError(req, StrL("TestPageImages expects string path, int pageNo"));
                break;
            }
            int exitCode = 0;
            Str res = PageImagesResultTemp(path, pageNo, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestPageLinks: {
            Str path = StringArg(req, 0);
            i32 pageNo = 1;
            if (len(path) == 0 || !IntArg(req, 1, pageNo)) {
                AppendError(req, StrL("TestPageLinks expects string path, int pageNo"));
                break;
            }
            // optional int x, y: also report the element at that page point
            i32 hitX = 0;
            i32 hitY = 0;
            bool hasHit = IntArg(req, 2, hitX) && IntArg(req, 3, hitY);
            PointF hit{(float)hitX, (float)hitY};
            int exitCode = 0;
            Str res = PageLinksResultTemp(path, pageNo, &exitCode, hasHit ? &hit : nullptr);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestInsertImage: {
            Str pdfPath = StringArg(req, 0);
            Str imagePath = StringArg(req, 1);
            if (len(pdfPath) == 0 || len(imagePath) == 0) {
                AppendError(req, StrL("TestInsertImage expects string pdfPath, string imagePath"));
                break;
            }
            int exitCode = 0;
            Str res = ImageInsertResultTemp(pdfPath, imagePath, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestListSigningCerts: {
            int exitCode = 0;
            Str res = ListSigningCertsResultTemp(&exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestSignDocument: {
            Str pdfPath = StringArg(req, 0);
            Str destPath = StringArg(req, 1);
            Str thumbprint = StringArg(req, 2);
            Str certPath = StringArg(req, 3);
            Str certPassword = StringArg(req, 4);
            Str imagePath = StringArg(req, 5);
            i32 appearanceFlags = -1;
            IntArg(req, 6, appearanceFlags);
            i32 certifyLevel = 0;
            IntArg(req, 7, certifyLevel);
            i32 lockFlags = 0; // 1: lock fields, 2: lock document
            IntArg(req, 8, lockFlags);
            if (len(pdfPath) == 0 || len(destPath) == 0) {
                AppendError(
                    req, StrL("TestSignDocument expects string pdfPath, string destPath [, thumbprint] [, certPath] [, "
                              "password] [, imagePath] [, appearanceFlags] [, certifyLevel] [, lockFlags]"));
                break;
            }
            int exitCode = 0;
            Str res = SignDocumentResultTemp(pdfPath, destPath, thumbprint, certPath, certPassword, imagePath,
                                             appearanceFlags, certifyLevel, lockFlags, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        // What InitializePolicies actually granted. Used by the restrict.ini
        // GHSA test so it does not have to detect an IFileOpenDialog window
        // (that dialog is often hosted out-of-process and misses a 3s poll).
        case ControlCmd::TestQuitProcess: {
            i32 pid = 0;
            if (!IntArg(req, 0, pid) || pid <= 0) {
                AppendError(req, StrL("TestQuitProcess expects a process id"));
                break;
            }
            bool gone = KillProcWithId((DWORD)pid, true);
            AppendTestResult(req, gone ? 0 : 1, gone ? StrL("OK") : StrL("still running"));
            break;
        }

        case ControlCmd::TestGetPolicies: {
            str::Builder out;
            out.Append(fmt("restricted=%d\n", HasPermission(Perm::RestrictedUse) ? 1 : 0));
            out.Append(fmt("internet=%d\n", HasPermission(Perm::InternetAccess) ? 1 : 0));
            out.Append(fmt("disk=%d\n", HasPermission(Perm::DiskAccess) ? 1 : 0));
            out.Append(fmt("prefs=%d\n", HasPermission(Perm::SavePreferences) ? 1 : 0));
            out.Append(fmt("registry=%d\n", HasPermission(Perm::RegistryAccess) ? 1 : 0));
            out.Append(fmt("printer=%d\n", HasPermission(Perm::PrinterAccess) ? 1 : 0));
            out.Append(fmt("copy=%d\n", HasPermission(Perm::CopySelection) ? 1 : 0));
            out.Append(fmt("fullscreen=%d\n", HasPermission(Perm::FullscreenAccess) ? 1 : 0));
            out.Append(fmt("aichat=%d\n", HasPermission(Perm::AIChat) ? 1 : 0));
            AppendTestResult(req, 0, ToStrTemp(out));
            break;
        }

        case ControlCmd::TestRenderPageColors: {
            Str path = StringArg(req, 0);
            if (len(path) == 0) {
                AppendError(req, StrL("TestRenderPageColors expects string path [, int pageNo] [, int zoomPercent]"));
                break;
            }
            i32 pageNo = 1;
            i32 zoomPercent = 100;
            IntArg(req, 1, pageNo);
            IntArg(req, 2, zoomPercent);
            int exitCode = 0;
            Str res = PageRenderColorsResultTemp(path, &exitCode, pageNo, zoomPercent);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestImageRenderEdges: {
            Str path = StringArg(req, 0);
            i32 zoomPercent = 100;
            i32 clipKind = 0;
            if (len(path) == 0) {
                AppendError(req, StrL("TestImageRenderEdges expects string path [, int zoomPercent] [, int clipKind]"));
                break;
            }
            IntArg(req, 1, zoomPercent);
            IntArg(req, 2, clipKind);
            int exitCode = 0;
            Str res = ImageRenderEdgesResultTemp(path, zoomPercent, clipKind, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestCadEnhanceColors: {
            Str path = StringArg(req, 0);
            i32 pageNo = 1;
            i32 zoomPercent = 25;
            if (len(path) == 0 || !IntArg(req, 1, pageNo)) {
                AppendError(req, StrL("TestCadEnhanceColors expects string path, int pageNo [, int zoomPercent]"));
                break;
            }
            IntArg(req, 2, zoomPercent); // optional
            int exitCode = 0;
            Str res = CadEnhanceColorsResultTemp(path, pageNo, zoomPercent, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestPageComments: {
            Str path = StringArg(req, 0);
            i32 pageNo = 1;
            if (len(path) == 0 || !IntArg(req, 1, pageNo)) {
                AppendError(req, StrL("TestPageComments expects string path, int pageNo"));
                break;
            }
            int exitCode = 0;
            Str res = PageCommentsResultTemp(path, pageNo, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestWindowStateDuringLoad: {
            int exitCode = 0;
            Str res = WindowStateDuringLoadResultTemp(&exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestTocNavigate: {
            i32 destNo = 1;
            if (!IntArg(req, 0, destNo)) {
                AppendError(req, StrL("TestTocNavigate expects int destNo (1-based)"));
                break;
            }
            int exitCode = 0;
            Str res = TocNavigateResultTemp(destNo, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestDestZoomNav: {
            i32 destNo = 1;
            i32 startZoomPerc = 0;
            if (!IntArg(req, 0, destNo)) {
                AppendError(req, StrL("TestDestZoomNav expects int destNo (1-based) [, int startZoomPerc]"));
                break;
            }
            IntArg(req, 1, startZoomPerc); // optional
            int exitCode = 0;
            Str res = DestZoomNavResultTemp(destNo, startZoomPerc, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestAnnotEditorLayout: {
            i32 clientDy = 0;
            i32 selectItem = 0;
            i32 selectLast = 0;
            IntArg(req, 0, clientDy);   // optional
            IntArg(req, 1, selectItem); // optional, 1-based; -1 = select all
            IntArg(req, 2, selectLast); // optional, 1-based range end
            int exitCode = 0;
            Str res = AnnotEditorLayoutResultTemp(clientDy, selectItem, &exitCode, selectLast);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestTocRows: {
            int exitCode = 0;
            Str res = TocRowsResultTemp(&exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestSelectedText: {
            int exitCode = 0;
            Str res = SelectedTextResultTemp(&exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestPageInfoBar: {
            int exitCode = 0;
            Str res = PageInfoBarResultTemp(&exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestPageInfoText: {
            int exitCode = 0;
            Str res = PageInfoTextResultTemp(&exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestWordCount: {
            int exitCode = 0;
            Str res = WordCountResultTemp(&exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestDisplayMode: {
            Str action = StringArg(req, 0);
            int exitCode = 0;
            Str res = DisplayModeResultTemp(action, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestDocumentSignatures: {
            int exitCode = 0;
            Str res = DocumentSignaturesResultTemp(&exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestCommandPalette: {
            if (str::Eq(StringArg(req, 0), StrL("update-theme"))) {
                CommandPaletteBaseUpdateTheme();
            }
            int exitCode = 0;
            Str res = CommandPaletteStateTemp(&exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestMinimizeFrame: {
            MainWindow* win = len(gWindows) > 0 ? gWindows[0] : nullptr;
            if (!win) {
                AppendTestResult(req, 1, StrL("no window"));
                break;
            }
            Str order = StringArg(req, 0);
            if (str::Eq(order, StrL("hide"))) {
                bool hidden = HidePopupForTest(win, StringArg(req, 1));
                AppendTestResult(req, hidden ? 0 : 1, hidden ? StrL("OK") : StrL("unknown popup"));
                break;
            }
            Str to = StringArg(req, 1);
            MinimizeFocus focus = MinimizeFocus::Kept;
            if (str::Eq(to, StrL("away"))) {
                focus = MinimizeFocus::Away;
            } else if (str::Eq(to, StrL("frame"))) {
                focus = MinimizeFocus::Frame;
            }
            if (str::Eq(order, StrL("restore")) && str::Eq(StringArg(req, 2), StrL("style-written"))) {
                TraceFocus(StrL("style-written"));
            }
            int nShown = MinimizeFrameForTest(win->hwndFrame, order, focus);
            if (nShown < 0) {
                AppendTestResult(req, 1, StrL("unknown order"));
                break;
            }
            // the last window opened takes the focus before the restore's posted syncs run
            if (str::Eq(order, StrL("restore")) && str::Eq(to, StrL("last"))) {
                ActivateForTest(gWindows[len(gWindows) - 1]->hwndFrame);
            }
            AppendTestResult(req, 0,
                             fmt("iconic=%d reshown=%d toFrame=%d leftApp=%d", (int)IsIconic(win->hwndFrame), nShown,
                                 gFocusedFrame, gLeftApp));
            break;
        }

        case ControlCmd::TestThemeWindows: {
            if (str::Eq(StringArg(req, 0), StrL("frame-paints"))) {
                AppendTestResult(req, 0, fmt("%d", gCtrlFramePaints));
                break;
            }
            if (str::Eq(StringArg(req, 0), StrL("text-trims"))) {
                AppendTestResult(req, 0, JoinTemp(&gGdiplusTrimmed, StrL("\n")));
                break;
            }
            if (str::Eq(StringArg(req, 0), StrL("set"))) {
                SetTheme(StringArg(req, 1));
            }
            str::Builder out;
            AppendWindowThemeDump(out);
            AppendTestResult(req, 0, ToStrTemp(out));
            break;
        }

        case ControlCmd::TestPageBoxes: {
            i32 pageNo = 0;
            IntArg(req, 0, pageNo);
            int exitCode = 0;
            Str res = PageBoxesResultTemp(pageNo, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestDocumentFontList: {
            int exitCode = 0;
            Str res = DocumentFontListResultTemp(&exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestDocumentProperties: {
            int exitCode = 0;
            Str action = StringArg(req, 0);
            Str res;
            if (str::Eq(action, StrL("buttons"))) {
                res = PropertiesDialogButtonsTemp(&exitCode);
            } else if (str::Eq(action, StrL("display"))) {
                MainWindow* win = len(gWindows) > 0 ? gWindows[0] : nullptr;
                if (win && win->ctrl) {
                    res = DocumentPropertiesTextTemp(win->ctrl);
                } else {
                    exitCode = 2;
                    res = StrL("NOTREADY no-document");
                }
            } else {
                res = DocumentPropertiesResultTemp(&exitCode);
            }
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestFindPageRange: {
            Str pdf = StringArg(req, 0);
            Str needle = StringArg(req, 1);
            i32 first = 0;
            i32 last = 0;
            IntArg(req, 2, first);
            IntArg(req, 3, last);
            Str spec = StringArg(req, 4); // optional "3,4-6,18-"
            if (len(pdf) == 0 || len(needle) == 0) {
                AppendError(
                    req,
                    StrL(
                        "TestFindPageRange expects string pdf, string needle [, int first, int last [, string spec]]"));
                break;
            }
            int exitCode = 0;
            i32 backward = 0;
            IntArg(req, 5, backward); // optional: 1 searches backward
            FindDirection dir = backward ? FindDirection::Backward : FindDirection::Forward;
            Str res = FindPageRangeResultTemp(pdf, needle, first, last, spec, &exitCode, dir);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestSidebarLayout: {
            int exitCode = 0;
            Str res = SidebarLayoutResultTemp(&exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestLayout: {
            Str action = StringArg(req, 0);
            int exitCode = 0;
            Str res = LayoutInfoResultTemp(action, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestDpi: {
            Str action = StringArg(req, 0);
            int exitCode = 0;
            // the manual's window, on a blank page: the manual itself needs the website's docs
            if (str::Eq(action, StrL("browser"))) {
                SimpleBrowserCreateArgs args;
                args.title = StrL("DPI test browser");
                args.url = StrL("about:blank");
                SimpleBrowserWindow* w = SimpleBrowserWindowCreate(args);
                HWND hwnd = w ? w->hwnd : nullptr;
                AppendTestResult(req, hwnd ? 0 : 1, fmt("hwnd=%d\n", (i64)(intptr_t)hwnd));
                break;
            }
            if (str::Eq(action, StrL("window"))) {
                i32 hwnd = 0;
                i32 dpi = 0;
                if (!IntArg(req, 1, hwnd) || !IntArg(req, 2, dpi)) {
                    AppendError(req, StrL("TestDpi window expects int hwnd, int dpi"));
                    break;
                }
                Str res = DpiChangeResultTemp((HWND)(intptr_t)hwnd, dpi, &exitCode);
                AppendTestResult(req, exitCode, res);
                break;
            }
            Str res = DpiResultTemp(action, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestFindUiState: {
            Str action = StringArg(req, 0);
#ifdef _DEBUG
            if (str::Eq(action, StrL("progress")) || str::Eq(action, StrL("count")) ||
                str::Eq(action, StrL("status"))) {
                i32 idx = 0;
                if (!IntArg(req, 1, idx) || idx < 0 || idx >= len(gWindows)) {
                    AppendError(req, StrL("Expected a window index"));
                    break;
                }
                MainWindow* win = gWindows[idx];
                if (str::Eq(action, StrL("progress"))) {
                    i32 page = 0, found = 0, epoch = 0;
                    if (!IntArg(req, 2, page) || !IntArg(req, 3, found) || !IntArg(req, 4, epoch)) {
                        AppendError(req, StrL("Expected a page, count and epoch"));
                        break;
                    }
                    TestFindCountUpdate(win, page, found, epoch < 0 ? win->findCountEpoch : epoch);
                } else if (str::Eq(action, StrL("count"))) {
                    StartFindCount(win, StringArg(req, 2), false, false);
                }
                AppendTestResult(req, win->findCountEpoch, FindBarStatus(win));
                break;
            }
#endif
            int exitCode = 0;
            Str res = FindUiStateResultTemp(action, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestRenderViewPrint: {
            Str path = StringArg(req, 0);
            if (len(path) == 0) {
                AppendError(req, StrL("TestRenderViewPrint expects string path"));
                break;
            }
            int exitCode = 0;
            Str res = PageRenderViewPrintResultTemp(path, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestReadAloudPlaybackBar: {
            int exitCode = 0;
            Str res = ReadAloudPlaybackBarStateTemp(&exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestSelectWordEdges: {
            int exitCode = 0;
            Str res = SelectWordEdgesResultTemp(StringArg(req, 0), &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestRotatedTextMouseDrag: {
            Str word = StringArg(req, 0);
            if (len(word) == 0) {
                AppendError(req, StrL("TestRotatedTextMouseDrag expects string word"));
                break;
            }
            int exitCode = 0;
            Str res = RotatedTextMouseDragResultTemp(word, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestSelectionVars: {
            Str pattern = StringArg(req, 0);
            int exitCode = 0;
            Str res = SelectionVarsResultTemp(pattern, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestSelectionToolbar: {
            Str action = StringArg(req, 0);
            if (action) {
                int exitCode = 0;
                Str res = SelectionToolbarClickTemp(action, &exitCode);
                AppendTestResult(req, exitCode, res);
                break;
            }
            AppendTestResult(req, 0, SelectionToolbarLayoutDumpTemp());
            break;
        }

        case ControlCmd::TestMarkupAnnots: {
            Str action = StringArg(req, 0);
            i32 x = 0;
            i32 y = 0;
            if (action && (!IntArg(req, 1, x) || !IntArg(req, 2, y))) {
                AppendError(req, StrL("TestMarkupAnnots expects action, x, y"));
                break;
            }
            int exitCode = 0;
            Str res = MarkupAnnotsResultTemp(action, x, y, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestFindWindowContents: {
            int exitCode = 0;
            Str res = FindWindowContentsResultTemp(&exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestMarkdownTocNavigate: {
            i32 destNo = 0;
            i32 minScrollY = 1;
            if (!IntArg(req, 0, destNo) || !IntArg(req, 1, minScrollY)) {
                AppendError(req, StrL("TestMarkdownTocNavigate expects int destNo, int minScrollY"));
                break;
            }
            int exitCode = 0;
            Str res = MarkdownTocNavigateResultTemp(destNo, minScrollY, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestMarkdownFollowLink: {
            Str href = StringArg(req, 0);
            i32 follow = 0;
            if (!IntArg(req, 1, follow)) {
                AppendError(req, StrL("TestMarkdownFollowLink expects string href, int follow"));
                break;
            }
            int exitCode = 0;
            Str res = MarkdownFollowLinkResultTemp(href, follow != 0, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestTemporaryFile: {
            int exitCode = 0;
            Str res = TemporaryFileResultTemp(StringArg(req, 0), &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestConvertEpubToPdf: {
            Str destPath = StringArg(req, 0);
            i32 pageSizeIdx = 0;
            i32 fontSize = 0;
            if (len(destPath) == 0 || !IntArg(req, 1, pageSizeIdx) || !IntArg(req, 2, fontSize)) {
                AppendError(req, StrL("TestConvertEpubToPdf expects string destPath, int pageSizeIdx, int fontSize"));
                break;
            }
            int exitCode = 0;
            Str res = ConvertEpubToPdfResultTemp(destPath, pageSizeIdx, fontSize, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestSidebarCursor: {
            i32 x = 0;
            i32 y = 0;
            if (!IntArg(req, 0, x) || !IntArg(req, 1, y)) {
                AppendError(req, StrL("TestSidebarCursor expects int x, int y"));
                break;
            }
            // a frame client point, as the test cursor
            MainWindow* win = len(gWindows) > 0 ? gWindows[0] : nullptr;
            if (!win) {
                AppendError(req, StrL("TestSidebarCursor: no window"));
                break;
            }
            SetTestCursorPosition(HwndClientToScreen(win->hwndFrame, Point(x, y)));
            AppendTestResult(req, 0, StrL("OK"));
            break;
        }

        case ControlCmd::TestMarkdownServed: {
            Str action = StringArg(req, 0);
#if defined(DEBUG)
            if (gForTesting && str::Eq(action, StrL("replay-completion"))) {
                MainWindow* win = len(gWindows) ? gWindows[0] : nullptr;
                BrowserDocController* browser = win && win->ctrl ? win->ctrl->AsBrowser() : nullptr;
                Str url = StringArg(req, 1);
                bool replayed = browser && url && ReplayOldBrowserNavigation(browser->docView, url);
                AppendTestResult(req, replayed ? 0 : 2,
                                 replayed ? fmt("%d", browser->CurrentPageNo()) : StrL("no previous navigation"));
                break;
            }
#endif
            int exitCode = 0;
            Str res = MarkdownServedResultTemp(&exitCode);
            if (gTraceFocus && str::Eq(action, StrL("trace"))) {
                TraceTestPageNav(StrL("served-snapshot"), nullptr, exitCode, res);
            }
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestLinkDestHighlight: {
            int exitCode = 0;
            Str res = LinkDestHighlightResultTemp(&exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestConvertToImages: {
            Str templatePath = StringArg(req, 0);
            Str pagesSpec = StringArg(req, 1);
            if (len(templatePath) == 0 || len(pagesSpec) == 0) {
                AppendError(req, StrL("TestConvertToImages expects string templatePath, string pages"));
                break;
            }
            // optional; 0 means the dialog's default
            i32 dpi = 0;
            IntArg(req, 2, dpi);
            int exitCode = 0;
            Str res = ConvertPagesToImagesResultTemp(templatePath, pagesSpec, dpi, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestSaveSelectionAsImage: {
            Str destPath = StringArg(req, 0);
            i32 dpi = 0;
            i32 pageNo = 0;
            i32 x = 0;
            i32 y = 0;
            i32 dx = 0;
            i32 dy = 0;
            if (len(destPath) == 0 || !IntArg(req, 1, dpi) || !IntArg(req, 2, pageNo) || !IntArg(req, 3, x) ||
                !IntArg(req, 4, y) || !IntArg(req, 5, dx) || !IntArg(req, 6, dy)) {
                AppendError(req, StrL("TestSaveSelectionAsImage expects path, dpi, page, x, y, dx, dy"));
                break;
            }
            int exitCode = 0;
            Str res = SaveSelectionAsImageResultTemp(destPath, dpi, pageNo, x, y, dx, dy, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestConvertToPdf: {
            Str srcPath = StringArg(req, 0);
            Str destPath = StringArg(req, 1);
            if (len(srcPath) == 0 || len(destPath) == 0) {
                AppendError(req, StrL("TestConvertToPdf expects string srcPath, string destPath"));
                break;
            }
            int exitCode = 0;
            Str res = ConvertImageCollectionToPdfResultTemp(srcPath, destPath, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestInvokeCommand: {
            Str name = StringArg(req, 0);
            if (len(gWindows) == 0 || !gWindows[0] || !gWindows[0]->hwndFrame) {
                AppendTestResult(req, 2, StrL("NOTREADY no-window"));
                break;
            }
            MainWindow* win = gWindows[0];
            if (str::EqI(name, StrL("WM_CLOSE"))) {
                PostMessageW(win->hwndFrame, WM_CLOSE, 0, 0);
                AppendTestResult(req, 0, StrL("OK"));
                break;
            }
            int cmdId = GetCommandIdByName(name);
            if (cmdId <= 0 && str::IndexOfChar(name, ' ') >= 0) {
                CustomCommand* custom = CreateCommandFromDefinition(name);
                if (custom) {
                    cmdId = custom->id;
                }
            }
            if (cmdId <= 0) {
                AppendError(req, StrL("TestInvokeCommand expects a command name"));
                break;
            }
            i32 x = 0;
            i32 y = 0;
            LPARAM lp = 0;
            if (IntArg(req, 1, x) && IntArg(req, 2, y)) {
                lp = MAKELPARAM((WORD)x, (WORD)y);
            }
            HwndPostCommand(win->hwndFrame, cmdId, lp);
            AppendTestResult(req, 0, StrL("OK"));
            break;
        }

        case ControlCmd::TestSelectTab: {
            if (len(gWindows) == 0 || !gWindows[0]) {
                AppendTestResult(req, 2, StrL("NOTREADY no-window"));
                break;
            }
            MainWindow* win = gWindows[0];
            i32 idx = -1;
            IntArg(req, 0, idx);
            int nTabs = len(win->Tabs());
            if (idx >= nTabs) {
                AppendTestResult(req, 1, fmt("bad tab index %d, count=%d", idx, nTabs));
                break;
            }
            if (idx >= 0) {
                TabsSelect(win, idx);
            }
            int curr = win->tabsCtrl ? win->tabsCtrl->GetSelected() : -1;
            str::Builder out;
            Vec<WindowTab*> tabs = win->Tabs();
            out.Append(fmt("idx=%d count=%d", curr, len(tabs)));
            for (int i = 0; i < len(tabs); i++) {
                out.Append(fmt("\ntab=%d path=%s", i, tabs[i]->filePath));
            }
            AppendTestResult(req, 0, ToStrTemp(out));
            break;
        }

        case ControlCmd::TestCurrentTab: {
            if (len(gWindows) == 0 || !gWindows[0]) {
                AppendTestResult(req, 2, StrL("NOTREADY no-window"));
                break;
            }
            WindowTab* tab = gWindows[0]->CurrentTab();
            if (!tab || len(tab->filePath) == 0) {
                AppendTestResult(req, 2, StrL("NOTREADY no-tab"));
                break;
            }
            int page = tab->ctrl ? tab->ctrl->CurrentPageNo() : 0;
            AppendTestResult(req, 0, fmt("path=%s page=%d", tab->filePath, page));
            break;
        }

        case ControlCmd::TestControllerDelete: {
#if IS_DEBUG
            if (!gForTesting) {
                AppendError(req, StrL("requires -for-testing"));
                break;
            }
            Str action = StringArg(req, 0);
            if (str::StartsWith(action, StrL("dangerous-"))) {
                TestShutdownThread(action);
            }
            int held = TestRenderHold(action);
            AppendTestResult(req, 0, fmt("held=%d pending=%d", held, TestPendingControllerDeletes()));
#else
            AppendTestResult(req, 0, StrL("unsupported"));
#endif
            break;
        }

        case ControlCmd::TestCurrentPdf: {
            WindowTab* tab = len(gWindows) > 0 && gWindows[0] ? gWindows[0]->CurrentTab() : nullptr;
            DisplayModel* dm = tab ? tab->AsFixed() : nullptr;
            EngineBase* engine = dm ? dm->GetEngine() : nullptr;
            if (!engine) {
                AppendTestResult(req, 2, StrL("NOTREADY no-engine"));
                break;
            }
            Str signAction = StringArg(req, 0);
            if (gForTesting && str::Eq(signAction, StrL("render-home-thumbnail"))) {
                FileState* fs = FileHistoryFindByPath(engine->FilePath());
                if (!fs || fs->thumbnailPending) {
                    AppendTestResult(req, 1, StrL("Home thumbnail busy or absent from history"));
                    break;
                }
                engine->AddRef();
                CreateThumbnailFromFileAsync(fs, engine);
                AppendTestResult(req, 0, StrL("started"));
                break;
            }
#if IS_DEBUG
            if (gForTesting && str::Eq(signAction, StrL("print-ready"))) {
                HANDLE thread = tab->win->printThread;
                bool ready = thread && WaitForSingleObject(thread, 0) == WAIT_OBJECT_0;
                AppendTestResult(req, 0, ready ? StrL("ready") : StrL("waiting"));
                break;
            }
            if (gForTesting && str::Eq(signAction, StrL("print-close"))) {
                AppendTestResult(req, 0, TestPrintClose(tab->win, StringArg(req, 1)));
                break;
            }
#endif
            if (str::Eq(signAction, StrL("save-faults"))) {
#if IS_DEBUG && defined(SOLOKPDF_PDFIUM)
                AppendTestResult(req, 0, gForTesting ? StrL("supported") : StrL("unsupported"));
#else
                AppendTestResult(req, 0, StrL("unsupported"));
#endif
                break;
            }
#if IS_DEBUG
            if (gForTesting && str::Eq(signAction, StrL("save-copy"))) {
                bool saved = EngineMupdfSaveCopy(engine, StringArg(req, 1));
                AppendTestResult(req, 0, fmt("saved=%d", (int)saved));
                break;
            }
            if (gForTesting && str::Eq(signAction, StrL("save-result"))) {
                extern bool SaveAnnotationsToExistingFile(WindowTab * tab);
                bool saved = SaveAnnotationsToExistingFile(tab);
                NotificationWnd* notification = GetNotificationForGroup(tab->win, kNotifActionResponse);
                AppendTestResult(req, 0,
                                 fmt("saved=%d message=%s", (int)saved,
                                     notification ? NotificationGetMessageTemp(notification) : Str{}));
                break;
            }
#endif
#if IS_DEBUG && defined(SOLOKPDF_PDFIUM)
            if (gForTesting && str::Eq(signAction, StrL("redact-resume"))) {
                SetEnvironmentVariableW(L"SOLOKPDF_TEST_REDACT_RELOAD", nullptr);
                AppendTestResult(req, 0, StrL("resumed"));
                break;
            }
#endif
            if (str::Eq(signAction, StrL("redact-faults"))) {
#if IS_DEBUG && defined(SOLOKPDF_PDFIUM)
                AppendTestResult(req, 0, gForTesting ? StrL("supported") : StrL("unsupported"));
#else
                AppendTestResult(req, 0, StrL("unsupported"));
#endif
                break;
            }
#if IS_DEBUG
            if (gForTesting && str::Eq(signAction, StrL("edit-selected-annotation"))) {
                Annotation* annot = tab->selectedAnnotation;
                if (!annot) {
                    AppendTestResult(req, 1, StrL("no selected annotation"));
                    break;
                }
                Str edit = StringArg(req, 1);
                bool changed = str::Eq(edit, StrL("color")) ? SetColor(annot, MkPdfColor(255, 0, 0, 255))
                                                            : SetContents(annot, edit);
                if (changed) {
                    MainWindowRerender(tab->win);
                }
                AppendTestResult(req, 0, fmt("changed=%d", (int)changed));
                break;
            }
            if (str::Eq(signAction, StrL("set-annot-contents"))) {
                if (!gForTesting) {
                    AppendTestResult(req, 1, StrL("testing only"));
                    break;
                }
                Vec<Annotation*> annots;
                if (!EngineGetAnnotations(engine, annots) || len(annots) == 0) {
                    AppendTestResult(req, 1, StrL("no annotation"));
                    break;
                }
                Annotation* annot = annots[0];
                TempStr before = str::DupTemp(Contents(annot));
                bool changed = SetContents(annot, StringArg(req, 1));
                AppendTestResult(req, 0,
                                 fmt("changed=%d before='%s' after='%s'", (int)changed, before, Contents(annot)));
                break;
            }
#endif
            if (str::Eq(signAction, StrL("cbx-copy"))) {
#if IS_DEBUG
                AppendTestResult(req, 0, TestCbxCacheCopyTemp(StringArg(req, 1), StringArg(req, 2)));
#else
                AppendTestResult(req, 0, StrL("unsupported"));
#endif
                break;
            }
            if (str::Eq(signAction, StrL("sign")) || str::Eq(signAction, StrL("sign-state")) ||
                str::Eq(signAction, StrL("sign-save"))) {
                i32 failure = 0;
                IntArg(req, 5, failure);
                AppendTestResult(req, 0,
                                 SignRollbackResultTemp(engine, signAction, StringArg(req, 1), StringArg(req, 2),
                                                        StringArg(req, 3), StringArg(req, 4), failure));
                break;
            }
            if (str::Eq(StringArg(req, 0), StrL("pages"))) {
                AppendTestResult(req, 0, fmt("pages=%d", engine->PageCount()));
                break;
            }
            if (str::Eq(StringArg(req, 0), StrL("zoom"))) {
                AppendTestResult(req, 0, fmt("zoom=%g", dm->GetZoomVirtual()));
                break;
            }
            // the scale a page is drawn at, which CustomScreenDPI changes at the same zoom
            if (str::Eq(signAction, StrL("zoom-real"))) {
                AppendTestResult(req, 0, fmt("zoom=%g", dm->GetZoomReal(dm->CurrentPageNo())));
                break;
            }
            if (str::Eq(signAction, StrL("cad"))) {
                AppendTestResult(req, 0, fmt("active=%d", (int)EngineMupdfCadEnhanceActive(engine)));
                break;
            }
            // the open engine's comment tooltips on a page, newlines as "|"
            if (str::Eq(signAction, StrL("comments"))) {
                i32 pageNo = 0;
                IntArg(req, 1, pageNo);
                if (pageNo < 1 || pageNo > engine->PageCount()) {
                    AppendTestResult(req, 1, StrL("invalid page"));
                    break;
                }
                str::Builder out;
                for (IPageElement* el : engine->GetElements(pageNo)) {
                    if (el && el->Is(kindPageElementComment)) {
                        out.Append(fmt("comment=%s\n", str::ReplaceTemp(el->GetValue(), StrL("\n"), StrL("|"))));
                    }
                }
                AppendTestResult(req, 0, ToStrTemp(out));
                break;
            }
            if (str::Eq(StringArg(req, 0), StrL("text-page"))) {
                i32 pageNo = 0;
                IntArg(req, 1, pageNo);
                if (pageNo < 1 || pageNo > engine->PageCount()) {
                    AppendTestResult(req, 1, StrL("invalid page"));
                    break;
                }
                PageText text = engine->ExtractPageText(pageNo);
                AppendTestResult(req, 0, fmt("chars=%d partial=%d", text.nCodepoints, (int)text.partial));
                FreePageText(&text);
                break;
            }
            if (str::Eq(signAction, StrL("search-first")) || str::Eq(signAction, StrL("search-next"))) {
                // like the UI's own searches, don't race a find thread on dm->textSearch
                JoinFindThread(tab->win, false);
                TextSearch* search = dm->textSearch;
                Vec<TextSel>* matches = str::Eq(signAction, StrL("search-first"))
                                            ? search->FindFirst(1, StringArg(req, 1))
                                            : search->FindNext();
                TempStr text = matches && len(*matches) ? search->ExtractTextTemp(StrL(" ")) : TempStr{};
                AppendTestResult(req, 0, fmt("found=%d text=%s", matches && len(*matches) ? 1 : 0, text));
                break;
            }
            if (str::Eq(signAction, StrL("prefetch-text")) || str::Eq(signAction, StrL("cached-text")) ||
                str::Eq(signAction, StrL("editor-text")) || str::Eq(signAction, StrL("has-cached-text")) ||
                (gForTesting && str::Eq(signAction, StrL("reset-cached-text")))) {
                i32 pageNo = 0;
                IntArg(req, 1, pageNo);
                if (pageNo < 1 || pageNo > engine->PageCount()) {
                    AppendTestResult(req, 1, StrL("invalid page"));
                    break;
                }
                if (str::Eq(signAction, StrL("has-cached-text"))) {
                    AppendTestResult(req, 0, fmt("ready=%d", (int)engine->HasTextForPage(pageNo)));
                    break;
                }
                if (str::Eq(signAction, StrL("reset-cached-text"))) {
                    engine->InvalidateTextForPage(pageNo);
                    AppendTestResult(req, 0, StrL("OK"));
                    break;
                }
                int chars = 0;
                if (str::Eq(StringArg(req, 0), StrL("prefetch-text"))) {
                    engine->PrefetchTextForPage(pageNo);
                    bool ready = engine->TryGetTextForPage(pageNo, &chars);
                    AppendTestResult(req, 0, fmt("ready=%d chars=%d", (int)ready, chars));
                    break;
                }
                EngineBase* source = engine;
                if (str::Eq(signAction, StrL("editor-text")) && engine->HasAnnotationEditor()) {
                    source = engine->AnnotationEditor(EditorLoad::Load);
                }
                Str text = source ? source->GetTextForPage(pageNo, &chars) : Str{};
                AppendTestResult(req, 0, fmt("chars=%d text=%s", chars, text));
                break;
            }
            bool getElements = str::Eq(signAction, StrL("get-elements"));
            bool tryEditorElements = str::Eq(StringArg(req, 0), StrL("try-editor-elements"));
            if (str::Eq(StringArg(req, 0), StrL("try-text")) || str::Eq(StringArg(req, 0), StrL("try-elements")) ||
                tryEditorElements || getElements) {
                i32 pageNo = 0;
                IntArg(req, 1, pageNo);
                if (pageNo < 1 || pageNo > engine->PageCount()) {
                    AppendTestResult(req, 1, StrL("invalid page"));
                    break;
                }
                if (str::Eq(StringArg(req, 0), StrL("try-text"))) {
                    PageText text;
                    PageReadResult res = engine->TryExtractPageText(pageNo, &text);
                    bool ok = res == PageReadResult::Ready;
                    AppendTestResult(req, 0,
                                     fmt("ok=%d use-editor=%d chars=%d partial=%d", (int)ok,
                                         (int)(res == PageReadResult::UseEditor), text.nCodepoints, (int)text.partial));
                    FreePageText(&text);
                    break;
                }
                EngineBase* source = tryEditorElements ? engine->AnnotationEditor(EditorLoad::IfLoaded) : engine;
                if (!source) {
                    AppendTestResult(req, 1, StrL("no editor"));
                    break;
                }
                Vec<IPageElement*> els;
                bool ok = true;
                if (getElements) {
#if IS_DEBUG && defined(SOLOKPDF_PDFIUM)
                    constexpr const WCHAR* kFailLoad = L"SOLOKPDF_TEST_FAIL_BENCH_LOAD";
                    bool failLoad = gForTesting && str::Eq(StringArg(req, 2), StrL("fail-load"));
                    if (failLoad) {
                        SetEnvironmentVariableW(kFailLoad, L"1");
                    }
                    defer {
                        if (failLoad) {
                            SetEnvironmentVariableW(kFailLoad, nullptr);
                        }
                    };
#endif
                    els = source->GetElements(pageNo);
                } else {
                    ok = source->TryGetElements(pageNo, &els);
                }
                int links = 0;
                for (IPageElement* el : els) {
                    links += el && el->IsLink() ? 1 : 0;
                }
                AppendTestResult(req, 0, fmt("ok=%d elements=%d links=%d", (int)ok, len(els), links));
                break;
            }
            if (str::Eq(StringArg(req, 0), StrL("hold-editor-lock")) ||
                str::Eq(StringArg(req, 0), StrL("hold-pages-lock")) ||
                str::Eq(StringArg(req, 0), StrL("hold-render-lock"))) {
                i32 ms = 0;
                IntArg(req, 1, ms);
                Str action = StringArg(req, 0);
                MupdfLock lock = MupdfLock::Doc;
                if (str::Eq(action, StrL("hold-pages-lock"))) {
                    lock = MupdfLock::Pages;
                } else if (str::Eq(action, StrL("hold-render-lock"))) {
                    lock = MupdfLock::Render;
                }
                bool held = EngineMupdfHoldLock(engine, lock, ms);
                AppendTestResult(req, held ? 0 : 1, held ? StrL("held") : StrL("no editor"));
                break;
            }
            if (str::Eq(StringArg(req, 0), StrL("park-render")) || str::Eq(StringArg(req, 0), StrL("park-state"))) {
                // park-render ms stage [window] [page] [any], park-state [window]
                bool arm = str::Eq(StringArg(req, 0), StrL("park-render"));
                i32 winIdx = 0;
                IntArg(req, arm ? 3 : 1, winIdx);
                MainWindow* win = winIdx >= 0 && winIdx < len(gWindows) ? gWindows[winIdx] : nullptr;
                DisplayModel* target = win ? win->AsFixed() : nullptr;
                if (!target || !gRenderCache) {
                    AppendTestResult(req, 1, StrL("no document"));
                    break;
                }
                if (arm) {
                    // renders the visible tiles again; the first of the current page to reach the stage
                    // parks there for ms
                    i32 ms = 0;
                    IntArg(req, 1, ms);
                    i32 page = target->CurrentPageNo();
                    IntArg(req, 4, page);
                    Str stage = StringArg(req, 2);
                    RenderPark at = RenderPark::Contents;
                    if (str::Eq(stage, StrL("annotations"))) {
                        at = RenderPark::Annotations;
                    } else if (str::Eq(stage, StrL("display-list"))) {
                        at = RenderPark::DisplayList;
                    } else if (str::Eq(stage, StrL("widgets"))) {
                        at = RenderPark::Widgets;
#if IS_DEBUG
                    } else if (gForTesting && str::Eq(stage, StrL("fingerprint"))) {
                        at = RenderPark::Fingerprint;
                        page = 0;
#endif
                    }
                    RenderParkMode mode =
                        str::Eq(StringArg(req, 5), StrL("any")) ? RenderParkMode::Any : RenderParkMode::Abortable;
                    TestArmRenderPark(at, page, ms, mode);
                    if (page == target->CurrentPageNo()) {
                        gRenderCache->InvalidateAll(target);
                        target->RepaintDisplay();
                    }
                    AppendTestResult(req, 0, StrL("armed"));
                    break;
                }
                // doesn't paint: tiles=1 only once the app rendered the visible tiles on its own
                bool tiles = !gRenderCache->IsBusyFor(target) && gRenderCache->VisibleTargetTilesReady(target);
                bool text = target->GetEngine()->HasTextForPage(target->CurrentPageNo());
                AppendTestResult(req, 0,
                                 fmt("%s tiles=%d frees=%d text=%d windows=%d", TestRenderParkStateTemp(), (int)tiles,
                                     target->actionPageFrees, (int)text, len(gWindows)));
                break;
            }
#if IS_DEBUG
            if (gForTesting && str::Eq(signAction, StrL("print-band-state"))) {
                AppendTestResult(req, 0, TestPrintBandStateTemp());
                break;
            }
            if (gForTesting && str::Eq(signAction, StrL("park-print-band"))) {
                i32 page = 0;
                i32 ms = 0;
                IntArg(req, 1, page);
                IntArg(req, 2, ms);
                bool started =
                    page >= 1 && page <= engine->PageCount() && ms > 0 && TestStartPrintBand(engine, page, ms);
                AppendTestResult(req, started ? 0 : 1, started ? StrL("armed") : StrL("could not start print band"));
                break;
            }
            if (gForTesting && str::Eq(signAction, StrL("park-prefetch"))) {
                i32 page = 0;
                i32 ms = 0;
                IntArg(req, 1, page);
                IntArg(req, 2, ms);
                if (page < 1 || page > engine->PageCount() || ms <= 0) {
                    AppendTestResult(req, 1, StrL("invalid page or duration"));
                    break;
                }
                engine->InvalidateTextForPage(page);
                TestArmRenderPark(RenderPark::Text, page, ms, RenderParkMode::Any);
                engine->RequestTextExtraction(page);
                AppendTestResult(req, 0, StrL("armed"));
                break;
            }
#endif
            if (str::Eq(StringArg(req, 0), StrL("hold-pdfium-lock"))) {
                i32 ms = 0;
                IntArg(req, 1, ms);
                bool held = false;
#if defined(SOLOKPDF_PDFIUM) && !defined(SUMATRA_NG)
                held = engine->kind == kindEnginePdfium && EnginePdfiumHoldLock(ms);
#endif
                AppendTestResult(req, held ? 0 : 1, held ? StrL("held") : StrL("not pdfium"));
                break;
            }
            bool printPage = gForTesting && str::Eq(signAction, StrL("print-page"));
            if (printPage || str::Eq(StringArg(req, 0), StrL("clone-page")) ||
                str::Eq(StringArg(req, 0), StrL("clone-editor-page")) ||
                str::Eq(StringArg(req, 0), StrL("clone-form-highlights"))) {
                // a page of the copy print and palette thumbnails render, printed
                i32 pageNo = 0;
                IntArg(req, 1, pageNo);
                if (pageNo < 1 || pageNo > engine->PageCount()) {
                    AppendTestResult(req, 1, StrL("invalid page"));
                    break;
                }
#if defined(SOLOKPDF_PDFIUM) && !defined(SUMATRA_NG)
                if (printPage && str::Eq(StringArg(req, 2), StrL("profile"))) {
                    ProfilePrintPage(req, engine, pageNo);
                    break;
                }
#endif
                EngineBase* clone = printPage ? CreatePrintEngine(engine) : engine->Clone();
                if (!clone) {
                    AppendTestResult(req, 1, StrL("clone failed"));
                    break;
                }
                if (str::Eq(StringArg(req, 0), StrL("clone-form-highlights"))) {
                    bool before = clone->AnnotationEditor(EditorLoad::IfLoaded) != nullptr;
                    Vec<RectF> rects;
                    EngineMupdfGetFormFieldHighlightRects(clone, pageNo, nullptr, rects);
                    bool after = clone->AnnotationEditor(EditorLoad::IfLoaded) != nullptr;
                    AppendTestResult(req, 0, fmt("before=%d after=%d rects=%d", (int)before, (int)after, len(rects)));
                    SafeEngineRelease(&clone);
                    break;
                }
                if (str::Eq(StringArg(req, 0), StrL("clone-editor-page"))) {
                    EngineBase* editor = clone->AnnotationEditor(EditorLoad::Load);
                    if (editor) {
                        editor->AddRef();
                    }
                    SafeEngineRelease(&clone);
                    clone = editor;
                    if (!clone) {
                        AppendTestResult(req, 1, StrL("editor failed"));
                        break;
                    }
                }
                if (printPage && str::Eq(StringArg(req, 2), StrL("undo"))) {
                    SendMessageW(gWindows[0]->hwndFrame, WM_COMMAND, CmdUndo, 0);
                }
                bool printSignature = printPage && str::Eq(StringArg(req, 2), StrL("signature-state"));
                RectF crop;
                i32 x, y, dx, dy;
                if (printSignature && IntArg(req, 3, x) && IntArg(req, 4, y) && IntArg(req, 5, dx) &&
                    IntArg(req, 6, dy)) {
                    crop = RectF((float)x, (float)y, (float)dx, (float)dy);
                }
                RenderPageArgs args(pageNo, 1.f, 0, crop.IsEmpty() ? nullptr : &crop, RenderTarget::Print);
                Pixmap* raw = clone->RenderPage(args);
                Pixmap* px = raw ? EnsureReadablePixmap(raw) : nullptr;
                int ink = px ? CountNonWhitePixels(px) : -1;
                if (px != raw) {
                    FreePixmap(px);
                }
                FreePixmap(raw);
                PageText text = clone->ExtractPageText(pageNo);
                if (printSignature) {
                    int signedCount = EngineMupdfCountSignedSignatures(clone);
                    AppendTestResult(req, 0, fmt("ink=%d signed=%d text=%s", ink, signedCount, text.text));
                } else {
                    AppendTestResult(req, 0, fmt("ink=%d text=%s", ink, text.text));
                }
                FreePageText(&text);
                SafeEngineRelease(&clone);
                break;
            }
            if (str::Eq(StringArg(req, 0), StrL("editor"))) {
                bool loaded = engine->AnnotationEditor(EditorLoad::IfLoaded) != nullptr;
                AppendTestResult(req, 0, loaded ? StrL("editor=loaded") : StrL("editor=none"));
                break;
            }
            if (str::Eq(StringArg(req, 0), StrL("form-highlights"))) {
                i32 pageNo = 0;
                IntArg(req, 1, pageNo);
                if (pageNo < 1 || pageNo > engine->PageCount()) {
                    AppendTestResult(req, 1, StrL("invalid page"));
                    break;
                }
                Vec<RectF> rects;
                EngineMupdfGetFormFieldHighlightRects(engine, pageNo, nullptr, rects);
                str::Builder res;
                res.Append(fmt("rects=%d", len(rects)));
                for (RectF& r : rects) {
                    res.Append(fmt(" %.1f,%.1f,%.1f,%.1f", r.x, r.y, r.dx, r.dy));
                }
                AppendTestResult(req, 0, ToStrTemp(res));
                break;
            }
            Str query = StringArg(req, 0);
            if (str::Eq(query, StrL("element")) || str::Eq(query, StrL("follow-element"))) {
                i32 pageNo = 0;
                i32 x = 0;
                i32 y = 0;
                IntArg(req, 1, pageNo);
                IntArg(req, 2, x);
                IntArg(req, 3, y);
                if (pageNo < 1 || pageNo > engine->PageCount()) {
                    AppendTestResult(req, 1, StrL("invalid page"));
                    break;
                }
                ElementAt hit = engine->ElementAtPos(pageNo, PointF((float)x, (float)y), EngineWait::NoWait);
                if (hit.busy) {
                    AppendTestResult(req, 2, StrL("busy"));
                    break;
                }
                IPageElement* el = hit.value;
                IPageDestination* dest = el ? el->AsLink() : nullptr;
                if (str::Eq(query, StrL("follow-element"))) {
                    bool followed = dest && dm->HandleLink(dest, gWindows[0]->linkHandler);
                    AppendTestResult(req, followed ? 0 : 1, followed ? StrL("followed") : StrL("no destination"));
                    break;
                }
                Str kind = !el                              ? StrL("none")
                           : el->Is(kindPageElementDest)    ? StrL("link")
                           : el->Is(kindPageElementComment) ? StrL("comment")
                                                            : StrL("other");
                Str target = !dest                                              ? StrL("none")
                             : dest->GetKind() == kindDestinationLaunchEmbedded ? StrL("embedded")
                                                                                : StrL("other");
                AppendTestResult(req, 0, fmt("kind=%s target=%s value=%s", kind, target, el ? el->GetValue() : Str{}));
                break;
            }
            if (str::Eq(query, StrL("widget-cursor")) || str::Eq(query, StrL("widget-hit"))) {
                // form field at a page point, as canvas hover (cursor) or a click (hit) finds it
                i32 pageNo = 0;
                i32 x = 0;
                i32 y = 0;
                IntArg(req, 1, pageNo);
                IntArg(req, 2, x);
                IntArg(req, 3, y);
                if (pageNo < 1 || pageNo > engine->PageCount()) {
                    AppendTestResult(req, 1, StrL("invalid page"));
                    break;
                }
                Point pt = dm->CvtToScreen(pageNo, PointF((float)x, (float)y));
                if (str::Eq(query, StrL("widget-hit"))) {
                    AppendTestResult(req, 0, dm->GetWidgetAtPos(pt) ? StrL("widget=yes") : StrL("widget=no"));
                    break;
                }
                WidgetCursorKind kind;
                bool haveKind = dm->TryWidgetCursorAt(pt).Read(kind);
                Str name = !haveKind                          ? StrL("busy")
                           : kind == WidgetCursorKind::Text   ? StrL("text")
                           : kind == WidgetCursorKind::Button ? StrL("button")
                                                              : StrL("none");
                IPageElement* el;
                bool haveElement = dm->TryElementAtPos(pt, nullptr).Read(el);
                Str tip = haveElement && el && el->Is(kindPageElementComment) ? el->GetValue() : StrL("-");
                AppendTestResult(req, 0, fmt("cursor=%s tip=%s pt=%d,%d", name, tip, pt.x, pt.y));
                break;
            }
            if (str::Eq(query, StrL("cursor-shape"))) {
                HCURSOR cur = GetCursor();
                Str shape = cur == GetCachedCursor(IDC_IBEAM)   ? StrL("ibeam")
                            : cur == GetCachedCursor(IDC_HAND)  ? StrL("hand")
                            : cur == GetCachedCursor(IDC_ARROW) ? StrL("arrow")
                                                                : StrL("other");
                AppendTestResult(req, 0, fmt("cursor=%s", shape));
                break;
            }
            if (str::Eq(query, StrL("annot-hover"))) {
                // what the hover mark outlines: an editor annotation, or PDFium's bounds before it loads
                const HoveredAnnotation& hover = gWindows[0]->annotationUnderCursor;
                AppendTestResult(req, 0,
                                 fmt("annot=%d page=%d bounds=%g,%g,%g,%g", hover.annot ? 1 : 0, hover.boundsPage,
                                     hover.bounds.x, hover.bounds.y, hover.bounds.dx, hover.bounds.dy));
                break;
            }
            if (str::Eq(StringArg(req, 0), StrL("press"))) {
                MainWindow* w = gWindows[0];
                AppendTestResult(
                    req, 0,
                    fmt("link=%d image=%d", (int)(w->linkOnLastButtonDown != nullptr), (int)w->imageDragPending));
                break;
            }
            if (str::Eq(StringArg(req, 0), StrL("sync"))) {
                AppendTestResult(req, 0, dm->pdfSync ? StrL("sync=loaded") : StrL("sync=none"));
                break;
            }
            if (str::Eq(StringArg(req, 0), StrL("print-prefs"))) {
                PdfViewerPrintPrefs prefs;
                bool found = GetPdfViewerPrintPrefs(engine, prefs);
                AppendTestResult(
                    req, 0,
                    fmt("found=%d tray=%d copies=%d duplex=%d scaling=%d", found,
                        prefs.hasPickTrayByPdfSize && prefs.pickTrayByPdfSize, prefs.hasNumCopies ? prefs.numCopies : 0,
                        prefs.hasDuplex ? (int)prefs.duplex + 1 : 0, prefs.hasPrintScaling && prefs.printScalingNone));
                break;
            }
            int textLen = 0;
            Str pageText = engine->GetTextForPage(1, &textLen);
            bool found = false;
            Str needle = StringArg(req, 0);
            if (needle) {
                TextSearch search(engine);
                search.SetDirection(TextSearch::Direction::Forward);
                Vec<TextSel>* matches = search.FindFirst(1, needle);
                found = matches && len(*matches) > 0;
            }
            TocTree* toc = engine->GetToc();
            TocItem* first = toc && toc->root ? toc->root->child : nullptr;
            Str title = first && first->title ? first->title : Str{};
            int tocPage = first ? first->pageNo : 0;
            Str linkValue;
            for (IPageElement* el : engine->GetElements(1)) {
                if (el && el->Is(kindPageElementDest) && el->AsLink()) {
                    linkValue = el->AsLink()->GetValue();
                    break;
                }
            }
            AppendTestResult(req, 0,
                             fmt("engine=%s pages=%d found=%d text=%s toc=%s tocPage=%d link=%s", Str(engine->kind),
                                 engine->PageCount(), found ? 1 : 0, pageText, title, tocPage, linkValue));
            break;
        }

        case ControlCmd::TestNavFiles: {
            Str action = StringArg(req, 0);
            i32 idx = -1;
            IntArg(req, 1, idx);
            int exitCode = 0;
            Str res = NavFilesInFolderStateTemp(action, idx, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestSaveFileAs: {
            Str dstPath = StringArg(req, 0);
            if (len(dstPath) == 0) {
                AppendError(req, StrL("TestSaveFileAs expects string dstPath"));
                break;
            }
            int exitCode = 0;
            Str res = SaveFileAsResultTemp(dstPath, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestSaveFileName: {
            if (str::Eq(StringArg(req, 1), StrL("dialog"))) {
                int exitCode = 0;
                Str res = AcceptSaveDialog(StringArg(req, 0), &exitCode);
                AppendTestResult(req, exitCode, res);
                break;
            }
            SetTestSaveFileName(StringArg(req, 0));
            AppendTestResult(req, 0, StrL("OK"));
            break;
        }

        case ControlCmd::TestPlaceSignature: {
            i32 x = 0;
            i32 y = 0;
            if (!IntArg(req, 0, x) || !IntArg(req, 1, y)) {
                AppendError(req, StrL("TestPlaceSignature expects int x, int y"));
                break;
            }
            MainWindow* win = len(gWindows) > 0 ? gWindows[0] : nullptr;
            if (!win || !IsPlacingSignature(win)) {
                AppendTestResult(req, 2, StrL("NOTREADY not-placing"));
                break;
            }
            FinishSignaturePlacement(win, x, y, true);
            AppendTestResult(req, 0, StrL("OK"));
            break;
        }

        case ControlCmd::TestPdfScript: {
            i32 idx = -1;
            IntArg(req, 1, idx);
            Str action = StringArg(req, 0);
            bool pick = str::Eq(action, StrL("pick"));
            if (pick) {
                TraceFocus(StrL("pick-begin"), nullptr, idx);
            }
            int exitCode = 0;
            Str res = PDFScriptTestTemp(action, idx, StringArg(req, 2), &exitCode);
            if (pick) {
                TraceFocus(StrL("pick-end"), nullptr, exitCode);
            }
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestPageAdjust: {
            MainWindow* win = len(gWindows) > 0 ? gWindows[0] : nullptr;
            i32 brightness = 0;
            i32 contrast = 0;
            bool set = IntArg(req, 0, brightness) && IntArg(req, 1, contrast);
            TempStr res = PageAdjustTestTemp(win ? win->CurrentTab() : nullptr, set, brightness, contrast);
            if (len(res) == 0) {
                AppendError(req, StrL("TestPageAdjust needs an open fixed-page document"));
                break;
            }
            AppendTestResult(req, 0, res);
            break;
        }

        case ControlCmd::TestVirtTree: {
            str::Builder out;
            Str action = StringArg(req, 0);
            if (str::Eq(action, StrL("about-links"))) {
                TempStr links = AboutLinksResultTemp();
                AppendTestResult(req, len(links) > 0 ? 0 : 1, links);
                break;
            }
            if (str::Eq(action, StrL("hit"))) {
                Str cls = StringArg(req, 1);
                i32 x = 0;
                i32 y = 0;
                if (len(cls) == 0 || !IntArg(req, 2, x) || !IntArg(req, 3, y)) {
                    AppendError(req, StrL("TestVirtTree hit expects string class, int x, int y"));
                    break;
                }
                if (!AppendVirtHit(out, cls, x, y)) {
                    out.Append(StrL("NONE\n"));
                }
            } else {
                AppendVirtTreeDump(out, action);
            }
            AppendTestResult(req, 0, ToStrTemp(out));
            break;
        }

        case ControlCmd::TestRenameFile: {
            Str dstPath = StringArg(req, 0);
            if (len(dstPath) == 0) {
                AppendError(req, StrL("TestRenameFile expects string dstPath"));
                break;
            }
            int exitCode = 0;
            Str res = RenameFileResultTemp(dstPath, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestChapterLayoutHold: {
            i32 hold = 0;
            if (!IntArg(req, 0, hold)) {
                AppendError(req, StrL("TestChapterLayoutHold expects int hold"));
                break;
            }
            SetChapterLayoutHold(hold != 0);
            AppendTestResult(req, 0, StrL("OK"));
            break;
        }

        case ControlCmd::TestImageOrientation: {
            Str pdfPath = StringArg(req, 0);
            i32 pageNo = 0;
            if (len(pdfPath) == 0 || !IntArg(req, 1, pageNo) || pageNo < 1) {
                AppendError(req, StrL("TestImageOrientation expects string pdfPath, int pageNo"));
                break;
            }
            Str bmpPath = StringArg(req, 2); // optional
            i32 imageIndex = 0;
            IntArg(req, 3, imageIndex);       // optional
            Str dataPath = StringArg(req, 4); // optional original bytes
            int exitCode = 0;
            Str res = ImageOrientationResultTemp(pdfPath, pageNo, imageIndex, bmpPath, dataPath, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestCommandVisibility: {
            Str name = StringArg(req, 0);
            int cmdId = GetCommandIdByName(name);
            if (cmdId <= 0) {
                AppendError(req, StrL("TestCommandVisibility expects a command name"));
                break;
            }
            if (len(gWindows) == 0 || !gWindows[0]) {
                AppendTestResult(req, 2, StrL("NOTREADY no-window"));
                break;
            }
            CommandSurface surface = CommandSurface::Menu;
            Str surf = StringArg(req, 1);
            if (str::EqI(surf, StrL("palette"))) {
                surface = CommandSurface::Palette;
            } else if (str::EqI(surf, StrL("toolbar"))) {
                surface = CommandSurface::Toolbar;
            }
            Point pt{};
            i32 x = 0;
            i32 y = 0;
            if (IntArg(req, 2, x) && IntArg(req, 3, y)) {
                pt = Point{x, y};
            }
            AppCommandCtx ctx = NewAppCommandCtx(gWindows[0], pt);
            CommandVisibility vis = GetCommandVisibility(cmdId, ctx, surface);
            Str visName = StrL("show");
            if (vis == CommandVisibility::Hide) {
                visName = StrL("hide");
            } else if (vis == CommandVisibility::Disable) {
                visName = StrL("disable");
            }
            AppendTestResult(req, 0, fmt("cmd=%s vis=%s", name, visName));
            break;
        }

        case ControlCmd::TestAllCommandVisibility: {
            if (len(gWindows) == 0 || !gWindows[0]) {
                AppendTestResult(req, 2, StrL("NOTREADY no-window"));
                break;
            }
            CommandSurface surface =
                str::EqI(StringArg(req, 0), StrL("palette")) ? CommandSurface::Palette : CommandSurface::Menu;
            AppCommandCtx ctx = NewAppCommandCtx(gWindows[0], Point{});
            str::Builder out;
            for (int i = 0; i < gCommandsCount; i++) {
                CommandVisibility vis = GetCommandVisibility(gCommands[i].id, ctx, surface);
                Str visName = StrL("show");
                if (vis == CommandVisibility::Hide) {
                    visName = StrL("hide");
                } else if (vis == CommandVisibility::Disable) {
                    visName = StrL("disable");
                }
                out.Append(fmt("%s %s\n", Str(gCommands[i].name), visName));
            }
            AppendTestResult(req, 0, ToStrTemp(out));
            break;
        }

        case ControlCmd::TestExtractPages: {
            Str destPath = StringArg(req, 0);
            Str pagesSpec = StringArg(req, 1);
            i32 annotsOnly = 0;
            IntArg(req, 2, annotsOnly);
            if (len(destPath) == 0 || len(pagesSpec) == 0) {
                AppendError(req, StrL("TestExtractPages expects string dest, string pages [, int annotsOnly]"));
                break;
            }
            int exitCode = 0;
            Str res = ExtractPdfPagesResultTemp(destPath, pagesSpec, annotsOnly, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestAnnotFilter: {
            if (len(gWindows) == 0 || !gWindows[0]) {
                AppendTestResult(req, 2, StrL("NOTREADY no-window"));
                break;
            }
            MainWindow* win = gWindows[0];
            Str action = StringArg(req, 0);
            if (str::EqI(action, StrL("set"))) {
                ApplyAnnotFilterText(win, StringArg(req, 1));
            } else if (str::EqI(action, StrL("paint"))) {
                PaintAnnotFilterWindow(win);
            } else if (str::EqI(action, StrL("note"))) {
                ToggleAnnotFilterNote(win);
            } else {
                i32 arg = -1;
                IntArg(req, 1, arg);
                AnnotFilterTestAction(win, action, arg, 0);
            }
            AppendTestResult(req, 0, AnnotFilterToolbarStateTemp(win));
            break;
        }

        case ControlCmd::CrashMe:
            log(StrL("ControlCmd::CrashMe\n"));
            CrashMe();
            break;

        case ControlCmd::TestParkInLoader: {
            if (!gForTesting) {
                AppendError(req, StrL("requires -for-testing"));
                break;
            }
            Str res = TestParkInLoader();
            AppendTestResult(req, str::Eq(res, StrL("parked")) ? 0 : 1, res);
            break;
        }

        case ControlCmd::TestCrashHandler: {
            if (!gForTesting) {
                AppendError(req, StrL("requires -for-testing"));
                break;
            }
            Str action = StringArg(req, 0);
            bool ok = false;
            if (str::Eq(action, StrL("heap-lock"))) {
                TestCrashWithHeapLocked();
            } else if (str::Eq(action, StrL("private-handles"))) {
                ok = CrashTestHandlesPrivate();
            } else if (str::Eq(action, StrL("restore-filter"))) {
                ok = CrashTestRestoreFilter();
            }
            AppendTestResult(req, ok ? 0 : 1, action);
            break;
        }

        case ControlCmd::TestTtsEngineCrash: {
            Str action = StringArg(req, 0);
            if (str::EqI(action, StrL("crash"))) {
                str::ReplaceWithCopy(&gSettings->readAloudVoiceId, StrL("test-voice"));
                if (!TtsTestEngineCrash()) {
                    AppendTestResult(req, 1, StrL("FAIL could not start the crashing thread"));
                    break;
                }
            }
            TempStr state = fmt("crashed=%d voice='%s'", (int)TtsEngineCrashed(), gSettings->readAloudVoiceId);
            AppendTestResult(req, 0, state);
            break;
        }

        case ControlCmd::TestTtsPumpOnSpeak: {
            TtsTestPumpOnNextSpeak();
            AppendTestResult(req, 0, StrL("OK"));
            break;
        }

        case ControlCmd::TestCanvasFlags: {
            Str action = StringArg(req, 0);
            if (str::EqI(action, StrL("scroll-annotation-toolbar"))) {
                MainWindow* win = len(gWindows) > 0 ? gWindows[0] : nullptr;
                DisplayModel* dm = win ? win->AsFixed() : nullptr;
                if (!dm) {
                    AppendTestResult(req, 1, StrL("no document"));
                    break;
                }
                // Sample the toolbar before the scroll's queued repaint.
                HwndSendCommand(win->hwndFrame, CmdScrollDownPage);
                AppendTestResult(req, 0, fmt("page=%d %s", dm->CurrentPageNo(), AnnotEditToolbarStateTemp(win)));
                break;
            }
            if (str::EqI(action, StrL("set-grid"))) {
                i32 on = 0;
                IntArg(req, 1, on);
                SetShowPageGrid(on != 0);
            } else if (str::EqI(action, StrL("reset-grid"))) {
                ResetPageGridToDefaults();
            } else if (str::EqI(action, StrL("set-slant"))) {
                i32 deg = (int)kPageGridDefaultSlant;
                IntArg(req, 1, deg);
                if (PageGrid* pg = PageGridPrefs()) {
                    pg->slant = PageGridClampSlant((float)deg);
                }
                RedrawAllWindows();
            } else if (str::EqI(action, StrL("probe-grid"))) {
                MainWindow* win = len(gWindows) > 0 ? gWindows[0] : nullptr;
                AppendTestResult(req, 0, PageGridProbeTemp(win ? win->AsFixed() : nullptr));
                break;
            } else if (str::EqI(action, StrL("drag-grid"))) {
                Str phase = StringArg(req, 1);
                i32 x = 0;
                i32 y = 0;
                bool hasPt = IntArg(req, 2, x) && IntArg(req, 3, y);
                MainWindow* win = len(gWindows) > 0 ? gWindows[0] : nullptr;
                DisplayModel* dm = win ? win->AsFixed() : nullptr;
                if (str::EqI(phase, StrL("down"))) {
                    AppendTestResult(req, 0, fmt("hit=%d", PageGridDragStart(dm, x, y) ? 1 : 0));
                    break;
                }
                if (str::EqI(phase, StrL("move"))) {
                    PageGridDragMove(dm, x, y);
                } else if (str::EqI(phase, StrL("up"))) {
                    if (hasPt) {
                        PageGridDragMove(dm, x, y);
                    }
                    PageGridDragEnd();
                } else if (str::EqI(phase, StrL("cancel"))) {
                    PageGridDragCancel();
                }
            }
            AppendTestResult(req, 0, PageGridStateTemp());
            break;
        }

        case ControlCmd::TestImageReplace: {
            i32 pageNo = 0, imageIdx = 0;
            IntArg(req, 1, pageNo);
            IntArg(req, 2, imageIdx);
            MainWindow* win = len(gWindows) > 0 ? gWindows[0] : nullptr;
            AppendTestResult(req, 0, TestImageReplace(win, StringArg(req, 0), pageNo, imageIdx, StringArg(req, 3)));
            break;
        }

        case ControlCmd::TestMeasurement: {
            i32 pageNo = 0, x = 0, y = 0;
            IntArg(req, 1, pageNo);
            IntArg(req, 2, x);
            IntArg(req, 3, y);
            MainWindow* win = len(gWindows) > 0 ? gWindows[0] : nullptr;
            Str res = TestMeasurement(win, StringArg(req, 0), pageNo, PointF((float)x, (float)y), StringArg(req, 1),
                                      StringArg(req, 2));
            AppendTestResult(req, 0, res);
            break;
        }

        case ControlCmd::TestCmykImageSave: {
            Str jpegPath = StringArg(req, 0);
            Str tiffPath = StringArg(req, 1);
            if (len(jpegPath) == 0 || len(tiffPath) == 0) {
                AppendError(req, StrL("TestCmykImageSave expects string jpegPath, string tiffPath"));
                break;
            }
            int exitCode = 0;
            Str res = CmykImageSaveResultTemp(jpegPath, tiffPath, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestFindHistory: {
            int exitCode = 0;
            Str res = FindHistoryResultTemp(&exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestHomeSelection: {
            Str mode = StringArg(req, 0);
            i32 winIdx = 0;
            IntArg(req, mode ? 1 : 0, winIdx);
            if (mode) {
                SetHomePageListView(str::EqI(mode, StrL("list")));
                if (len(gWindows) > 0) {
                    MainWindow* win = gWindows[0];
                    if (win && win->IsCurrentTabAbout()) {
                        HomePageInvalidateLayoutCache();
                        win->RedrawAll(true);
                    }
                }
            }
            int exitCode = 0;
            Str res = HomeSelectionForWindowTemp(&exitCode, winIdx);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestHomeListRows: {
            int exitCode = 0;
            Str res = HomeListRowsResultTemp(&exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestAdvSettingsRows: {
            Str action = StringArg(req, 0);
            i32 arg = 0;
            IntArg(req, 1, arg); // optional; only "scroll" uses it
            if (len(action) == 0) {
                AppendError(req, StrL("TestAdvSettingsRows expects string action [, int rows]"));
                break;
            }
            int exitCode = 0;
            Str res = AdvSettingsRowsResultTemp(action, arg, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestScrollState: {
            int exitCode = 0;
            Str res = ScrollStateResultTemp(&exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestShortcutsDialog: {
            Str action = StringArg(req, 0);
            Str command = StringArg(req, 1);
            Str key = StringArg(req, 2);
            int exitCode = 0;
            Str res = HotkeysTestTemp(action, command, key, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestVimKeys: {
            Str action = StringArg(req, 0);
            Str key = StringArg(req, 1);
            int exitCode = 0;
            Str res = VimKeysTestResultTemp(action, key, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestFavoriteNav: {
            Str action = StringArg(req, 0);
            i32 pageNo = 0;
            IntArg(req, 1, pageNo); // optional for next/prev/page
            if (len(action) == 0) {
                AppendError(req, StrL("TestFavoriteNav expects string action [, int pageNo]"));
                break;
            }
            int exitCode = 0;
            Str res = FavoriteNavResultTemp(action, pageNo, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestToolbarButtons: {
            int exitCode = 0;
            Str res = ToolbarButtonsResultTemp(&exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestKeyboardLinkFollow: {
            int exitCode = 0;
            Str res = KeyboardLinkFollowResultTemp(StringArg(req, 0), StringArg(req, 1), &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestSelectTextKeyboard: {
            int exitCode = 0;
            Str res = SelectTextKeyboardResultTemp(&exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestManual: {
#if IS_DEBUG
            if (!gForTesting) {
                AppendError(req, StrL("requires -for-testing"));
                break;
            }
            Str action = StringArg(req, 0);
            WebviewWnd* view = str::Eq(action, StrL("open")) ? OpenTestManual() : ManualWebViewForTest();
            if (str::Eq(action, StrL("eval"))) {
                Str script = StringArg(req, 1);
                if (script && view && view->EvalForTest(script, MkFunc1(CompleteChatEval, req))) {
                    return;
                }
                view = nullptr;
            }
            AppendTestResult(req, view ? 0 : 2, view ? StrL("OK") : StrL("NOTREADY no-manual"));
#else
            AppendTestResult(req, 0, StrL("unsupported"));
#endif
            break;
        }

        case ControlCmd::TestAIChat: {
#if defined(SOLOKPDF_PDFIUM)
            Str action = StringArg(req, 0);
            if (str::Eq(action, StrL("attach-pdf"))) {
                MainWindow* win = len(gWindows) > 0 ? gWindows[0] : nullptr;
                bool attached = gForTesting && AttachChatPdfForTest(win, StringArg(req, 1));
                AppendTestResult(req, attached ? 0 : 2, attached ? StrL("OK") : StrL("Open PDF unavailable"));
                break;
            }
            if (str::Eq(action, StrL("perf-transcript"))) {
                MainWindow* win = len(gWindows) > 0 ? gWindows[0] : nullptr;
                constexpr Str script = StrL(
                    "(() => {const chat=document.querySelector('#chat'), "
                    "progress=document.querySelector('#chat-progress');"
                    "if(document.readyState!=='complete'||!chat||!progress||typeof replayChat!=='function')return null;"
                    "return {idle:progress.hidden,users:chat.querySelectorAll('.user').length,"
                    "assistants:chat.querySelectorAll('.assistant').length,"
                    "last:[...chat.querySelectorAll('.assistant .message-body')].at(-1)?.textContent??''};})()");
                if (gForTesting && win && win->aiChatWebViewReady && win->aiChatWebView &&
                    win->aiChatWebView->EvalForTest(script, MkFunc1(CompleteChatEval, req))) {
                    return;
                }
                AppendTestResult(req, 2, StrL("Chat transcript unavailable"));
                break;
            }
            if (str::Eq(action, StrL("startup-web"))) {
                MainWindow* win = len(gWindows) > 0 ? gWindows[0] : nullptr;
                constexpr Str script = StrL(
                    "(() => {const n=performance.getEntriesByType('navigation')[0];"
                    "if(document.readyState!=='complete'||!n?.loadEventEnd||typeof replayChat!=='function')return null;"
                    "const entries=type=>performance.getEntriesByType(type).map(e=>({"
                    "name:e.name.startsWith('data:')?'data:':e.name.split('/').at(-1),"
                    "start:e.startTime,end:e.responseEnd??e.startTime,duration:e.duration,"
                    "external:/^https?:/.test(e.name)&&new URL(e.name).origin!==location.origin}));"
                    "return {url:location.href,navigation:{fetchStart:n.fetchStart,"
                    "domainLookupStart:n.domainLookupStart,domainLookupEnd:n.domainLookupEnd,"
                    "connectStart:n.connectStart,connectEnd:n.connectEnd,secureConnectionStart:n.secureConnectionStart,"
                    "requestStart:n.requestStart,responseStart:n.responseStart,responseEnd:n.responseEnd,"
                    "interactive:n.domInteractive,domReady:n.domContentLoadedEventEnd,load:n.loadEventEnd},"
                    "marks:entries('mark'),resources:entries('resource'),paint:entries('paint'),"
                    "math:!!(globalThis.chatMarkdown?.katex&&md?.renderer.rules.math_block)};})()");
                if (ChatStartupTracing() && win && win->aiChatWebViewReady && win->aiChatWebView &&
                    win->aiChatWebView->EvalForTest(script, MkFunc1(CompleteChatEval, req))) {
                    return;
                }
                AppendTestResult(req, 2, StrL("Chat startup page unavailable"));
                break;
            }
            if (str::Eq(action, StrL("startup-version")) || str::Eq(action, StrL("startup-render-check")) ||
                str::Eq(action, StrL("startup-click-citation"))) {
                MainWindow* win = len(gWindows) > 0 ? gWindows[0] : nullptr;
                auto* view = win ? win->aiChatWebView : nullptr;
                if (!ChatStartupTracing() || !view || !view->resourceProvider.localOnly || !win->aiChatWebViewReady) {
                    AppendTestResult(req, 2, StrL("Chat host comparison page unavailable"));
                    break;
                }
                if (str::Eq(action, StrL("startup-version"))) {
                    Str version = WebViewRuntimeVersionTemp();
                    AppendTestResult(req, version ? 0 : 2, version);
                    break;
                }
                constexpr Str render = StrL(
                    "(() => {const a=[...document.querySelectorAll('.assistant')].at(-1);"
                    "const heading=a?.querySelector('h2'), formula=a?.querySelector('.katex'),"
                    "citation=a?.querySelector('button.citation');"
                    "return {ready:document.getElementById('chat-progress').hidden,"
                    "markdown:heading?.textContent==='Host comparison'&&!!a.querySelector('strong'),"
                    "math:!!formula?.querySelector('.katex-html'),"
                    "font:!!formula&&getComputedStyle(formula).fontFamily.includes('KaTeX')&&"
                    "[...document.fonts].some(f=>f.family.includes('KaTeX')&&f.status==='loaded'),"
                    "theme:getComputedStyle(document.documentElement).colorScheme==='light'&&"
                    "!!getComputedStyle(document.body).getPropertyValue('--bg').trim(),"
                    "background:getComputedStyle(document.body).backgroundColor,"
                    "external:performance.getEntriesByType('resource').some(e=>"
                    "/^https?:/.test(e.name)&&new URL(e.name).origin!==location.origin),"
                    "citation:citation?.textContent??''};})()");
                constexpr Str click = StrL(
                    "(() => {const a=[...document.querySelectorAll('.assistant')].at(-1);"
                    "const buttons=a?.querySelectorAll('button.citation');"
                    "if(buttons?.length!==1)return false;buttons[0].click();return true;})()");
                Str script = str::Eq(action, StrL("startup-render-check")) ? render : click;
                if (view->EvalForTest(script, MkFunc1(CompleteChatEval, req))) return;
                AppendTestResult(req, 2, StrL("Chat host comparison script unavailable"));
                break;
            }
#endif
#if IS_DEBUG
            if (str::Eq(StringArg(req, 0), StrL("eval"))) {
                if (!gForTesting && !str::Eq(GetEnvVariableTemp(StrL("SOLOKPDF_TEST_CHAT_EVAL")), StrL("1"))) {
                    AppendError(req, StrL("Chat evaluation requires test mode"));
                    break;
                }
                MainWindow* win = len(gWindows) > 0 ? gWindows[0] : nullptr;
                WebviewWnd* view = win ? win->aiChatWebView : nullptr;
                Str script = StringArg(req, 1);
                if (script && view && view->EvalForTest(script, MkFunc1(CompleteChatEval, req))) {
                    return;
                }
                AppendTestResult(req, 2, StrL("Chat WebView2 is not ready"));
                break;
            }
#if defined(SOLOKPDF_PDFIUM)
            // the transcript's context menu Copy, given the selection's plain text
            if (str::Eq(StringArg(req, 0), StrL("context-copy"))) {
                MainWindow* win = len(gWindows) > 0 ? gWindows[0] : nullptr;
                WebviewWnd* view = win ? win->aiChatWebView : nullptr;
                if (!view) {
                    AppendTestResult(req, 2, StrL("no chat WebView"));
                    break;
                }
                WebViewContextCopyForTest(view, StringArg(req, 1));
                AppendTestResult(req, 0, StrL("OK"));
                break;
            }
#endif
            if (str::Eq(StringArg(req, 0), StrL("eval-count"))) {
                MainWindow* win = len(gWindows) > 0 ? gWindows[0] : nullptr;
                WebviewWnd* view = win ? win->aiChatWebView : nullptr;
                if (!view) {
                    AppendTestResult(req, 2, StrL("no chat WebView"));
                    break;
                }
                AppendTestResult(req, 0, fmt("%d", view->evalCount));
                break;
            }
#endif
            if (str::Eq(StringArg(req, 0), StrL("background"))) {
                // what the transcript shows until its page paints: rrggbb, or none
                MainWindow* win = len(gWindows) > 0 ? gWindows[0] : nullptr;
                WebviewWnd* view = win ? win->aiChatWebView : nullptr;
                if (!view) {
                    AppendTestResult(req, 2, StrL("no chat WebView"));
                    break;
                }
                Color c = view->defaultBackgroundColor;
                TempStr hex = fmt("%02x%02x%02x", GetRed(c), GetGreen(c), GetBlue(c));
                AppendTestResult(req, 0, ColorSkipsPaint(c) ? StrL("none") : Str(hex));
                break;
            }
            if (str::Eq(StringArg(req, 0), StrL("installed"))) {
                bool installed = GetClaudeCodeProvider()->IsInstalled();
                AppendTestResult(req, 0, installed ? StrL("installed=1") : StrL("installed=0"));
                break;
            }
            i32 backend = 0;
            Str filePath = StringArg(req, 1);
            Str message = StringArg(req, 2);
            if (!IntArg(req, 0, backend) || len(filePath) == 0 || len(message) == 0) {
                AppendError(req, StrL("TestAIChat expects int backend, string filePath, string message"));
                break;
            }
            int exitCode = 0;
            Str res = AIChatTestResultTemp(backend, filePath, message, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestAIChatReplay: {
            Str userMsg = StringArg(req, 0);
            Str response = StringArg(req, 1);
            if (len(userMsg) == 0 || len(response) == 0) {
                AppendError(req, StrL("TestAIChatReplay expects string userMsg, string response"));
                break;
            }
            int exitCode = 0;
            Str res = AIChatTestReplayResultTemp(userMsg, response, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestChapterInfo: {
            int exitCode = 0;
            Str res = ChapterInfoResultTemp(&exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestGoToLocation: {
            i32 chapter = 0;
            i32 page = 0;
            if (!IntArg(req, 0, chapter) || !IntArg(req, 1, page)) {
                AppendError(req, StrL("TestGoToLocation expects int chapter, int page"));
                break;
            }
            int exitCode = 0;
            Str res = GoToLocationResultTemp(chapter, page, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestTocSidebarNav: {
            i32 destNo = 1;
            if (!IntArg(req, 0, destNo)) {
                AppendError(req, StrL("TestTocSidebarNav expects int destNo (1-based)"));
                break;
            }
            int exitCode = 0;
            Str res = TocSidebarNavResultTemp(destNo, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestSelectionSurvivesRenumber: {
            i32 layoutChapter = 2;
            IntArg(req, 0, layoutChapter); // optional
            int exitCode = 0;
            Str res = RenumberSelResultTemp(layoutChapter, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestRenderSelections: {
            int exitCode = 0;
            Str res = RenderSelectionsResultTemp(&exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestToggleFormButton: {
            i32 pageNo = 1;
            i32 idx = 0;
            if (!IntArg(req, 0, pageNo) || !IntArg(req, 1, idx)) {
                AppendError(req, StrL("TestToggleFormButton expects int pageNo (1-based), int idx (0-based)"));
                break;
            }
            int exitCode = 0;
            Str res = ToggleFormButtonResultTemp(pageNo, idx, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestSetFormField: {
            i32 pageNo = 1;
            i32 idx = 0;
            Str value = StringArg(req, 2);
            if (!IntArg(req, 0, pageNo) || !IntArg(req, 1, idx) || len(value) == 0) {
                AppendError(req, StrL("TestSetFormField expects int pageNo, int idx, string value"));
                break;
            }
            int exitCode = 0;
            Str res = SetFormFieldResultTemp(pageNo, idx, value, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestDocumentJsOpen: {
            Str path = StringArg(req, 0);
            i32 pageNo = 1;
            i32 idx = 0;
            if (len(path) == 0 || !IntArg(req, 1, pageNo) || !IntArg(req, 2, idx)) {
                AppendError(req, StrL("TestDocumentJsOpen expects string path, int pageNo, int idx"));
                break;
            }
            int exitCode = 0;
            Str res = DocumentJsOpenResultTemp(path, pageNo, idx, &exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestSeedTextSelection: {
            i32 pageNo = 1;
            if (!IntArg(req, 0, pageNo)) {
                AppendError(req, StrL("TestSeedTextSelection expects int pageNo (1-based)"));
                break;
            }
            int exitCode = 0;
            i32 start = 0, end = -1;
            IntArg(req, 1, start);
            IntArg(req, 2, end);
            Str res = SeedTextSelectionResultTemp(pageNo, &exitCode, start, end);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestHiddenTabGoToPage: {
            int exitCode = 0;
            Str res = HiddenTabGoToPageResultTemp(&exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestReadingAutoScroll: {
            int exitCode = 0;
            Str res = ReadingAutoScrollBarStateTemp(&exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::TestReadingBar: {
            int exitCode = 0;
            Str res = ReadingBarStateTemp(&exitCode);
            AppendTestResult(req, exitCode, res);
            break;
        }

        case ControlCmd::StopPerfLog:
            StopPerfLog();
            AppendTestResult(req, 0, StrL("OK"));
            break;

        case ControlCmd::TestCursorPosition: {
            i32 x = 0;
            i32 y = 0;
            if (IntArg(req, 0, x) && IntArg(req, 1, y)) {
                SetTestCursorPosition(Point{x, y});
            } else {
                ClearTestCursorPosition();
            }
            Point pt = GetCursorPosition();
            AppendArgInt(req->results, pt.x);
            AppendArgInt(req->results, pt.y);
            AppendArgEnd(req->results);
            break;
        }

        case ControlCmd::TestClipboardText: {
            Str action = StringArg(req, 0);
            bool ok = true;
            if (str::Eq(action, StrL("enable"))) {
                SetTestClipboardMode();
            } else if (str::Eq(action, StrL("set"))) {
                if (!IsTestClipboardMode()) {
                    AppendError(req, StrL("test clipboard disabled"));
                    break;
                }
                Str value = StringArg(req, 1);
                if (len(value) > 0) {
                    ok = CopyTextToClipboard(value);
                } else if (ClipboardOpen(nullptr)) {
                    ok = ClipboardEmpty();
                    ClipboardClose();
                } else {
                    ok = false;
                }
            } else if (str::Eq(action, StrL("clear"))) {
                if (!IsTestClipboardMode()) {
                    AppendError(req, StrL("test clipboard disabled"));
                    break;
                }
                if (ClipboardOpen(nullptr)) {
                    ok = ClipboardEmpty();
                    ClipboardClose();
                } else {
                    ok = false;
                }
            }
            AppendTestResult(req, ok ? 0 : 1, GetTestClipboardText());
            break;
        }

        case ControlCmd::TestClipboardFormat: {
            if (!IsTestClipboardMode()) {
                AppendError(req, StrL("test clipboard disabled"));
                break;
            }
            Str action = StringArg(req, 0);
            i32 format = 0;
            IntArg(req, 1, format);
            if (str::Eq(action, StrL("register"))) {
                UINT registered = RegisterClipboardFormatW(CWStrTemp(ToWStrTemp(StringArg(req, 1))));
                AppendTestResult(req, registered ? 0 : 1, fmt("%d", (int)registered));
            } else if (str::Eq(action, StrL("set"))) {
                AppendTestResult(req, SetTestClipboardData((UINT)format, StringArg(req, 2)) ? 0 : 1, StrL("set"));
            } else if (str::Eq(action, StrL("get"))) {
                AppendTestResult(req, 0, TestClipboardDataTemp((UINT)format));
            } else if (str::Eq(action, StrL("has"))) {
                AppendTestResult(req, 0, ClipboardHasFormat((UINT)format) ? StrL("1") : StrL("0"));
            } else if (str::Eq(action, StrL("list"))) {
                AppendTestResult(req, 0, TestClipboardFormatsTemp());
            } else if (str::Eq(action, StrL("seq"))) {
                AppendTestResult(req, 0, fmt("%d", (int)ClipboardSequence()));
            } else {
                AppendError(req, StrL("invalid clipboard action"));
            }
            break;
        }

        case ControlCmd::TestActivationTrace: {
            Str action = StringArg(req, 0);
            if (gForTesting && str::Eq(action, StrL("start-focus"))) {
                gFocusTraceCount = 0;
                gTraceFocus = true;
                TraceFocus(StrL("start"));
                AppendTestResult(req, 0, StrL("OK"));
            } else if (gForTesting && str::Eq(action, StrL("stop-focus"))) {
                TraceFocus(StrL("stop"));
                gTraceFocus = false;
                AppendTestResult(req, 0, FocusTraceTemp());
            } else {
                AppendTestResult(req, 0, gForTesting ? ActivationTraceTemp() : StrL(""));
            }
            break;
        }

        case ControlCmd::TestFocusState: {
            MainWindow* win = len(gWindows) > 0 ? gWindows[0] : nullptr;
            Str action = StringArg(req, 0);
            if (str::Eq(action, StrL("ctrl-down")) || str::Eq(action, StrL("ctrl-up"))) {
                BYTE keys[256];
                GetKeyboardState(keys);
                keys[VK_CONTROL] = str::Eq(action, StrL("ctrl-down")) ? 0x80 : 0;
                SetKeyboardState(keys);
            }
            if (str::Eq(action, StrL("shift-down")) || str::Eq(action, StrL("shift-up"))) {
                BYTE keys[256];
                GetKeyboardState(keys);
                keys[VK_SHIFT] = str::Eq(action, StrL("shift-down")) ? 0x80 : 0;
                SetKeyboardState(keys);
            }
            if (str::Eq(action, StrL("alt-down")) || str::Eq(action, StrL("alt-up"))) {
                BYTE keys[256];
                GetKeyboardState(keys);
                keys[VK_MENU] = str::Eq(action, StrL("alt-down")) ? 0x80 : 0;
                SetKeyboardState(keys);
            }
            if (win && win->pageEdit && str::Eq(action, StrL("page-edit"))) SetFocus(win->pageEdit->hwnd);
            if (win && win->hwndToolbar && str::Eq(action, StrL("toolbar"))) SetFocus(win->hwndToolbar);
            if (win && win->findEdit && str::Eq(action, StrL("find-edit"))) win->findEdit->SetFocus();
            // shown again, the annotation list focuses its filter
            if (win && str::Eq(action, StrL("annot-filter"))) ShowAnnotFilterWindow(win);
            if (win && str::Eq(action, StrL("activate"))) {
                ActivateForTest(win->hwndFrame);
            }
            // the last window opened, as a click on it does
            if (win && str::Eq(action, StrL("activate-last"))) {
                ActivateForTest(gWindows[len(gWindows) - 1]->hwndFrame);
            }
            // the page box of the last window opened, which shows a caret, as a click in it
            MainWindow* last = len(gWindows) > 0 ? gWindows[len(gWindows) - 1] : nullptr;
            if (last && last->pageEdit && str::Eq(action, StrL("page-edit-last"))) {
                HwndSetFocus(last->pageEdit->hwnd);
            }
            if (win && str::Eq(action, StrL("dialog"))) {
                ShowDialogForTest(nullptr);
            }
            if (win && str::Eq(action, StrL("dialog-owned"))) {
                ShowDialogForTest(win->hwndFrame);
            }
            if (str::Eq(action, StrL("dialog-close"))) {
                CloseDialogForTest();
            }
            if (win && str::Eq(action, StrL("owned-popup"))) {
                FocusOwnedForTest(win->hwndFrame);
            }
            // a click on the shown window the frame owns, e.g. a modal dialog
            HWND owned = win && str::Eq(action, StrL("activate-owned")) ? ShownOwnedForTest(win->hwndFrame) : nullptr;
            if (owned) {
                ActivateForTest(owned);
            }
            // Another app takes the focus: the thread's focus goes, as a move to another
            // thread's window does (WM_KILLFOCUS without a window), then its activation. The
            // on-screen keyboard takes the focus, the window stays active
            if (str::Eq(action, StrL("away"))) {
                SetFocus(nullptr);
                SetActiveWindow(AwayWindow());
            }
            if (str::Eq(action, StrL("none"))) {
                SetFocus(nullptr);
            }
            // a click on the frame's or the last window's caption: Windows activates it, which
            // gives it the focus, with no SetFocus() after the loss handlers ran
            if (win && str::Eq(action, StrL("click-frame"))) {
                SetActiveWindow(win->hwndFrame);
            }
            if (last && str::Eq(action, StrL("click-last"))) {
                SetActiveWindow(last->hwndFrame);
            }
            // a CHM or Markdown page starts navigating (OnBeforeNavigate), maybe long after its load
            if (win && win->cbHandler && str::Eq(action, StrL("page-navigating"))) {
                win->cbHandler->FocusFrame(false);
            }
            i32 clicked = 0;
            if (str::Eq(action, StrL("click-hwnd")) && IntArg(req, 1, clicked)) {
                SetActiveWindow((HWND)(intptr_t)clicked);
            }
            i32 at = 0;
            if (str::Eq(action, StrL("activating-click")) && IntArg(req, 1, clicked) && IntArg(req, 2, at)) {
                auto target = (HWND)(intptr_t)clicked;
                if (!PostTestClientClick(target, at)) {
                    AppendTestResult(req, 1, StrL("client click was not queued"));
                    break;
                }
            }
            if (win && str::Eq(action, StrL("kill-moves-focus")) && GetFocus()) {
                gKillMovesTo = win->hwndCanvas;
                gKillMoved = 0;
                SetWindowSubclass(GetFocus(), KillMovesFocusProc, 1, 0);
            }
            if (win && gForTesting && str::Eq(action, StrL("close-tab-on-edit-destroy"))) {
                HWND editor = GetFocus();
                if (!editor || GetParent(editor) != win->hwndCanvas ||
                    !SetWindowSubclass(win->hwndCanvas, CloseOnEditDestroyProc, 1, (DWORD_PTR)editor)) {
                    AppendTestResult(req, 1, StrL("no focused canvas editor"));
                    break;
                }
            }
            Str state =
                fmt("focus=%s active=%s", FocusWindowName(GetFocus(), win), FocusWindowName(GetActiveWindow(), win));
            if (str::Eq(action, StrL("detail"))) {
                state = fmt("%s caret=%s killMoved=%d", state, CaretName(win), gKillMoved);
            }
            TraceFocus(StrL("focus-state"));
            AppendTestResult(req, 0, state);
            break;
        }

        default:
            AppendError(req, StrL("unknown control command"));
            break;
    }
    req->done.Set();
}

// Snapshot for WaitRenderIdle. Must run on the UI thread: window/doc state
// and the cache walk both belong there. Does not block; the control thread
// polls so WM_PAINT can still request missing tiles.
void SnapshotRenderIdle(ControlRequest* req) {
    req->idleState = RenderIdleState::NotReady;
    req->idleInfo[0] = 0;
    if (gIsStartup) {
        // LoadOnStartup applies -zoom after the first paint; a snapshot
        // during that window would see the default-zoom tiles as "done"
        str::BufSet(Str(req->idleInfo, dimof(req->idleInfo)), StrL("startup"));
        req->done.Set();
        return;
    }
    if (len(gWindows) == 0) {
        str::BufSet(Str(req->idleInfo, dimof(req->idleInfo)), StrL("no-window"));
        req->done.Set();
        return;
    }
    MainWindow* win = gWindows[0];
    if (!win || !win->IsDocLoaded()) {
        str::BufSet(Str(req->idleInfo, dimof(req->idleInfo)), StrL("no-doc"));
        req->done.Set();
        return;
    }
    DisplayModel* dm = win->AsFixed();
    if (!dm) {
        // ebook / CHM / etc.: nothing in RenderCache to wait for
        req->idleState = RenderIdleState::Idle;
        str::BufSet(Str(req->idleInfo, dimof(req->idleInfo)), StrL("no-fixed"));
        req->done.Set();
        return;
    }
    // Paint first: that's what queues missing target tiles. Checking the
    // cache before this paint sees a leftover preview and no in-flight work.
    // DrainQueue runs RenderFinished from tiles that completed during the
    // paint; that posts another repaint which may request the next resolution.
    if (win->hwndCanvas) {
        InvalidateRect(win->hwndCanvas, nullptr, FALSE);
        UpdateWindow(win->hwndCanvas);
    }
    uitask::DrainQueue();
    if (win->hwndCanvas) {
        InvalidateRect(win->hwndCanvas, nullptr, FALSE);
        UpdateWindow(win->hwndCanvas);
    }
    float zoomV = dm->GetZoomVirtual(true);
    int pageNo = dm->FirstVisiblePageNo();
    if (pageNo < 1) {
        pageNo = 1;
    }
    float zoomR = dm->GetZoomReal(pageNo);
    USHORT res = gRenderCache ? gRenderCache->GetTileRes(dm, pageNo) : (USHORT)0;
    Size vp = dm->GetViewPort().Size();
    Str whyNot;
    bool busy = gRenderCache && gRenderCache->IsBusyFor(dm);
    bool ready = false;
    // LoadDocument Relayouts before the canvas has a real size; fit zoom then
    // stays unset and no page is visible. That is not idle (issue-1203).
    if (dm->zoomReal < 0.01f || dm->GetCanvasSize().IsEmpty() || vp.IsEmpty()) {
        whyNot = StrL("no-layout");
    } else {
        ready = gRenderCache && !busy && gRenderCache->VisibleTargetTilesReady(dm, &whyNot);
    }
    if (busy) {
        whyNot = StrL("rendering");
    }
    if (win->scrollAnimActive) {
        whyNot = StrL("scrolling");
        ready = false;
    }
    int nQ = gRenderCache ? gRenderCache->requestCount : -1;
    TempStr busyInfo = gRenderCache ? gRenderCache->BusyInfoTemp(dm) : (TempStr) "";
    str::BufSet(Str(req->idleInfo, dimof(req->idleInfo)),
                fmt("zoomV=%.1f zoomR=%.3f res=%d vp=%dx%d ready=%d q=%d why=%s %s", zoomV, zoomR, (int)res, vp.dx,
                    vp.dy, ready ? 1 : 0, nQ, whyNot, busyInfo));
    req->idleState = ready ? RenderIdleState::Idle : (gRenderCache ? RenderIdleState::Busy : RenderIdleState::NotReady);
    req->done.Set();
}

void SnapshotSessionRestore(ControlRequest* req) {
    req->idleState = RenderIdleState::NotReady;
    req->idleInfo[0] = 0;
    if (!IsSessionRestoreFinished() || gIsStartup) {
        str::BufSet(Str(req->idleInfo, dimof(req->idleInfo)), StrL("startup"));
        req->done.Set();
        return;
    }
    if (HasPendingDocumentLoads()) {
        str::BufSet(Str(req->idleInfo, dimof(req->idleInfo)), StrL("loading"));
        req->done.Set();
        return;
    }
    if (len(gWindows) > 0 && gWindows[0] && gWindows[0]->uiState.updatePending) {
        str::BufSet(Str(req->idleInfo, dimof(req->idleInfo)), StrL("ui-pending"));
        req->done.Set();
        return;
    }
    req->idleState = RenderIdleState::Idle;
    str::BufSet(Str(req->idleInfo, dimof(req->idleInfo)), StrL("restored"));
    req->done.Set();
}

// Snapshot for WaitHomePainted: the home page has been painted at least once
// after startup finished.
static void SnapshotHomePainted(ControlRequest* req) {
    req->idleState = RenderIdleState::NotReady;
    int n = gHomePagePaintCount;
    Str why = gIsStartup ? StrL("startup") : (n == 0 ? StrL("not-painted") : StrL("painted"));
    if (!gIsStartup && n > 0) {
        req->idleState = RenderIdleState::Idle;
    }
    str::BufSet(Str(req->idleInfo, dimof(req->idleInfo)), fmt("%s n=%d", why, n));
    req->done.Set();
}

// Block on the control thread until the home page's first paint. Optional
// first int arg is the timeout.
static void RunWaitHomePainted(ControlRequest* req) {
    i32 timeoutMs = 15000;
    IntArg(req, 0, timeoutMs);
    u64 start = GetTickCount64();
    u64 deadline = start + (u64)std::max(timeoutMs, 1);
    for (;;) {
        req->done.Reset();
        uitask::Post(MkFunc0<ControlRequest>(SnapshotHomePainted, req), "WaitHomePainted");
        req->done.Wait();
        if (req->idleState == RenderIdleState::Idle) {
            AppendTestResult(req, 0, Str(req->idleInfo));
            return;
        }
        if (GetTickCount64() >= deadline) {
            AppendTestResult(req, 1, fmt("timeout %s", Str(req->idleInfo)));
            return;
        }
        ControlPollSleep(start);
    }
}

static void RunControlOnUi(ControlRequest* req) {
    if ((ControlCmd)req->cmd == ControlCmd::WaitHomePainted) {
        RunWaitHomePainted(req);
        return;
    }
    uitask::Post(MkFunc0<ControlRequest>(ExecuteControlRequest, req), "SumatraControl");
    req->done.Wait();
}

// returns true if the app is quitting, so the listener thread should exit
// instead of blocking in ConnectNamedPipe (ASan shutdown hangs on that).
// A failed write of Quit still counts as quitting.
bool ProcessControlConnection(HANDLE h) {
    for (;;) {
        ControlServeResult step = ServeControlRequest(h, RunControlOnUi);
        if (!step.hadRequest) {
            return false;
        }
        if (!step.wrote || step.isQuit) {
            return step.isQuit;
        }
    }
}

void StartSumatraControl(Str pipeName) {
    if (len(pipeName) == 0) {
        return;
    }
    auto* arg = new ControlThreadArg{str::Dup(pipeName)};
    RunAsync(MkFunc0(SumatraControlThread, arg), StrL("SumatraControl"));
}
