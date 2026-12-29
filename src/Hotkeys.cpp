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

// Keep old bindings editable on the same row as their current command.
int HotkeyCommandId(int id) {
#if defined(SOLOKPDF_PDFIUM)
    if (id == CmdAdvancedSettings) return CmdOptions;
    if (id == CmdToggleTableOfContents) return CmdToggleBookmarks;
#endif
    return id;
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
    return HotkeyCommandId(GetCommandIdByName(name));
}

// a default key can run a custom command made for it ("CmdCreateAnnotHighlight openedit")
static int OriginalCmdId(int id) {
    CustomCommand* custom = FindCustomCommand(id);
    return HotkeyCommandId(custom ? custom->origId : id);
}

// the key of a Shortcuts entry; a global one (registered with Windows) too
static bool ParseEntryKey(Str s, KeyShortcut& key) {
    TrimGlobalPrefix(s);
    return len(s) > 0 && ParseShortcutString(s, key);
}

static void FreeShortcut(Shortcut* sc) {
    str::Free(sc->cmd);
    str::Free(sc->key);
    str::Free(sc->pendingKey);
    str::Free(sc->name);
    str::Free(sc->toolbarText);
    str::Free(sc->toolbarSvgIcon);
    free(sc);
}

enum class EntryKey {
    Active,
    Pending
};

static void AppendShortcut(Str cmd, Str key, EntryKey which = EntryKey::Active) {
    auto* sc = (Shortcut*)calloc(1, sizeof(Shortcut));
    sc->cmd = str::Dup(cmd);
    if (which == EntryKey::Pending) {
        sc->pendingKey = str::Dup(key);
    } else {
        sc->key = str::Dup(key);
    }
    VecAppend(*gSettings->shortcuts, sc);
}

// An entry's palette name and toolbar button outlive its key
static void RemoveEntryKey(int idx, EntryKey which = EntryKey::Active) {
    Vec<Shortcut*>& entries = *gSettings->shortcuts;
    Shortcut* sc = entries[idx];
    str::FreePtr(which == EntryKey::Pending ? &sc->pendingKey : &sc->key);
    if (len(sc->key) || len(sc->pendingKey) || len(sc->name) || len(sc->toolbarText) || len(sc->toolbarSvgIcon)) {
        return;
    }
    FreeShortcut(sc);
    VecRemoveAt(entries, idx);
}

static void RemoveEntriesWithKey(const KeyShortcut& key) {
    Vec<Shortcut*>& entries = *gSettings->shortcuts;
    for (int i = len(entries) - 1; i >= 0; i--) {
        KeyShortcut other;
        if (ParseEntryKey(entries[i]->key, other) && other.SameKey(key)) {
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

static Shortcut* UserShortcutForKey(const KeyShortcut& key) {
    Shortcut* local = nullptr;
    // Windows hotkeys register in file order. Local accelerators use the last entry.
    for (Shortcut* sc : *gSettings->shortcuts) {
        KeyShortcut other;
        if (sc->cmdId > 0 && ParseEntryKey(sc->key, other) && other.SameKey(key)) {
            if (IsGlobalShortcut(sc->key) || DefinitionCmdId(sc->cmd) == CmdScreenshot) return sc;
            local = sc;
        }
    }
    return local;
}

static void AppendUnique(Vec<int>& v, int id) {
    if (VecFind(v, id) < 0) {
        VecAppend(v, id);
    }
}

static void AppendUnique(Vec<KeyShortcut>& keys, const KeyShortcut& key) {
    for (const KeyShortcut& existing : keys) {
        if (existing.SameKey(key)) return;
    }
    VecAppend(keys, key);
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
        Str arg;
        int cmdId = DefinitionCmdId(sc->cmd, &arg);
        if (cmdId <= 0 || cmdId == CmdNone) {
            continue;
        }
        auto append = [&](Str stroke, EntryKey which) {
            KeyShortcut key;
            if (!ParseEntryKey(stroke, key)) return;
            AppendUnique(out.customized, cmdId);
            if (which == EntryKey::Active && UserShortcutForKey(key) != sc) return;
            HotkeyChip chip;
            chip.cmdId = cmdId;
            chip.key = key;
            chip.isUser = true;
            chip.isPending = which == EntryKey::Pending;
            chip.arg = str::Dup(arg);
            VecAppend(out.chips, chip);
        };
        append(sc->key, EntryKey::Active);
        append(sc->pendingKey, EntryKey::Pending);
    }
    Vec<Accel> defaults;
    GetDefaults(defaults);
    for (const Accel& a : defaults) {
        int cmdId = OriginalCmdId(a.cmd);
        if (UserShortcutForKey(a.sc)) {
            AppendUnique(out.customized, cmdId);
            continue;
        }
        HotkeyChip chip;
        chip.cmdId = cmdId;
        chip.key = a.sc;
        VecAppend(out.chips, chip);
    }
    for (HotkeyChip& chip : out.chips) {
        if (!chip.isPending) continue;
        chip.hasConflict = true;
        for (HotkeyChip& other : out.chips) {
            if (other.key.SameKey(chip.key)) other.hasConflict = true;
        }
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

static TempStr StoredHotkey(const KeyShortcut& key) {
    TempStr stroke = ShortcutToSetting(key);
    KeyShortcut parsed;
    if (!ParseEntryKey(stroke, parsed) || !parsed.SameKey(key)) return {};
    return stroke;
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
    return len(StoredHotkey(out)) > 0;
}

// the command the key runs now; 0 when none or removed
static int HotkeyKeyOwner(const KeyShortcut& key, Str& arg) {
    if (Shortcut* sc = UserShortcutForKey(key)) {
        int cmdId = DefinitionCmdId(sc->cmd, &arg);
        return cmdId == CmdNone || cmdId < 0 ? 0 : cmdId;
    }
    Vec<Accel> defaults;
    GetDefaults(defaults);
    arg = {};
    return DefaultOwner(defaults, key);
}

// Applies and saves at once (ADR-033)
static void ApplyHotkeys() {
    ApplySettingsChanges();
}

HotkeySnapshot::HotkeySnapshot() {
    entries = new Vec<Shortcut*>();
    for (Shortcut* src : *gSettings->shortcuts) {
        auto* copy = AllocStruct<Shortcut>();
        copy->cmd = str::Dup(src->cmd);
        copy->key = str::Dup(src->key);
        copy->pendingKey = str::Dup(src->pendingKey);
        copy->name = str::Dup(src->name);
        copy->toolbarText = str::Dup(src->toolbarText);
        copy->toolbarSvgIcon = str::Dup(src->toolbarSvgIcon);
        VecAppend(*entries, copy);
    }
}

HotkeySnapshot::~HotkeySnapshot() {
    for (Shortcut* entry : *entries) FreeShortcut(entry);
    delete entries;
}

void HotkeySnapshot::Restore() {
    auto* replaced = gSettings->shortcuts;
    gSettings->shortcuts = entries;
    entries = replaced;
    ApplyHotkeys();
}

// The key runs the command, taken from whatever ran it. A default key of the
// command needs no entry: dropping the one that took it gives it back. With an
// argument the entry is "CmdScrollDown 4".
bool AddHotkey(int cmdId, const KeyShortcut& key, Str arg, HotkeyBinding binding) {
    TempStr stroke = StoredHotkey(key);
    if (!IsHotkeyCmd(cmdId) || len(stroke) == 0) {
        return false;
    }
    Str definition = len(arg) > 0 ? fmt("%s %s", GetCommandName(cmdId), arg) : GetCommandName(cmdId);
    Str ownerArg;
    int owner = HotkeyKeyOwner(key, ownerArg);
    if (binding == HotkeyBinding::DeferConflict && owner == cmdId && str::Eq(ownerArg, arg)) {
        return false;
    }
    bool deferConflict = binding == HotkeyBinding::DeferConflict && owner != 0;
    auto& entries = *gSettings->shortcuts;
    for (int i = len(entries) - 1; i >= 0; i--) {
        Shortcut* sc = entries[i];
        KeyShortcut other;
        Str pendingArg;
        if (DefinitionCmdId(sc->cmd, &pendingArg) != cmdId || !str::Eq(pendingArg, arg) ||
            !ParseEntryKey(sc->pendingKey, other) || !other.SameKey(key)) {
            continue;
        }
        if (deferConflict) return false;
        RemoveEntryKey(i, EntryKey::Pending);
    }
    if (deferConflict) {
        AppendShortcut(definition, stroke, EntryKey::Pending);
        ApplyHotkeys();
        return true;
    }
    RemoveEntriesWithKey(key);
    Vec<Accel> defaults;
    GetDefaults(defaults);
    if (len(arg) > 0 || DefaultOwner(defaults, key) != cmdId) {
        AppendShortcut(definition, stroke);
    }
    ApplyHotkeys();
    return true;
}

// The oldest pending assignment takes over when the active binding is removed.
static bool PromotePending(const KeyShortcut& key) {
    for (Shortcut* sc : *gSettings->shortcuts) {
        KeyShortcut pending;
        if (!ParseEntryKey(sc->pendingKey, pending) || !pending.SameKey(key) ||
            !IsHotkeyCmd(DefinitionCmdId(sc->cmd))) {
            continue;
        }
        if (len(sc->key) > 0) {
            AppendShortcut(sc->cmd, sc->pendingKey);
            str::FreePtr(&sc->pendingKey);
        } else {
            sc->key = sc->pendingKey;
            sc->pendingKey = {};
        }
        return true;
    }
    return false;
}

// A Shortcuts entry's key goes; a default key is bound to CmdNone
bool RemoveHotkey(const HotkeyChip& chip) {
    if (!chip.isUser) {
        TempStr stroke = StoredHotkey(chip.key);
        if (len(stroke) == 0) {
            return false;
        }
        if (!PromotePending(chip.key)) AppendShortcut(GetCommandName(CmdNone), stroke);
        ApplyHotkeys();
        return true;
    }
    Vec<Shortcut*>& entries = *gSettings->shortcuts;
    Shortcut* active = chip.isPending ? nullptr : UserShortcutForKey(chip.key);
    for (int i = 0; i < len(entries); i++) {
        KeyShortcut key;
        Str arg;
        Shortcut* sc = entries[i];
        if (!chip.isPending && sc != active) continue;
        Str stroke = chip.isPending ? sc->pendingKey : sc->key;
        if (DefinitionCmdId(sc->cmd, &arg) != chip.cmdId || !ParseEntryKey(stroke, key)) {
            continue;
        }
        if (!key.SameKey(chip.key) || !str::Eq(arg, chip.arg)) {
            continue;
        }
        RemoveEntryKey(i, chip.isPending ? EntryKey::Pending : EntryKey::Active);
        if (!chip.isPending && !UserShortcutForKey(key)) PromotePending(key);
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
    Vec<KeyShortcut> released;
    bool changed = false;
    for (int i = len(entries) - 1; i >= 0; i--) {
        KeyShortcut key;
        Shortcut* sc = entries[i];
        bool own = DefinitionCmdId(sc->cmd) == cmdId;
        if (ParseEntryKey(sc->key, key) && (own || DefaultOwner(defaults, key) == cmdId)) {
            if (DefaultOwner(defaults, key) == 0) AppendUnique(released, key);
            if (own) str::FreePtr(&sc->pendingKey);
            RemoveEntryKey(i);
            changed = true;
        } else if (own && len(sc->pendingKey) > 0) {
            RemoveEntryKey(i, EntryKey::Pending);
            changed = true;
        }
    }
    if (changed) {
        for (const KeyShortcut& key : released) {
            if (!UserShortcutForKey(key)) PromotePending(key);
        }
        ApplyHotkeys();
    }
    return changed;
}
