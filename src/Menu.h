/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

struct AppCommandCtx;
using BuildMenuCtx = AppCommandCtx;

struct MenuDef {
    Str title;
    UINT_PTR idOrSubmenu = 0;
};

#define kMenuSeparator "-----"

HMENU BuildMenuFromDef(MenuDef* menuDefs, HMENU menu, BuildMenuCtx* ctx);
#ifdef SOLOKPDF_PDFIUM
extern MenuDef solokTabBarMenu[];
constexpr int kPinTabMenuItem = 9;
enum class WebContextAction;
struct WebContextMenu;
WebContextAction ShowWebContextMenu(HWND, Point, WebContextMenu);
#endif
int TrackContextMenu(HMENU, HWND, Point);
void RemoveBadMenuSeparators(HMENU menu);
HMENU BuildMenu(MainWindow* win);
enum class CanvasMenuInput {
    Pointer,
    Keyboard
};
void OnWindowContextMenu(MainWindow* win, int x, int y, CanvasMenuInput = CanvasMenuInput::Pointer);
bool PostContextMenuKey(const MSG& msg, HWND owner);
enum class HomeMenuInput {
    Mouse,
    Keyboard
};
void OnAboutContextMenu(MainWindow* win, Point pt, HomeMenuInput input);
bool CommandUsesContextMenuPoint(int cmdId);
void ForgetFileFromFrequentlyRead(MainWindow* win, Str filePath);
int CmdIdFromVirtualZoom(float virtualZoom);
void UpdateAppMenu(MainWindow* win, HMENU m);
void ToggleMenuBar(MainWindow* win, bool showTemporarily);
float ZoomMenuItemToZoom(int menuItemId);

int GetMenuBarRebarHeight(MainWindow*);
void CreateMenuBarRebar(MainWindow*);
void DestroyMenuBarRebar(MainWindow*);
void ShowMenuBarRebar(MainWindow*);
void RebuildMenuBarButtons(MainWindow*);
bool IsShowingMenuBarRebar(MainWindow*);
bool NativeMenuBarOnMessage(MainWindow*, UINT msg, WPARAM wp, LPARAM lp, LRESULT& res);
bool HandleMenuBarCommand(MainWindow*, int cmdId);
bool ActivateMenuBarByAccel(MainWindow*, WCHAR accel);
void UpdateCustomMenuBarMenuSelect(MainWindow*, WPARAM, LPARAM);

struct MenuAccelText {
    Str display;
    int underlineOff = -1;
    int underlineLen = 0;
};

MenuAccelText ParseMenuAccelTextTemp(Str s);
