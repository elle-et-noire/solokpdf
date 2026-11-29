/* License: GPLv3 */

enum class ShellHandlerChoice {
    Preserve,
    Replace,
};

#if defined(SOLOKPDF_PDFIUM) || defined(SOLOKPDF_SHELL)
inline TempStr ShellClassKeyTemp(Str clsid) {
    return fmt("Software\\Classes\\CLSID\\%s", clsid);
}

inline TempStr ShellDllKeyTemp(Str clsid) {
    return fmt("%s\\InProcServer32", ShellClassKeyTemp(clsid));
}

// Match the view used for writes, without ReadRegStrTemp's WOW64 fallback.
inline TempStr ReadShellValueTemp(HKEY root, Str key, Str name = {}) {
    WCHAR* ws = CWStrTemp(key);
    WCHAR* valueName = CWStrTemp(name);
    DWORD size = 0;
    if (RegGetValueW(root, ws, valueName, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ | RRF_NOEXPAND, nullptr, nullptr,
                     &size) != ERROR_SUCCESS) {
        return {};
    }
    WCHAR* value = AllocArray<WCHAR>(size / sizeof(WCHAR) + 1);
    LSTATUS status =
        RegGetValueW(root, ws, valueName, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ | RRF_NOEXPAND, nullptr, value, &size);
    TempStr result = status == ERROR_SUCCESS ? ToUtf8Temp(value) : TempStr{};
    free(value);
    return result;
}

inline bool OwnShellClass(HKEY root, Str clsid, Str dllPath) {
    return len(dllPath) > 0 && path::IsSame(ReadShellValueTemp(root, ShellDllKeyTemp(clsid)), dllPath);
}

inline bool CanWriteShellClass(HKEY root, Str clsid, Str dllPath, Str previousDll) {
    TempStr key = ShellDllKeyTemp(clsid);
    TempStr registered = ReadShellValueTemp(root, key);
    if (len(registered) > 0) {
        return path::IsSame(registered, dllPath) || path::IsSame(registered, previousDll);
    }
    return !RegKeyExists(root, ShellClassKeyTemp(clsid));
}

inline bool ShellValueExists(HKEY root, Str key) {
    DWORD size = 0;
    LSTATUS status = RegGetValueW(root, CWStrTemp(key), nullptr, RRF_RT_ANY | RRF_NOEXPAND, nullptr, nullptr, &size);
    return status != ERROR_FILE_NOT_FOUND && status != ERROR_PATH_NOT_FOUND;
}

inline bool CanSetShellAssoc(HKEY root, Str key, Str ours, Str ownedLegacy, ShellHandlerChoice choice,
                             Str retiringMachineId) {
    if (choice == ShellHandlerChoice::Replace) {
        return true;
    }
    TempStr current = ReadShellValueTemp(root, key);
    if (len(current) > 0) {
        return str::EqI(current, ours) || str::EqI(current, ownedLegacy);
    }
    if (ShellValueExists(root, key)) {
        return false;
    }
    if (root != HKEY_CURRENT_USER || !ShellValueExists(HKEY_LOCAL_MACHINE, key)) {
        return true;
    }
    return len(retiringMachineId) > 0 && str::EqI(ReadShellValueTemp(HKEY_LOCAL_MACHINE, key), retiringMachineId);
}

inline bool RemoveShellAssoc(HKEY root, Str key, Str ours) {
    if (!str::EqI(ReadShellValueTemp(root, key), ours)) {
        return true;
    }
    if (!LoggedDeleteRegValue(root, key, {})) {
        return false;
    }
    // Empty per-user extension keys can obscure the machine registration.
    constexpr int prefixLen = sizeof("Software\\Classes\\") - 1;
    while (len(key) > prefixLen) {
        WCHAR* ws = CWStrTemp(key);
        HKEY subkey;
        if (RegOpenKeyExW(root, ws, 0, KEY_READ, &subkey) != ERROR_SUCCESS) {
            break;
        }
        DWORD children = 0;
        DWORD values = 0;
        LSTATUS status = RegQueryInfoKeyW(subkey, nullptr, nullptr, nullptr, &children, nullptr, nullptr, &values,
                                          nullptr, nullptr, nullptr, nullptr);
        RegCloseKey(subkey);
        if (status != ERROR_SUCCESS || children || values || RegDeleteKeyW(root, ws) != ERROR_SUCCESS) {
            break;
        }
        while (len(key) > prefixLen && key.s[len(key) - 1] != '\\') {
            key.len--;
        }
        key.len--;
    }
    return true;
}
#endif
