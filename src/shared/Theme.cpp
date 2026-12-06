/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
License: GPLv3 */

#include "base/Base.h"

#include "gui/UIModels.h"

#include "Settings.h"
#include "AppSettings.h"
#include "Commands.h"
#include "Translations.h"
#include "PdfDarkMode.h"
#if OS_WIN
#include "base/Win.h"
#endif

#include "Theme.h"

// The installer and uninstaller never load settings, so CreateThemeCommands()
// doesn't run and there is no current theme - every Theme*Color() accessor
// dereferences gCurrentTheme and would crash. They still create buttons and
// edits; those paint in gui/'s own defaults, which start out as the system
// colors, so nothing here has to answer without a theme. Defined next to
// gCurrentTheme.
static bool HasCurrentTheme();

/*
preserve those translations:
TrN("Dark")
TrN("Light")
TrN("Charcoal")
*/

// Optional colors (DisabledTextColor … NotificationHighlightTextColor) fix
// muddy derived hues when TextColor is not neutral gray (e.g. Dracula #f8f8f2).
// Built-in control backgrounds follow the canvas; custom themes specify their own.
static Str themesTxt = StrL(R"(Themes [
    [
        Name = Light
        TextColor = #000000
        BackgroundColor = #f2f2f2
        InactiveTabBackgroundColor = #e6e6e6
        LinkColor = #0020a0
        AccentColor = #0f6cbd
        DisabledTextColor = #808080
        DarkerTextColor = #404040
        HotBackgroundColor = #e8e8e8
        EdgeColor = #c0c0c0
        HotEdgeColor = #808080
        DisabledEdgeColor = #d0d0d0
        ErrorBackgroundColor = #ffe0e0
        NotificationBackgroundColor = #fafafa
        NotificationHighlightColor = #ffee70
        NotificationHighlightTextColor = #8d0801
        ColorizeControls = false
    ]
    [
        Name = Dark
        TextColor = #F9FAFB
        BackgroundColor = #000000
        InactiveTabBackgroundColor = #191919
        LinkColor = #6B7280
        AccentColor = #4c9ee8
        DisabledTextColor = #6B7280
        DarkerTextColor = #9CA3AF
        HotBackgroundColor = #1F2937
        EdgeColor = #424242
        HotEdgeColor = #6B7280
        DisabledEdgeColor = #1F2937
        ErrorBackgroundColor = #7F1D1D
        NotificationBackgroundColor = #111827
        NotificationHighlightColor = #422006
        NotificationHighlightTextColor = #fde68a
        ColorizeControls = true
    ]
    [
        Name = Light Warm
        TextColor = #333333
        BackgroundColor = #ebe6da
        InactiveTabBackgroundColor = #cbc4b3
        LinkColor = #0020a0
        AccentColor = #0b62c4
        DisabledTextColor = #8a8578
        DarkerTextColor = #5c574c
        HotBackgroundColor = #e8e2d4
        EdgeColor = #b1ab9c
        HotEdgeColor = #8a8578
        DisabledEdgeColor = #ddd6c6
        ErrorBackgroundColor = #f5d6d0
        NotificationBackgroundColor = #f8f4ea
        NotificationHighlightColor = #e8d48b
        NotificationHighlightTextColor = #5c3a0a
        ColorizeControls = true
    ]
    [
        Name = Light Gray
        TextColor = #000000
        BackgroundColor = #eaeaea
        InactiveTabBackgroundColor = #d8d8d8
        LinkColor = #0020a0
        AccentColor = #1f5fbf
        DisabledTextColor = #808080
        DarkerTextColor = #404040
        HotBackgroundColor = #dcdcdc
        EdgeColor = #b4b4b4
        HotEdgeColor = #808080
        DisabledEdgeColor = #d0d0d0
        ErrorBackgroundColor = #ffe0e0
        NotificationBackgroundColor = #f2f2f2
        NotificationHighlightColor = #ffee70
        NotificationHighlightTextColor = #8d0801
        ColorizeControls = true
    ]
    [
        Name = Dark from 3.5
        TextColor = #bac9d0
        BackgroundColor = #263238
        InactiveTabBackgroundColor = #152026
        LinkColor = #8aa3b0
        AccentColor = #5aa8d8
        DisabledTextColor = #6b7c85
        DarkerTextColor = #8aa3b0
        HotBackgroundColor = #324047
        EdgeColor = #47575e
        HotEdgeColor = #546e7a
        DisabledEdgeColor = #1e272c
        ErrorBackgroundColor = #5c2b2b
        NotificationBackgroundColor = #2e3c43
        NotificationHighlightColor = #4a3a12
        NotificationHighlightTextColor = #ffdf9e
        ColorizeControls = true
    ]
    [
        Name = Charcoal
        TextColor = #ffffff
        BackgroundColor = #2d2d30
        InactiveTabBackgroundColor = #1b1b1e
        LinkColor = #9999a0
        AccentColor = #3794ff
        DisabledTextColor = #808088
        DarkerTextColor = #b0b0b8
        HotBackgroundColor = #3e3e42
        EdgeColor = #505058
        HotEdgeColor = #808088
        DisabledEdgeColor = #252528
        ErrorBackgroundColor = #5a1d1d
        NotificationBackgroundColor = #38383c
        NotificationHighlightColor = #4a3c16
        NotificationHighlightTextColor = #ffe2a0
        ColorizeControls = true
    ]
    [
        Name = Solarized Light
        TextColor = #212323
        BackgroundColor = #fdf6e3
        InactiveTabBackgroundColor = #e0d5b1
        LinkColor = #268bd2
        AccentColor = #268bd2
        DisabledTextColor = #93a1a1
        DarkerTextColor = #586e75
        HotBackgroundColor = #e6dfc8
        EdgeColor = #bdb9ab
        HotEdgeColor = #657b83
        DisabledEdgeColor = #eee8d5
        ErrorBackgroundColor = #f8d0c8
        NotificationBackgroundColor = #f5efdc
        NotificationHighlightColor = #f3e2b3
        NotificationHighlightTextColor = #5c4405
        ColorizeControls = true
    ]
    [
        Name = Solarized Dark
        TextColor = #839496
        BackgroundColor = #002b36
        InactiveTabBackgroundColor = #00232f
        LinkColor = #268bd2
        AccentColor = #268bd2
        DisabledTextColor = #586e75
        DarkerTextColor = #657b83
        HotBackgroundColor = #0a4a58
        EdgeColor = #33525b
        HotEdgeColor = #839496
        DisabledEdgeColor = #002b36
        ErrorBackgroundColor = #5c1a1a
        NotificationBackgroundColor = #003543
        NotificationHighlightColor = #3d3208
        NotificationHighlightTextColor = #eec97a
        ColorizeControls = true
    ]
    [
        Name = Dracula
        TextColor = #f8f8f2
        BackgroundColor = #282a36
        InactiveTabBackgroundColor = #343746
        LinkColor = #8be9fd
        AccentColor = #bd93f9
        DisabledTextColor = #6272a4
        DarkerTextColor = #6272a4
        HotBackgroundColor = #565a73
        EdgeColor = #4d587c
        HotEdgeColor = #bd93f9
        DisabledEdgeColor = #343746
        ErrorBackgroundColor = #ff5555
        NotificationBackgroundColor = #343746
        NotificationHighlightColor = #4a3c14
        NotificationHighlightTextColor = #f1fa8c
        ColorizeControls = true
    ]
    [
        Name = Nebula
        TextColor = #CBE3E7
        BackgroundColor = #100E23
        InactiveTabBackgroundColor = #312e51
        LinkColor = #91DDFF
        AccentColor = #91ddff
        DisabledTextColor = #6b6b8a
        DarkerTextColor = #a0a0c0
        HotBackgroundColor = #2a2745
        EdgeColor = #3e3a5c
        HotEdgeColor = #91DDFF
        DisabledEdgeColor = #15132a
        ErrorBackgroundColor = #5c1a2e
        NotificationBackgroundColor = #1a1830
        NotificationHighlightColor = #3d2f12
        NotificationHighlightTextColor = #f0d9a0
        ColorizeControls = true
    ]
    [
        Name = Greeny
        TextColor = #FDD085
        BackgroundColor = #4F6232
        InactiveTabBackgroundColor = #394c22
        LinkColor = #A2E53B
        AccentColor = #a2e53b
        DisabledTextColor = #8a9a60
        DarkerTextColor = #c0c878
        HotBackgroundColor = #2a4210
        EdgeColor = #7d8549
        HotEdgeColor = #A2E53B
        DisabledEdgeColor = #152808
        ErrorBackgroundColor = #5c2810
        NotificationBackgroundColor = #3a4a28
        NotificationHighlightColor = #5c4a18
        NotificationHighlightTextColor = #fde7b0
        ColorizeControls = true
    ]
    [
        Name = Choco
        TextColor = #D7AD62
        BackgroundColor = #2A1104
        InactiveTabBackgroundColor = #1c0802
        LinkColor = #E8CD12
        AccentColor = #6c6cf0
        DisabledTextColor = #8a7040
        DarkerTextColor = #b09050
        HotBackgroundColor = #482f22
        EdgeColor = #5a4235
        HotEdgeColor = #E8CD12
        DisabledEdgeColor = #22120a
        ErrorBackgroundColor = #5c2010
        NotificationBackgroundColor = #3d261a
        NotificationHighlightColor = #4a3208
        NotificationHighlightTextColor = #f5d89b
        ColorizeControls = true
    ]
    [
        Name = Choco Navy
        TextColor = #D7AD62
        BackgroundColor = #0a1a28
        InactiveTabBackgroundColor = #03111f
        LinkColor = #E8CD12
        AccentColor = #5fa8d3
        DisabledTextColor = #8a7040
        DarkerTextColor = #b09050
        HotBackgroundColor = #243848
        EdgeColor = #3a4a58
        HotEdgeColor = #E8CD12
        DisabledEdgeColor = #0e1820
        ErrorBackgroundColor = #5c2010
        NotificationBackgroundColor = #1e2e3c
        NotificationHighlightColor = #4a3208
        NotificationHighlightTextColor = #f5d89b
        ColorizeControls = true
    ]
    [
        Name = Purpy
        TextColor = #E2C3C3
        BackgroundColor = #2c1b30
        InactiveTabBackgroundColor = #301d35
        LinkColor = #EFF0B8
        AccentColor = #c792ea
        DisabledTextColor = #8a7088
        DarkerTextColor = #b0a0b0
        HotBackgroundColor = #2e1838
        EdgeColor = #563c68
        HotEdgeColor = #EFF0B8
        DisabledEdgeColor = #140018
        ErrorBackgroundColor = #5c1a2a
        NotificationBackgroundColor = #301d35
        NotificationHighlightColor = #46360f
        NotificationHighlightTextColor = #f0d9a8
        ColorizeControls = true
    ]
    [
        Name = Purpy Slate
        TextColor = #E2C3C3
        BackgroundColor = #20222A
        InactiveTabBackgroundColor = #282a35
        LinkColor = #EFF0B8
        AccentColor = #c792ea
        DisabledTextColor = #8a7088
        DarkerTextColor = #b0a0b0
        HotBackgroundColor = #20222d
        EdgeColor = #464652
        HotEdgeColor = #EFF0B8
        DisabledEdgeColor = #060811
        ErrorBackgroundColor = #5c1a2a
        NotificationBackgroundColor = #22252f
        NotificationHighlightColor = #46360f
        NotificationHighlightTextColor = #f0d9a8
        ColorizeControls = true
    ]
    [
        Name = One Dark
        TextColor = #abb2bf
        BackgroundColor = #282c34
        InactiveTabBackgroundColor = #0b0e14
        LinkColor = #61afef
        AccentColor = #61afef
        DisabledTextColor = #5c6370
        DarkerTextColor = #7f848e
        HotBackgroundColor = #2c313c
        EdgeColor = #4b4f57
        HotEdgeColor = #528bff
        DisabledEdgeColor = #1b1d23
        ErrorBackgroundColor = #be5046
        NotificationBackgroundColor = #2c313a
        NotificationHighlightColor = #40351a
        NotificationHighlightTextColor = #e5c07b
        ColorizeControls = true
    ]
    [
        Name = Monokai
        TextColor = #f8f8f2
        BackgroundColor = #272822
        InactiveTabBackgroundColor = #272822
        LinkColor = #66d9ef
        AccentColor = #ae81ff
        DisabledTextColor = #75715e
        DarkerTextColor = #a6a68a
        HotBackgroundColor = #49483e
        EdgeColor = #504f42
        HotEdgeColor = #a6e22e
        DisabledEdgeColor = #1e1f1c
        ErrorBackgroundColor = #f92672
        NotificationBackgroundColor = #34352f
        NotificationHighlightColor = #46411c
        NotificationHighlightTextColor = #e6db74
        ColorizeControls = true
    ]
    [
        Name = Nord
        TextColor = #d8dee9
        BackgroundColor = #2e3440
        InactiveTabBackgroundColor = #2e3440
        LinkColor = #88c0d0
        AccentColor = #88c0d0
        DisabledTextColor = #4c566a
        DarkerTextColor = #81a1c1
        HotBackgroundColor = #434c5e
        EdgeColor = #4c566a
        HotEdgeColor = #88c0d0
        DisabledEdgeColor = #2e3440
        ErrorBackgroundColor = #bf616a
        NotificationBackgroundColor = #3b4252
        NotificationHighlightColor = #4a3f26
        NotificationHighlightTextColor = #ebcb8b
        ColorizeControls = true
    ]
    [
        Name = GitHub Dark
        TextColor = #e6edf3
        BackgroundColor = #0d1117
        InactiveTabBackgroundColor = #30363d
        LinkColor = #2f81f7
        AccentColor = #388bfd
        DisabledTextColor = #6e7681
        DarkerTextColor = #8b949e
        HotBackgroundColor = #21262d
        EdgeColor = #373d44
        HotEdgeColor = #58a6ff
        DisabledEdgeColor = #21262d
        ErrorBackgroundColor = #da3633
        NotificationBackgroundColor = #161b22
        NotificationHighlightColor = #3d2a04
        NotificationHighlightTextColor = #e3b341
        ColorizeControls = true
    ]
    [
        Name = Catppuccin Mocha
        TextColor = #cdd6f4
        BackgroundColor = #1e1e2e
        InactiveTabBackgroundColor = #313244
        LinkColor = #89b4fa
        AccentColor = #89b4fa
        DisabledTextColor = #6c7086
        DarkerTextColor = #a6adc8
        HotBackgroundColor = #313244
        EdgeColor = #45475a
        HotEdgeColor = #cba6f7
        DisabledEdgeColor = #11111b
        ErrorBackgroundColor = #f38ba8
        NotificationBackgroundColor = #181825
        NotificationHighlightColor = #45391f
        NotificationHighlightTextColor = #f9e2af
        ColorizeControls = true
    ]
    [
        Name = Tokyo Night
        TextColor = #c0caf5
        BackgroundColor = #1a1b26
        InactiveTabBackgroundColor = #24283b
        LinkColor = #7aa2f7
        AccentColor = #7aa2f7
        DisabledTextColor = #565f89
        DarkerTextColor = #a9b1d6
        HotBackgroundColor = #292e42
        EdgeColor = #3b4261
        HotEdgeColor = #7dcfff
        DisabledEdgeColor = #0f0f14
        ErrorBackgroundColor = #f7768e
        NotificationBackgroundColor = #16161e
        NotificationHighlightColor = #3d3117
        NotificationHighlightTextColor = #e0af68
        ColorizeControls = true
    ]
    [
        Name = Gruvbox
        TextColor = #ebdbb2
        BackgroundColor = #282828
        InactiveTabBackgroundColor = #282828
        LinkColor = #83a598
        AccentColor = #4a8fe0
        DisabledTextColor = #928374
        DarkerTextColor = #a89984
        HotBackgroundColor = #504945
        EdgeColor = #554d48
        HotEdgeColor = #fabd2f
        DisabledEdgeColor = #1d2021
        ErrorBackgroundColor = #fb4934
        NotificationBackgroundColor = #3c3836
        NotificationHighlightColor = #4a3a1a
        NotificationHighlightTextColor = #fabd2f
        ColorizeControls = true
    ]
    [
        Name = Night Owl
        TextColor = #d6deeb
        BackgroundColor = #011627
        InactiveTabBackgroundColor = #011627
        LinkColor = #82aaff
        AccentColor = #82aaff
        DisabledTextColor = #5f7e97
        DarkerTextColor = #7fdbca
        HotBackgroundColor = #1d3b53
        EdgeColor = #284055
        HotEdgeColor = #c792ea
        DisabledEdgeColor = #01111d
        ErrorBackgroundColor = #ef5350
        NotificationBackgroundColor = #0b2942
        NotificationHighlightColor = #3a2d16
        NotificationHighlightTextColor = #ecc48d
        ColorizeControls = true
    ]
    [
        Name = Ayu
        TextColor = #bfbdb6
        BackgroundColor = #0b0e14
        InactiveTabBackgroundColor = #1b2733
        LinkColor = #59c2ff
        AccentColor = #59c2ff
        DisabledTextColor = #565b66
        DarkerTextColor = #acb6bf
        HotBackgroundColor = #1b2733
        EdgeColor = #323c45
        HotEdgeColor = #e6b450
        DisabledEdgeColor = #06070a
        ErrorBackgroundColor = #f07178
        NotificationBackgroundColor = #0d1017
        NotificationHighlightColor = #362a12
        NotificationHighlightTextColor = #e6b450
        ColorizeControls = true
    ]
    [
        Name = Palenight
        TextColor = #a6accd
        BackgroundColor = #292d3e
        InactiveTabBackgroundColor = #292d3e
        LinkColor = #82aaff
        AccentColor = #82aaff
        DisabledTextColor = #676e95
        DarkerTextColor = #8796b0
        HotBackgroundColor = #32374d
        EdgeColor = #49506b
        HotEdgeColor = #c792ea
        DisabledEdgeColor = #151820
        ErrorBackgroundColor = #ff5370
        NotificationBackgroundColor = #1b1e2b
        NotificationHighlightColor = #3f3520
        NotificationHighlightTextColor = #ffcb6b
        ColorizeControls = true
    ]
    [
        Name = Catppuccin Latte
        TextColor = #4c4f69
        BackgroundColor = #eff1f5
        InactiveTabBackgroundColor = #ccd0da
        LinkColor = #1e66f5
        AccentColor = #1e66f5
        DisabledTextColor = #9ca0b0
        DarkerTextColor = #5c5f77
        HotBackgroundColor = #ccd0da
        EdgeColor = #bcc0cc
        HotEdgeColor = #8839ef
        DisabledEdgeColor = #dce0e8
        ErrorBackgroundColor = #f5ccd4
        NotificationBackgroundColor = #e6e9ef
        NotificationHighlightColor = #f5e0b8
        NotificationHighlightTextColor = #7a4a00
        ColorizeControls = true
    ]
    [
        Name = Catppuccin Frappe
        TextColor = #c6d0f5
        BackgroundColor = #303446
        InactiveTabBackgroundColor = #171928
        LinkColor = #8caaee
        AccentColor = #8caaee
        DisabledTextColor = #737994
        DarkerTextColor = #a5adce
        HotBackgroundColor = #414559
        EdgeColor = #51576d
        HotEdgeColor = #ca9ee6
        DisabledEdgeColor = #232634
        ErrorBackgroundColor = #5e3a44
        NotificationBackgroundColor = #292c3c
        NotificationHighlightColor = #4a4231
        NotificationHighlightTextColor = #e5c890
        ColorizeControls = true
    ]
    [
        Name = Catppuccin Macchiato
        TextColor = #cad3f5
        BackgroundColor = #24273a
        InactiveTabBackgroundColor = #363a4f
        LinkColor = #8aadf4
        AccentColor = #8aadf4
        DisabledTextColor = #6e738d
        DarkerTextColor = #a5adcb
        HotBackgroundColor = #363a4f
        EdgeColor = #494d64
        HotEdgeColor = #c6a0f6
        DisabledEdgeColor = #181926
        ErrorBackgroundColor = #5c3644
        NotificationBackgroundColor = #1e2030
        NotificationHighlightColor = #463e2c
        NotificationHighlightTextColor = #eed49f
        ColorizeControls = true
    ]
    [
        Name = Gruvbox Light
        TextColor = #3c3836
        BackgroundColor = #fbf1c7
        InactiveTabBackgroundColor = #d5c4a1
        LinkColor = #076678
        AccentColor = #076678
        DisabledTextColor = #928374
        DarkerTextColor = #7c6f64
        HotBackgroundColor = #ebdbb2
        EdgeColor = #c9b998
        HotEdgeColor = #b57614
        DisabledEdgeColor = #ebdbb2
        ErrorBackgroundColor = #f2c9b8
        NotificationBackgroundColor = #f9f5d7
        NotificationHighlightColor = #f5d78e
        NotificationHighlightTextColor = #9d0006
        ColorizeControls = true
    ]
    [
        Name = Everforest Light
        TextColor = #5c6a72
        BackgroundColor = #fdf6e3
        InactiveTabBackgroundColor = #dcd8c2
        LinkColor = #3a94c5
        AccentColor = #3a94c5
        DisabledTextColor = #a6b0a0
        DarkerTextColor = #829181
        HotBackgroundColor = #efebd4
        EdgeColor = #c0c1b8
        HotEdgeColor = #8da101
        DisabledEdgeColor = #e6e2cc
        ErrorBackgroundColor = #fde3da
        NotificationBackgroundColor = #f4f0d9
        NotificationHighlightColor = #f3dfa4
        NotificationHighlightTextColor = #a05c00
        ColorizeControls = true
    ]
    [
        Name = Rose Pine Dawn
        TextColor = #575279
        BackgroundColor = #faf4ed
        InactiveTabBackgroundColor = #dfdad9
        LinkColor = #286983
        AccentColor = #8a5cc4
        DisabledTextColor = #9893a5
        DarkerTextColor = #797593
        HotBackgroundColor = #f4ede8
        EdgeColor = #c1bcc4
        HotEdgeColor = #d7827e
        DisabledEdgeColor = #f2e9e1
        ErrorBackgroundColor = #f6dde3
        NotificationBackgroundColor = #fffaf3
        NotificationHighlightColor = #f6e0bd
        NotificationHighlightTextColor = #8e5a12
        ColorizeControls = true
    ]
    [
        Name = Sepia
        TextColor = #433422
        BackgroundColor = #f4ecd8
        InactiveTabBackgroundColor = #cdbf9f
        LinkColor = #2f5d8a
        AccentColor = #0b62c4
        DisabledTextColor = #9c8e74
        DarkerTextColor = #6b5a42
        HotBackgroundColor = #e6dbbf
        EdgeColor = #c3b596
        HotEdgeColor = #8c6a3c
        DisabledEdgeColor = #e0d3b4
        ErrorBackgroundColor = #f0cfc4
        NotificationBackgroundColor = #f8f2e3
        NotificationHighlightColor = #f0dc9a
        NotificationHighlightTextColor = #7a2e0a
        ColorizeControls = true
    ]
]
)");

extern void UpdateAfterThemeChange();
extern void ThemeStartPlatformColors();
extern void ThemeApplyPlatformColors();
extern void ThemeFinishPlatformColors();

int gFirstSetThemeCmdId;
int gLastSetThemeCmdId;
int gCurrSetThemeCmdId;

static Vec<Theme*>* gThemes = nullptr;
static int gThemeCount;
static int gCurrThemeIndex = 0;
static Theme* gCurrentTheme = nullptr;
static Theme* gThemeLight = nullptr;
static Themes* gParsedThemes = nullptr;

static bool HasCurrentTheme() {
    return gCurrentTheme != nullptr;
}

bool IsCurrentThemeDefault() {
    return gCurrThemeIndex == 0;
}

// Windows high contrast mode uses the system palette.
static bool gIsHighContrast = false;

// true when the UI colors have to come from the system palette instead of the
// theme. Every color accessor tests this, so it's computed once by
// RecalcUseHighContrast() instead of on every call.
static bool gUseHighContrast = false;

static void DetectHighContrastMode() {
#if OS_WIN
    HIGHCONTRASTW hc{};
    hc.cbSize = sizeof(hc);
    if (!SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0)) {
        gIsHighContrast = false;
        return;
    }
    gIsHighContrast = (hc.dwFlags & HCF_HIGHCONTRASTON) != 0;
#else
    // ng: no system-wide high contrast palette off Windows
    gIsHighContrast = false;
#endif
}

// call whenever the OS high contrast setting or the current theme changes
static void RecalcUseHighContrast() {
    gUseHighContrast = gIsHighContrast && HasCurrentTheme();
}

// exported so the few places that hardcode a color for the default theme (a
// white page box on the toolbar, say) can defer to the palette instead
bool ThemeUsesHighContrastColors() {
    return gUseHighContrast;
}

void FreeThemes() {
    delete gThemes; // no need to free members, they are owned by gParsedThemes
    gThemes = nullptr;
    FreeParsedThemes(gParsedThemes);
    gParsedThemes = nullptr;
    gCurrentTheme = nullptr;
    gThemeLight = nullptr;
    gThemeCount = 0;
    RecalcUseHighContrast();
}

#if IS_DEBUG
bool ThemeFree_UnitTest() {
    return !gCurrentTheme && !gThemeLight && !gThemes && !gParsedThemes && gThemeCount == 0 && !gUseHighContrast;
}
#endif

void CreateThemeCommands() {
    FreeThemes();
    DetectHighContrastMode();

    gThemes = new Vec<Theme*>();
    gParsedThemes = ParseThemes(themesTxt);
    for (Theme* theme : *gParsedThemes->themes) {
        VecAppend(*gThemes, theme);
    }

    for (Theme* theme : *gSettings->themes) {
        VecAppend(*gThemes, theme);
    }

    gThemeCount = len(*gThemes);
    if (gCurrThemeIndex >= gThemeCount) {
        gCurrThemeIndex = 0;
    }
    gCurrentTheme = (*gThemes)[gCurrThemeIndex];
    gThemeLight = (*gThemes)[0];
    RecalcUseHighContrast();

    CustomCommand* cmd;
    for (int i = 0; i < gThemeCount; i++) {
        Theme* theme = (*gThemes)[i];
        Str themeName = theme->name;
        auto* args = NewStringArg(kCmdArgTheme, themeName);
        cmd = CreateCustomCommand(themeName, CmdSetTheme, args, fmt(Tr("Set theme '%s'").s, themeName));
        if (i == 0) {
            gFirstSetThemeCmdId = cmd->id;
        } else if (i == gThemeCount - 1) {
            gLastSetThemeCmdId = cmd->id;
        }
    }
    gCurrSetThemeCmdId = gFirstSetThemeCmdId + gCurrThemeIndex;
}

// when true, the user picked "System" as the theme: we resolve it to the
// preferred light/dark theme from the OS setting and re-resolve when Windows
// switches modes; gSettings->theme stays "System"
static bool gThemeFollowsSystem = false;
#if defined(SOLOKPDF_PDFIUM) && !defined(SUMATRA_NG)
static bool gThemePreviewActive = false;
#endif

// remember the last explicitly used light and dark theme so the light/dark
// toggle and the System theme know what to switch to
static void RememberLastLightDarkTheme() {
    if (!gSettings || !gCurrentTheme) {
        return;
    }
    if (gUseHighContrast) {
        // the theme's own colors are not in use, so they say nothing about
        // whether the user's light or dark preference is this theme
        return;
    }
    if (IsLightColor(ThemeWindowBackgroundColor())) {
        str::ReplaceWithCopy(&gSettings->lastLightTheme, gCurrentTheme->name);
    } else {
        str::ReplaceWithCopy(&gSettings->lastDarkTheme, gCurrentTheme->name);
    }
}

int ThemeGetCount() {
    return gThemeCount;
}

Str ThemeGetNameAt(int idx) {
    if (idx < 0 || idx >= gThemeCount) {
        return {};
    }
    return (*gThemes)[idx]->name;
}

int ThemeGetCurrentIndex() {
    return gCurrThemeIndex;
}

enum class ThemeApply {
    SavePreference,
    Preview
};

static void ApplyThemeIndex(int themeIdx, ThemeApply mode) {
    ReportIf((themeIdx < 0) || (themeIdx >= gThemeCount));
    if (themeIdx >= gThemeCount) {
        themeIdx = 0;
    }
    bool themeChanged = (gCurrThemeIndex != themeIdx);
    gCurrThemeIndex = themeIdx;
    gCurrSetThemeCmdId = gFirstSetThemeCmdId + themeIdx;
    gCurrentTheme = (*gThemes)[gCurrThemeIndex];
    RecalcUseHighContrast(); // it depends on which theme is current
    if (mode == ThemeApply::SavePreference) {
        str::ReplaceWithCopy(&gSettings->theme, gCurrentTheme->name);
        RememberLastLightDarkTheme();
    }
    ThemeStartPlatformColors();
    // always, not only when the theme changed: the same theme can resolve to
    // different colors (the System theme, high contrast, a settings edit)
    ThemeApplyPlatformColors();
    if (themeChanged) {
        UpdateAfterThemeChange();
    }
    ThemeFinishPlatformColors();
}

void SetThemeByIndex(int themeIdx) {
#if defined(SOLOKPDF_PDFIUM) && !defined(SUMATRA_NG)
    gThemePreviewActive = false;
#endif
    gThemeFollowsSystem = false;
    ApplyThemeIndex(themeIdx, ThemeApply::SavePreference);
}

// Map removed / renamed themes so existing settings keep working.
static Str ResolveThemeAlias(Str name) {
    if (str::EqI(name, StrL("Darker")) || str::EqI(name, StrL("Dark background Bright text"))) {
        return StrL("Charcoal");
    }
    return name;
}

// a Themes[] entry the user wrote themselves; that theme does exist, whatever
// we once shipped under the same name, so it must not be migrated away
static bool HasCustomThemeNamed(Str name) {
    if (!gSettings || !gSettings->themes) {
        return false;
    }
    for (Theme* theme : *gSettings->themes) {
        if (str::EqI(theme->name, name)) {
            return true;
        }
    }
    return false;
}

// Rewrite the theme names dropped in 971623174 to what replaced them.
// ResolveThemeAlias() already makes them work, but only in memory: the settings
// file keeps naming a theme that no longer exists, is saved back that way every
// time, and shows a stale name to anyone who looks (#5887). Returns true if
// anything changed, so the caller can save.
bool MigrateRenamedThemeNames() {
    if (!gSettings) {
        return false;
    }
    Str* names[] = {&gSettings->theme, &gSettings->lastLightTheme, &gSettings->lastDarkTheme};
    bool changed = false;
    for (Str* name : names) {
        if (str::IsEmptyOrWhiteSpace(*name)) {
            continue;
        }
        Str newName = ResolveThemeAlias(*name);
        if (str::EqI(*name, newName) || HasCustomThemeNamed(*name)) {
            continue;
        }
        logf("MigrateRenamedThemeNames: '%s' -> '%s'\n", *name, newName);
        str::ReplaceWithCopy(name, newName);
        changed = true;
    }
    return changed;
}

// not case sensitive
static int GetThemeByName(Str name) {
    name = ResolveThemeAlias(name);
    for (int i = 0; i < gThemeCount; i++) {
        Theme* theme = (*gThemes)[i];
        if (str::EqI(theme->name, name)) {
            return i;
        }
    }
    return -1;
}

// true if Windows "choose your default app mode" is set to dark
static bool OsAppsUseDarkMode() {
#if OS_WIN
    DWORD val = 1; // AppsUseLightTheme defaults to 1 (light)
    DWORD cb = sizeof(val);
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                 L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &val, &cb);
    return val == 0;
#else
    // ng: gpui reports the system appearance; step 12 asks it here
    return false;
#endif
}

static int GetPreferredLightThemeIndex() {
    int idx = GetThemeByName(gSettings->lastLightTheme);
    if (idx >= 0) {
        return idx;
    }
    return 0; // gThemeLight
}

static int GetPreferredDarkThemeIndex() {
    int idx = GetThemeByName(gSettings->lastDarkTheme);
    if (idx >= 0) {
        return idx;
    }
    idx = GetThemeByName(StrL("Dark"));
    return idx >= 0 ? idx : 0;
}

static int GetSystemThemeIndex() {
    return OsAppsUseDarkMode() ? GetPreferredDarkThemeIndex() : GetPreferredLightThemeIndex();
}

#if defined(SOLOKPDF_PDFIUM) && !defined(SUMATRA_NG)
// Apply the palette without changing Theme or the last light/dark preferences.
void SetThemePreview(Str name) {
    int idx = GetThemeByName(name);
    gThemeFollowsSystem = str::EqI(name, StrL("System"));
    if (gThemeFollowsSystem) {
        idx = GetSystemThemeIndex();
    }
    gThemePreviewActive = true;
    ApplyThemeIndex(std::max(idx, 0), ThemeApply::Preview);
}

void EndThemePreview() {
    if (gThemePreviewActive) {
        SetThemePreview(gSettings->theme);
        gThemePreviewActive = false;
    }
}
#endif

void SetTheme(Str name) {
    if (str::EqI(name, StrL("System"))) {
        // resolve to the preferred light/dark theme from the OS setting; keep
        // "System" in prefs so it persists and keeps following the OS
        SetThemeByIndex(GetSystemThemeIndex());
        gThemeFollowsSystem = true;
        str::ReplaceWithCopy(&gSettings->theme, StrL("System"));
        return;
    }
    name = ResolveThemeAlias(name);
    int idx = GetThemeByName(name);
    if (idx < 0) {
        // invalid name, reset to light theme
        str::ReplaceWithCopy(&gSettings->theme, gThemeLight->name);
        idx = 0;
    }
    SetThemeByIndex(idx);
}

// switch between the last used light and dark theme (CmdToggleLightDarkTheme)
void ToggleLightDarkTheme() {
    bool isDark = !IsLightColor(ThemeWindowBackgroundColor());
    int idx = isDark ? GetPreferredLightThemeIndex() : GetPreferredDarkThemeIndex();
    SetThemeByIndex(idx);
}

// step through the themes in menu order, wrapping around (CmdNextTheme, CmdPrevTheme);
// returns the new theme's name
Str CycleTheme(int step) {
    int idx = (gCurrThemeIndex + step + gThemeCount) % gThemeCount;
    SetThemeByIndex(idx);
    return ThemeGetNameAt(idx);
}

// name of the theme ToggleLightDarkTheme() would switch to, for the command
// palette: ": set to true" says nothing useful when a toggle picks a theme
Str ToggleLightDarkThemeTargetName() {
    bool isDark = !IsLightColor(ThemeWindowBackgroundColor());
    int idx = isDark ? GetPreferredLightThemeIndex() : GetPreferredDarkThemeIndex();
    return ThemeGetNameAt(idx);
}

// Spreads the current theme over gui/'s per-control color defaults. This is the
// whole of the app -> gui coupling: the controls never ask us for a color, they
// paint in the defaults, and an individual control that wants something else
// (the toolbar's palette, a notification's) overrides its own slots.
static void UpdatePlatformColors() {
    if (!HasCurrentTheme()) {
        return;
    }
    ThemeApplyPlatformColors();
}

// The app's theme, or the system palette it follows, changed: push our colors
// into gui/'s defaults, then rebuild and repaint everything that shows them.
void SumatraUpdateTheme() {
    UpdatePlatformColors();
    UpdateAfterThemeChange();
}

// call on WM_SETTINGCHANGE "ImmersiveColorSet": re-resolves the System theme
// when the user switches Windows between light and dark mode
void UpdateThemeAfterSystemColorChange() {
    if (!gThemeFollowsSystem) {
        return;
    }
#if defined(SOLOKPDF_PDFIUM) && !defined(SUMATRA_NG)
    if (gThemePreviewActive) {
        SetThemePreview(StrL("System"));
        return;
    }
#endif
    SetTheme(StrL("System")); // no-op unless the resolved theme changed
}

// call on WM_SETTINGCHANGE: the user can turn high contrast on and off at any
// time (Alt+Shift+PrtScr), which swaps the whole palette out from under us
void UpdateThemeAfterHighContrastChange() {
    bool wasUsingHighContrast = gUseHighContrast;
    DetectHighContrastMode();
    RecalcUseHighContrast();
    if (wasUsingHighContrast == gUseHighContrast) {
        return;
    }
    logf("UpdateThemeAfterHighContrastChange: using high contrast colors: %d\n", (int)gUseHighContrast);
    ThemeStartPlatformColors();
    SumatraUpdateTheme();
    ThemeFinishPlatformColors();
}

// call after loading settings
void SetCurrentThemeFromSettings() {
    SetTheme(gSettings->theme);
}

#define GetThemeCol(name, def) GetParsedColor(name, def)

Color ThemeDocumentColors(Color& bg) {
    bg = ThemeMainWindowBackgroundColor();
    return ThemeWindowTextColor();
}

// CmdInvertColors swaps the effective page colors for this session.
static bool gInvertPageColors = false;

bool GetInvertPageColors() {
    return gInvertPageColors;
}

void SetInvertPageColors(bool invert) {
    gInvertPageColors = invert;
}

// colors for page bitmap recoloring (render cache)
// TextColor substitutes black, BackgroundColor substitutes white in rendered pages
static Color ThemePageRenderColorsNoInvert(Color& bg, DocumentColorsFollowTheme mode) {
    Color text = kColBlack;
    bg = kColWhite;

    // Headless harnesses such as -extract-text run before LoadSettings.
    if (!gSettings || !HasCurrentTheme()) {
        return text;
    }

    if (mode == DocumentColorsFollowTheme::Off) {
        return text;
    }

    text = ThemeWindowTextColor();
    bg = ThemeMainWindowBackgroundColor();
    return text;
}

Color ThemePageRenderColors(Color& bg) {
    return ThemePageRenderColors(bg, GetDocumentColorsFollowTheme());
}

Color ThemePageRenderColors(Color& bg, DocumentColorsFollowTheme mode) {
    Color text = ThemePageRenderColorsNoInvert(bg, mode);
    if (!gInvertPageColors) {
        return text;
    }
    std::swap(text, bg);
    return text;
}

#if IS_DEBUG
bool ThemeHighContrast_UnitTest() {
    Settings* oldSettings = gSettings;
    Theme* oldTheme = gCurrentTheme;
    int oldIndex = gCurrThemeIndex;
    bool oldHighContrast = gIsHighContrast;
    bool oldUseHighContrast = gUseHighContrast;
    bool oldInvert = gInvertPageColors;

    gSettings = NewSettings({});
    Theme theme{};
    gCurrentTheme = &theme;
    gIsHighContrast = true;
    gInvertPageColors = false;
    bool ok = true;
    for (int index = 0; index < 2; index++) {
        gCurrThemeIndex = index;
        RecalcUseHighContrast();
        Color bg;
        ok &= ThemeUsesHighContrastColors();
        ok &= ThemeMainWindowBackgroundColor() == SysWindowBgColor();
        ok &= ThemeControlBackgroundColor() == SysWindowBgColor();
        ok &= ThemeRaisedColor() == SysWindowBgColor();
        ok &= ThemeChromeColor() == SysWindowBgColor();
        ok &= ThemeWindowBackgroundColor() == SysWindowBgColor();
        ok &= ThemeWindowTextColor() == SysWindowTextColor();
        ok &= ThemeSelectionBg(kColWhite) == SysHighlightBgColor();
        ok &= ThemeSelectionText(kColWhite, kColBlack) == SysHighlightTextColor();
        ok &= ThemeDocumentColors(bg) == SysWindowTextColor() && bg == SysWindowBgColor();
        SetDocumentColorsFollowTheme(DocumentColorsFollowTheme::Smart);
        ok &= ThemePageRenderColors(bg) == SysWindowTextColor() && bg == SysWindowBgColor();
        SetInvertPageColors(true);
        ok &= ThemePageRenderColors(bg) == SysWindowBgColor() && bg == SysWindowTextColor();
        SetInvertPageColors(false);
        SetDocumentColorsFollowTheme(DocumentColorsFollowTheme::Legacy);
        ok &= ThemePageRenderColors(bg) == SysWindowTextColor() && bg == SysWindowBgColor();
        SetInvertPageColors(true);
        ok &= ThemePageRenderColors(bg) == SysWindowBgColor() && bg == SysWindowTextColor();
        SetInvertPageColors(false);
        SetDocumentColorsFollowTheme(DocumentColorsFollowTheme::Off);
        ok &= ThemePageRenderColors(bg) == kColBlack && bg == kColWhite;
        SetInvertPageColors(true);
        ok &= ThemePageRenderColors(bg) == kColWhite && bg == kColBlack;
        SetInvertPageColors(false);
    }
    gUseHighContrast = false;
    SetColorText(theme.chromeBackgroundColor, StrL("#123456"));
    ok &= ThemeChromeColor() == MkRgb(0x12, 0x34, 0x56);
    FreeColorText(theme.chromeBackgroundColor);
    SetColorText(theme.selectionBackgroundColor, StrL("#ffffff"));
    Color selectedBg = ThemeSelectionBg(kColBlack);
    ok &= selectedBg == kColWhite;
    ok &= ThemeSelectionBg(kColWhite) == kColWhite;
    ok &= ContrastRatio(ThemeSelectionText(selectedBg, kColWhite), selectedBg) >= 4.5f;
    SetColorText(theme.selectionTextColor, StrL("#ffffff"));
    ok &= ThemeSelectionText(selectedBg, kColBlack) == kColWhite;
    FreeColorText(theme.selectionBackgroundColor);
    ok &= ThemeSelectionText(ThemeSelectionBg(kColWhite), kColBlack) == kColWhite;
    FreeColorText(theme.selectionTextColor);
    SetColorText(theme.textColor, StrL("#ffffff"));
    ok &= ContrastRatio(ThemeSelectionBg(kColWhite), kColWhite) >= 1.35f;
    SetColorText(theme.textColor, StrL("#000000"));
    ok &= ContrastRatio(ThemeSelectionBg(kColBlack), kColBlack) >= 1.35f;
    ok &= ContrastRatio(ThemeSelectionEdgeOn(kColWhite), kColWhite) >= 3.f;
    // an explicit selection color keeps its hue in the outline
    SetColorText(theme.selectionBackgroundColor, StrL("#cce4f7"));
    Color edge = ThemeSelectionEdgeOn(kColWhite);
    ok &= ContrastRatio(edge, kColWhite) >= 3.f && GetBlue(edge) > GetRed(edge);
    FreeColorText(theme.selectionBackgroundColor);
    // ADR-026: a selection and the focus ring take the accent's hue, hover stays gray
    SetColorText(theme.textColor, StrL("#ffffff"));
    SetColorText(theme.accentColor, StrL("#3080ff"));
    Color gray = MkRgb(0x40, 0x40, 0x40);
    ok &= ThemeStateAccentColor() == MkRgb(0x30, 0x80, 0xff);
    Color sel = ThemeSelectedColorOn(gray);
    ok &= GetBlue(sel) > GetRed(sel) + 16 && ContrastRatio(sel, gray) >= 1.35f;
    Color hover = ThemeHoverColorOn(gray);
    ok &= GetRed(hover) == GetBlue(hover) && hover != gray;
    Color focus = ThemeFocusColorOn(gray);
    ok &= ContrastRatio(focus, gray) >= 3.f && GetBlue(focus) > GetRed(focus);
    FreeColorText(theme.accentColor);
    FreeColorText(theme.textColor);
    DeleteSettings(gSettings);
    gSettings = oldSettings;
    gCurrentTheme = oldTheme;
    gCurrThemeIndex = oldIndex;
    gIsHighContrast = oldHighContrast;
    gUseHighContrast = oldUseHighContrast;
    gInvertPageColors = oldInvert;
    return ok;
}
#endif

Color ThemeControlBackgroundColor() {
    if (gUseHighContrast) {
        return SysWindowBgColor();
    }
    Color fallback = kColRed;
    if (gParsedThemes && gCurrThemeIndex < len(*gParsedThemes->themes)) {
        fallback = ThemeCanvasColor();
    }
    return GetThemeCol(gCurrentTheme->controlBackgroundColor, fallback);
}

Color ThemeMainWindowBackgroundColor() {
    if (gUseHighContrast) {
        return SysWindowBgColor();
    }
    return GetThemeCol(gCurrentTheme->backgroundColor, kColRed);
}

Color ThemeWindowBackgroundColor() {
    return gUseHighContrast ? SysWindowBgColor() : GetThemeCol(gCurrentTheme->backgroundColor, kColRed);
}

Color ThemeWindowTextColor() {
    return gUseHighContrast ? SysWindowTextColor() : GetThemeCol(gCurrentTheme->textColor, kColRed);
}

static Color BlendTextAndBgHalfway() {
    // fallback when DisabledTextColor is unset: mute text toward background
    Color txt = ThemeWindowTextColor();
    Color bg = ThemeMainWindowBackgroundColor();
    u8 r = (u8)((GetRed(txt) + GetRed(bg)) / 2);
    u8 g = (u8)((GetGreen(txt) + GetGreen(bg)) / 2);
    u8 b = (u8)((GetBlue(txt) + GetBlue(bg)) / 2);
    return MkRgb(r, g, b);
}

// WCAG minimums: 4.5 for text, 3 for disabled (WCAG exempts it, users don't)
constexpr float kMinSecondaryTextContrast = 4.5f;
constexpr float kMinDisabledTextContrast = 3.f;

// a theme's muted color lifted to `minRatio` against bg, but never past the
// theme's own text (Solarized Dark's text is only 4.1)
static Color WithMinContrastOn(Color col, Color bg, float minRatio) {
    float textRatio = ContrastRatio(ThemeWindowTextColor(), bg);
    return EnsureContrastRatio(col, bg, std::min(minRatio, textRatio));
}

// the same against the dialog background, the raised surface and the chrome
static Color WithMinContrast(Color col, float minRatio) {
    for (Color bg : {ThemeWindowControlBackgroundColor(), ThemeRaisedColor(), ThemeChromeColor()}) {
        col = WithMinContrastOn(col, bg, minRatio);
    }
    return col;
}

Color ThemeWindowTextDisabledColor() {
    if (gUseHighContrast) {
        return SysDisabledTextColor();
    }
    Color col = GetThemeCol(gCurrentTheme->disabledTextColor, BlendTextAndBgHalfway());
    return WithMinContrast(col, kMinDisabledTextContrast);
}

Color ThemeWindowDarkerTextColor() {
    if (gUseHighContrast) {
        // high contrast has no muted text: muting it is the opposite of the point
        return SysWindowTextColor();
    }
    // fallback: slightly muted primary text (not as flat as disabled)
    Color fallback = AccentColor(ThemeWindowTextColor(), 40);
    Color col = GetThemeCol(gCurrentTheme->darkerTextColor, fallback);
    col = WithMinContrast(col, kMinSecondaryTextContrast);
    // an inactive window's menu bar items, on the tab strip
    return WithMinContrastOn(col, ThemeTabStripColor(), kMinSecondaryTextContrast);
}

// secondary text beside primary text on `bg` (a bookmark's page number):
// the muted color, kept at 4.5 there or the text's own contrast if lower
Color ThemeMutedTextOn(Color bg) {
    float minRatio = std::min(kMinSecondaryTextContrast, ContrastRatio(ThemeWindowTextColor(), bg));
    return EnsureContrastRatio(ThemeWindowDarkerTextColor(), bg, minRatio);
}

Color ThemeWindowControlBackgroundColor() {
    return ThemeControlBackgroundColor();
}

// the canvas around the pages, which themed pages share
Color ThemeCanvasColor() {
    Color bg;
    ThemeDocumentColors(bg);
    return bg;
}

// the selected tab over the toolbar
Color ThemeActiveTabBackgroundColor() {
    return ThemeActiveTabColorOn(ThemeChromeColor());
}

Color ThemeInactiveTabBackgroundColor() {
    if (gUseHighContrast) {
        return SysWindowBgColor();
    }
    Color fallback = AccentColor(ThemeWindowControlBackgroundColor(), 25);
    return GetThemeCol(gCurrentTheme->inactiveTabBackgroundColor, fallback);
}

Color ThemeWindowLinkColor() {
    return gUseHighContrast ? SysLinkColor() : GetThemeCol(gCurrentTheme->linkColor, kColRed);
}

Color ThemeHotBackgroundColor() {
    if (gUseHighContrast) {
        return SysHighlightBgColor();
    }
    Color fallback = AccentColor(ThemeWindowControlBackgroundColor(), 20);
    return GetThemeCol(gCurrentTheme->hotBackgroundColor, fallback);
}

// WCAG relative luminance, 0..1
static float RelLuminance(Color c) {
    auto lin = [](u8 v) {
        float x = (float)v / 255.0f;
        return x <= 0.03928f ? x / 12.92f : powf((x + 0.055f) / 1.055f, 2.4f);
    };
    return (0.2126f * lin(GetRed(c))) + (0.7152f * lin(GetGreen(c))) + (0.0722f * lin(GetBlue(c)));
}

// which side of the background PickPaletteColor looks on
enum class PaletteSide {
    Any,
    Darker
};

struct PalettePickArgs {
    Color bg = 0;
    PaletteSide side = PaletteSide::Any;
    float minContrast = 1.0f;
};

// The theme color nearest to a.bg on a.side of it, at least a.minContrast from
// it; kColorUnset if none. BackgroundColor isn't a candidate: themed pages take it.
static Color PickPaletteColor(const PalettePickArgs& a) {
    float bgLum = RelLuminance(a.bg);
    Color candidates[] = {
        ThemeEdgeColor(),         ThemeHotBackgroundColor(),           ThemeInactiveTabBackgroundColor(),
        ThemeDisabledEdgeColor(), ThemeNotificationsBackgroundColor(), ThemeControlBackgroundColor()};
    Color res = kColorUnset;
    float best = 0;
    for (Color c : candidates) {
        bool lighter = RelLuminance(c) > bgLum;
        if (a.side == PaletteSide::Darker && lighter) {
            continue;
        }
        float contrast = ContrastRatio(c, a.bg);
        if (contrast < a.minContrast) {
            continue;
        }
        if (best == 0 || contrast < best) {
            best = contrast;
            res = c;
        }
    }
    return res;
}

// a selection against the surface it sits on
constexpr float kSelectedContrast = 1.35f;
// how far a selection moves toward the text color per step
constexpr float kSelectionMixStep = 0.01f;

// t of the way from a to b
static Color MixColors(Color a, Color b, float t) {
    auto mix = [t](u8 x, u8 y) { return (u8)lroundf((float)x + (((float)y - (float)x) * t)); };
    return MkRgb(mix(GetRed(a), GetRed(b)), mix(GetGreen(a), GetGreen(b)), mix(GetBlue(a), GetBlue(b)));
}

// The color of selections, toggled-on buttons and keyboard focus (ADR-026):
// AccentColor, else Light's or Dark's blue for the canvas's side. Not the
// yellow of ThemeAccentColor, which marks progress and search matches.
Color ThemeStateAccentColor() {
    if (gUseHighContrast) {
        return SysHighlightBgColor();
    }
    ParsedColor* own = GetParsedColor(gCurrentTheme->accentColor);
    if (own->parsedOk) {
        return own->col;
    }
    return IsLightColor(ThemeCanvasColor()) ? MkRgb(0x0f, 0x6c, 0xbd) : MkRgb(0x4c, 0x9e, 0xe8);
}

// A neutral step on surface bg: bg mixed toward the text color until it stands
// out by kSelectedContrast. A pressed button takes it, a hovered one half of it.
Color ThemePressedColorOn(Color bg) {
    if (gUseHighContrast) {
        return AccentColor(bg, 28);
    }
    Color text = ThemeWindowTextColor();
    for (float t = kSelectionMixStep; t < 1.0f; t += kSelectionMixStep) {
        Color c = MixColors(bg, text, t);
        if (ContrastRatio(c, bg) >= kSelectedContrast) {
            return c;
        }
    }
    return MixColors(bg, text, 0.5f);
}

// how far a selection goes toward the accent before it turns toward the text
constexpr float kMaxAccentTint = 0.5f;

// A selection on surface bg: bg mixed toward the accent until it stands out by
// kSelectedContrast, so every theme shows it equally strong in the accent's hue.
// An accent as light as bg stops at kMaxAccentTint and goes on toward the text
// rather than filling the row with the accent itself.
Color ThemeSelectedColorOn(Color bg) {
    if (gUseHighContrast) {
        return AccentColor(bg, 28);
    }
    Color accent = ThemeStateAccentColor();
    for (float t = kSelectionMixStep; t <= kMaxAccentTint; t += kSelectionMixStep) {
        Color c = MixColors(bg, accent, t);
        if (ContrastRatio(c, bg) >= kSelectedContrast) {
            return c;
        }
    }
    Color tint = MixColors(bg, accent, kMaxAccentTint);
    Color text = ThemeWindowTextColor();
    for (float t = kSelectionMixStep; t < 1.0f; t += kSelectionMixStep) {
        Color c = MixColors(tint, text, t);
        if (ContrastRatio(c, bg) >= kSelectedContrast) {
            return c;
        }
    }
    return MixColors(tint, text, 0.5f);
}

Color ThemeSelectionBg(Color bg) {
    if (gUseHighContrast) {
        return SysHighlightBgColor();
    }
    Color specified = GetThemeCol(gCurrentTheme->selectionBackgroundColor, kColorUnset);
    if (!IsSpecialColor(specified)) {
        return specified;
    }
    return EnsureContrastRatio(ThemeSelectedColorOn(bg), bg, kSelectedContrast);
}

Color ThemeSelectionText(Color bg, Color text) {
    if (gUseHighContrast) {
        return SysHighlightTextColor();
    }
    Color specified = GetThemeCol(gCurrentTheme->selectionTextColor, kColorUnset);
    if (!IsSpecialColor(specified)) {
        return specified;
    }
    if (ContrastRatio(text, bg) >= kMinSecondaryTextContrast) {
        return text;
    }
    return ContrastRatio(kColBlack, bg) > ContrastRatio(kColWhite, bg) ? kColBlack : kColWhite;
}

// a floating surface against the canvas, as Fluent's flyouts: #2c2c2c on
// #202020 (1.17) in dark mode, #f9f9f9 on #f3f3f3 (1.05) in light mode
constexpr float kRaisedDarkContrast = 1.17f;
constexpr float kRaisedLightContrast = 1.05f;

// The topmost layer (command palette, floating toolbars), lighter than the
// canvas as Fluent's flyouts. A theme's ControlBackgroundColor wins; else the
// canvas mixed toward white until it stands out by the target, or until the
// text would drop under 4.5:1 on it (Solarized Dark, Greeny).
Color ThemeRaisedColor() {
    if (gUseHighContrast) {
        return SysWindowBgColor();
    }
    ParsedColor* own = GetParsedColor(gCurrentTheme->controlBackgroundColor);
    if (own->parsedOk) {
        return own->col;
    }
    Color canvas = ThemeCanvasColor();
    float target = IsLightColor(canvas) ? kRaisedLightContrast : kRaisedDarkContrast;
    Color text = ThemeWindowTextColor();
    float minText = std::min(kMinSecondaryTextContrast, ContrastRatio(text, canvas));
    Color res = canvas;
    for (float t = kSelectionMixStep; t < 1.0f; t += kSelectionMixStep) {
        Color c = MixColors(canvas, kColWhite, t);
        if (ContrastRatio(text, c) < minText) {
            break;
        }
        res = c;
        if (ContrastRatio(c, canvas) >= target) {
            break;
        }
    }
    return res;
}

static Color ThemeOverlay(ParsedColor& setting, Color fallback, u8& alpha) {
    ParsedColor* parsed = GetParsedColor(setting);
    if (!parsed->parsedOk || str::EqI(parsed->s, StrL("unset")) || str::EqI(parsed->s, StrL("checkered"))) {
        return fallback;
    }
    TempStr value = str::DupTemp(parsed->s);
    str::TrimWSInPlace(value, str::TrimOpt::Both);
    if ((str::StartsWith(value, StrL("#")) && len(value) == 9) ||
        (str::StartsWith(value, StrL("0x")) && len(value) == 10) ||
        (!str::StartsWith(value, StrL("0x")) && !str::StartsWith(value, StrL("#")) && len(value) == 8)) {
        alpha = GetAlpha(parsed->col);
    }
    return parsed->col;
}

Color ThemeTextOverlay(u8& alpha) {
    return ThemeOverlay(gCurrentTheme->textSelectionColor, MkRgb(0x33, 0x99, 0xff), alpha);
}

Color ThemeSearchOverlay(u8& alpha) {
    return ThemeOverlay(gCurrentTheme->searchMatchColor, MkRgb(0xff, 0x96, 0x32), alpha);
}

Color ThemeCurrentSearchOverlay(u8& alpha) {
    return ThemeOverlay(gCurrentTheme->currentSearchMatchColor, MkRgb(0xff, 0xff, 0x00), alpha);
}

// non-text UI against its background (WCAG 1.4.11)
constexpr float kMinInkContrast = 3.0f;

// A mark drawn on a surface outside the app (the taskbar icon on the
// taskbar): the text color, else the canvas color, as long as it shows by
// kMinInkContrast; else the better one pushed toward white or black.
Color ThemeInkOn(Color bg) {
    Color text = ThemeWindowTextColor();
    if (ContrastRatio(text, bg) >= kMinInkContrast) {
        return text;
    }
    Color canvas = ThemeCanvasColor();
    if (ContrastRatio(canvas, bg) >= kMinInkContrast) {
        return canvas;
    }
    Color ink = ContrastRatio(text, bg) >= ContrastRatio(canvas, bg) ? text : canvas;
    Color away = ContrastRatio(kColWhite, bg) >= ContrastRatio(kColBlack, bg) ? kColWhite : kColBlack;
    for (float t = kSelectionMixStep; t < 1.0f; t += kSelectionMixStep) {
        Color c = MixColors(ink, away, t);
        if (ContrastRatio(c, bg) >= kMinInkContrast) {
            return c;
        }
    }
    return away;
}

// the first color from `from` toward `to` that shows on bg by kMinInkContrast
static Color InkToward(Color from, Color to, Color bg) {
    for (float t = kSelectionMixStep; t < 1.0f; t += kSelectionMixStep) {
        Color c = MixColors(from, to, t);
        if (ContrastRatio(c, bg) >= kMinInkContrast) {
            return c;
        }
    }
    return kColorUnset;
}

// A selection's outline on surface bg: its fill mixed toward the accent until
// it shows by kMinInkContrast (WCAG 1.4.11), then from the accent toward the
// text if the accent is fainter. A theme's own SelectionBackgroundColor heads
// for the text, keeping its hue. The fill alone stands out by kSelectedContrast.
Color ThemeSelectionEdgeOn(Color bg) {
    Color fill = ThemeSelectionBg(bg);
    if (gUseHighContrast || ContrastRatio(fill, bg) >= kMinInkContrast) {
        return fill;
    }
    Color text = ThemeWindowTextColor();
    bool ownFill = !IsSpecialColor(GetThemeCol(gCurrentTheme->selectionBackgroundColor, kColorUnset));
    Color accent = ownFill ? text : ThemeStateAccentColor();
    Color c = InkToward(fill, accent, bg);
    if (c == kColorUnset && !ownFill) {
        c = InkToward(accent, text, bg);
    }
    // the text itself is fainter than that
    return c == kColorUnset ? EnsureContrastRatio(fill, bg, kMinInkContrast) : c;
}

// the keyboard focus ring on surface bg: the selection outline's accent
Color ThemeFocusColorOn(Color bg) {
    return ThemeSelectionEdgeOn(bg);
}

// A hover outline on surface bg: bg mixed toward the text color until it has
// half the selection outline's strength. Ratios multiply, so half is the
// square root (3:1 -> 1.73:1) in every theme. Neutral, as the hover fill is.
Color ThemeHoverEdgeOn(Color bg) {
    if (gUseHighContrast) {
        return ThemeHotEdgeColor();
    }
    float half = sqrtf(ContrastRatio(ThemeSelectionEdgeOn(bg), bg));
    Color text = ThemeWindowTextColor();
    for (float t = kSelectionMixStep; t < 1.0f; t += kSelectionMixStep) {
        Color c = MixColors(bg, text, t);
        if (ContrastRatio(c, bg) >= half) {
            return c;
        }
    }
    return text;
}

// the selected tab against the tab strip
constexpr float kMinStripContrast = 1.13f;

// The title bar and the tab strip, as in Chrome: unselected tabs share it and
// the selected tab takes the surface below it. InactiveTabBackgroundColor, unless
// the canvas nearly matches it (Monokai, Nord); then the nearest palette color,
// darker if one fits.
Color ThemeTabStripColor() {
    Color strip = ThemeInactiveTabBackgroundColor();
    if (gUseHighContrast) {
        return strip;
    }
    PalettePickArgs args;
    args.bg = ThemeCanvasColor();
    args.minContrast = kMinStripContrast;
    if (ContrastRatio(strip, args.bg) >= kMinStripContrast) {
        return strip;
    }
    args.side = PaletteSide::Darker;
    Color res = PickPaletteColor(args);
    if (res == kColorUnset) {
        args.side = PaletteSide::Any;
        res = PickPaletteColor(args);
    }
    return res == kColorUnset ? strip : res;
}

// the chrome against the canvas and the tab strip: one step off each
constexpr float kChromeStep = 1.10f;
// the chrome against the raised surface: Fluent's light layer step
constexpr float kMinChromeRaisedContrast = 1.05f;

// The first color from the canvas toward `to` that stands apart from the
// canvas, the tab strip and the raised surface; kColorUnset if the text drops
// under minText on the way.
static Color ChromeToward(Color to, Color text, float minText) {
    Color canvas = ThemeCanvasColor();
    Color strip = ThemeTabStripColor();
    Color raised = ThemeRaisedColor();
    for (float t = kSelectionMixStep; t < 1.0f; t += kSelectionMixStep) {
        Color c = MixColors(canvas, to, t);
        if (ContrastRatio(text, c) < minText) {
            return kColorUnset;
        }
        bool apart = ContrastRatio(c, canvas) >= kChromeStep && ContrastRatio(c, strip) >= kChromeStep &&
                     ContrastRatio(c, raised) >= kMinChromeRaisedContrast;
        if (apart) {
            return c;
        }
    }
    return kColorUnset;
}

// The toolbar and the side panels (ADR-025): ChromeBackgroundColor, else the
// canvas mixed toward white in a dark theme (black in a light one) until it
// stands apart from its neighbors, while the text keeps 4.5:1 (or the
// canvas's own ratio, Solarized Dark); the other way if that side has no room.
// A black canvas (Dark) only has the lighter side.
Color ThemeChromeColor() {
    if (gUseHighContrast) {
        return SysWindowBgColor();
    }
    ParsedColor* own = GetParsedColor(gCurrentTheme->chromeBackgroundColor);
    if (own->parsedOk) {
        return own->col;
    }
    Color canvas = ThemeCanvasColor();
    Color text = ThemeWindowTextColor();
    float minText = std::min(kMinSecondaryTextContrast, ContrastRatio(text, canvas));
    bool dark = !IsLightColor(canvas);
    Color res = ChromeToward(dark ? kColWhite : kColBlack, text, minText);
    if (res == kColorUnset) {
        res = ChromeToward(dark ? kColBlack : kColWhite, text, minText);
    }
    return res == kColorUnset ? canvas : res;
}

// a field on the chrome (a search box, the page number): the theme's
// ControlBackgroundColor, else the chrome itself
Color ThemeChromeFieldColor() {
    if (gUseHighContrast) {
        return SysWindowBgColor();
    }
    ParsedColor* own = GetParsedColor(gCurrentTheme->controlBackgroundColor);
    return own->parsedOk ? own->col : ThemeChromeColor();
}

// the line between the chrome and the document
constexpr float kMinChromeEdgeContrast = 1.5f;

// EdgeColor, mixed toward the text color until it shows on bg by
// kMinChromeEdgeContrast: the outline of a control on that surface
Color ThemeCtrlEdgeOn(Color bg) {
    Color edge = ThemeEdgeColor();
    if (gUseHighContrast || ContrastRatio(edge, bg) >= kMinChromeEdgeContrast) {
        return edge;
    }
    Color text = ThemeWindowTextColor();
    for (float t = kSelectionMixStep; t < 1.0f; t += kSelectionMixStep) {
        Color c = MixColors(edge, text, t);
        if (ContrastRatio(c, bg) >= kMinChromeEdgeContrast) {
            return c;
        }
    }
    return text;
}

Color ThemeChromeEdgeColor() {
    return ThemeCtrlEdgeOn(ThemeChromeColor());
}

// The selected tab joins the surface right below it: the toolbar's chrome, or
// the canvas with the toolbar hidden.
Color ThemeActiveTabColorOn(Color below) {
    return gUseHighContrast ? SysWindowBgColor() : GetThemeCol(gCurrentTheme->activeTabBackgroundColor, below);
}

// how far a hovered button's fill goes from its surface to the pressed step
constexpr float kHoverTowardPressed = 0.5f;

// A hovered button or row on surface bg: halfway to the pressed step, a
// neutral shade of the surface; the selection takes the accent (ADR-026).
Color ThemeHoverColorOn(Color bg) {
    if (gUseHighContrast) {
        return ThemeHotBackgroundColor();
    }
    return MixColors(bg, ThemePressedColorOn(bg), kHoverTowardPressed);
}

Color ThemeEdgeColor() {
    if (gUseHighContrast) {
        // borders have to stay visible, so they take the text color
        return SysWindowTextColor();
    }
    Color fallback = AccentColor(ThemeWindowControlBackgroundColor(), 40);
    return GetThemeCol(gCurrentTheme->edgeColor, fallback);
}

// the app icon's yellow, lighter on a dark page: reading progress, the build
// note, the search matches. Not the theme's AccentColor (ThemeStateAccentColor).
Color ThemeAccentColor() {
    bool light = IsLightColor(ThemeMainWindowBackgroundColor());
    return light ? MkRgb(0xe9, 0xb4, 0x00) : MkRgb(0xf2, 0xc5, 0x3d);
}

Color ThemeHotEdgeColor() {
    if (gUseHighContrast) {
        return SysHighlightBgColor();
    }
    Color fallback = AccentColor(ThemeEdgeColor(), 30);
    return GetThemeCol(gCurrentTheme->hotEdgeColor, fallback);
}

Color ThemeDisabledEdgeColor() {
    if (gUseHighContrast) {
        return SysDisabledTextColor();
    }
    Color fallback = AccentColor(ThemeWindowControlBackgroundColor(), 15);
    return GetThemeCol(gCurrentTheme->disabledEdgeColor, fallback);
}

Color ThemeErrorBackgroundColor() {
    if (gUseHighContrast) {
        // no error color in the system palette; the text carries the message
        return SysWindowBgColor();
    }
    // soft red tint of control background when unset
    Color fallback = RgbToColor(0x5c1a1a);
    if (IsLightColor(ThemeWindowControlBackgroundColor())) {
        fallback = RgbToColor(0xffe0e0);
    }
    return GetThemeCol(gCurrentTheme->errorBackgroundColor, fallback);
}

Color ThemeNotificationsBackgroundColor() {
    if (gUseHighContrast) {
        return SysWindowBgColor();
    }
    Color fallback = AdjustLightness2(ThemeWindowBackgroundColor(), 10);
    return GetThemeCol(gCurrentTheme->notificationBackgroundColor, fallback);
}

Color ThemeNotificationsTextColor() {
    return ThemeWindowTextColor();
}

// Warning notifications are meant to read as warnings, so the fallback is amber
// in both directions: light themes get the classic yellow, dark themes a muted
// dark amber. Deriving it from the theme's own accent (as we used to) produced
// saturated, unrelated hues -- Dracula's warnings came out bright purple.
Color ThemeNotificationsHighlightColor() {
    if (gUseHighContrast) {
        return SysHighlightBgColor();
    }
    Color fallback;
    if (IsLightColor(ThemeNotificationsBackgroundColor())) {
        fallback = RgbToColor(0xFFEE70); // yellowish
    } else {
        fallback = RgbToColor(0x422006); // dark amber
    }
    return GetThemeCol(gCurrentTheme->notificationHighlightColor, fallback);
}

Color ThemeNotificationsHighlightTextColor() {
    if (gUseHighContrast) {
        return SysHighlightTextColor();
    }
    Color fallback;
    if (IsLightColor(ThemeNotificationsBackgroundColor())) {
        fallback = RgbToColor(0x8d0801); // reddish
    } else {
        fallback = RgbToColor(0xFDE68A); // light amber
    }
    return GetThemeCol(gCurrentTheme->notificationHighlightTextColor, fallback);
}

// the padding around the citation hover preview's page snippet: the classic
// tooltip yellow in a light theme, which glares in a dark one (#6328)
Color ThemeHoverPreviewBackgroundColor() {
    if (gUseHighContrast) {
        return SysWindowBgColor();
    }
    Color fallback = ThemeHotBackgroundColor();
    if (IsLightColor(ThemeWindowControlBackgroundColor())) {
        fallback = MkRgb(255, 252, 200);
    }
    return GetThemeCol(gCurrentTheme->hoverPreviewBackgroundColor, fallback);
}

Color ThemeHoverPreviewEdgeColor() {
    if (gUseHighContrast) {
        return SysWindowTextColor();
    }
    return GetThemeCol(gCurrentTheme->hoverPreviewEdgeColor, ThemeHotEdgeColor());
}

// Overlay scrollbars take the theme's colors, like the sidebar's thumbnails;
// high contrast keeps Windows' own.
bool ThemeTintsScrollbars() {
    return HasCurrentTheme() && !gUseHighContrast;
}

// A bar's track: the theme's ScrollbarColor, else the surface the bar scrolls
// (the canvas, or the chrome in the side panels)
Color ThemeScrollbarColorOn(Color surface) {
    return GetThemeCol(gCurrentTheme->scrollbarColor, IsSpecialColor(surface) ? ThemeCanvasColor() : surface);
}

Color ThemeScrollbarColor() {
    return ThemeScrollbarColorOn(ThemeCanvasColor());
}

// a thumb too close to its track to see
constexpr float kMinThumbContrast = 1.5f;

// A palette color, not a shade derived from the track (a lightness shift
// turned Solarized Dark's teal and Greeny's green garish): the edge color, or
// the disabled text color where the edge is faint on the track (custom
// themes). Also the lists' and thumbnails' (kColListScrollbar).
Color ThemeScrollbarThumbColorOn(Color track) {
    Color thumb = ThemeEdgeColor();
    float edgeContrast = ContrastRatio(thumb, track);
    if (edgeContrast < kMinThumbContrast) {
        Color disabled = ThemeWindowTextDisabledColor();
        if (ContrastRatio(disabled, track) > edgeContrast) {
            thumb = disabled;
        }
    }
    return GetThemeCol(gCurrentTheme->scrollbarThumbColor, thumb);
}

Color ThemeScrollbarThumbColor() {
    return ThemeScrollbarThumbColorOn(ThemeScrollbarColor());
}

// Links inside a warning notification. The theme's link color is picked to sit on
// the window background and can vanish on the amber warning background (Dracula's
// cyan, Choco's yellow). Links are underlined, so reusing the warning text color
// stays legible and still reads as a link.
Color ThemeNotificationsHighlightLinkColor() {
    return ThemeNotificationsHighlightTextColor();
}

Color ThemeNotificationsProgressColor() {
    return ThemeWindowLinkColor();
}

bool ThemeColorizeControls() {
    if (gCurrentTheme->colorizeControls) {
        return true;
    }
    return !IsMenuFontSizeDefault();
}

#if OS_WIN

// The colors Windows draws its own UI in. The default theme defers to them so
// the app follows the system appearance, and every theme defers to them in high
// contrast mode, where the user's palette is the whole point. The rest of the
// file asks for them by name so it doesn't have to know the OS palette itself.

Color SysWindowBgColor() {
    return GetSysColor(COLOR_WINDOW);
}

Color SysWindowTextColor() {
    return GetSysColor(COLOR_WINDOWTEXT);
}

Color SysControlTextColor() {
    return GetSysColor(COLOR_BTNTEXT);
}

Color SysDisabledTextColor() {
    return GetSysColor(COLOR_GRAYTEXT);
}

Color SysLinkColor() {
    return GetSysColor(COLOR_HOTLIGHT);
}

Color SysHighlightBgColor() {
    return GetSysColor(COLOR_HIGHLIGHT);
}

Color SysHighlightTextColor() {
    return GetSysColor(COLOR_HIGHLIGHTTEXT);
}

#else

// ng: no system palette off Windows. These are the Windows light-mode defaults;
// step 12 takes them from gpui's theme tokens.
Color SysWindowBgColor() {
    return kColWhite;
}

Color SysWindowTextColor() {
    return kColBlack;
}

Color SysControlTextColor() {
    return kColBlack;
}

Color SysDisabledTextColor() {
    return MkGray(0x6d);
}

Color SysLinkColor() {
    return MkRgb(0, 0x66, 0xcc);
}

Color SysHighlightBgColor() {
    return MkRgb(0, 0x78, 0xd7);
}

Color SysHighlightTextColor() {
    return kColWhite;
}

#endif

#if IS_DEBUG

// a step between two control states (hover, pressed, the surface)
constexpr float kMinStateStepContrast = 1.1f;
// a focus ring against the selection fill it outlines
constexpr float kMinFocusOnSelContrast = 1.5f;
// how far a selection may turn from the accent's hue, in degrees
constexpr float kMaxSelHueTurn = 30.f;

// the part of a color difference off the gray axis: its hue and strength
struct Chroma {
    float x = 0;
    float y = 0;
};

static Chroma ChromaOf(Color to, Color from) {
    float r = (float)GetRed(to) - (float)GetRed(from);
    float g = (float)GetGreen(to) - (float)GetGreen(from);
    float b = (float)GetBlue(to) - (float)GetBlue(from);
    // opponent axes: red-green and yellow-blue
    return {r - g, ((r + g) / 2) - b};
}

static float ChromaLen(Chroma c) {
    return sqrtf((c.x * c.x) + (c.y * c.y));
}

// The angle between a state color's tint on surface and the accent's: a
// selection made of the accent keeps its hue, one gone gray or toward the text
// turns away (or has no tint left)
static float HueTurn(Color state, Color surface, Color accent) {
    Chroma s = ChromaOf(state, surface);
    Chroma a = ChromaOf(accent, surface);
    float ls = ChromaLen(s);
    float la = ChromaLen(a);
    if (ls < 1 || la < 1) {
        return 180;
    }
    float cosA = ((s.x * a.x) + (s.y * a.y)) / (ls * la);
    return acosf(std::clamp(cosA, -1.f, 1.f)) * 180.f / 3.14159265f;
}

struct ThemeAuditRow {
    Str theme;
    const char* surface = nullptr;
    float fill = 0;
    float edge = 0;
    float focus = 0;
    float selText = 0;
    float hoverEdge = 0;
    float hover = 0;
    float pressed = 0;
    float hoverPressed = 0;
    float thumb = 0;
    float muted = 0;
    float disabled = 0;
    float focusOnSel = 0;
    float focusOnPrimary = 0;
    float fillTurn = 0;
    float edgeTurn = 0;
    Str failed;
};

static void LogThemeAudit(const Vec<ThemeAuditRow>& rows) {
    logf(
        "%-20s %-7s fill  edge  focus selTx hEdge hover press h/p   thumb muted disab f/sel f/pri fHue  eHue  "
        "failed\n",
        StrL("theme"), StrL("surface"));
    for (const ThemeAuditRow& r : rows) {
        // the formatter takes 32 parts at most
        str::Builder line;
        line.Append(fmt("%-20s %-7s %5.2f %5.2f %5.2f %5.2f %5.2f ", r.theme, Str(r.surface), r.fill, r.edge, r.focus,
                        r.selText, r.hoverEdge));
        line.Append(fmt("%5.2f %5.2f %5.2f %5.2f ", r.hover, r.pressed, r.hoverPressed, r.thumb));
        line.Append(fmt("%5.2f %5.2f %5.2f %5.2f %5.0f %5.0f %s\n", r.muted, r.disabled, r.focusOnSel, r.focusOnPrimary,
                        r.fillTurn, r.edgeTurn, r.failed));
        log(ToStrTemp(line));
    }
}

// one surface a control is drawn on; primary buttons only sit on dialogs, and
// the tab strip shows no disabled text (the menu bar's items stay enabled)
struct AuditSurface {
    const char* name;
    Color col;
    bool hasPrimary;
    bool hasDisabled;
};

// Every built-in theme's control states on every surface they sit on
// (ADR-026): the contrast floors, and selections in the accent's hue
bool ThemeAllColors_UnitTest() {
    Theme* oldTheme = gCurrentTheme;
    int oldIndex = gCurrThemeIndex;
    bool oldUseHighContrast = gUseHighContrast;
    Themes* oldParsed = gParsedThemes;

    Themes* parsed = ParseThemes(themesTxt);
    gParsedThemes = parsed;
    gUseHighContrast = false;
    Vec<ThemeAuditRow> rows;
    bool ok = true;
    for (int i = 0; i < len(*parsed->themes); i++) {
        gCurrThemeIndex = i;
        gCurrentTheme = (*parsed->themes)[i];
        bool ownSel = !IsSpecialColor(GetThemeCol(gCurrentTheme->selectionBackgroundColor, kColorUnset));
        Color text = ThemeWindowTextColor();
        Color accent = ThemeStateAccentColor();
        AuditSurface surfaces[] = {
            {"canvas", ThemeCanvasColor(), false, true},
            {"chrome", ThemeChromeColor(), false, true},
            {"field", ThemeChromeFieldColor(), false, true},
            {"raised", ThemeRaisedColor(), false, true},
            {"dialog", ThemeWindowControlBackgroundColor(), true, true},
            {"strip", ThemeTabStripColor(), false, false},
        };
        for (const AuditSurface& s : surfaces) {
            ThemeAuditRow r;
            r.theme = gCurrentTheme->name;
            r.surface = s.name;
            Color bg = s.col;
            Color fill = ThemeSelectionBg(bg);
            Color edge = ThemeSelectionEdgeOn(bg);
            Color focus = ThemeFocusColorOn(bg);
            Color hover = ThemeHoverColorOn(bg);
            Color pressed = ThemePressedColorOn(bg);
            float textRatio = ContrastRatio(text, bg);
            r.fill = ContrastRatio(fill, bg);
            r.edge = ContrastRatio(edge, bg);
            r.focus = ContrastRatio(focus, bg);
            r.selText = ContrastRatio(ThemeSelectionText(fill, text), fill);
            r.hoverEdge = ContrastRatio(ThemeHoverEdgeOn(bg), bg);
            r.hover = ContrastRatio(hover, bg);
            r.pressed = ContrastRatio(pressed, bg);
            r.hoverPressed = ContrastRatio(hover, pressed);
            r.thumb = ContrastRatio(ThemeScrollbarThumbColorOn(bg), ThemeScrollbarColorOn(bg));
            r.muted = ContrastRatio(ThemeWindowDarkerTextColor(), bg);
            r.disabled = ContrastRatio(ThemeWindowTextDisabledColor(), bg);
            r.focusOnSel = ContrastRatio(focus, fill);
            r.focusOnPrimary = ContrastRatio(focus, text);
            r.fillTurn = HueTurn(fill, bg, accent);
            r.edgeTurn = HueTurn(edge, bg, accent);

            str::Builder failed;
            auto check = [&failed](bool cond, const char* what) {
                if (!cond) {
                    failed.Append(Str(what));
                    failed.AppendChar(' ');
                }
            };
            constexpr float eps = 0.01f;
            check(r.fill >= kSelectedContrast - eps, "fill");
            check(r.edge >= kMinInkContrast - eps, "edge");
            check(r.focus >= kMinInkContrast - eps, "focus");
            check(r.selText >= kMinSecondaryTextContrast, "selText");
            check(r.hoverEdge > 1 && r.hoverEdge < r.edge, "hoverEdge");
            check(r.hover >= kMinStateStepContrast && r.pressed >= kMinStateStepContrast, "hover/pressed");
            check(r.hoverPressed >= kMinStateStepContrast, "hover~pressed");
            check(fill != pressed && fill != hover, "fill~gray");
            check(r.thumb >= kMinThumbContrast - eps, "thumb");
            check(r.muted >= std::min(kMinSecondaryTextContrast, textRatio) - 0.05f, "muted");
            check(!s.hasDisabled || r.disabled >= std::min(kMinDisabledTextContrast, textRatio) - 0.05f, "disabled");
            check(r.focusOnSel >= kMinFocusOnSelContrast, "focus~sel");
            check(!s.hasPrimary || r.focusOnPrimary >= kMinFocusOnSelContrast, "focus~primary");
            if (!ownSel) {
                check(r.fillTurn <= kMaxSelHueTurn, "fillHue");
                check(r.edgeTurn <= kMaxSelHueTurn, "edgeHue");
            }
            r.failed = failed.TakeStr();
            ok &= len(r.failed) == 0;
            VecAppend(rows, r);
        }
    }
    if (!ok) {
        LogThemeAudit(rows);
    }

    for (ThemeAuditRow& r : rows) {
        str::Free(r.failed);
    }
    FreeParsedThemes(parsed);
    gParsedThemes = oldParsed;
    gCurrentTheme = oldTheme;
    gCurrThemeIndex = oldIndex;
    gUseHighContrast = oldUseHighContrast;
    return ok;
}
#endif
