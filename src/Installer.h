/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

constexpr int kInstallerWinDy = 340;

// DWORD 0|1 in the uninstall key: whether the install created a desktop shortcut
#define kRegDesktopShortcut "DesktopShortcut"

enum class PreviousInstallationType {
    None = 0,
    User = 1,
    Machine = 2,
    Both = 3
};

struct PreviousInstallationInfo {
    Str installationDir;
    PreviousInstallationType typ = PreviousInstallationType::None;
    bool searchFilterInstalled = false;
    bool previewInstalled = false;
    bool thumbnailsInstalled = false;
    // other apps' handlers, a bit per extension (see PreviewHandlers)
    u32 foreignPreview = 0;
    u32 foreignThumbnails = 0;
    bool allUsers = false;
    // installs before the DesktopShortcut registry value always created one
    bool desktopShortcut = true;

    PreviousInstallationInfo() = default;
    ~PreviousInstallationInfo();
};

constexpr int kWmAppInstallationFinished = (WM_APP + 1);
constexpr int kWmAppStartInstallation = (WM_APP + 2);
// tests: shows the options; returns the footer's top in client pixels
constexpr int kWmAppShowOptions = (WM_APP + 44);

extern Str gFirstError;
extern Str gDefaultMsg;
extern HWND gHwndFrame;
extern Str gMsgError;

enum class InstallerMsg {
    Normal,
    Failed,
};

struct ILayout;
struct HBox;
struct VirtCtrl;
struct PlatformFont;
struct WindowBase;

bool CreateInstallerFrame(WindowBase* w, Str title);
void ShowInstallerFrame(WindowBase* w, ILayout* layout);
ILayout* NewInstallerLayout(VirtCtrl* message, ILayout* options, HBox* footer);
VirtCtrl* NewInstallerMessage();
PlatformFont* InstallerFont();
void InstallerOnSettingChange(UINT msg, LPARAM lp);
int RunInstallerLoop(HWND hwnd, const Func0& idle);

void NotifyFailed(Str msg);

void SetMsg(Str msg, InstallerMsg kind);
void SetDefaultMsg();

int KillProcessesWithModule(Str modulePath, bool waitUntilTerminated);

TempStr GetShortcutPathTemp(int csidl);

bool ExtractInstallerFiles(Str dir);
bool ExtractLibsumatrapdfToDir(Str destDir);

TempStr GetExistingInstallationDirTemp();
void GetPreviousInstallInfo(PreviousInstallationInfo* info);
bool IsOurExeInstalled();

bool IsPathUnderProgramFiles(Str path);
bool InstallNeedsElevation(Str installDir, bool allUsers);

TempStr GetInstallationFilePathTemp(Str installDir, Str name);

struct PreviewHandlers;
void RegisterPreviewer(bool allUsers, Str installDir, const PreviewHandlers& which);
void UnRegisterPreviewer();

void RegisterSearchFilter(bool allUsers, Str installDir);
void UnRegisterSearchFilter();

void UpdateShellExtensions(const struct Flags& cli, const PreviewHandlers& which);

// Unregister shell extensions and kill processes holding install-dir files
// so ExtractInstallerFiles can overwrite PdfFilter.dll / PdfPreview.dll / etc.
// Call before extracting over an existing install. removedOut (optional) is
// filled for RestoreShellExtensions if install fails later.
struct ShellExtInstallState {
    bool searchFilter = false;
    // our preview pane / thumbnail handlers, a bit per extension
    u32 ourPreview = 0;
    u32 ourThumbnails = 0;
    bool allUsers = false;
    Str installDir;
};
void FreeInstallationFilesInUse(Str installDir, bool allUsers, ShellExtInstallState* removedOut = nullptr);
void RestoreShellExtensions(const ShellExtInstallState& state);

bool CheckInstallUninstallPossible(bool silent = false);
Str GetInstallerLogPath();

bool IsDirInPath(Str path, Str dir);
bool WriteRegExpandSz(HKEY root, Str keyName, Str valueName, Str value);

TempStr GetRegPathUninstTemp(Str appName);

void RemoveAppShortcuts();

bool WriteUninstallerRegistryInfo(HKEY hkey, bool allUsers, Str installDir);
bool WriteExtendedFileExtensionInfo(HKEY hkey, Str installedExePath);
bool RemoveUninstallerRegistryInfo(HKEY hkey);
void RemoveInstallRegistryKeys(HKEY hkey);
int GetInstallerWinDx();

void ReRegisterFileAssociations();
void LogNonDefaultRegisteredExtensions();
void CollectNonDefaultRegisteredExtensions(StrVec& out);
void LaunchDefaultAppDialogForExtension(HWND hwnd, Str ext);
int RunInstaller();
int RunUninstaller();
