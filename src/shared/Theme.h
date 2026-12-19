/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
License: GPLv3 */

enum class DocumentColorsFollowTheme;
struct Theme;

void SetTheme(Str name);
void SetCurrentThemeFromSettings();
void SetThemeByIndex(int themeIdx);
#if defined(SOLOKPDF_PDFIUM) && !defined(SUMATRA_NG)
void SetThemePreview(Str name);
void EndThemePreview();
#endif
int ThemeGetCount();
Str ThemeGetNameAt(int idx);
int ThemeGetCurrentIndex();
const Theme* ThemeCurrentDefinition();
extern const float kMaxThemeLetterSpacing;
float ThemeLetterSpacing();
bool ThemeNameExists(Str name);
void ToggleLightDarkTheme();
Str CycleTheme(int step);
Str ToggleLightDarkThemeTargetName();
void SumatraUpdateTheme();
void UpdateThemeAfterSystemColorChange();
void UpdateThemeAfterHighContrastChange();
bool ThemeUsesHighContrastColors();
#if IS_DEBUG
bool ThemeHighContrast_UnitTest();
bool ThemeAllColors_UnitTest();
#endif
void CreateThemeCommands();

Color ThemeDocumentColors(Color&);
Color ThemePageRenderColors(Color&);
Color ThemePageRenderColors(Color&, DocumentColorsFollowTheme);
Color ThemeMainWindowBackgroundColor();
Color ThemeCanvasColor();
Color ThemeControlBackgroundColor();
Color ThemeWindowBackgroundColor();
Color ThemeWindowTextColor();
Color ThemeWindowTextDisabledColor();
// the colors the OS draws its own UI in (Theme.cpp); the default theme and
// high contrast mode defer to them
Color SysWindowBgColor();
Color SysWindowTextColor();
Color SysControlTextColor();
Color SysDisabledTextColor();
Color SysLinkColor();
Color SysHighlightBgColor();
Color SysHighlightTextColor();
Color ThemeWindowDarkerTextColor();
Color ThemeMutedTextOn(Color bg);
Color ThemeWindowControlBackgroundColor();
Color ThemeActiveTabBackgroundColor();
Color ThemeInactiveTabBackgroundColor();
Color ThemeTabStripColor();
Color ThemeWindowLinkColor();
Color ThemeHotBackgroundColor();
Color ThemeStateAccentColor();
Color ThemePressedColorOn(Color bg);
Color ThemeSelectedColorOn(Color bg);
Color ThemeSelectionBg(Color bg);
Color ThemeSelectionText(Color bg, Color text);
Color ThemeSelectionEdgeOn(Color bg);
Color ThemeFocusColorOn(Color bg);
Color ThemeHoverEdgeOn(Color bg);
Color ThemeRaisedColor();
Color ThemeTextOverlay(u8& alpha);
Color ThemeSearchOverlay(u8& alpha);
Color ThemeCurrentSearchOverlay(u8& alpha);
Color ThemeInkOn(Color bg);
Color ThemeHoverColorOn(Color bg);
Color ThemeChromeColor();
Color ThemePanelColor();
Color ThemePageNumberOn(Color bg);
Color ThemeChromeFieldColor();
Color ThemeChromeEdgeColor();
Color ThemeCtrlEdgeOn(Color bg);
Color ThemeActiveTabColorOn(Color below);
Color ThemeEdgeColor();
Color ThemeAccentColor();
Color ThemeHotEdgeColor();
Color ThemeDisabledEdgeColor();
Color ThemeErrorBackgroundColor();
Color ThemeNotificationsBackgroundColor();
Color ThemeNotificationsTextColor();
Color ThemeNotificationsHighlightColor();
Color ThemeNotificationsHighlightTextColor();
Color ThemeHoverPreviewBackgroundColor();
Color ThemeHoverPreviewEdgeColor();
Color ThemeNotificationsHighlightLinkColor();
Color ThemeNotificationsProgressColor();
bool ThemeColorizeControls();
bool ThemeTintsScrollbars();
Color ThemeScrollbarColorOn(Color surface);
Color ThemeScrollbarColor();
Color ThemeScrollbarThumbColorOn(Color track);
Color ThemeScrollbarThumbColor();
bool IsCurrentThemeDefault();
void FreeThemes();
#if IS_DEBUG
bool ThemeFree_UnitTest();
#endif
bool MigrateRenamedThemeNames();
bool GetInvertPageColors();
void SetInvertPageColors(bool);

struct VirtButton;
struct PlatformFont;

extern int gFirstSetThemeCmdId;
extern int gLastSetThemeCmdId;
extern int gCurrSetThemeCmdId;
