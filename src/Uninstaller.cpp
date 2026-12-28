/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */
#include "base/Base.h"
#include "base/File.h"
#include "base/Timer.h"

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

#include "Settings.h"
#include "SumatraConfig.h"
#include "Flags.h"
#include "SumatraPDF.h"
#include "Installer.h"
#include "InstallerUtil.h"
#include "AppTools.h"
#include "Translations.h"
#include "Version.h"
#include "SumatraDialogs.h"

#include "RegistryPreview.h"
#include "RegistrySearchFilter.h"
#include "SumatraLog.h"

static WindowBase* gWin = nullptr;
static ThreadHandle hThread = nullptr;
static bool success = false;
static VirtButton* gButtonExit = nullptr;
static VirtButton* gButtonUninstaller = nullptr;
#if !defined(SOLOKPDF_PDFIUM)
static bool gWasSearchFilterInstalled = false;
static bool gWasPreviewInstaller = false;
static PreviewHandlers gOurPreviewHandlers;
#endif
static Str gUninstallerLogPath;

static void UninstallerThread() {
    log(StrL("UninstallerThread started\n"));
#if defined(SOLOKPDF_PDFIUM)
    UnRegisterSearchFilter();
    UnRegisterPreviewer();
    KillProcessesUsingInstallationDir(gCli->installDir);
#endif
    // also kill the original uninstaller, if it's just spawned
    // a DELETE_ON_CLOSE copy from the temp directory
    TempStr exePath = GetInstalledExePathTemp();
    TempStr ownPath = GetSelfExePathTemp();
    if (!path::IsSame(exePath, ownPath)) {
        KillProcessesWithModule(exePath, true);
    }

    // TODO: reconsider what is failure
    bool ok = RemoveUninstallerRegistryInfo(HKEY_LOCAL_MACHINE);
    ok |= RemoveUninstallerRegistryInfo(HKEY_CURRENT_USER);

    if (!ok) {
        log(StrL("RemoveUninstallerRegistryInfo failed\n"));
        NotifyFailed(Tr("Failed to delete uninstaller registry keys"));
    }

#if !defined(SOLOKPDF_PDFIUM)
    gWasSearchFilterInstalled = false;
    gWasPreviewInstaller = false;
#endif

    RemoveInstallRegistryKeys(HKEY_LOCAL_MACHINE);
    RemoveInstallRegistryKeys(HKEY_CURRENT_USER);
    RemoveAppShortcuts();

    RemoveInstallDirFromPath(gCli->allUsers, gCli->installDir);
    RemoveInstalledFiles();
    LoggedDeleteRegValue(HKEY_CURRENT_USER, StrL("Software\\Microsoft\\Windows\\CurrentVersion\\Run"),
#if defined(SOLOKPDF_PDFIUM)
                         StrL("SolokPDF-QuickLook"));
#else
                         StrL("SumatraPDF-QuickLook"));
#endif

    // always succeed, even for partial uninstallations
    success = true;

    log(StrL("UninstallerThread finished\n"));
    if (!gCli->silent) {
        PostMessageW(gHwndFrame, kWmAppInstallationFinished, 0, 0);
    }
}

static void OnButtonUninstall(VirtMouseEvent*) {
    if (!CheckInstallUninstallPossible()) {
        return;
    }

    // disable the button during uninstallation
    gButtonUninstaller->SetIsEnabled(false);
    SetMsg(Tr("Uninstallation in progress..."), InstallerMsg::Normal);
    HwndRepaintNow(gHwndFrame);

    auto fn = MkFunc0Void(UninstallerThread);
    hThread = StartThread(fn, StrL("UninstallerThread"));
    if (!hThread) {
        // nothing was removed: say so and let the user retry
        log(StrL("OnButtonUninstall: couldn't start the uninstaller thread\n"));
        gButtonUninstaller->SetIsEnabled(true);
        SetMsg(Tr("Uninstallation failed"), InstallerMsg::Failed);
        HwndRepaintNow(gHwndFrame);
    }
}

static void OnButtonExit(VirtMouseEvent*) {
    SendMessageW(gHwndFrame, WM_CLOSE, 0, 0);
}

// Close takes Uninstall's place; Enter clicks it
static void OnUninstallationFinished() {
    gButtonUninstaller->SetVisibility(Visibility::Collapse);
    gButtonExit->SetVisibility(Visibility::Visible);
    gButtonExit->SetIsDefault(true);
    InstallerMsg kind = gMsgError ? InstallerMsg::Failed : InstallerMsg::Normal;
    SetMsg(fmt(Tr("%s has been uninstalled.").s, StrL(kAppName)), kind);
    gMsgError = gFirstError;
    gWin->DoLayout();
    HwndRepaintNow(gHwndFrame);

    SafeCloseThreadHandle(&hThread);
}

static void OnUninstallerWndProc(WindowBase::WndProcEvent* ev) {
    InstallerOnSettingChange(ev->msg, ev->lparam);
    if (ev->msg != kWmAppInstallationFinished) {
        return;
    }
    OnUninstallationFinished();
    RaiseAppWindow(ev->hwnd, WindowRaise::Foreground);
    ev->didHandle = true;
}

// Uninstall looks like the window's action but isn't the default: Enter
// didn't uninstall before either
static bool CreateUninstallerWindow() {
    gWin = new WindowBase();
    gWin->onWndProc = MkFunc1Void(OnUninstallerWndProc);
    TempStr title = fmt(Tr("%s %s Uninstaller").s, StrL(kAppName), StrL(CURR_VERSION_STRA));
    if (!CreateInstallerFrame(gWin, title)) {
        return false;
    }

    HWND hwnd = gWin->hwnd;
    PlatformFont* font = InstallerFont();
    Str s = fmt(Tr("Uninstall %s").s, StrL(kAppName));
    gButtonUninstaller = NewCtrlButton(hwnd, s, font, CtrlSurface::Dialog, CtrlButton::Primary);
    gButtonUninstaller->onClick = MkFunc1Void(OnButtonUninstall);
    gButtonExit = NewCtrlButton(hwnd, Tr("Close"), font, CtrlSurface::Dialog, CtrlButton::Primary);
    gButtonExit->onClick = MkFunc1Void(OnButtonExit);
    gButtonExit->SetVisibility(Visibility::Collapse);

    HBox* footer = NewDlgRow();
    footer->AddChild(new Spacer(0, 0), 1);
    footer->AddChild(gButtonUninstaller);
    footer->AddChild(gButtonExit);
    gWin->layout = NewInstallerLayout(NewInstallerMessage(), nullptr, footer);
    return true;
}

static void ShowUsage() {
    // Note: translation services aren't initialized at this point, so English only
    TempStr caption = str::JoinTemp(StrL(kAppName), StrL(" Uninstaller Usage"));
    TempStr msg = fmt(R"(uninstall.exe [/s][/d <path>]

/s	uninstalls %s silently (without user interaction).
/d	changes the directory from where %s will be uninstalled.)",
                      StrL(kAppName), StrL(kAppName));
    MsgBox(nullptr, msg, caption, MB_OK | MB_ICONINFORMATION);
}

static bool InstanceInit() {
    if (!CreateUninstallerWindow()) {
        return false;
    }
    SetDefaultMsg();
    ShowInstallerFrame(gWin, gWin->layout);
    RaiseAppWindow(gHwndFrame, WindowRaise::Foreground);
    return true;
}

static TimeStamp gLastPossibleCheck;

// Before the uninstallation starts, asks again for processes using the
// installation to be closed, at most once per ten seconds
static void CheckPossibleIfDue() {
    if (!gButtonUninstaller->IsEnabled() || !gButtonUninstaller->IsVisible()) {
        return;
    }
    if (TimeSinceInMs(gLastPossibleCheck) <= kTenSecondsInMs) {
        return;
    }
    CheckInstallUninstallPossible(true);
    gLastPossibleCheck = TimeGet();
}

static int RunApp() {
    gLastPossibleCheck = TimeGet();
    return RunInstallerLoop(gHwndFrame, MkFunc0Void(CheckPossibleIfDue));
}

int RunUninstaller() {
    gLogRegistryCalls = true;
    Str uninstallerLogPath;
    trans::SetCurrentLangByCode(trans::DetectUserLang());

    if (gCli->log) {
        // same as installer
        uninstallerLogPath = GetInstallerLogPath();
        if (uninstallerLogPath) {
            StartLogToFile(uninstallerLogPath, false);
        }
        logf("------------- Starting %s uninstallation\n", StrL(kAppName));
    }

    // TODO: remove dependency on this in the uninstaller
    // dup from the perm arena: flag strings are never individually freed
    gCli->installDir = str::Dup(GetPermArena(), GetExistingInstallationDirTemp());
    Str instDir = gCli->installDir;
    TempStr cmdLine = ToUtf8Temp(GetCommandLineW());
    TempStr exePath = GetSelfExePathTemp();
    logf("Running uninstaller '%s' with args '%s' for '%s'\n", exePath, cmdLine, instDir);

    int ret = 1;
    auto installerExists = file::Exists(exePath);
    if (!installerExists) {
        log(StrL("Uninstaller executable doesn't exist\n"));
        auto caption = Tr("Uninstallation failed");
        auto msg = fmt(Tr("%s installation not found.").s, StrL(kAppName));
        MsgBox(nullptr, msg, caption, MB_ICONEXCLAMATION | MB_OK);
        goto Exit;
    }

    if (gCli->showHelp) {
        ShowUsage();
        ret = 0;
        goto Exit;
    }

    RelaunchMaybeElevatedFromTempDirectory(gCli);

#if !defined(SOLOKPDF_PDFIUM)
    gWasSearchFilterInstalled = IsSearchFilterInstalled();
    if (gWasSearchFilterInstalled) {
        log(StrL("Search filter is installed\n"));
    }
    gWasPreviewInstaller = IsPreviewInstalled();
    gOurPreviewHandlers = GetOurPreviewHandlers();
    if (gWasPreviewInstaller) {
        log(StrL("Previewer is installed\n"));
    }

    // unregister search filter and previewer to reduce
    // possibility of blocking
    if (gWasSearchFilterInstalled) {
        UnRegisterSearchFilter();
    }
    if (gWasPreviewInstaller) {
        UnRegisterPreviewer();
    }
#endif

    gDefaultMsg = str::Dup(fmt(Tr("Are you sure you want to uninstall %s?").s, StrL(kAppName)));

    if (gCli->silent) {
        UninstallerThread();
        ret = success ? 0 : 1;
        goto Exit;
    }

    if (!InstanceInit()) {
        goto Exit;
    }
    ret = RunApp();

#if !defined(SOLOKPDF_PDFIUM)
    // re-register if we un-registered but uninstallation was cancelled
    if (gWasSearchFilterInstalled) {
        RegisterSearchFilter(gCli->allUsers, gCli->installDir);
    }
    if (gWasPreviewInstaller) {
        RegisterPreviewer(gCli->allUsers, gCli->installDir, gOurPreviewHandlers);
    }
#endif
    InitSelfDelete();
    LaunchFileIfExists(uninstallerLogPath);

Exit:
#if 0 // technically a leak but there's no point
    str::Free(gFirstError);
#endif
    return ret;
}
