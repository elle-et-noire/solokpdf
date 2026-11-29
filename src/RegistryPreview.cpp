/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

#include "base/Base.h"
#include "base/Win.h"
#include "base/File.h"

#include "Version.h"
#include "RegistryShell.h"
#include "RegistryPreview.h"
#include "SumatraLog.h"

#define kThumbnailProviderClsid "{e357fccd-a995-4576-b01f-234630154e96}"
#define kExtractImageClsid "{bb2e617c-0920-11d1-9a0b-00c04fc2d6c1}"
#define kPreviewHandlerClsid "{8895b1c6-b41f-4c1c-a562-0d564250836f}"
#define kAppIdPrevHostExe "{6d2b5079-2f0b-48dd-ab7f-97cec514d30b}"
#define kAppIdPrevHostExeWow64 "{534a1e02-d58f-44f0-b58b-36cbed287c7c}"

#define kRegKeyPreviewHandlers "Software\\Microsoft\\Windows\\CurrentVersion\\PreviewHandlers"

// clang-format off
static struct {
    Str clsid;
    Str legacy;
    Str ext;
    Str ext2;
    bool skip = false;
} gPreviewers[] = {
    {StrL(kPdfPreviewClsid), StrL(kLegacyPdfPreviewClsid), StrL(".pdf")},
    {StrL(kCbxPreviewClsid), StrL(kLegacyCbxPreviewClsid), StrL(".cbz"), StrL(".cbr")},
    {StrL(kCbxPreviewClsid), StrL(kLegacyCbxPreviewClsid), StrL(".cb7"), StrL(".cbt")},
    {StrL(kTgaPreviewClsid), StrL(kLegacyTgaPreviewClsid), StrL(".tga")},
    {StrL(kDjVuPreviewClsid), StrL(kLegacyDjVuPreviewClsid), StrL(".djvu")},
    {StrL(kXpsPreviewClsid), StrL(kLegacyXpsPreviewClsid), StrL(".xps"), StrL(".oxps")},
    {StrL(kEpubPreviewClsid), StrL(kLegacyEpubPreviewClsid), StrL(".epub")},
    // FictionBook: plain .fb2 and common zip containers (.fb2z, .fbz, .zfb2,
    // .fb2.zip). Multi-dot .fb2.zip needs its own Classes key so Explorer does
    // not treat it as a generic .zip (issue #1677).
    {StrL(kFb2PreviewClsid), StrL(kLegacyFb2PreviewClsid), StrL(".fb2"), StrL(".fb2z")},
    {StrL(kFb2PreviewClsid), StrL(kLegacyFb2PreviewClsid), StrL(".fbz"), StrL(".zfb2")},
    {StrL(kFb2PreviewClsid), StrL(kLegacyFb2PreviewClsid), StrL(".fb2.zip")},
    {StrL(kMobiPreviewClsid), StrL(kLegacyMobiPreviewClsid), StrL(".mobi")},
    {StrL(kOfdPreviewClsid), StrL(kLegacyOfdPreviewClsid), StrL(".ofd")},
};
// clang-format on

static_assert(dimof(gPreviewers) * 2 <= 32, "a PreviewHandlers mask has a bit per extension");

// bit of gPreviewers[i].ext is 2*i, of .ext2 2*i+1
static u32 ExtBit(int previewerIdx, int extNo) {
    return 1u << (previewerIdx * 2 + extNo);
}

// HKCR\<ext>\shellex\<handlerIid>: the merged view Explorer reads
static TempStr ShellExHandlerTemp(Str ext, Str handlerIid) {
    TempStr key = fmt("%s\\shellex\\%s", ext, handlerIid);
    return ReadRegStrTemp(HKEY_CLASSES_ROOT, key, {});
}

#if !defined(SOLOKPDF_PDFIUM) && !defined(SOLOKPDF_SHELL)
// a handler of another app is registered, e.g. SageThumbs for thumbnails (#6442).
// A CLSID left behind by an uninstalled app doesn't count.
static bool IsForeignHandler(Str handlerClsid, Str ourClsid) {
    if (len(handlerClsid) == 0 || str::EqI(handlerClsid, ourClsid)) {
        return false;
    }
    TempStr key = fmt("CLSID\\%s\\InProcServer32", handlerClsid);
    return RegKeyExists(HKEY_CLASSES_ROOT, key);
}

enum class HandlerOwner {
    Us,
    OtherApp,
};

// mask of extensions whose <handlerIid> is registered by <owner>
static u32 HandlersMask(Str handlerIid, HandlerOwner owner) {
    u32 mask = 0;
    for (int i = 0; i < dimofi(gPreviewers); i++) {
        auto& prev = gPreviewers[i];
        Str exts[2] = {prev.ext, prev.ext2};
        for (int extNo = 0; extNo < 2; extNo++) {
            if (len(exts[extNo]) == 0) {
                continue;
            }
            TempStr clsid = ShellExHandlerTemp(exts[extNo], handlerIid);
            bool match =
                owner == HandlerOwner::OtherApp ? IsForeignHandler(clsid, prev.clsid) : str::EqI(clsid, prev.clsid);
            if (match) {
                mask |= ExtBit(i, extNo);
            }
        }
    }
    return mask;
}

PreviewHandlers GetOurPreviewHandlers() {
    return {HandlersMask(StrL(kPreviewHandlerClsid), HandlerOwner::Us),
            HandlersMask(StrL(kThumbnailProviderClsid), HandlerOwner::Us)};
}

PreviewHandlers GetForeignPreviewHandlers() {
    return {HandlersMask(StrL(kPreviewHandlerClsid), HandlerOwner::OtherApp),
            HandlersMask(StrL(kThumbnailProviderClsid), HandlerOwner::OtherApp)};
}

#else
static u32 PreviewMask(HKEY root, int i, Str clsid, Str iid) {
    auto& prev = gPreviewers[i];
    Str exts[] = {prev.ext, prev.ext2};
    u32 mask = 0;
    for (int n = 0; n < dimofi(exts); n++) {
        if (len(exts[n]) &&
            str::EqI(ReadShellValueTemp(root, fmt("Software\\Classes\\%s\\shellex\\%s", exts[n], iid)), clsid)) {
            mask |= ExtBit(i, n);
        }
    }
    return mask;
}

PreviewHandlers GetOwnedPreviewHandlers(Str dllPath, HKEY root) {
    PreviewHandlers result;
    for (int i = 0; i < dimofi(gPreviewers); i++) {
        auto& prev = gPreviewers[i];
        Str clsids[] = {prev.clsid, prev.legacy};
        for (Str clsid : clsids) {
            if (!OwnShellClass(root, clsid, dllPath)) {
                continue;
            }
            result.preview |= PreviewMask(root, i, clsid, StrL(kPreviewHandlerClsid));
            result.thumbnails |= PreviewMask(root, i, clsid, StrL(kThumbnailProviderClsid));
        }
    }
    return result;
}

static u32 AllowedPreviewMask(HKEY root, int i, u32 requested, Str iid, Str legacy, ShellHandlerChoice choice,
                              Str retiringMachineDll) {
    auto& prev = gPreviewers[i];
    Str exts[] = {prev.ext, prev.ext2};
    u32 mask = 0;
    for (int n = 0; n < dimofi(exts); n++) {
        u32 bit = ExtBit(i, n);
        if (!(requested & bit) || len(exts[n]) == 0) {
            continue;
        }
        TempStr key = fmt("Software\\Classes\\%s\\shellex\\%s", exts[n], iid);
        Str machineId = ReadShellValueTemp(HKEY_LOCAL_MACHINE, key);
        if ((!str::EqI(machineId, prev.clsid) && !str::EqI(machineId, prev.legacy)) ||
            !OwnShellClass(HKEY_LOCAL_MACHINE, machineId, retiringMachineDll)) {
            machineId = {};
        }
        if (CanSetShellAssoc(root, key, prev.clsid, legacy, choice, machineId)) {
            mask |= bit;
        }
    }
    return mask;
}
#endif

// registers the handlers in <which>: preview pane and / or thumbnails, per extension
#if defined(SOLOKPDF_PDFIUM) || defined(SOLOKPDF_SHELL)
bool InstallPreviewDll(Str dllPath, bool allUsers, PreviewHandlers which, ShellHandlerChoice choice, Str previousDll,
                       Str retiringMachineDll) {
#else
bool InstallPreviewDll(Str dllPath, bool allUsers, PreviewHandlers which) {
#endif
    HKEY hkey = allUsers ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER;
    logf("InstallPreviewDll: preview=0x%x thumbnails=0x%x\n", which.preview, which.thumbnails);

    for (int i = 0; i < dimofi(gPreviewers); i++) {
        auto& prev = gPreviewers[i];
        PreviewHandlers selected = which;
#if defined(SOLOKPDF_PDFIUM) || defined(SOLOKPDF_SHELL)
        Str legacy;
        if (OwnShellClass(hkey, prev.legacy, previousDll)) {
            legacy = prev.legacy;
        }
        selected.preview =
            AllowedPreviewMask(hkey, i, which.preview, StrL(kPreviewHandlerClsid), legacy, choice, retiringMachineDll);
        selected.thumbnails = AllowedPreviewMask(hkey, i, which.thumbnails, StrL(kThumbnailProviderClsid), legacy,
                                                 choice, retiringMachineDll);
#endif
        u32 bits = ExtBit(i, 0) | ExtBit(i, 1);
        bool withPreview = selected.preview & bits;
        bool withThumbnails = selected.thumbnails & bits;
        if (prev.skip || (!withPreview && !withThumbnails)) {
            continue;
        }
        Str clsid = prev.clsid;
        Str exts[2] = {prev.ext, prev.ext2};
        bool ok = true;

#if defined(SOLOKPDF_PDFIUM) || defined(SOLOKPDF_SHELL)
        if (!CanWriteShellClass(hkey, clsid, dllPath, previousDll)) {
            return false;
        }
#endif
        TempStr displayName = fmt(kAppName " Preview (*%s)", prev.ext);
        TempStr key = fmt("Software\\Classes\\CLSID\\%s", clsid);
        TempStr dllKey = fmt("%s\\InProcServer32", key);
#if defined(SOLOKPDF_PDFIUM) || defined(SOLOKPDF_SHELL)
        if (!LoggedWriteRegStr(hkey, dllKey, {}, dllPath)) {
            return false;
        }
#else
        ok &= LoggedWriteRegStr(hkey, dllKey, {}, dllPath);
#endif
        ok &= LoggedWriteRegStr(hkey, key, {}, displayName);
        ok &= LoggedWriteRegStr(hkey, key, StrL("AppId"),
                                IsRunningInWow64() ? StrL(kAppIdPrevHostExeWow64) : StrL(kAppIdPrevHostExe));
        ok &= LoggedWriteRegStr(hkey, key, StrL("DisplayName"), displayName);
        ok &= LoggedWriteRegStr(hkey, dllKey, StrL("ThreadingModel"), StrL("Apartment"));

        if (!ok) {
            return false;
        }
        if (withPreview && !LoggedWriteRegStr(hkey, StrL(kRegKeyPreviewHandlers), clsid, displayName)) {
            return false;
        }
        for (int extNo = 0; extNo < 2; extNo++) {
            Str ext = exts[extNo];
            if (len(ext) == 0) {
                continue;
            }
            u32 bit = ExtBit(i, extNo);
            if (selected.thumbnails & bit) {
                key = fmt("Software\\Classes\\%s\\shellex\\" kThumbnailProviderClsid, ext);
                ok &= LoggedWriteRegStr(hkey, key, {}, clsid);
            }
            if (selected.preview & bit) {
                key = fmt("Software\\Classes\\%s\\shellex\\" kPreviewHandlerClsid, ext);
                ok &= LoggedWriteRegStr(hkey, key, {}, clsid);
            }
        }
        if (!ok) {
            return false;
        }
    }

    return true;
}

#if !defined(SOLOKPDF_PDFIUM) && !defined(SOLOKPDF_SHELL)
// deletes HKLM and HKCU <key> if its default value is <clsid>: another app may
// have registered its own handler there since
static void DeleteIfOurs(Str key, Str clsid, HRESULT* hr) {
    HKEY hkeys[2] = {HKEY_LOCAL_MACHINE, HKEY_CURRENT_USER};
    for (HKEY hkey : hkeys) {
        TempStr val = ReadRegStrTemp(hkey, key, {});
        if (!str::EqI(val, clsid)) {
            continue;
        }
        if (!LoggedDeleteRegKey(hkey, key) && hkey == HKEY_CURRENT_USER) {
            *hr = E_FAIL;
        }
    }
}

static void DeleteOrFail(Str key, HRESULT* hr) {
    LoggedDeleteRegKey(HKEY_LOCAL_MACHINE, key);
    if (!LoggedDeleteRegKey(HKEY_CURRENT_USER, key)) {
        *hr = E_FAIL;
    }
}

// we delete from HKLM and HKCU for compat with pre-3.4
bool UninstallPreviewDll() {
    HRESULT hr = S_OK;

    TempStr key;
    for (auto& prev : gPreviewers) {
        if (prev.skip) {
            logf("UninstallPreviewDll: skipping '%s'\n", prev.ext);
            continue;
        }
        Str clsid = prev.clsid;
        Str exts[2] = {prev.ext, prev.ext2};

        // unregister preview handler
        DeleteRegValue(HKEY_LOCAL_MACHINE, StrL(kRegKeyPreviewHandlers), clsid);
        DeleteRegValue(HKEY_CURRENT_USER, StrL(kRegKeyPreviewHandlers), clsid);
        // remove class data
        key = fmt("Software\\Classes\\CLSID\\%s", clsid);
        DeleteOrFail(key, &hr);
        for (Str ext : exts) {
            if (len(ext) == 0) {
                continue;
            }
            // IThumbnailProvider, IExtractImage (for Windows XP), IPreviewHandler
            key = fmt("Software\\Classes\\%s\\shellex\\" kThumbnailProviderClsid, ext);
            DeleteIfOurs(key, clsid, &hr);
            key = fmt("Software\\Classes\\%s\\shellex\\" kExtractImageClsid, ext);
            DeleteIfOurs(key, clsid, &hr);
            key = fmt("Software\\Classes\\%s\\shellex\\" kPreviewHandlerClsid, ext);
            DeleteIfOurs(key, clsid, &hr);
        }
        logf("UninstallPreviewDll: removed '%s'\n", prev.ext);
    }
    return hr == S_OK ? true : false;
}

#else
static bool RemovePreviewClass(HKEY root, Str clsid, u32 bits, PreviewHandlers keep) {
    bool ok = true;
    for (int i = 0; i < dimofi(gPreviewers); i++) {
        auto& prev = gPreviewers[i];
        u32 rowBits = ExtBit(i, 0) | ExtBit(i, 1);
        if (!(bits & rowBits)) {
            continue;
        }
        if (prev.skip) {
            keep.preview |= rowBits;
            continue;
        }
        Str exts[] = {prev.ext, prev.ext2};
        for (int n = 0; n < dimofi(exts); n++) {
            Str ext = exts[n];
            if (len(ext) == 0) {
                continue;
            }
            u32 bit = ExtBit(i, n);
            if (!(keep.preview & bit)) {
                ok &= RemoveShellAssoc(root, fmt("Software\\Classes\\%s\\shellex\\" kPreviewHandlerClsid, ext), clsid);
            }
            if (!(keep.thumbnails & bit)) {
                ok &=
                    RemoveShellAssoc(root, fmt("Software\\Classes\\%s\\shellex\\" kThumbnailProviderClsid, ext), clsid);
                ok &= RemoveShellAssoc(root, fmt("Software\\Classes\\%s\\shellex\\" kExtractImageClsid, ext), clsid);
            }
        }
    }
    if (bits & keep.preview) {
        return ok;
    }
    ok &= LoggedDeleteRegValue(root, StrL(kRegKeyPreviewHandlers), clsid);
    if (ok && !(bits & keep.thumbnails)) {
        return LoggedDeleteRegKey(root, ShellClassKeyTemp(clsid));
    }
    return ok;
}

bool UninstallPreviewDll(Str dllPath, HKEY root, PreviewHandlers keep, Str updatedDll) {
    bool ok = true;
    u32 visited = 0;
    for (int i = 0; i < dimofi(gPreviewers); i++) {
        if (visited & ExtBit(i, 0)) {
            continue;
        }
        auto& prev = gPreviewers[i];
        u32 bits = 0;
        // All extensions sharing a class must be checked before its class key can be removed.
        for (int j = i; j < dimofi(gPreviewers); j++) {
            if (str::EqI(gPreviewers[j].clsid, prev.clsid)) {
                bits |= ExtBit(j, 0) | ExtBit(j, 1);
            }
        }
        visited |= bits;
        if (OwnShellClass(root, prev.legacy, dllPath)) {
            ok &= RemovePreviewClass(root, prev.legacy, bits, {});
        }
        if (OwnShellClass(root, prev.clsid, dllPath) || OwnShellClass(root, prev.clsid, updatedDll)) {
            ok &= RemovePreviewClass(root, prev.clsid, bits, keep);
        }
    }
    return ok;
}
#endif

// TODO: is anyone using this functionality?
void DisablePreviewInstallExts(Str cmdLine) {
    // allows installing only a subset of available preview handlers
    if (str::TrimPrefixI(cmdLine, StrL("exts:"))) {
        TempStr extsList = str::DupTemp(cmdLine);
        str::ToLowerInPlace(extsList);
        str::TransCharsInPlace(extsList, StrL(";. :"), StrL(",,,\0"));
        StrVec exts;
        Split(&exts, extsList, StrL(","), true);
        for (auto& p : gPreviewers) {
            Str extNoDot = Str(p.ext.s + 1, p.ext.len - 1);
            p.skip = !exts.Contains(extNoDot);
        }
    }
}

// any of our preview pane or thumbnail handlers is registered
bool IsPreviewInstalled() {
#if defined(SOLOKPDF_PDFIUM) || defined(SOLOKPDF_SHELL)
    for (auto& prev : gPreviewers) {
        Str exts[] = {prev.ext, prev.ext2};
        for (Str ext : exts) {
            if (len(ext) && (str::EqI(ShellExHandlerTemp(ext, StrL(kPreviewHandlerClsid)), prev.clsid) ||
                             str::EqI(ShellExHandlerTemp(ext, StrL(kThumbnailProviderClsid)), prev.clsid))) {
                return true;
            }
        }
    }
    return false;
#else
    PreviewHandlers ours = GetOurPreviewHandlers();
    bool isInstalled = ours.preview != 0 || ours.thumbnails != 0;
    logf("IsPreviewInstalled() preview=0x%x thumbnails=0x%x\n", ours.preview, ours.thumbnails);
    return isInstalled;
#endif
}

// --- opt-in PdfPreview.dll file logging ---------------------------------------

#if defined(SOLOKPDF_PDFIUM) || defined(SOLOKPDF_SHELL)
#define kRegKeyPreviewLogging "Software\\SolokPDF"
#else
#define kRegKeyPreviewLogging "Software\\SumatraPDF"
#endif
#define kRegValLogPdfPreview "LogPdfPreview"

bool IsPdfPreviewLoggingEnabled() {
    DWORD val = 0;
    if (!ReadRegDWORD(HKEY_CURRENT_USER, StrL(kRegKeyPreviewLogging), StrL(kRegValLogPdfPreview), val)) {
        return false;
    }
    return val != 0;
}

void SetPdfPreviewLoggingEnabled(bool enable) {
    WriteRegDWORD(HKEY_CURRENT_USER, StrL(kRegKeyPreviewLogging), StrL(kRegValLogPdfPreview), enable ? 1 : 0);
    logf("SetPdfPreviewLoggingEnabled: %d\n", (int)enable);
}

// The preview host reads the sibling app exe to find its per-build log dir.
TempStr GetPdfPreviewLogDirTemp() {
    TempStr exeDir = GetSelfExeDirTemp();
    if (len(exeDir) == 0) {
        return {};
    }
    TempStr exePath = path::JoinTemp(exeDir, StrL(kAppName ".exe"));
    TempStr buildId = GetPeBuildIdTemp(exePath);
    if (len(buildId) == 0) {
        return {};
    }
    char id[7] = "000000";
    str::BufSet(Str(id, dimof(id)), buildId);
    TempStr local = GetSpecialFolderTemp(CSIDL_LOCAL_APPDATA, false);
    if (len(local) == 0) {
        return {};
    }
    TempStr dir = path::JoinTemp(local, str::JoinTemp(StrL(kAppName), StrL("-data")));
    return path::JoinTemp(dir, Str(id));
}

// pdfpreview.log.<month>-<day>.<hour>-<minute>.<unique>.txt
static TempStr GetNewPdfPreviewLogFilePathTemp() {
    TempStr dir = GetPdfPreviewLogDirTemp();
    if (len(dir) == 0) {
        return {};
    }
    SYSTEMTIME st{};
    GetLocalTime(&st);
    // unique part: pid plus low bits of tick, so concurrent preview hosts that
    // start in the same minute don't collide
    DWORD uniq = (GetCurrentProcessId() << 16) ^ (DWORD)(GetTickCount64() & 0xffff);
    TempStr name = fmt("%s%02d-%02d.%02d-%02d.%08x.txt", Str(kPdfPreviewLogPrefix), (int)st.wMonth, (int)st.wDay,
                       (int)st.wHour, (int)st.wMinute, uniq);
    return path::JoinTemp(dir, name);
}

// if logging is enabled, route this module's log to a fresh unique file
void StartPdfPreviewLoggingIfEnabled() {
    static bool started = false;
    if (started || !IsPdfPreviewLoggingEnabled()) {
        return;
    }
    started = true;
    TempStr path = GetNewPdfPreviewLogFilePathTemp();
    if (len(path) == 0) {
        return;
    }
    // WriteCurrentLogToFile creates the directory and flushes whatever we've
    // already buffered (e.g. DllMain); StartLogToFile appends subsequent lines.
    WriteCurrentLogToFile(path);
    StartLogToFile(path, false);
    logf("PdfPreview: logging to '%s'\n", path);
}
