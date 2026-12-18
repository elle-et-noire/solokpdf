/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

struct Theme;

struct ThemeDisplayPrefs {
    Str uiFont;
    int uiSize = 0;
    float chatSpacing = 0;
    bool compactLists = false;
    bool compactCards = false;
};

struct ThemeDraft : NonCopyable {
    Theme* colors = nullptr;
    ThemeDisplayPrefs display;
    ~ThemeDraft();
};

enum class ThemeParts : u8 {
    None = 0,
    Colors = 1,
    Display = 2,
    Both = 3,
};

constexpr int kThemeUiSizeMin = 9;
constexpr int kThemeUiSizeMax = 96;

ThemeDraft* NewThemeDraft();
ThemeDraft* LoadThemeDraft(Str path, Str& error);
bool SaveThemeDraft(Str path, const ThemeDraft& draft);
bool ApplyThemeDraft(const ThemeDraft& draft, ThemeParts parts, Str& error);
bool ParseThemeUiSize(Str text, int& size);
bool ParseThemeChatSpacing(Str text, float& spacing);
bool ParseThemeLetterSpacing(Str text, float& spacing);
bool IsThemeEditorText(Str text);
bool IsThemeEditorRgb(Str text);

inline bool HasThemePart(ThemeParts parts, ThemeParts part) {
    return ((u8)parts & (u8)part) != 0;
}
