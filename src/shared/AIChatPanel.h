/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

namespace gpui {
struct Ctx;
struct El;
} // namespace gpui

struct MainWindow;
struct WindowTab;
struct AIChatProvider;
struct TabStop;
struct VirtCtrl;

AIChatProvider* GetClaudeCodeProvider();

AIChatProvider* GetGrokBuildProvider();

AIChatProvider* GetCodexBuildProvider();

constexpr char kAntiGravityDefaultModel[] = "gemini-3.8-flash-medium";
AIChatProvider* GetAntiGravityProvider();

AIChatProvider* GetAIChatProvider(int providerId);

void CreateAIChatPanel(MainWindow* win);
void DestroyAIChatPanel(MainWindow* win);
void ShutdownAIChatForMainWindow(MainWindow* win);

void OnAIChatToggle(MainWindow* win, int providerId);
void OnAIChatTabChanged(MainWindow* win);
#if !defined(SUMATRA_NG)
bool CanCloseAIChat(MainWindow* win);
bool CanReturnFromChat(MainWindow* win);
bool ReturnFromChat(MainWindow* win);
void WaitForAIChatCopies();
void ToggleDocumentChat(MainWindow* win);
void RunAIChatCommand(MainWindow* win, int cmdId);
void RestoreAIChatInputFocus(MainWindow* win);
void RefreshAIChatSettings(MainWindow* win);
void AIChatTabClosed(MainWindow* win);
void AIChatHistoryPageSource(MainWindow* win, Str source);
#if defined(SOLOKPDF_PDFIUM)
bool CanAddChatQuote(WindowTab* tab);
void AddChatQuote(WindowTab* tab, int first, int last, Str text);
void AttachChatQuote(WindowTab* tab, int page, RectF area, Str text);
bool AttachChatPdfForTest(MainWindow* win, Str path);
#endif
void UpdateAIChatScrollbar(MainWindow* win);
void CollectAIChatTabStops(MainWindow* win, Vec<TabStop>& out);
VirtCtrl* AIChatVirtFocus(MainWindow* win);
void FocusAIChatVirt(MainWindow* win, VirtCtrl* w);
bool AIChatTakesTab(MainWindow* win, HWND hwnd);
#endif
void UpdateAIChatTheme(MainWindow* win);
void UpdateAIChatDpi(MainWindow* win, int dpi);
void RelayoutAIChatPanel(MainWindow* win);
enum class ChatDensity {
    Regular,
    Compact
};
int AIChatMinDy(MainWindow* win, int dx, ChatDensity density);

gpui::El* AIChatPanelBuild(MainWindow* win, gpui::Ctx* cx);
void AIChatTick(MainWindow* win, int elapsedMs);
int AIChatPanelDx(MainWindow* win);
TempStr AIChatPanelStateTemp(MainWindow* win);

void AIChatHistoryAddUser(MainWindow* win, Str text);
void AIChatHistoryAppendText(MainWindow* win, Str text);
void AIChatHistoryAddTool(MainWindow* win, Str text, Str details = {});
void AIChatHistoryFlushBlock(MainWindow* win);
