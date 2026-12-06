/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

// code used in both Installer.cpp and Uninstaller.cpp

#include "base/Base.h"
#include "base/AutoWin.h"
#include "base/File.h"
#include "base/Win.h"

#include "Translations.h"

#include "RegistryPreview.h"
#include "RegistrySearchFilter.h"
#include "RegistryShell.h"

#include "Settings.h"
#include "SumatraConfig.h"
#include "Flags.h"
#include "Version.h"
#include "gui/UIModels.h"
#include "gui/Layout.h"
#include "gui/win/WinGui.h"
#include "gui/Dpi.h"
#include "gui/PlatformFont.h"
#include "gui/Gfx.h"
#include "gui/VirtCtrl.h"
#include "gui/GuiColors.h"
#include "gui/win/ChromeCtrl.h"

#include "AppSettings.h"
#include "SumatraPDF.h"
#include "Theme.h"
#include "DarkMode.h"
#include "HomePage.h"
#include "HomePageCommon.h"
#include "EngineBase.h"
#include "SumatraDialogs.h"
#include "shared/PdfToolsCommon.h"

#include "Installer.h"
#include "InstallerUtil.h"

HWND gHwndFrame = nullptr;
__unused static bool gForceCrash = false;

static Str gMsg;
static InstallerMsg gMsgKind = InstallerMsg::Normal;

constexpr Str kSearchFilterDllName = StrL("PdfFilter.dll");
constexpr Str kPreviewDllName = StrL("PdfPreview.dll");

#if defined(SOLOKPDF_PDFIUM)
static HKEY gShellRoots[] = {HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE};

static TempStr ShellOwnerDirTemp(HKEY root) {
    TempStr key = GetRegPathUninstTemp(StrL(kAppName));
    TempStr dir = ReadShellValueTemp(root, key, StrL("InstallLocation"));
    return str::EndsWithI(dir, StrL(".exe")) ? path::GetDirTemp(dir) : dir;
}

static TempStr OwnedShellDirTemp(HKEY root, Str dir) {
    TempStr owner = ShellOwnerDirTemp(root);
    return path::IsSame(owner, dir) ? owner : TempStr{};
}
#endif

void SetMsg(Str msg, InstallerMsg kind) {
    gMsg = str::Dup(GetPermArena(), msg);
    gMsgKind = kind;
}

// whether the previous installation registered the search filter / previewer
void GetPrevInstallShellExt(PreviousInstallationInfo* info) {
#if defined(SOLOKPDF_PDFIUM)
    for (HKEY root : gShellRoots) {
        TempStr dir = OwnedShellDirTemp(root, info->installationDir);
        if (len(dir) == 0) {
            continue;
        }
        auto ours = GetOwnedPreviewHandlers(path::JoinTemp(dir, kPreviewDllName), root);
        info->previewInstalled |= ours.preview != 0;
        info->thumbnailsInstalled |= ours.thumbnails != 0;
        info->searchFilterInstalled |= IsOwnedSearchFilter(path::JoinTemp(dir, kSearchFilterDllName), root);
    }
#else
    info->searchFilterInstalled = IsSearchFilterInstalled();
    PreviewHandlers ours = GetOurPreviewHandlers();
    PreviewHandlers foreign = GetForeignPreviewHandlers();
    info->previewInstalled = ours.preview != 0;
    info->thumbnailsInstalled = ours.thumbnails != 0;
    info->foreignPreview = foreign.preview;
    info->foreignThumbnails = foreign.thumbnails;
    logf("GetPrevInstallShellExt: search filter: %d, preview: %d, thumbnails: %d, foreign: 0x%x 0x%x\n",
         (int)info->searchFilterInstalled, (int)info->previewInstalled, (int)info->thumbnailsInstalled, foreign.preview,
         foreign.thumbnails);
#endif
}

static TempStr GetExistingInstallationFilePathTemp(Str name) {
    TempStr dir = GetExistingInstallationDirTemp();
    if (len(dir) == 0) {
        return {};
    }
    return path::JoinTemp(dir, name);
}

TempStr GetShortcutPathTemp(int csidl) {
    TempStr dir = GetSpecialFolderTemp(csidl, false);
    if (len(dir) == 0) {
        return {};
    }
    TempStr lnkName = str::JoinTemp(StrL(kAppName), StrL(".lnk"));
    return path::JoinTemp(dir, lnkName);
}

void RegisterSearchFilter(bool allUsers, Str installDir) {
    TempStr dllPath = GetInstallationFilePathTemp(installDir, Str(kSearchFilterDllName));
    logf("RegisterSearchFilter() dllPath=%s\n", dllPath);
#if defined(SOLOKPDF_PDFIUM)
    HKEY root = allUsers ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER;
    bool ok = InstallSearchFilter(dllPath, allUsers, ShellHandlerChoice::Replace) &&
              UninstallSearchFilter(dllPath, root, true);
#else
    bool ok = InstallSearchFilter(dllPath, allUsers);
#endif
    if (ok) {
        log(StrL("  did register\n"));
        return;
    }
    log(StrL("  failed to register\n"));
    NotifyFailed(Tr("Couldn't install PDF search filter"));
}

void UnRegisterSearchFilter() {
    TempStr dllPath = GetExistingInstallationFilePathTemp(Str(kSearchFilterDllName));
    logf("UnRegisterSearchFilter() dllPath=%s\n", dllPath);
#if defined(SOLOKPDF_PDFIUM)
    bool ok = true;
    Str dir = GetExistingInstallationDirTemp();
    for (HKEY root : gShellRoots) {
        if (OwnedShellDirTemp(root, dir)) {
            ok &= UninstallSearchFilter(dllPath, root);
        }
    }
#else
    bool ok = UninstallSearchFilter();
#endif
    if (ok) {
        log(StrL("  did unregister\n"));
        return;
    }
    log(StrL("  failed to unregister\n"));
    NotifyFailed(Tr("Couldn't uninstall PDF search filter"));
}

void RegisterPreviewer(bool allUsers, Str installDir, const PreviewHandlers& which) {
    TempStr dllPath = GetInstallationFilePathTemp(installDir, Str(kPreviewDllName));
    logf("RegisterPreviewer() dllPath=%s\n", dllPath);
#if defined(SOLOKPDF_PDFIUM)
    HKEY root = allUsers ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER;
    bool ok = InstallPreviewDll(dllPath, allUsers, which, ShellHandlerChoice::Replace) &&
              UninstallPreviewDll(dllPath, root, which);
#else
    bool ok = InstallPreviewDll(dllPath, allUsers, which);
#endif
    if (ok) {
        log(StrL("  did register\n"));
        return;
    }
    log(StrL("  failed to register\n"));
    NotifyFailed(Tr("Couldn't install PDF previewer"));
}

void UnRegisterPreviewer() {
    TempStr dllPath = GetExistingInstallationFilePathTemp(Str(kPreviewDllName));
    logf("UnRegisterPreviewer() dllPath=%s\n", dllPath);
#if defined(SOLOKPDF_PDFIUM)
    bool ok = true;
    Str dir = GetExistingInstallationDirTemp();
    for (HKEY root : gShellRoots) {
        if (OwnedShellDirTemp(root, dir)) {
            ok &= UninstallPreviewDll(dllPath, root);
        }
    }
#else
    bool ok = UninstallPreviewDll();
#endif
    if (ok) {
        log(StrL("  did unregister\n"));
        return;
    }
    log(StrL(" failed to unregister\n"));
    NotifyFailed(Tr("Couldn't uninstall PDF previewer"));
}

#if defined(SOLOKPDF_PDFIUM)
void UpdateShellExtensions(const Flags& cli, const PreviewHandlers& which) {
    HKEY target = cli.allUsers ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER;
    TempStr existing = GetExistingInstallationDirTemp();
    TempStr oldDir = OwnedShellDirTemp(target, existing);
    TempStr machine = cli.allUsers ? TempStr{} : OwnedShellDirTemp(HKEY_LOCAL_MACHINE, existing);
    TempStr oldPreview = oldDir ? path::JoinTemp(oldDir, kPreviewDllName) : TempStr{};
    TempStr oldFilter = oldDir ? path::JoinTemp(oldDir, kSearchFilterDllName) : TempStr{};
    TempStr preview = path::JoinTemp(cli.installDir, kPreviewDllName);
    TempStr filter = path::JoinTemp(cli.installDir, kSearchFilterDllName);
    ShellHandlerChoice choice = cli.replaceShellHandlers ? ShellHandlerChoice::Replace : ShellHandlerChoice::Preserve;
    TempStr machinePreview = machine ? path::JoinTemp(machine, kPreviewDllName) : TempStr{};
    TempStr machineFilter = machine ? path::JoinTemp(machine, kSearchFilterDllName) : TempStr{};
    bool previewOk = InstallPreviewDll(preview, cli.allUsers, which, choice, oldPreview, machinePreview);
    bool filterOk = !cli.withFilter || InstallSearchFilter(filter, cli.allUsers, choice, oldFilter, machineFilter);

    // Publish the new registrations before retiring classes from the previous installation.
    for (HKEY root : gShellRoots) {
        TempStr dir = OwnedShellDirTemp(root, existing);
        if (len(dir) == 0) {
            continue;
        }
        if (previewOk) {
            previewOk &=
                UninstallPreviewDll(path::JoinTemp(dir, kPreviewDllName), root,
                                    root == target ? which : PreviewHandlers{}, root == target ? preview : TempStr{});
        }
        if (filterOk) {
            filterOk &= UninstallSearchFilter(path::JoinTemp(dir, kSearchFilterDllName), root,
                                              root == target && cli.withFilter);
        }
    }
    if (!previewOk) {
        NotifyFailed(Tr("Couldn't update PDF previewer registration"));
    }
    if (!filterOk) {
        NotifyFailed(Tr("Couldn't update PDF search filter registration"));
    }
}
#endif

// Kill processes that have any of our install-dir modules loaded:
// libsumatrapdf.dll, PdfFilter.dll, PdfPreview.dll, SumatraPDF.exe.
// dllhost/prevhost/SearchFilterHost load the shell-extension DLLs; they may
// keep PdfFilter.dll locked even after libsumatrapdf.dll was renamed aside.
// returns false if there are processes and we failed to kill them
bool KillProcessesUsingInstallationDir(Str dir) {
    logf("KillProcessesUsingInstallationDir('%s')\n", dir);
    if (len(dir) == 0) {
        return true;
    }
    TempStr libsumatrapdf = path::JoinTemp(dir, StrL("libsumatrapdf.dll"));
    TempStr libmupdfLegacy = path::JoinTemp(dir, StrL("libmupdf.dll")); // through 3.6
    TempStr filterDll = path::JoinTemp(dir, Str(kSearchFilterDllName));
    TempStr previewDll = path::JoinTemp(dir, Str(kPreviewDllName));
    TempStr exePath = path::JoinTemp(dir, Str(kExeName));

    AutoCloseHandle snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (INVALID_HANDLE_VALUE == snap) {
        return false;
    }

    bool killedAllProcesses = true;
    PROCESSENTRY32W proc{};
    proc.dwSize = sizeof(proc);
    BOOL ok = Process32First(snap, &proc);
    while (ok) {
        DWORD procID = proc.th32ProcessID;
        bool uses = IsProcessUsingFiles(procID, libsumatrapdf, libmupdfLegacy) ||
                    IsProcessUsingFiles(procID, filterDll, previewDll) || IsProcessUsingFiles(procID, exePath, {});
        if (uses) {
            TempStr s = ToUtf8Temp(proc.szExeFile);
            logf("  attempting to kill process %d '%s'\n", (int)procID, s);
            bool didKill = KillProcWithId(procID, true);
            logf("  KillProcWithId(%d) returned %d\n", (int)procID, (int)didKill);
            if (!didKill) {
                killedAllProcesses = false;
            }
        }
        proc.dwSize = sizeof(proc);
        ok = Process32Next(snap, &proc);
    }

    // Also target by module path (covers short-lived filter hosts).
    const TempStr modulePaths[] = {libsumatrapdf, libmupdfLegacy, filterDll, previewDll, exePath};
    for (TempStr mod : modulePaths) {
        if (file::Exists(mod)) {
            int n = KillProcessesWithModule(mod, true);
            if (n > 0) {
                logf("  KillProcessesWithModule('%s') killed=%d\n", mod, n);
            }
        }
    }
    return killedAllProcesses;
}

// Unregister PdfFilter/PdfPreview (so Windows Search / Explorer stop loading
// them) and kill processes still holding install-dir files. Must run before
// overwriting those DLLs — especially on elevated -run-install-now, which
// skips the GUI path's CheckInstallUninstallPossible().
// removedOut (optional): state to pass to RestoreShellExtensions if install fails.
void FreeInstallationFilesInUse(Str installDir, bool allUsers, ShellExtInstallState* removedOut) {
    logf("FreeInstallationFilesInUse('%s' allUsers=%d)\n", installDir, (int)allUsers);

#if !defined(SOLOKPDF_PDFIUM)
    ShellExtInstallState removed{};
    removed.searchFilter = IsSearchFilterInstalled();
    PreviewHandlers ours = GetOurPreviewHandlers();
    removed.ourPreview = ours.preview;
    removed.ourThumbnails = ours.thumbnails;
    removed.allUsers = allUsers;
    if (installDir) {
        removed.installDir = str::Dup(installDir);
    }

    if (removed.searchFilter) {
        log(StrL("  unregistering search filter before file overwrite\n"));
        UninstallSearchFilter();
    }
    if (removed.ourPreview || removed.ourThumbnails) {
        log(StrL("  unregistering previewer before file overwrite\n"));
        UninstallPreviewDll();
    }
#endif

    if (installDir) {
        KillProcessesUsingInstallationDir(installDir);
    }
    TempStr existing = GetExistingInstallationDirTemp();
    if (existing && (len(installDir) == 0 || !str::EqI(existing, installDir))) {
        KillProcessesUsingInstallationDir(existing);
    }

    // Brief pause so terminated SearchFilterHost / dllhost release file handles.
    Sleep(250);

#if !defined(SOLOKPDF_PDFIUM)
    if (removedOut) {
        str::Free(removedOut->installDir);
        *removedOut = removed;
        // ownership of installDir transferred to caller
        removed.installDir = {};
    } else {
        str::Free(removed.installDir);
    }
#else
    (void)removedOut;
#endif
}

void RestoreShellExtensions(const ShellExtInstallState& state) {
    if (len(state.installDir) == 0) {
        log(StrL("RestoreShellExtensions: no installDir, skip\n"));
        return;
    }
    logf("RestoreShellExtensions: filter=%d preview=0x%x thumbnails=0x%x allUsers=%d dir='%s'\n",
         (int)state.searchFilter, state.ourPreview, state.ourThumbnails, (int)state.allUsers, state.installDir);
    if (state.searchFilter) {
        RegisterSearchFilter(state.allUsers, state.installDir);
    }
    if (state.ourPreview || state.ourThumbnails) {
        RegisterPreviewer(state.allUsers, state.installDir, {state.ourPreview, state.ourThumbnails});
    }
}

// return names of processes that are running part of the installation
// (i.e. have libsumatrapdf.dll, PdfFilter.dll, or PdfPreview.dll loaded)
void ProcessesUsingInstallation(StrVec& names) {
    log(StrL("ProcessesUsingInstallation()\n"));
    TempStr dir = GetExistingInstallationDirTemp();
    if (len(dir) == 0) {
        return;
    }
    TempStr libsumatrapdf = path::JoinTemp(dir, StrL("libsumatrapdf.dll"));
    TempStr libmupdfLegacy = path::JoinTemp(dir, StrL("libmupdf.dll")); // through 3.6
    TempStr filterDll = path::JoinTemp(dir, Str(kSearchFilterDllName));
    TempStr previewDll = path::JoinTemp(dir, Str(kPreviewDllName));
    TempStr exePath = path::JoinTemp(dir, Str(kExeName));

    AutoCloseHandle snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (INVALID_HANDLE_VALUE == snap) {
        return;
    }

    PROCESSENTRY32W proc{};
    proc.dwSize = sizeof(proc);
    BOOL ok = Process32First(snap, &proc);
    while (ok) {
        DWORD procID = proc.th32ProcessID;
        bool uses = IsProcessUsingFiles(procID, libsumatrapdf, libmupdfLegacy) ||
                    IsProcessUsingFiles(procID, filterDll, previewDll) || IsProcessUsingFiles(procID, exePath, {});
        if (uses) {
            // TODO: this kils ReadableProcName logic
            TempStr s = ToUtf8Temp(proc.szExeFile);
            TempStr name = fmt("%s (%d)", s, (int)procID);
            names.Append(name);
        }
        proc.dwSize = sizeof(proc);
        ok = Process32Next(snap, &proc);
    }
}

//--- the window (ADR-044)

// The installer's and the uninstaller's window is an app dialog: the app's
// theme, UI font and controls (ChromeCtrl.h).
//
//   ||||| SolokPDF                      the brand, as About shows it
//   64-bit, built ...                   muted
//
//   Thank you for choosing SolokPDF!    the message, in the larger font
//   [ Close SolokPDF to continue. ]     a failure, in the warning colors
//
//   options                             the installer's, while shown
//   [Options]        [Install SolokPDF] the footer

constexpr const WCHAR* kInstallerWindowClassName = L"SUMATRA_PDF_INSTALLER_FRAME";
constexpr int kInstallerPadDy = 16;
constexpr int kInstallerVersionGapDy = 2;
constexpr int kInstallerMsgGapDy = 8;
// a warning's text to the edge of its fill
constexpr int kWarningPadDx = 8;
constexpr int kWarningPadDy = 4;
// how often the message loop runs its idle check
constexpr DWORD kInstallerIdleMs = 1000;

// the installed app's settings, or -appdata's
static TempStr AppSettingsDirTemp() {
    if (len(gCli->appdataDir) > 0) {
        return path::NormalizeTemp(gCli->appdataDir);
    }
    TempStr dir = GetSpecialFolderTemp(CSIDL_LOCAL_APPDATA, false);
    return path::JoinTemp(dir, StrL(kAppName));
}

PlatformFont* InstallerFont() {
    return DlgUiFont(kToolDlgTextFontPx);
}

// shows a changed message before a long operation blocks the message loop
void InstallerRepaintNow() {
    HwndRepaintNow(gHwndFrame);
}

// the height of `s` wrapped at `width`, or 0
static int MessageDy(Gfx* gfx, Str s, PlatformFont* font, int width) {
    return len(s) > 0 ? gfx->MeasureWrappedHeight(s, font, width) : 0;
}

// a failure: the warning notifications' colors, as a chip that fits the text
static int PaintWarning(Gfx* gfx, Str s, PlatformFont* font, Rect r, u32 flags) {
    int padDx = DpiScale(kWarningPadDx);
    int padDy = DpiScale(kWarningPadDy);
    int textDx = std::min(gfx->MeasureText(s, font).dx, r.dx - (2 * padDx));
    int textDy = MessageDy(gfx, s, font, textDx);
    Rect chip{r.x + ((r.dx - textDx) / 2) - padDx, r.y, textDx + (2 * padDx), textDy + (2 * padDy)};
    gfx->FillRoundedRect(chip, DpiScale(2 * kCtrlRadiusDip), ThemeNotificationsHighlightColor());
    Rect rt{chip.x + padDx, chip.y + padDy, textDx, textDy};
    gfx->DrawText(s, rt, flags, font, ThemeNotificationsHighlightTextColor());
    return chip.dy;
}

static void PaintMessage(VirtPaintCtx* ctx) {
    Gfx* gfx = ctx->gfx;
    Rect r = ctx->content;
    u32 flags = gfxTextCenter | gfxTextWrap | (IsUIRtl() ? gfxTextRtl : 0);
    PlatformFont* font = DlgUiFont(kToolDlgQueryFontPx);
    int gap = DpiScale(kInstallerMsgGapDy);
    if (len(gMsg) > 0) {
        if (gMsgKind == InstallerMsg::Failed) {
            r.y += PaintWarning(gfx, gMsg, font, r, flags) + gap;
        } else {
            int dy = MessageDy(gfx, gMsg, font, r.dx);
            gfx->DrawText(gMsg, {r.x, r.y, r.dx, dy}, flags, font, ThemeWindowTextColor());
            r.y += dy + gap;
        }
    }
    if (len(gMsgError) > 0) {
        PaintWarning(gfx, gMsgError, InstallerFont(), r, flags);
    }
}

VirtCtrl* NewInstallerMessage() {
    auto* msg = new VirtCustom();
    msg->flags |= vwfNoHitTest;
    msg->onPaint = MkFunc1Void(PaintMessage);
    msg->padding = DpiScaledInsets(0, kToolDlgPadDx);
    return msg;
}

// the brand over the version line, as About shows them
static ILayout* NewInstallerHeader() {
    auto* box = new VBox();
    box->alignCross = CrossAxisAlign::CrossCenter;
    box->AddChild(NewAppBrand());
    box->AddChild(new Spacer(0, DpiScale(kInstallerVersionGapDy)));
    box->AddChild(NewVirtText({
        .s = AboutVersionLineTemp(),
        .font = DlgUiFont(kToolDlgMetaFontPx),
        .role = TextRole::Muted,
        .isRtl = IsUIRtl(),
    }));
    return new Padding(box, DpiScaledInsets(kInstallerPadDy, kToolDlgPadDx));
}

// the header, then the message and the options (can be null) sharing the
// middle, then the footer
ILayout* NewInstallerLayout(VirtCtrl* message, ILayout* options, HBox* footer) {
    auto* middle = new Overlay();
    middle->AddChild(message, CrossAxisAlign::Stretch, CrossAxisAlign::Stretch);
    if (options) {
        middle->AddChild(options, CrossAxisAlign::Stretch, CrossAxisAlign::CrossEnd);
    }
    auto* root = new VBox();
    root->alignCross = CrossAxisAlign::Stretch;
    root->AddChild(NewInstallerHeader());
    root->AddChild(middle, 1);
    root->AddChild(new Padding(footer, DpiScaledInsets(kToolDlgFootPadDy, kToolDlgPadDx)));
    return root;
}

static void OnInstallerDestroy(WindowBase::DestroyEvent*) {
    PostQuitMessage(0);
}

// Creates the hidden window in the app's theme and UI font, at the installer's
// size. Esc closes it, as Cancel did.
bool CreateInstallerFrame(WindowBase* w, Str title) {
    DarkModeInit();
    LoadSettingsReadOnly(AppSettingsDirTemp());

    CreateCustomArgs args;
    args.className = kInstallerWindowClassName;
    args.title = title;
    args.visible = false;
    args.style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN;
    args.font = InstallerFont();
    args.isRtl = IsUIRtl();
    args.icon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(GetAppIconID()));
    w->closeOnEsc = true;
    w->onDestroy = MkFunc1Void(OnInstallerDestroy);
    w->CreateCustom(args);
    if (!w->hwnd) {
        return false;
    }
    gHwndFrame = w->hwnd;
    DpiSetFromHwnd(w->hwnd);
    int dx = GetInstallerWinDx();
    int dy = kInstallerWinDy;
    DpiScale(dx, dy);
    HwndResizeClientSize(w->hwnd, dx, dy);
    return true;
}

// lays out `layout`, applies the theme and shows the window, centered
void ShowInstallerFrame(WindowBase* w, ILayout* layout) {
    w->layout = layout;
    w->DoLayout();
    w->UpdateTheme();
    HwndCenterDialog(w->hwnd);
    ShowAppWindow(w->hwnd, SW_SHOW);
}

// Windows' light / dark switch (Theme = System) and high contrast reach the
// window as they reach the app's
void InstallerOnSettingChange(UINT msg, LPARAM lp) {
    if (msg != WM_SETTINGCHANGE) {
        return;
    }
    if (lp && str::EqI(ToUtf8Temp((const WCHAR*)lp), StrL("ImmersiveColorSet"))) {
        UpdateThemeAfterSystemColorChange();
    }
    UpdateThemeAfterHighContrastChange();
}

// the message loop: the dialog keys, then `idle` at least once a second
int RunInstallerLoop(HWND hwnd, const Func0& idle) {
    MSG msg;
    for (;;) {
        MsgWaitForMultipleObjects(0, nullptr, TRUE, kInstallerIdleMs, QS_ALLINPUT);
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                return (int)msg.wParam;
            }
            if (PreTranslateMessage(msg) || IsDialogMessage(hwnd, &msg)) {
                continue;
            }
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        idle.Call();
    }
}
