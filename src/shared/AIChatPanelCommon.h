/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

// --- shared by AIChatPanelCommon.cpp and each app's AIChatPanel.cpp ---

bool AIChatPathIs(Str path, Str name);
Str AIChatAssetData(Str path, Str* mime = nullptr);
AIChatProvider* CurrentProvider(MainWindow* win);
AIChatApproval GetAIChatApproval(AIChatProvider*);
AIChatPermissions ResolveAIChatPermissions(AIChatProvider*, int option);
#if defined(SUMATRA_NG)
AIChatTabState* GetTabState(WindowTab* tab, int providerId);
#else
AIChatTabState* CurrentChat(MainWindow* win);
AIChatTabState* FindChatTurn(int provider, int turnId);
MainWindow* ChatTurnWindow(AIChatTabState*, HWND origin);
void SyncChatViews(AIChatTabState*, MainWindow*, int from);
void RecordChatEvent(AIChatTabState*, Str type, Str text = {}, Str details = {});
#endif
Str kAIChatPendingSessionId();
Str BgColorForProvider(AIChatProvider* p);
void WebViewAppendText(MainWindow* win, Str text);
constexpr Str kChatUserWithPdfs = StrL("userWithPdfs");
TempStr AIChatUserJsTemp(Str text, Str attachments);
void WebViewAddUser(MainWindow* win, Str text, Str attachments = {});
void WebViewAddTool(MainWindow* win, Str text);
void WebViewAddError(MainWindow* win, Str text);
void WebViewFlushBlock(MainWindow* win);
void WebViewClearChat(MainWindow* win, Str nextScript = {});
#if !defined(SUMATRA_NG)
void UpdateChatProgress(MainWindow* win);
#endif
void WebViewShowUnsupportedFileType(MainWindow* win);
void SetAIChatWorking(MainWindow* win, bool /*working*/);
#if defined(SUMATRA_NG)
WindowTab* FindAIChatUpdateTab(MainWindow* win, int pid, int turnId);
#endif
int AIChatNewTurnId();

// implemented by each app
void WebViewEval(MainWindow* win, Str js, bool record = true);
void UpdateAIChatPanelForCurrentTab(MainWindow* win);
bool RunAIChatSync(AIChatBackend backend, Str filePath, Str message, Str& outText, Str& outErr);

// post an update to be applied on the UI thread (implemented in AIChatPanel.cpp)
// When set (only during a headless RunAIChatSync), provider updates are
// collected here instead of being posted to a webview: there's no window, and
// the message loop isn't pumping while the test blocks on the pipe.
struct AIChatCaptureSink {
    str::Builder text;
    str::Builder err;
    bool finished = false;
};

void AutoSelectRecentSession(MainWindow* win);
void StopAIChat(MainWindow* win);
#if !defined(SUMATRA_NG)
enum class AIChatStopResult {
    Stopped,
    Unconfirmed
};
void CompleteAIChatStop(MainWindow*, AIChatTabState*, AIChatStopResult);
void SetAIChatSessionId(AIChatTabState*, Str id);
void ShowChatApproval(MainWindow*, AIChatTabState*, Str title, Str details, bool isActiveTab);
#endif

// implemented by each app
MainWindow* AIChatUpdateWindow(HWND hwndFrame, MainWindow* win);
bool AIChatPanelShown(MainWindow* win);
void AIChatUpdateApplied(MainWindow* win);
void OnAIChatFinished(MainWindow* win, AIChatProvider* p, AIChatTabState* st, bool isActiveTab);

// --- Splitter ---
constexpr int kAIChatMinDx = 150;
