/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

namespace gpui {
struct Ctx;
struct El;
} // namespace gpui

struct MainWindow;
struct PlatformFont;
struct WindowTab;
struct WebViewResourceResult;

#if OS_WIN && !defined(SUMATRA_NG)
bool ChatStartupTracing();
void ChatStartupMark(Str stage);

struct ChatStartupSpan : NonCopyable {
    explicit ChatStartupSpan(Str stage);
    ~ChatStartupSpan();
    void Finish();

  private:
    Str stage;
    i64 start = 0;
};
#endif

struct AIChatSessionInfo {
    Str sessionId;
    Str display;
    Str project;
    i64 timestamp;
    bool folderHistory = false;

    void Free();
};

#if !defined(SUMATRA_NG)
void RecordCodexSession(Str id, Str document, Str question);
void RecordClaudeSession(Str id, Str document, Str title);
TempStr CodexSavedTitleTemp(Str id);
TempStr ClaudeSavedTitleTemp(Str id);
bool RenameCodexSession(Str id, Str name);
#endif

class AIChatJsonlReader : NonCopyable {
    Str data;
    Str rest;

  public:
    explicit AIChatJsonlReader(Str path);
    ~AIChatJsonlReader();
    bool Next(Str& line);
    bool IsEmpty() const { return len(data) == 0; }
};

struct AIChatLogger {
    Mutex* mutex;
    Str logFileName;
    Str logTag;
};

struct AIChatNotInstalledDialogArgs {
    Str windowTitle;
    Str mainInstruction;
    Str docUri;
};

struct AIChatProcessLaunchResult {
    bool ok = false;
    void* hProcess = nullptr;
    void* hReadPipe = nullptr;
    u32 processId = 0;
#if !defined(SUMATRA_NG)
    void* hJob = nullptr;
    void* hWritePipe = nullptr;
#endif
};

enum class AIChatPromptMode {
    Argument,
    Stdin,
};

#if !defined(SUMATRA_NG)
enum class AIChatJobState {
    Running,
    Exited,
    Unknown
};
struct AIChatProvider;
bool AIChatLaunchTurnProcess(Str cmdLine, Str cwd, AIChatPromptMode mode, AIChatProcessLaunchResult* out,
                             AIChatProvider* p = nullptr);
bool AIChatLaunchProcessWithStdoutPipe(Str cmdLine, Str cwd, AIChatProcessLaunchResult* out, AIChatProvider* p);
TempStr AIChatPathWithoutTemp(Str path, Str exe, StrVec* dropped);
int AIChatReadTurnPipe(HANDLE pipe, HANDLE process, char* buf, int size);
bool AIChatCaptureTitle(Str cmdLine, Str cwd, str::Builder& out);
bool AIChatStopJob(void* job);
void AIChatReleaseJob(void* job);
void AIChatEndReleasedJobs();
AIChatJobState AIChatGetJobState(void* job);
bool AIChatUsesPageContext(int provider);
TempStr AIChatDocKeyTemp(Str document);
TempStr AIChatPageWorkDirTemp(Str document);
TempStr AIChatSessionFileTemp(Str store, Str id, Str suffix);
bool AIChatSaveSessionFile(Str dst, Str data);
TempStr AIChatPageSourceTemp(Str document, int pageNo);
TempStr AIChatPageEntryTemp(Str source, Str pageText, int imageNumber);
TempStr AIChatPdfPromptTemp(Str question, Str document, int pageNo, Str readablePath, Str pages);
TempStr AIChatQuestionTemp(Str text, Str* sources);
void AppendClaudeChatImage(str::Builder& blocks, Str png);
void BuildClaudeChatPrompt(str::Builder& out, Str prompt, Str blocks);
TempStr ClaudeInterruptTemp();
#endif
TempStr AIChatDocPathTemp(Str path);

// updates flowing from a provider (reader thread or history parsing)
// to the chat UI
enum class AIChatUpdateType {
    Text,
    Tool,
    Error,
    Flush,
    SessionId,
#if !defined(SUMATRA_NG)
    PageSource,
    TokenUsage,
    Approval,
#endif
    Finished,
};

// context for parsing a provider's stdout stream on the reader thread
struct AIChatStreamCtx {
    HWND hwndFrame = nullptr;
    MainWindow* win = nullptr;
    int providerId = 0;
    Str sessionId;  // owned; the session the output belongs to
    int turnId = 0; // AIChatTabState::turnId of the turn this streams
    // a one-shot request collects its output here instead of the chat panel
    struct AIChatCaptureSink* capture = nullptr;
    bool finished = false;
};

void AIChatPostUpdate(AIChatStreamCtx* ctx, AIChatUpdateType type, Str text, Str details = {});
void AIChatStreamSetSessionId(AIChatStreamCtx* ctx, Str sessionId);
#if !defined(SUMATRA_NG)
i64 AIChatTokenCount(Str value);
void AIChatPostUsage(AIChatStreamCtx* ctx, i64 tokens, i64 limit = 0);
#endif

enum class AIChatApproval {
    Settings,
    Auto,
    Bypass,
};
AIChatApproval GetClaudeChatPermission();
void SetClaudeChatPermission(AIChatApproval);

struct AIChatPermissions {
    AIChatApproval approval = AIChatApproval::Settings;
    Str sandbox;
    Str approvalPolicy; // Codex's approval_policy
    Str windowsSandbox; // Codex's windows.sandbox; empty follows config.toml
};

// everything needed to build a provider's command line
struct AIChatCmdArgs {
    Str exePath;
    Str model;
    Str effort;
    Str sessionId;
    Str filePath; // document the user is reading
    Str dir;      // cwd for the process
    // Raw user input (not pre-escaped). Providers must pass it through
    // QuoteCmdLineArgTemp when embedding it in a CreateProcessW command line.
    Str escapedInput;
#if !defined(SUMATRA_NG)
    const StrVec* imagePaths = nullptr;
    bool pageContextOnly = false;
#endif
    AIChatPromptMode promptMode = AIChatPromptMode::Argument;
    int option = 0; // effort / sandbox index
    AIChatPermissions permissions;
    bool skipSandbox = false;
    bool isNewSession = false;
};

#if !defined(SUMATRA_NG)
Str CodexSandboxName(int option);

enum class CodexApproval {
    Never,
    OnRequest,
};
CodexApproval GetCodexApproval();
void SetCodexApproval(CodexApproval);
Str CodexApprovalPolicy(CodexApproval);
TempStr CodexConfigArgsTemp(const AIChatPermissions&);
TempStr CodexAccessReportTemp(Str exePath, const AIChatPermissions&, Str pdfPath);
// exec runs without a client to ask, so it never asks
constexpr Str kCodexExecApprovalPolicy = StrL("never");

// signaled by the chat panel when the user answers an approval request
struct CodexAnswerEvents {
    HANDLE allow = nullptr;
    HANDLE deny = nullptr;
};

enum class CodexChatResult {
    Unavailable,
    Finished,
};
TempStr CodexChatCommandTemp(const AIChatCmdArgs& args);
CodexChatResult RunCodexChat(const AIChatProcessLaunchResult& process, HANDLE interrupt, CodexAnswerEvents answers,
                             const AIChatCmdArgs& args, Str prompt, AIChatStreamCtx& stream, Func0 publishPages);
#endif

// a chat CLI backend (Claude Code, Grok Build, OpenAI Codex); the panel UI
// in AIChatPanel.cpp is shared, providers supply everything backend-specific
struct AIChatProvider {
    AIChatBackend backend = AIChatBackend::None;
    AIChatLogger* logger = nullptr;
    Str name;    // "Claude Code", used in user-visible messages
    Str exeName; // "claude", used in error messages
    Str virtualHost;
    Str docUri;                       // documentation anchor for the not-installed dialog
    Str defaultModel;                 // fallback when the saved model isn't in the list
    SeqStrings optionItems = nullptr; // items of the effort / sandbox combo
    int optionCount = 0;
    int optionDefault = 1;
    Str checkboxLabel; // "Skip Permissions" / "Always Approve" / "Skip Sandbox"
    // session id is generated before launching the process (Claude);
    // otherwise the provider reports it mid-stream via AIChatStreamSetSessionId
    bool generatesSessionId = false;
    // the provider signals completion before the process exits, so the
    // process is terminated on Finished instead of waited for
    bool terminateOnFinish = false;
#if !defined(SUMATRA_NG)
    // the CLI's PATH loses the folders holding this tool
    Str hiddenTool;
#endif

    virtual ~AIChatProvider() = default;

    virtual TempStr TitleTemp() = 0;                   // translated "Claude chat"
    virtual TempStr NotInstalledInstructionTemp() = 0; // translated dialog text
    virtual TempStr FindExecutableTemp() = 0;
    // built-in models plus extras from settings
    virtual void BuildModelsList(StrVec& models) = 0;
    virtual void BuildEffortList(Str, StrVec& efforts) { efforts.Reset(); }
    // settings accessors (resolved on each call: gSettings can be reloaded)
    virtual Str GetModel() = 0;
    virtual void SetModel(Str) = 0;
    virtual Str GetEffort() { return {}; }
    virtual void SetEffort(Str) {}
    virtual int GetOption() = 0;
    virtual void SetOption(int) = 0;
    virtual bool GetFlag() = 0;
    virtual void SetFlag(bool) = 0;
    virtual Str GetBgColor() = 0;
    virtual void CollectSessions(Str dir, Vec<AIChatSessionInfo>& sessions) = 0;
#if !defined(SUMATRA_NG)
    virtual void CollectDocSessions(Str, Vec<AIChatSessionInfo>&) {}
    virtual bool LoadPageSessionHistory(MainWindow*, Str, Str) { return false; }
    virtual TempStr MakeTitleTemp(Str, Str, Str) { return {}; }
#endif
    // replay a session from disk into the chat via AIChatHistory* helpers
    virtual void LoadSessionHistory(MainWindow* win, Str sessionId, Str dir) = 0;
    virtual TempStr BuildCmdLineTemp(const AIChatCmdArgs& args) = 0;
    // parse one line of the process' stdout (reader thread); emit updates
    // via AIChatPostUpdate / AIChatStreamSetSessionId
    virtual void ParseStreamLine(Str line, AIChatStreamCtx* ctx) = 0;

    virtual bool IsInstalled() { return len(FindExecutableTemp()) > 0; }
};

bool IsAIChatAllowed();
bool IsAIChatAvailable();
bool IsBackendInstalled(AIChatBackend backend);
bool IsAIChatSupportedForFile(Str filePath, Kind engineKind = nullptr);
bool IsAIChatSupportedForTab(WindowTab* tab);

TempStr AIChatJsEscapeTemp(Str s);
TempStr AIChatJsonStrTemp(Str json, Str key);
TempStr AIChatJsonTopStrTemp(Str json, Str key);
bool AIChatJsonTopIsTrue(Str json, Str key);
inline Str AIChatFindHistoryPrompt(Str data, Str sessionId, Str key) {
    Str line;
    while (str::NextLine(data, line, data)) {
        TempStr sid = AIChatJsonStrTemp(line, StrL("session_id"));
        if (!str::Eq(sid, sessionId)) {
            continue;
        }
        TempStr prompt = AIChatJsonStrTemp(line, key);
        if (len(prompt) > 0) {
            return str::Dup(prompt);
        }
    }
    return {};
}
TempStr AIChatEncodeSessionDirTemp(Str dir);
TempStr AIChatExtractUserTextTemp(Str line);
Str AIChatSessionDescription(Str sessionPath);
void AIChatLoadSessionHistory(MainWindow* win, Str sessionPath);

MainWindow* AIChatFindMainWindowByFrame(HWND hwndFrame);
TempStr AIChatHomeDirTemp();

void AIChatFreeSessions(Vec<AIChatSessionInfo>& sessions);
void AIChatCollectJsonlSessions(Str sessionDir, Str project, Vec<AIChatSessionInfo>& sessions);
void AIChatCollectProjectSessions(Str dir, const Str* roots, int rootCount, Vec<AIChatSessionInfo>& sessions);
TempStr AIChatFindProjectSessionTemp(Str dir, Str sessionId, const Str* roots, int rootCount);
void AIChatSortSessionsByTimestampDesc(Vec<AIChatSessionInfo>& sessions);
i64 AIChatFileTimeToMs(const FILETIME& ft);

void AIChatLog(AIChatLogger* logger, Str direction, Str text);
#if defined(SOLOKPDF_PDFIUM) && !defined(SUMATRA_NG)
Str AIChatLogPathTemp();
bool AIChatDetailsEnabled();
void AIChatEnableDetails(bool enabled);
bool AIChatDeleteLogs();
void AIChatExpireLog();
#endif

// in-memory record of the most recent chat traffic, for debugging failures
void AIChatDebugReset();
TempStr AIChatDebugGetTemp();

// Run one chat turn synchronously (headless) with the given backend, file and
// message, using the same provider code the panel does; returns "OK\n<text>" or
// "FAIL: <reason>\n--- debug log ---\n<log>". For -dbg-control tests.
TempStr AIChatTestResultTemp(int backend, Str filePath, Str message, int* exitCode);

// Inject a canned (user, assistant) turn into the chat webview (opening the grok
// panel if needed) to debug webview rendering without a live provider call.
TempStr AIChatTestReplayResultTemp(Str userMsg, Str response, int* exitCode);

void AIChatShowNotInstalledDialog(const AIChatNotInstalledDialogArgs& args);
void AIChatShowNotInstalledDialog(MainWindow* win, const AIChatNotInstalledDialogArgs& args);
bool IsAIChatNotInstalledDialogVisible();
void CloseAIChatNotInstalledDialog();
gpui::El* AIChatNotInstalledDialogBuild(MainWindow* win, gpui::Ctx* cx);

TempStr AIChatFindExecutableTemp(const StrVec& fullPathCandidates, Str searchExeName, Str searchNameNoExt = {});

void AIChatAppendModelUnique(StrVec& models, Str model);
inline void AIChatAppendModels(StrVec& models, Str values) {
    StrVec parts;
    Split(&parts, values, StrL(","), true);
    for (Str model : parts) {
        AIChatAppendModelUnique(models, model);
    }
}
int AIChatFindModelInList(const StrVec& models, Str model);
Str AIChatResolveModel(const StrVec& models, Str model, Str defaultModel);
TempStr AIChatModelDisplayNameTemp(Str model, Str defaultDisplay);

Str AIChatHtml();
Color AIChatBgColor(Str bgColor);
TempStr AIChatThemeCssTemp(Str bgColor);
TempStr AIChatThemeJsTemp(Str bgColor);
Str AIChatStyleSnapshot();

void AIChatCloseProcess(void** processHandle, bool terminateIfRunning);
bool AIChatLaunchProcessWithStdoutPipe(Str cmdLine, Str cwd, AIChatProcessLaunchResult* out);
bool AIChatRunCapture(Str cmdLine, int timeoutMs, str::Builder& out);
int AIChatReadPipeChunk(void* hReadPipe, char* buf, int size);
void AIChatCloseReadPipe(void* hReadPipe);
// reads the whole pipe into `out` and closes it
void AIChatReadPipeToEnd(void* hReadPipe, str::Builder& out);
// waits up to timeoutMs for the process to exit; true if it did
bool AIChatWaitForProcess(void* hProcess, int timeoutMs);
void AIChatTerminateProcess(void* hProcess);

TempStr AIChatGenerateSessionIdTemp();
TempStr AIChatFormatSessionIdTemp(const u8* bytes);

AIChatBackend AIChatGetTabPanelOpen(WindowTab* tab);
void AIChatSetTabPanelOpen(WindowTab* tab, AIChatBackend backend);
void AIChatSyncPanelsToCurrentTab(MainWindow* win);
void AIChatApplySavedSidebarDx(MainWindow* win);
void AIChatUpdateSidebarDx(MainWindow* win, int dx, bool persist);
void AIChatUpdatePanelDy(MainWindow* win, int dy, bool persist);
void AIChatWaitForTabProcessesToFinish(MainWindow* win, bool (*tabHasRunningProcess)(WindowTab*));
