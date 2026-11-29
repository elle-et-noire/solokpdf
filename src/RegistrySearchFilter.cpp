/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

#include "base/Base.h"
#include "base/File.h"
#include "base/Win.h"

#include "Version.h"
#include "RegistryShell.h"
#include "RegistrySearchFilter.h"

#define kFilterIid "{89BCB740-6119-101A-BCB7-00DD010655AF}"

static const struct FilterReg {
    Str ext;
    Str clsid;
    Str handler;
    Str oldClsid;
    Str oldHandler;
} kFilterRegs[] = {
    {StrL(".pdf"), StrL(kPdfFilterClsid), StrL(kPdfFilterHandler), StrL(kLegacyPdfFilterClsid),
     StrL(kLegacyPdfFilterHandler)},
#ifdef BUILD_TEX_IFILTER
    {StrL(".tex"), StrL(kTexFilterClsid), StrL(kTexFilterHandler), StrL(kLegacyTexFilterClsid),
     StrL(kLegacyTexFilterHandler)},
#endif
#ifdef BUILD_EPUB_IFILTER
    {StrL(".epub"), StrL(kEpubFilterClsid), StrL(kEpubFilterHandler), StrL(kLegacyEpubFilterClsid),
     StrL(kLegacyEpubFilterHandler)},
#endif
};

static TempStr FilterAssocKeyTemp(Str ext) {
    return fmt("Software\\Classes\\%s\\PersistentHandler", ext);
}

static TempStr AddinsKeyTemp(Str handler) {
    return fmt("Software\\Classes\\CLSID\\%s\\PersistentAddinsRegistered", handler);
}

#if defined(SOLOKPDF_PDFIUM) || defined(SOLOKPDF_SHELL)
static bool OwnFilterHandler(HKEY root, Str handler, Str clsid) {
    return str::EqI(ReadShellValueTemp(root, fmt("%s\\" kFilterIid, AddinsKeyTemp(handler))), clsid);
}

bool IsOwnedSearchFilter(Str dllPath, HKEY root) {
    for (auto& reg : kFilterRegs) {
        TempStr cur = ReadShellValueTemp(root, FilterAssocKeyTemp(reg.ext));
        if (str::EqI(cur, reg.handler) && OwnFilterHandler(root, reg.handler, reg.clsid) &&
            OwnShellClass(root, reg.clsid, dllPath)) {
            return true;
        }
        if (str::EqI(cur, reg.oldHandler) && OwnFilterHandler(root, reg.oldHandler, reg.oldClsid) &&
            OwnShellClass(root, reg.oldClsid, dllPath)) {
            return true;
        }
    }
    return false;
}

bool InstallSearchFilter(Str dllPath, bool allUsers, ShellHandlerChoice choice, Str previousDll,
                         Str retiringMachineDll) {
#else
bool InstallSearchFilter(Str dllPath, bool allUsers) {
#endif
    HKEY root = allUsers ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER;
    for (auto& reg : kFilterRegs) {
        TempStr assoc = FilterAssocKeyTemp(reg.ext);
        TempStr classKey = fmt("Software\\Classes\\CLSID\\%s", reg.clsid);
        TempStr dllKey = fmt("%s\\InProcServer32", classKey);
        TempStr handlerKey = fmt("Software\\Classes\\CLSID\\%s", reg.handler);
        TempStr addins = AddinsKeyTemp(reg.handler);
#if defined(SOLOKPDF_PDFIUM) || defined(SOLOKPDF_SHELL)
        Str legacy;
        if (OwnFilterHandler(root, reg.oldHandler, reg.oldClsid) && OwnShellClass(root, reg.oldClsid, previousDll)) {
            legacy = reg.oldHandler;
        }
        Str machineId;
        if (len(retiringMachineDll) > 0) {
            TempStr cur = ReadShellValueTemp(HKEY_LOCAL_MACHINE, assoc);
            Str clsid = str::EqI(cur, reg.handler) ? reg.clsid : reg.oldClsid;
            if ((str::EqI(cur, reg.handler) || str::EqI(cur, reg.oldHandler)) &&
                OwnFilterHandler(HKEY_LOCAL_MACHINE, cur, clsid) &&
                OwnShellClass(HKEY_LOCAL_MACHINE, clsid, retiringMachineDll)) {
                machineId = cur;
            }
        }
        if (!CanSetShellAssoc(root, assoc, reg.handler, legacy, choice, machineId)) {
            continue;
        }
        if (!CanWriteShellClass(root, reg.clsid, dllPath, previousDll) ||
            (RegKeyExists(root, handlerKey) && !OwnFilterHandler(root, reg.handler, reg.clsid))) {
            return false;
        }
#endif
        if (!LoggedWriteRegStr(root, dllKey, {}, dllPath) ||
            !LoggedWriteRegStr(root, classKey, {}, StrL(kAppName " IFilter")) ||
            !LoggedWriteRegStr(root, dllKey, StrL("ThreadingModel"), StrL("Both")) ||
            !LoggedWriteRegStr(root, fmt("%s\\" kFilterIid, addins), {}, reg.clsid) ||
            !LoggedWriteRegStr(root, handlerKey, {}, fmt(kAppName " IFilter Persistent Handler (*%s)", reg.ext)) ||
            !LoggedWriteRegStr(root, addins, {}, StrL("")) || !LoggedWriteRegStr(root, assoc, {}, reg.handler)) {
            return false;
        }
    }
    return true;
}

#if defined(SOLOKPDF_PDFIUM) || defined(SOLOKPDF_SHELL)
static bool RemoveFilterReg(HKEY root, Str dllPath, Str ext, Str clsid, Str handler) {
    if (!OwnShellClass(root, clsid, dllPath)) {
        return true;
    }
    if (OwnFilterHandler(root, handler, clsid)) {
        if (!RemoveShellAssoc(root, FilterAssocKeyTemp(ext), handler) ||
            !LoggedDeleteRegKey(root, ShellClassKeyTemp(handler))) {
            return false;
        }
    }
    return LoggedDeleteRegKey(root, ShellClassKeyTemp(clsid));
}

bool UninstallSearchFilter(Str dllPath, HKEY root, bool keep) {
    bool ok = true;
    for (auto& reg : kFilterRegs) {
        ok &= RemoveFilterReg(root, dllPath, reg.ext, reg.oldClsid, reg.oldHandler);
        if (!keep) {
            ok &= RemoveFilterReg(root, dllPath, reg.ext, reg.clsid, reg.handler);
        }
    }
    return ok;
}
#else
// For compat with pre-3.4, remove HKLM and HKCU keys.
bool UninstallSearchFilter() {
    bool ok = true;
    for (auto& reg : kFilterRegs) {
        TempStr keys[] = {fmt("Software\\Classes\\CLSID\\%s", reg.clsid),
                          fmt("Software\\Classes\\CLSID\\%s", reg.handler), FilterAssocKeyTemp(reg.ext)};
        for (Str key : keys) {
            LoggedDeleteRegKey(HKEY_LOCAL_MACHINE, key);
            ok &= LoggedDeleteRegKey(HKEY_CURRENT_USER, key);
        }
    }
    return ok;
}
#endif

bool IsSearchFilterInstalled() {
    TempStr iid = LoggedReadRegStrTemp(HKEY_CLASSES_ROOT, StrL(".pdf\\PersistentHandler"), {});
    bool isInstalled = str::EqI(iid, StrL(kPdfFilterHandler));
    logf("IsSearchFilterInstalled() isInstalled=%d\n", (int)isInstalled);
    return isInstalled;
}
