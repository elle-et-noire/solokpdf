/* Copyright 2026 the SolokPDF project authors.
   License: GPLv3 */

// --- the keys of each command: the app's defaults merged with the Shortcuts setting ---
//
//   Hotkeys (this)          which keys run a command; add, remove, reset; apply and save
//   SettingsPage(Draw)      the Hotkeys page's rows
//   AdvancedSettingsDialog  the window, key recording and the conflict prompt

int HotkeyCommandId(int id);

// a key that runs a command
struct HotkeyChip {
    int cmdId = 0;
    KeyShortcut key;
    // false: one of the app's default keys
    bool isUser = false;
    bool isPending = false;
    bool hasConflict = false;
    // "4" of "CmdScrollDown 4"; owned
    Str arg;
};

// every command's keys as they work now
struct HotkeyState {
    Vec<HotkeyChip> chips;
    // commands whose keys differ from the defaults
    Vec<int> customized;

    ~HotkeyState();
    void Reset();
};

struct Shortcut;
struct HotkeySnapshot {
    Vec<Shortcut*>* entries = nullptr;
    HotkeySnapshot();
    ~HotkeySnapshot();
    HotkeySnapshot(const HotkeySnapshot&) = delete;
    HotkeySnapshot& operator=(const HotkeySnapshot&) = delete;
    void Restore();
};

Str HotkeyCmdLabel(int cmdId);
TempStr HotkeyRowLabelTemp(int cmdId, Str arg);
void CollectHotkeyState(HotkeyState& out);
bool HotkeyCustomized(const HotkeyState& state, int cmdId);
TempStr HotkeyKeyLabelTemp(const KeyShortcut& key);
TempStr HotkeyChipLabelTemp(const HotkeyChip& chip);
TempStr HotkeyKeysTemp(const HotkeyState& state, int cmdId, Str arg = {});
bool HotkeyFromKeyDown(int vkey, bool ctrl, bool shift, bool alt, KeyShortcut& out);
enum class HotkeyBinding {
    DeferConflict,
    Replace
};
bool AddHotkey(int cmdId, const KeyShortcut& key, Str arg, HotkeyBinding binding);
bool RemoveHotkey(const HotkeyChip& chip);
bool ResetHotkeys(int cmdId);
