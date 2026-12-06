/* Copyright 2026 the SolokPDF project authors.
   License: GPLv3 */

// The keys of each command, for the Hotkeys settings. The Shortcuts setting
// keeps its format: an entry binds a key to a command, and an entry that binds
// a default key to CmdNone removes that key.
//
//   default keys (Accelerators.cpp)  +  Shortcuts entries  =  the keys that work
//   Ctrl+K -> CmdCommandPalette         Cmd = CmdNone           Ctrl+K: nothing
//                                       Key = ctrl-k

#include "base/Base.h"

#include "Settings.h"
#include "AppSettings.h"
#include "Commands.h"
#include "CommandAvailability.h"
#include "Accelerators.h"
#include "Translations.h"
#include "Hotkeys.h"

HotkeyState::~HotkeyState() {
    Reset();
}

void HotkeyState::Reset() {
    for (HotkeyChip& chip : chips) {
        str::Free(chip.arg);
    }
    VecReset(chips);
    VecReset(customized);
}

// "CmdScrollDown 4" => CmdScrollDown, "4"
static int DefinitionCmdId(Str definition, Str* argOut = nullptr) {
    str::TrimWs(definition);
    Str name;
    Str arg;
    str::CutChar(definition, ' ', &name, &arg);
    str::TrimWs(arg);
    if (argOut) {
        *argOut = arg;
    }
    return GetCommandIdByName(name);
}

// a default key can run a custom command made for it ("CmdCreateAnnotHighlight openedit")
static int OriginalCmdId(int id) {
    CustomCommand* custom = FindCustomCommand(id);
    return custom ? custom->origId : id;
}

// the key of a Shortcuts entry; a global one (registered with Windows) too
static bool ParseEntryKey(Shortcut* sc, KeyShortcut& key) {
    Str s = sc->key;
    TrimGlobalPrefix(s);
    return len(s) > 0 && ParseShortcutString(s, key);
}

static void FreeShortcut(Shortcut* sc) {
    str::Free(sc->cmd);
    str::Free(sc->key);
    str::Free(sc->name);
    str::Free(sc->toolbarText);
    str::Free(sc->toolbarSvgIcon);
    free(sc);
}

static void AppendShortcut(Str cmd, Str key) {
    auto* sc = (Shortcut*)calloc(1, sizeof(Shortcut));
    sc->cmd = str::Dup(cmd);
    sc->key = str::Dup(key);
    VecAppend(*gSettings->shortcuts, sc);
}

// An entry's palette name and toolbar button outlive its key
static void RemoveEntryKey(int idx) {
    Vec<Shortcut*>& entries = *gSettings->shortcuts;
    Shortcut* sc = entries[idx];
    if (len(sc->name) || len(sc->toolbarText) || len(sc->toolbarSvgIcon)) {
        str::FreePtr(&sc->key);
        return;
    }
    FreeShortcut(sc);
    VecRemoveAt(entries, idx);
}

static void RemoveEntriesWithKey(const KeyShortcut& key) {
    Vec<Shortcut*>& entries = *gSettings->shortcuts;
    for (int i = len(entries) - 1; i >= 0; i--) {
        KeyShortcut other;
        if (ParseEntryKey(entries[i], other) && other.SameKey(key)) {
            RemoveEntryKey(i);
        }
    }
}

// the app's own keys; the table is built first so its custom ids are current
static void GetDefaults(Vec<Accel>& out) {
    int n = 0;
    GetAcceleratorTable(n);
    GetDefaultAccelerators(out);
}

static int DefaultOwner(const Vec<Accel>& defaults, const KeyShortcut& key) {
    for (const Accel& a : defaults) {
        if (a.sc.SameKey(key)) {
            return OriginalCmdId(a.cmd);
        }
    }
    return 0;
}

static bool UserHasKey(const KeyShortcut& key) {
    for (Shortcut* sc : *gSettings->shortcuts) {
        KeyShortcut other;
        if (ParseEntryKey(sc, other) && other.SameKey(key)) {
            return true;
        }
    }
    return false;
}

static void AppendUnique(Vec<int>& v, int id) {
    if (VecFind(v, id) < 0) {
        VecAppend(v, id);
    }
}

// the command's name as the palette shows it
Str HotkeyCmdLabel(int cmdId) {
    return Tr(GetCommandDescription(cmdId));
}

// "Scroll Down 4": a command with its argument has a row of its own
TempStr HotkeyRowLabelTemp(int cmdId, Str arg) {
    Str label = HotkeyCmdLabel(cmdId);
    return len(arg) > 0 ? fmt("%s %s", label, arg) : str::DupTemp(label);
}

// a Shortcuts entry's key first (it wins over a default), then the defaults no entry took
void CollectHotkeyState(HotkeyState& out) {
    out.Reset();
    for (Shortcut* sc : *gSettings->shortcuts) {
        KeyShortcut key;
        Str arg;
        int cmdId = DefinitionCmdId(sc->cmd, &arg);
        if (cmdId <= 0 || cmdId == CmdNone || !ParseEntryKey(sc, key)) {
            continue;
        }
        HotkeyChip chip;
        chip.cmdId = cmdId;
        chip.key = key;
        chip.isUser = true;
        chip.arg = str::Dup(arg);
        VecAppend(out.chips, chip);
        AppendUnique(out.customized, cmdId);
    }
    Vec<Accel> defaults;
    GetDefaults(defaults);
    for (const Accel& a : defaults) {
        int cmdId = OriginalCmdId(a.cmd);
        if (UserHasKey(a.sc)) {
            AppendUnique(out.customized, cmdId);
            continue;
        }
        HotkeyChip chip;
        chip.cmdId = cmdId;
        chip.key = a.sc;
        VecAppend(out.chips, chip);
    }
}

bool HotkeyCustomized(const HotkeyState& state, int cmdId) {
    return VecFind(state.customized, cmdId) >= 0;
}

// "Ctrl + K", as the menus show it; a keypad key is "Ctrl + Num 8", told apart from 8
TempStr HotkeyKeyLabelTemp(const KeyShortcut& key) {
    TempStr s = AppendAccelKeyToMenuStringTemp(StrL(""), key);
    if (len(s) > 0 && s.s[0] == '\t') {
        s = Str(s.s + 1, len(s) - 1);
    }
    bool keypad = key.isVirt && key.vk >= VK_NUMPAD0 && key.vk <= VK_DIVIDE;
    if (!keypad) {
        return s;
    }
    // the key follows the last " + "
    int keyStart = 0;
    for (int i = 0; i + 3 <= len(s); i++) {
        if (str::StartsWith(Str(s.s + i, len(s) - i), StrL(" + "))) {
            keyStart = i + 3;
        }
    }
    return fmt("%sNum %s", Str(s.s, keyStart), Str(s.s + keyStart, len(s) - keyStart));
}

// the key alone: a key with an argument is on the argument's row
TempStr HotkeyChipLabelTemp(const HotkeyChip& chip) {
    return HotkeyKeyLabelTemp(chip.key);
}

// "Ctrl + K, Ctrl + Shift + P" for search and screen readers
TempStr HotkeyKeysTemp(const HotkeyState& state, int cmdId, Str arg) {
    str::Builder b;
    for (const HotkeyChip& chip : state.chips) {
        if (chip.cmdId != cmdId || !str::Eq(chip.arg, arg)) {
            continue;
        }
        if (len(b) > 0) {
            b.Append(StrL(", "));
        }
        b.Append(HotkeyChipLabelTemp(chip));
    }
    return ToStrTemp(b);
}

// the key a key press records; false while only modifiers are down
bool HotkeyFromKeyDown(int vkey, bool ctrl, bool shift, bool alt, KeyShortcut& out) {
    switch (vkey) {
        case VK_SHIFT:
        case VK_CONTROL:
        case VK_MENU:
        case VK_LSHIFT:
        case VK_RSHIFT:
        case VK_LCONTROL:
        case VK_RCONTROL:
        case VK_LMENU:
        case VK_RMENU:
        case VK_LWIN:
        case VK_RWIN:
            return false;
    }
    u8 mods = KeyShortcut::kVirtKey;
    if (ctrl) {
        mods |= KeyShortcut::kCtrlKey;
    }
    if (shift) {
        mods |= KeyShortcut::kShiftKey;
    }
    if (alt) {
        mods |= KeyShortcut::kAltKey;
    }
    out = KeyShortcut(mods, (u16)vkey);
    return len(ShortcutToGpuiStroke(out)) > 0;
}

// the command the key runs now; 0 when none or removed
int HotkeyKeyOwner(const KeyShortcut& key) {
    for (Shortcut* sc : *gSettings->shortcuts) {
        KeyShortcut other;
        if (ParseEntryKey(sc, other) && other.SameKey(key)) {
            int cmdId = DefinitionCmdId(sc->cmd);
            return cmdId == CmdNone || cmdId < 0 ? 0 : cmdId;
        }
    }
    Vec<Accel> defaults;
    GetDefaults(defaults);
    return DefaultOwner(defaults, key);
}

// Applies and saves at once (ADR-033)
static void ApplyHotkeys() {
    ApplySettingsChanges();
}

// The key runs the command, taken from whatever ran it. A default key of the
// command needs no entry: dropping the one that took it gives it back. With an
// argument the entry is "CmdScrollDown 4".
bool AddHotkey(int cmdId, const KeyShortcut& key, Str arg) {
    TempStr stroke = ShortcutToGpuiStroke(key);
    if (!IsHotkeyCmd(cmdId) || len(stroke) == 0) {
        return false;
    }
    RemoveEntriesWithKey(key);
    Vec<Accel> defaults;
    GetDefaults(defaults);
    if (len(arg) > 0) {
        AppendShortcut(fmt("%s %s", GetCommandName(cmdId), arg), stroke);
    } else if (DefaultOwner(defaults, key) != cmdId) {
        AppendShortcut(GetCommandName(cmdId), stroke);
    }
    ApplyHotkeys();
    return true;
}

// A Shortcuts entry's key goes; a default key is bound to CmdNone
bool RemoveHotkey(const HotkeyChip& chip) {
    if (!chip.isUser) {
        TempStr stroke = ShortcutToGpuiStroke(chip.key);
        if (len(stroke) == 0) {
            return false;
        }
        AppendShortcut(GetCommandName(CmdNone), stroke);
        ApplyHotkeys();
        return true;
    }
    Vec<Shortcut*>& entries = *gSettings->shortcuts;
    for (int i = 0; i < len(entries); i++) {
        KeyShortcut key;
        Str arg;
        if (DefinitionCmdId(entries[i]->cmd, &arg) != chip.cmdId || !ParseEntryKey(entries[i], key)) {
            continue;
        }
        if (!key.SameKey(chip.key) || !str::Eq(arg, chip.arg)) {
            continue;
        }
        RemoveEntryKey(i);
        ApplyHotkeys();
        return true;
    }
    return false;
}

// Drops the command's entries and every entry that took one of its default keys
bool ResetHotkeys(int cmdId) {
    Vec<Accel> defaults;
    GetDefaults(defaults);
    Vec<Shortcut*>& entries = *gSettings->shortcuts;
    bool changed = false;
    for (int i = len(entries) - 1; i >= 0; i--) {
        KeyShortcut key;
        bool hasKey = ParseEntryKey(entries[i], key);
        bool own = DefinitionCmdId(entries[i]->cmd) == cmdId;
        if (!hasKey || (!own && DefaultOwner(defaults, key) != cmdId)) {
            continue;
        }
        RemoveEntryKey(i);
        changed = true;
    }
    if (changed) {
        ApplyHotkeys();
    }
    return changed;
}
