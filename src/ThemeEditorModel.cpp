/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

#include "base/Base.h"
#include "base/File.h"
#include "base/JsonParser.h"
#include "base/SettingsUtil.h"

#include "Settings.h"
#include "AppSettings.h"
#include "SumatraPDF.h"
#include "Theme.h"
#include "Translations.h"
#include "ThemeEditorModel.h"

constexpr int kThemeFileVersion = 1;
constexpr int kThemeFileMaxBytes = 64 * 1024;
constexpr int kThemeEditorMaxText = 256;

static const FieldInfo kDisplayFields[] = {
    {offsetof(ThemeDisplayPrefs, uiFont), SettingType::String},
    {offsetof(ThemeDisplayPrefs, uiSize), SettingType::Int},
    {offsetof(ThemeDisplayPrefs, chatSpacing), SettingType::Float},
    {offsetof(ThemeDisplayPrefs, compactLists), SettingType::Bool},
    {offsetof(ThemeDisplayPrefs, compactCards), SettingType::Bool},
};

static const StructInfo kDisplayInfo = {
    sizeof(ThemeDisplayPrefs),
    dimof(kDisplayFields),
    kDisplayFields,
    "UIFontName\0UIFontSize\0ChatLineSpacing\0CompactReaderLists\0CompactAnnotationCards",
};

static const StructInfo* ColorInfo() {
    return (const StructInfo*)gThemesInfo.fields[0].value;
}

static Theme* CopyColors(const Theme* source) {
    Str serialized = SerializeStruct(ColorInfo(), source);
    auto* copy = (Theme*)DeserializeStruct(ColorInfo(), serialized);
    str::Free(serialized);
    return copy;
}

ThemeDraft::~ThemeDraft() {
    FreeStruct(ColorInfo(), colors);
    str::Free(display.uiFont);
}

bool ParseThemeUiSize(Str text, int& size) {
    int parsed = -1;
    if (len(text) > 3 || str::IsNull(str::Parse(text, "%d%$", &parsed))) {
        return false;
    }
    if (parsed != 0 && (parsed < kThemeUiSizeMin || parsed > kThemeUiSizeMax)) {
        return false;
    }
    size = parsed;
    return true;
}

bool ParseThemeChatSpacing(Str text, float& spacing) {
    float parsed = -1;
    if (str::IsNull(str::Parse(text, "%f%$", &parsed)) || (parsed != 0.f && !(parsed >= 1.f && parsed <= 3.f))) {
        return false;
    }
    spacing = parsed;
    return true;
}

bool ParseThemeLetterSpacing(Str text, float& spacing) {
    float n = -1;
    if (str::IsNull(str::Parse(text, "%f%$", &n)) || !(n >= 0 && n <= kMaxThemeLetterSpacing)) {
        return false;
    }
    spacing = n;
    return true;
}

bool IsThemeEditorText(Str text) {
    if (len(text) > kThemeEditorMaxText) {
        return false;
    }
    for (int i = 0; i < len(text); i++) {
        char c = text.s[i];
        if ((u8)c < ' ' || c == 0x7f) {
            return false;
        }
    }
    return len(text) == 0 || MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.s, len(text), nullptr, 0) > 0;
}

bool IsThemeEditorRgb(Str text) {
    if (len(text) != 7 || text.s[0] != '#') {
        return false;
    }
    Color parsed;
    return ParseColor(&parsed, text);
}

ThemeDraft* NewThemeDraft() {
    auto* draft = new ThemeDraft();
    draft->colors = CopyColors(ThemeCurrentDefinition());
    Theme* color = draft->colors;
    color->letterSpacing = ThemeLetterSpacing();
    for (int i = 0; i < ColorInfo()->fieldCount; i++) {
        const FieldInfo& field = ColorInfo()->fields[i];
        if (field.type != SettingType::Color) {
            continue;
        }
        auto& value = *(ParsedColor*)((u8*)color + field.offset);
        if (len(value.s) > 0 && !GetParsedColor(value)->parsedOk) {
            SetColorText(value, {});
        }
    }
    if (len(color->controlBackgroundColor.s) == 0) {
        Color bg = ThemeUsesHighContrastColors() ? GetParsedColor(color->backgroundColor, kColWhite)
                                                 : ThemeWindowControlBackgroundColor();
        SetColorText(color->controlBackgroundColor, SerializeColorTemp(bg));
    }
    Str name = fmt(Tr("%s Copy").s, color->name);
    Str available = name;
    for (int i = 2; ThemeNameExists(available); i++) {
        available = fmt("%s %d", name, i);
    }
    str::ReplaceWithCopy(&color->name, available);
    draft->display = {str::Dup(gSettings->uIFontName), gSettings->uIFontSize, gSettings->aiChat.lineSpacing,
                      gSettings->compactReaderLists, gSettings->compactAnnotationCards};
    return draft;
}

static bool ReadField(json::Value& value, const FieldInfo& field, void* object, Str name) {
    auto* dest = (u8*)object + field.offset;
    Str text = value.value;
    switch (field.type) {
        case SettingType::String:
            if (value.type != json::Type::String || !IsThemeEditorText(text)) {
                return false;
            }
            str::ReplaceWithCopy((Str*)dest, text);
            return true;
        case SettingType::Color: {
            Color col;
            if (value.type != json::Type::String || (len(text) > 0 && !ParseColor(&col, text))) {
                return false;
            }
            SetColorText(*(ParsedColor*)dest, text);
            return true;
        }
        case SettingType::Bool:
            if (value.type != json::Type::Bool) {
                return false;
            }
            *(bool*)dest = str::Eq(text, StrL("true"));
            return true;
        case SettingType::Int:
            return value.type == json::Type::Number && ParseThemeUiSize(text, *(int*)dest);
        case SettingType::Float:
            if (value.type != json::Type::Number) {
                return false;
            }
            return str::Eq(name, StrL("LetterSpacing")) ? ParseThemeLetterSpacing(text, *(float*)dest)
                                                        : ParseThemeChatSpacing(text, *(float*)dest);
        default:
            return false;
    }
}

static bool ReadGroup(json::Value& value, const StructInfo* info, void* data, u8* seen) {
    StrNode* key = value.path->next;
    if (!key || key->next) {
        return false;
    }
    Str name = json::PathSegKey(key);
    const char* fieldName = info->fieldNames;
    for (int i = 0; i < info->fieldCount; i++) {
        Str field(fieldName);
        fieldName += len(field) + 1;
        if (!str::Eq(field, name)) {
            continue;
        }
        if (seen[i] || !ReadField(value, info->fields[i], data, name)) {
            return false;
        }
        seen[i] = 1;
        return true;
    }
    return false;
}

static bool ReadDraft(Str data, ThemeDraft& draft, Str& error) {
    Str invalid = Tr("The theme file contains missing or invalid values.");
    error = invalid;
    const StructInfo* colors = ColorInfo();
    u8* colorSeen = AllocArrayTemp<u8>(colors->fieldCount);
    ZeroMemory(colorSeen, colors->fieldCount);
    u8 displaySeen[dimof(kDisplayFields)]{};
    bool versionSeen = false;
    json::Reader reader(data);
    for (json::Value& value : reader) {
        Str key = json::PathSegKey(value.path);
        if (str::Eq(key, StrL("Version")) && !value.path->next && !versionSeen && value.type == json::Type::Number) {
            if (!str::Eq(value.value, fmt("%d", kThemeFileVersion))) {
                error = Tr("This version of the theme file is unsupported.");
                return false;
            }
            versionSeen = true;
        } else if (str::Eq(key, StrL("Colors"))) {
            if (!ReadGroup(value, colors, draft.colors, colorSeen)) {
                return false;
            }
        } else if (str::Eq(key, StrL("Display"))) {
            if (!ReadGroup(value, &kDisplayInfo, &draft.display, displaySeen)) {
                return false;
            }
        } else {
            return false;
        }
    }
    for (u8 seen : displaySeen) {
        if (!seen) {
            return false;
        }
    }
    return reader.Ok() && versionSeen && !str::IsEmptyOrWhiteSpace(draft.colors->name) &&
           IsThemeEditorRgb(draft.colors->textColor.s) && IsThemeEditorRgb(draft.colors->backgroundColor.s) &&
           (len(draft.colors->accentColor.s) == 0 || IsThemeEditorRgb(draft.colors->accentColor.s));
}

ThemeDraft* LoadThemeDraft(Str path, Str& error) {
    u8* buf = AllocArrayTemp<u8>(kThemeFileMaxBytes + 1);
    int n = file::ReadN(path, buf, kThemeFileMaxBytes + 1);
    if (n < 0 || n > kThemeFileMaxBytes) {
        error = Tr("The theme file could not be read or is too large.");
        return nullptr;
    }
    auto* draft = new ThemeDraft();
    draft->colors = (Theme*)DeserializeStruct(ColorInfo(), {});
    Str data((char*)buf, n);
    str::TrimPrefix(data, StrL(kUtf8Bom));
    if (!ReadDraft(data, *draft, error)) {
        delete draft;
        return nullptr;
    }
    if (len(draft->colors->controlBackgroundColor.s) == 0) {
        SetColorText(draft->colors->controlBackgroundColor, draft->colors->backgroundColor.s);
    }
    return draft;
}

static void WriteGroup(str::Builder& out, const StructInfo* info, const void* data) {
    for (int i = 0; i < info->fieldCount; i++) {
        const FieldInfo& field = info->fields[i];
        const u8* value = (const u8*)data + field.offset;
        out.Append(fmt("    \"%s\": ", SeqStrByIndex(info->fieldNames, i)));
        switch (field.type) {
            case SettingType::String:
                out.Append(fmt("\"%s\"", json::EscapeStrTemp(*(const Str*)value)));
                break;
            case SettingType::Color:
                out.Append(fmt("\"%s\"", json::EscapeStrTemp(((const ParsedColor*)value)->s)));
                break;
            case SettingType::Bool:
                out.Append(*(const bool*)value ? StrL("true") : StrL("false"));
                break;
            case SettingType::Int:
                out.Append(fmt("%d", *(const int*)value));
                break;
            case SettingType::Float:
                out.Append(fmt("%g", *(const float*)value));
                break;
            default:
                ReportIf(true);
                break;
        }
        out.Append(i + 1 < info->fieldCount ? StrL(",\n") : StrL("\n"));
    }
}

bool SaveThemeDraft(Str path, const ThemeDraft& draft) {
    str::Builder out;
    out.Append(fmt("{\n  \"Version\": %d,\n  \"Colors\": {\n", kThemeFileVersion));
    WriteGroup(out, ColorInfo(), draft.colors);
    out.Append(StrL("  },\n  \"Display\": {\n"));
    WriteGroup(out, &kDisplayInfo, &draft.display);
    out.Append(StrL("  }\n}\n"));

    Str stage = file::CreateTempNear(path);
    if (len(stage) == 0) {
        return false;
    }
    if (file::WriteFile(stage, ToStrTemp(out)) && file::RenameReplace(path, stage)) {
        return true;
    }
    file::Delete(stage);
    return false;
}

bool ApplyThemeDraft(const ThemeDraft& draft, ThemeParts parts, Str& error) {
    bool colors = HasThemePart(parts, ThemeParts::Colors);
    if (colors && ThemeNameExists(draft.colors->name)) {
        error = Tr("A theme with this name already exists. Choose another name.");
        return false;
    }
    auto before = GetSettingsApplyState();
    if (colors) {
        auto* theme = CopyColors(draft.colors);
        VecAppend(*gSettings->themes, theme);
        str::ReplaceWithCopy(&gSettings->theme, theme->name);
    }
    if (HasThemePart(parts, ThemeParts::Display)) {
        str::ReplaceWithCopy(&gSettings->uIFontName, draft.display.uiFont);
        gSettings->uIFontSize = draft.display.uiSize;
        gSettings->aiChat.lineSpacing = draft.display.chatSpacing;
        gSettings->compactReaderLists = draft.display.compactLists;
        gSettings->compactAnnotationCards = draft.display.compactCards;
    }
    ApplySettingsChanges();
    ApplyChangedSettingsAndRelayout(before);
    return true;
}
