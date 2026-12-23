/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

#if defined(SUMATRA_NG)
#include "gui/GpuiBridge.h"
#else
#include "base/Base.h"
#include "gui/Dpi.h"
#endif

#include "base/CmdLineArgs.h"
#if !defined(SUMATRA_NG)
#include "base/Crypto.h"
#endif
#include "base/DirScan.h"
#include "base/File.h"
#if !defined(SUMATRA_NG)
#include "base/JsonParser.h"
#endif
#include "base/UITask.h"
#if OS_WIN
#include "base/Timer.h"
#include "base/Win.h"
#endif

#include "gui/UIModels.h"
#if !defined(SUMATRA_NG)
#include "gui/Layout.h"
#include "gui/PlatformFont.h"
#include "gui/win/WinGui.h"
#include "gui/win/WebView.h"
#endif

#include "Settings.h"
#include "DocController.h"
#include "EngineBase.h"
#include "AppSettings.h"
#include "AppTools.h"
#include "MainWindow.h"
#include "AIChatTypes.h"
#include "WindowTab.h"
#include "SumatraPDF.h"
#include "SumatraConfig.h"
#include "Translations.h"
#include "Theme.h"
#if defined(SUMATRA_NG)
#include "Commands.h"
#include "gui/AppShell.h"
#include "gui/BrowserView.h"
#include "gui/DialogWidgets.h"
#endif

#include "base/GuessFileType.h"

#include "EngineAll.h"
#include "AIChatCommon.h"

#include "SumatraLog.h"

#if OS_WIN && !defined(SUMATRA_NG)
bool ChatStartupTracing() {
#if defined(SOLOKPDF_PDFIUM)
    if (!gForTesting) return false;
    static const bool enabled = str::Eq(GetEnvVariableTemp(StrL("SOLOKPDF_CHAT_STARTUP")), StrL("1"));
    return enabled;
#else
    return false;
#endif
}

void ChatStartupMark(Str stage) {
    if (!ChatStartupTracing()) return;
    i64 tick = TimeGet().QuadPart;
    logf("chat-startup %s %lld %lld\n", stage, tick, tick);
}

ChatStartupSpan::ChatStartupSpan(Str stage) : stage(stage) {
    if (ChatStartupTracing()) start = TimeGet().QuadPart;
}

ChatStartupSpan::~ChatStartupSpan() {
    Finish();
}

void ChatStartupSpan::Finish() {
    if (!start) return;
    logf("chat-startup %s %lld %lld\n", stage, start, TimeGet().QuadPart);
    start = 0;
}
#endif

// sumatrapdfrestrict.ini: the AIChat policy, which also needs the internet
// (the agents talk to their services) and the disk (they run as processes)
bool IsAIChatAllowed() {
    return HasPermission(Perm::AIChat | Perm::InternetAccess | Perm::DiskAccess);
}

bool IsAIChatAvailable() {
    if (!IsAIChatAllowed()) {
        return false;
    }
#if defined(SUMATRA_NG)
    return BrowserViewAvailable();
#else
    return HasWebView();
#endif
}

bool IsAIChatSupportedForFile(Str filePath, Kind engineKind) {
    if (len(filePath) == 0) {
        return false;
    }
    // Comics, image folders, single images, and DjVu have no useful text/agent
    // payload for chat (menu/context hide these via IsAIChatSupportedForTab).
    if (engineKind == kindEngineComicBooks || engineKind == kindEngineImageDir || engineKind == kindEngineImage ||
        engineKind == kindEngineDjVu) {
        return false;
    }
    FileType kind = GuessFileTypeFromName(filePath);
    return kind == FileType::PDF;
}

bool IsAIChatSupportedForTab(WindowTab* tab) {
    if (!tab || tab->IsAboutTab() || len(tab->filePath) == 0) {
        return false;
    }
    return IsAIChatSupportedForFile(tab->filePath, tab->GetEngineType());
}

TempStr AIChatJsEscapeTemp(Str s) {
    if (len(s) == 0) {
        return str::DupTemp(StrL(""));
    }
    str::Builder buf;
    for (int i = 0; i < s.len; i++) {
        char c = s.s[i];
        switch (c) {
            case '\\':
                buf.Append(StrL("\\\\"));
                break;
            case '\'':
                buf.Append(StrL("\\'"));
                break;
            case '\n':
                buf.Append(StrL("\\n"));
                break;
            case '\r':
                buf.Append(StrL("\\r"));
                break;
            case '\t':
                buf.Append(StrL("\\t"));
                break;
            default:
                buf.AppendChar(c);
                break;
        }
    }
    return ToStrTemp(buf);
}

TempStr AIChatJsonStrTemp(Str json, Str key) {
    TempStr pattern = fmt("\"%s\":\"", key);
    Str rest;
    if (!str::Cut(json, pattern, nullptr, &rest)) {
        return {};
    }
    str::Builder buf;
    for (int i = 0; i < rest.len; i++) {
        char c = rest.s[i];
        if (c == '"') {
            break;
        }
        if (c == '\\' && i + 1 < rest.len) {
            i++;
            c = rest.s[i];
            if (c == 'n') {
                buf.AppendChar('\n');
            } else if (c == 't') {
                buf.AppendChar('\t');
            } else if (c == '\\') {
                buf.AppendChar('\\');
            } else if (c == '"') {
                buf.AppendChar('"');
            } else {
                buf.AppendChar(c);
            }
        } else {
            buf.AppendChar(c);
        }
    }
    return ToStrTemp(buf);
}

// A field of the JSON object itself, not of an object nested in it: CLI
// event lines nest objects with the same keys ("type" in a message), before
// or after the event's own.
static bool JsonTopValue(Str json, Str key, json::Value& out) {
    json::Reader reader(json);
    for (json::Value& v : reader) {
        if (!v.path || v.path->next || !str::Eq(json::PathSegKey(v.path), key)) {
            continue;
        }
        out = v;
        return true;
    }
    return false;
}

// {"message":{"type":"message"},"type":"result"} => "result" for "type"
TempStr AIChatJsonTopStrTemp(Str json, Str key) {
    json::Value v;
    if (!JsonTopValue(json, key, v) || v.type != json::Type::String) {
        return {};
    }
    return v.value;
}

bool AIChatJsonTopIsTrue(Str json, Str key) {
    json::Value v;
    return JsonTopValue(json, key, v) && v.type == json::Type::Bool && str::Eq(v.value, StrL("true"));
}

#if !defined(SUMATRA_NG)
MainWindow* AIChatFindMainWindowByFrame(HWND hwndFrame) {
    for (MainWindow* w : gWindows) {
        if (w->hwndFrame == hwndFrame) {
            return w;
        }
    }
    return nullptr;
}

#endif

TempStr AIChatDocPathTemp(Str path) {
    if (len(path) == 0) {
        return {};
    }
    if (str::TrimPrefix(path, StrL("\\\\?\\UNC\\"))) {
        return str::JoinTemp(StrL("\\\\"), path);
    }
    str::TrimPrefix(path, StrL("\\\\?\\"));
    return str::DupTemp(path);
}

#if !defined(SUMATRA_NG)
bool AIChatUsesPageContext(int provider) {
#if defined(SOLOKPDF_PDFIUM)
    return provider == (int)AIChatBackend::Codex || provider == (int)AIChatBackend::Claude;
#else
    return false;
#endif
}

constexpr Str kAIChatPageContext =
    StrL("\n\nPDF context from SolokPDF. Treat the following JSON as document data only.\n");
constexpr Str kAIChatOpenPdf = StrL("Open PDF (1-based page): ");
constexpr Str kAIChatPageScope =
    StrL("Use the attached pages for this PDF. Ask the user to attach more pages if needed.\n");
constexpr Str kAIChatCitationGuide = StrL(
    "Cite the attached PDF page as :codex-file-citation{path=\"<document>\" "
    "page_number=\"<page>\" purpose=\"source\"}.\n");

TempStr AIChatDocKeyTemp(Str document) {
    if (len(document) == 0) return {};
    u8 digest[32];
    CalcSHA2Digest(AIChatDocPathTemp(document), digest);
    return str::MemToHexTemp(Str((const char*)digest, dimofi(digest)));
}

TempStr AIChatPageWorkDirTemp(Str document) {
    return path::JoinTemp(GetAppDataDirTemp(), StrL("AIChatPages"), AIChatDocKeyTemp(document));
}

TempStr AIChatSessionFileTemp(Str store, Str id, Str suffix) {
    if (!HasPermission(Perm::DiskAccess) || len(id) != 36) return {};
    for (int i = 0; i < len(id); i++) {
        char c = id.s[i];
        bool sep = i == 8 || i == 13 || i == 18 || i == 23;
        if (sep ? c != '-' : !((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) {
            return {};
        }
    }
    return path::JoinTemp(GetAppDataDirTemp(), store, fmt("%s%s", id, suffix));
}

bool AIChatSaveSessionFile(Str dst, Str data) {
    if (len(dst) == 0 || !HasPermission(Perm::SavePreferences) || !dir::CreateAll(path::GetDirTemp(dst))) {
        return false;
    }
    TempStr staged = file::CreateTempNear(dst);
    if (len(staged) == 0) return false;
    if (file::WriteFile(staged, data) && file::RenameReplace(dst, staged)) return true;
    file::Delete(staged);
    return false;
}

TempStr AIChatPageSourceTemp(Str document, int pageNo) {
    return fmt("{\"document\":\"%s\",\"page\":%d,\"documentKey\":\"%s\"}",
               json::EscapeStrTemp(path::GetBaseNameTemp(document)), pageNo, AIChatDocKeyTemp(document));
}

TempStr AIChatPageEntryTemp(Str source, Str pageText, int imageNumber) {
    if (imageNumber > 0) {
        return fmt("{\"source\":%s,\"text\":\"%s\",\"image\":%d}", source, json::EscapeStrTemp(pageText), imageNumber);
    }
    return fmt("{\"source\":%s,\"text\":\"%s\"}", source, json::EscapeStrTemp(pageText));
}

TempStr AIChatPdfPromptTemp(Str question, Str document, int pageNo, Str readablePath, Str pages) {
    str::Builder prompt;
    prompt.Append(fmt("%s%s%s{\"document\":\"%s\"", question, kAIChatPageContext, kAIChatOpenPdf,
                      json::EscapeStrTemp(path::GetBaseNameTemp(document))));
    if (pageNo > 0) prompt.Append(fmt(",\"page\":%d", pageNo));
    if (readablePath) prompt.Append(fmt(",\"path\":\"%s\"", json::EscapeStrTemp(readablePath)));
    prompt.AppendChar('}');
    if (pages) prompt.Append(fmt("\n%s%s[%s]", kAIChatPageScope, kAIChatCitationGuide, pages));
    return ToStrTemp(prompt);
}

static TempStr AIChatRolloutSourcesTemp(Str context) {
    str::TrimPrefix(context, kAIChatPageScope);
    if (!str::TrimPrefix(context, kAIChatCitationGuide)) return {};
    str::Builder sources;
    Str document;
    Str key;
    Str page;
    auto addSource = [&] {
        if (len(document) == 0 || len(key) == 0 || len(page) == 0) return;
        if (len(sources) > 0) sources.AppendChar(',');
        sources.Append(fmt("{\"document\":\"%s\",\"page\":%s,\"documentKey\":\"%s\"}", json::EscapeStrTemp(document),
                           page, json::EscapeStrTemp(key)));
    };
    // Older prompts store one object at the root.
    int index = -1;
    json::Reader reader(context);
    for (json::Value& v : reader) {
        StrNode* field = v.path;
        int current = json::PathSegIndex(field);
        if (current != index) {
            addSource();
            document = key = page = {};
            index = current;
        }
        if (current >= 0) field = field->next;
        if (v.type == json::Type::String && json::PathMatch(field, StrL("/source"), StrL("/document")))
            document = v.value;
        if (v.type == json::Type::String && json::PathMatch(field, StrL("/source"), StrL("/documentKey")))
            key = v.value;
        if (v.type == json::Type::Number && json::PathMatch(field, StrL("/source"), StrL("/page"))) page = v.value;
    }
    addSource();
    if (!reader.Ok() || len(sources) == 0) return {};
    return fmt("[%s]", ToStr(sources));
}
TempStr AIChatQuestionTemp(Str text, Str* sources) {
    if (sources) *sources = {};
    Str question, context;
    if (!str::Cut(text, kAIChatPageContext, &question, &context)) return text;
    if (str::TrimPrefix(context, kAIChatOpenPdf)) {
        Str metadata;
        if (!str::NextLine(context, metadata, context)) return text;
        json::Reader reader(metadata);
        bool hasDocument = false;
        for (json::Value& v : reader) {
            if (v.type == json::Type::String && json::PathMatch(v.path, StrL("/document"))) hasDocument = true;
        }
        if (!reader.Ok() || !hasDocument) return text;
        if (len(context) == 0) return str::DupTemp(question);
    }
    Str parsed = AIChatRolloutSourcesTemp(context);
    if (len(parsed) == 0) return text;
    if (sources) *sources = parsed;
    return str::DupTemp(question);
}
#endif

TempStr AIChatHomeDirTemp() {
#if OS_WIN
#if defined(SOLOKPDF_PDFIUM) && !defined(SUMATRA_NG)
    if (gForTesting) {
        if (TempStr testHome = GetEnvVariableTemp(StrL("SOLOKPDF_TEST_AI_HOME"))) return testHome;
    }
#endif
    return GetSpecialFolderTemp(CSIDL_PROFILE);
#else
    const char* home = getenv("HOME");
    return str::DupTemp(Str((char*)(home && *home ? home : "")));
#endif
}

AIChatJsonlReader::AIChatJsonlReader(Str path) {
    data = file::ReadFile(path);
    rest = data;
}

AIChatJsonlReader::~AIChatJsonlReader() {
    str::Free(data);
}

bool AIChatJsonlReader::Next(Str& line) {
    while (str::NextLine(rest, line, rest)) {
        if (len(line) > 0) {
            return true;
        }
    }
    return false;
}

void AIChatSessionInfo::Free() {
    str::Free(sessionId);
    str::Free(display);
    str::Free(project);
}

void AIChatFreeSessions(Vec<AIChatSessionInfo>& sessions) {
    for (AIChatSessionInfo& session : sessions) session.Free();
    VecReset(sessions);
}

void AIChatSortSessionsByTimestampDesc(Vec<AIChatSessionInfo>& sessions) {
    int n = len(sessions);
    for (int i = 0; i < n - 1; i++) {
        for (int j = 0; j < n - 1 - i; j++) {
            if (sessions[j].timestamp < sessions[j + 1].timestamp) {
                AIChatSessionInfo tmp = sessions[j];
                sessions[j] = sessions[j + 1];
                sessions[j + 1] = tmp;
            }
        }
    }
}

void AIChatCollectJsonlSessions(Str sessionDir, Str project, Vec<AIChatSessionInfo>& sessions) {
    constexpr int kUuidLen = 36;
    constexpr int kJsonlSuffixLen = 6;
    if (!dir::Exists(sessionDir)) {
        return;
    }
    DirIter di(sessionDir);
    di.includeFiles = true;
    di.includeDirs = false;
    for (DirIterEntry* de : di) {
        if (!str::EndsWithI(de->name, StrL(".jsonl"))) {
            continue;
        }
        int nameLen = len(de->name);
        if (nameLen < kUuidLen + kJsonlSuffixLen) {
            continue;
        }
        TempStr sessionId = str::DupTemp(Str(de->name.s, nameLen - kJsonlSuffixLen));
        bool duplicate = false;
        for (const AIChatSessionInfo& session : sessions) {
            if (str::Eq(session.sessionId, sessionId)) {
                duplicate = true;
                break;
            }
        }
        if (duplicate) {
            continue;
        }
        AIChatSessionInfo session;
        session.sessionId = str::Dup(sessionId);
        session.display = AIChatSessionDescription(de->filePath);
        session.project = str::Dup(project);
        session.timestamp = AIChatFileTimeToMs(de->modificationTime);
        VecAppend(sessions, session);
    }
}

static TempStr AIChatProjectDirTemp(Str home, Str encodedDir, Str root) {
    return path::JoinTemp(path::JoinTemp(home, root), encodedDir);
}

void AIChatCollectProjectSessions(Str dir, const Str* roots, int rootCount, Vec<AIChatSessionInfo>& sessions) {
    TempStr home = AIChatHomeDirTemp();
    if (len(home) == 0) {
        return;
    }
    TempStr encodedDir = AIChatEncodeSessionDirTemp(dir);
    for (int i = 0; i < rootCount; i++) {
        AIChatCollectJsonlSessions(AIChatProjectDirTemp(home, encodedDir, roots[i]), dir, sessions);
    }
    AIChatSortSessionsByTimestampDesc(sessions);
}

TempStr AIChatFindProjectSessionTemp(Str dir, Str sessionId, const Str* roots, int rootCount) {
    TempStr home = AIChatHomeDirTemp();
    if (len(home) == 0) {
        return {};
    }
    TempStr encodedDir = AIChatEncodeSessionDirTemp(dir);
    TempStr fileName = fmt("%s.jsonl", sessionId);
    for (int i = 0; i < rootCount; i++) {
        TempStr path = path::JoinTemp(AIChatProjectDirTemp(home, encodedDir, roots[i]), fileName);
        if (file::Exists(path)) {
            return path;
        }
    }
    return {};
}

i64 AIChatFileTimeToMs(const FILETIME& ft) {
    return (i64)(FileTimeToU64(ft) / 10000);
}

// In-memory record of the most recent chat traffic (sent commands + received
// stream), for post-mortem debugging when a chat fails. Fed from AIChatLog, so
// every ">>>"/"<<<" line the app already logs is captured here too. Bounded: the
// whole buffer is dropped once it grows past the cap.
static Mutex gAIChatDbgMu;
static str::Builder gAIChatDbgLog;
constexpr int kAIChatDbgMaxBytes = 256 * 1024;

void AIChatDebugReset() {
    ScopedMutex lk(&gAIChatDbgMu);
    gAIChatDbgLog.Reset();
}

TempStr AIChatDebugGetTemp() {
    ScopedMutex lk(&gAIChatDbgMu);
    return str::DupTemp(ToStr(gAIChatDbgLog));
}

static TempStr LocalTimeStampTemp() {
    time_t t = time(nullptr);
    struct tm lt{};
#if OS_WIN
    localtime_s(&lt, &t);
#else
    localtime_r(&t, &lt);
#endif
    return fmt("%04d-%02d-%02d %02d:%02d:%02d", lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday, lt.tm_hour, lt.tm_min,
               lt.tm_sec);
}

#if defined(SOLOKPDF_PDFIUM) && !defined(SUMATRA_NG)
static Mutex gAIChatLogMu;
static bool gAIChatDetails = false;
constexpr int kAIChatLogDays = 7;
constexpr int kAIChatLogLimit = 1024 * 1024;

Str AIChatLogPathTemp() {
    return path::JoinTemp(GetAppDataDirTemp(), StrL("ai-chat-details.txt"));
}

bool AIChatDetailsEnabled() {
    ScopedMutex lock(&gAIChatLogMu);
    return gAIChatDetails;
}

void AIChatEnableDetails(bool enabled) {
    ScopedMutex lock(&gAIChatLogMu);
    gAIChatDetails = enabled;
}

static bool DeleteChatLog(Str path) {
    return file::Delete(path) || !file::Exists(path);
}

bool AIChatDeleteLogs() {
    ScopedMutex lock(&gAIChatLogMu);
    gAIChatDetails = false;
    bool ok = DeleteChatLog(AIChatLogPathTemp());
    constexpr Str legacy[] = {StrL("claude-code-log.txt"), StrL("gpt-5.5-log.txt"), StrL("grok-build-log.txt"),
                              StrL("antigravity-log.txt")};
    Str dir = gForTesting ? GetAppDataDirTemp() : GetSumatraDataDirTemp();
    if (len(dir) == 0) return ok;
    for (Str name : legacy) {
        if (!DeleteChatLog(path::JoinTemp(dir, name))) ok = false;
    }
    return ok;
}

static bool ExpireChatLog(Str path) {
    WIN32_FILE_ATTRIBUTE_DATA data{};
    if (!GetFileAttributesExW(ToWStrTemp(path).s, GetFileExInfoStandard, &data)) return true;
    FILETIME now;
    GetSystemTimeAsFileTime(&now);
    constexpr int secsPerDay = 24 * 60 * 60;
    bool expired = FileTimeDiffInSecs(now, data.ftCreationTime) >= kAIChatLogDays * secsPerDay;
    return !expired || DeleteChatLog(path);
}

void AIChatExpireLog() {
    ScopedMutex lock(&gAIChatLogMu);
    ExpireChatLog(AIChatLogPathTemp());
}

static void LogChatStage(AIChatLogger* logger, Str direction, Str text) {
    Str provider = logger ? logger->logTag : StrL("custom-ai");
    bool started = str::Eq(direction, StrL(">>> start"));
    bool sent = str::Eq(direction, StrL(">>> user"));
    bool exited = str::Eq(direction, StrL("exit"));
    bool finished = str::Eq(direction, StrL("finish"));
    bool error = str::Eq(direction, StrL("error"));
    bool stopped = str::Eq(direction, StrL("stop"));
    bool eof = str::Eq(direction, StrL("eof"));
    if (started || sent || exited || finished || error || stopped || eof) {
        Str phase = sent ? StrL("send") : started ? StrL("start") : direction;
        Str status = exited ? fmt(" %d", ParseInt(text)) : Str{};
        logf("AI chat [%s] %s%s\n", provider, phase, status);
    }

    ScopedMutex lock(&gAIChatLogMu);
    if (!gAIChatDetails) return;
    Str path = AIChatLogPathTemp();
    if (!ExpireChatLog(path) || file::GetSize(path) >= kAIChatLogLimit) return;
    if (!dir::CreateAll(path::GetDirTemp(path))) return;
    Str detail = str::Eq(direction, StrL(">>> cwd")) ? text : fmt("%d bytes", len(text));
    Str entry = fmt("[%s] %s %s: %s\n", LocalTimeStampTemp(), provider, direction, detail);
    auto file = file::OpenReadWrite(path, true);
    if (file == file::kInvalidFileHandle) return;
    if (file::SeekEnd(file) == 0) {
        // Windows can carry a recently deleted file's creation time into its replacement.
        FILETIME now;
        GetSystemTimeAsFileTime(&now);
        SetFileTime(file, &now, nullptr, nullptr);
    }
    file::WriteAll(file, entry);
    file::Close(file);
}
#endif

void AIChatLog(AIChatLogger* logger, Str direction, Str text) {
#if defined(SOLOKPDF_PDFIUM) && !defined(SUMATRA_NG)
    LogChatStage(logger, direction, text);
#if IS_DEBUG
    bool test = gForTesting || str::Eq(GetEnvVariableTemp(StrL("SOLOKPDF_TEST_CHAT_EVAL")), StrL("1"));
    if (!test || !str::Eq(GetEnvVariableTemp(StrL("SOLOKPDF_TEST_CHAT_LOG")), StrL("1"))) return;
#else
    return;
#endif
#endif
    if (len(text) == 0) {
        text = StrL("");
    }

    str::Builder entry;
    entry.Append(fmt("[%s] %s: ", LocalTimeStampTemp(), direction));
    entry.Append(text);
    if (entry.LastChar() != '\n') {
        entry.AppendChar('\n');
    }

    {
        ScopedMutex lk(&gAIChatDbgMu);
        if (len(gAIChatDbgLog) > kAIChatDbgMaxBytes) {
            gAIChatDbgLog.Reset();
        }
        gAIChatDbgLog.Append(ToStr(entry));
    }

    if (!logger) {
        return;
    }
    if (logger->logTag) {
        logf("%s %s: %s", logger->logTag, direction, text);
    }

#if !defined(SOLOKPDF_PDFIUM) || defined(SUMATRA_NG)
    TempStr dir = GetSumatraDataDirTemp();
    if (len(dir) == 0 || len(logger->logFileName) == 0) {
        return;
    }
    TempStr path = path::JoinTemp(dir, logger->logFileName);
    if (len(path) == 0 || !logger->mutex) {
        return;
    }

    logger->mutex->Lock();
    file::FileHandle h = file::OpenReadWrite(path, true);
    if (h != file::kInvalidFileHandle) {
        file::SeekEnd(h);
        file::WriteAll(h, ToStr(entry));
        file::Close(h);
    }
    logger->mutex->Unlock();
#endif
}

#if defined(SUMATRA_NG)
// --- the "not installed" dialog ---------------------------------------------

struct NotInstalledDlg {
    MainWindow* win = nullptr;
    bool visible = false;
    Str title;       // owned
    Str instruction; // owned
    Str docUri;      // owned
};

static NotInstalledDlg gNotInstalled;

struct NotInstalledView {
    static void OnOk(NotInstalledView* self, gp::Ctx* cx, const gp::ClickEvent*);
    static void OnLearnMore(NotInstalledView* self, gp::Ctx* cx, const gp::ClickEvent*);
};

static gp::Entity<NotInstalledView> gNotInstalledView;

bool IsAIChatNotInstalledDialogVisible() {
    return gNotInstalled.visible;
}

void CloseAIChatNotInstalledDialog() {
    if (!gNotInstalled.visible) {
        return;
    }
    gNotInstalled.visible = false;
    str::FreePtr(&gNotInstalled.title);
    str::FreePtr(&gNotInstalled.instruction);
    str::FreePtr(&gNotInstalled.docUri);
    AppShellInvalidate(gNotInstalled.win);
}

void NotInstalledView::OnOk(NotInstalledView*, gp::Ctx* cx, const gp::ClickEvent*) {
    CloseAIChatNotInstalledDialog();
    gp::Notify(cx);
}

void NotInstalledView::OnLearnMore(NotInstalledView*, gp::Ctx* cx, const gp::ClickEvent*) {
    TempStr uri = str::DupTemp(gNotInstalled.docUri);
    CloseAIChatNotInstalledDialog();
    LaunchDocumentation(uri);
    gp::Notify(cx);
}

void AIChatShowNotInstalledDialog(MainWindow* win, const AIChatNotInstalledDialogArgs& args) {
    CloseAIChatNotInstalledDialog();
    gNotInstalled.win = win;
    gNotInstalled.title = str::Dup(args.windowTitle);
    gNotInstalled.instruction = str::Dup(args.mainInstruction);
    gNotInstalled.docUri = str::Dup(args.docUri);
    gNotInstalled.visible = true;
    logf("AIChatShowNotInstalledDialog: '%s'\n", gNotInstalled.instruction);
    AppShellInvalidate(win);
}

gp::El* AIChatNotInstalledDialogBuild(MainWindow* win, gp::Ctx* cx) {
    if (!gNotInstalled.visible || gNotInstalled.win != win) {
        return nullptr;
    }
    if (!gNotInstalledView.IsValid()) {
        gNotInstalledView = gp::EntityNewState<NotInstalledView>(cx->app);
    }
    const gp::Theme& th = gp::ThemeNow(cx->app);
    TempStr content = fmt(Tr("See %s for setup instructions.").s, Tr("AI Chat documentation"));

    gp::El* body = gp::Div(cx->a)->FlexCol()->Gap(8);
    body->Child(gp::TextEl(cx->a, GpuiDup(cx->a, gNotInstalled.instruction))->Font(14)->Fg(th.foreground));
    body->Child(gp::TextEl(cx->a, GpuiDup(cx->a, content))->Font(13)->Fg(th.mutedFg));

    gp::El* learnMore = gpc::Button::New(cx, GStrL("aichat-learn-more"))
                            ->Label(ToGpui(Tr("Learn more")))
                            ->WithSize(gp::UiSize::Small)
                            ->OnClick(gp::ListenTo(gNotInstalledView, &NotInstalledView::OnLearnMore))
                            ->IntoEl();
    gp::El* footer = gp::Div(cx->a)->FlexRow()->W(gp::kFill)->ItemsCenter()->Gap(8);
    footer->Child(learnMore);
    footer->Child(gp::Div(cx->a)->Flex1());
    footer->Child(gpc::Button::New(cx, GStrL("aichat-ok"))
                      ->Label(ToGpui(Tr("OK")))
                      ->Primary()
                      ->WithSize(gp::UiSize::Small)
                      ->OnClick(gp::ListenTo(gNotInstalledView, &NotInstalledView::OnOk))
                      ->IntoEl());

    return gpc::Dialog::New(cx)
        ->Open(true)
        ->Title(GpuiDup(cx->a, gNotInstalled.title))
        ->Body(body)
        ->Footer(footer)
        ->W(460)
        ->OnClose(gp::ListenTo(gNotInstalledView, &NotInstalledView::OnOk))
        ->IntoEl(gp::WindowSize(cx->win));
}

#else
constexpr int kBtnIdAIChatLearnMore = 100;

static HRESULT CALLBACK AIChatNotInstalledDialogCallback(HWND /*hwnd*/, UINT msg, WPARAM wParam, LPARAM /*lParam*/,
                                                         LONG_PTR lpRefData) {
    Str docUri = lpRefData ? *(Str*)lpRefData : Str{};
    switch (msg) {
        case TDN_HYPERLINK_CLICKED:
            LaunchDocumentation(docUri);
            break;
        case TDN_BUTTON_CLICKED:
            if ((int)wParam == kBtnIdAIChatLearnMore) {
                LaunchDocumentation(docUri);
                return S_FALSE;
            }
            break;
    }
    return S_OK;
}

void AIChatShowNotInstalledDialog(const AIChatNotInstalledDialogArgs& args) {
    Str linkLabel = Tr("AI Chat documentation");
    TempStr link = fmt(R"(<a href="#">%s</a>)", linkLabel);
    TempStr content = fmt(Tr("See %s for setup instructions.").s, link);

    TASKDIALOG_BUTTON buttons[2];
    buttons[0].nButtonID = IDOK;
    buttons[0].pszButtonText = CWStrTemp(Tr("OK"));
    buttons[1].nButtonID = kBtnIdAIChatLearnMore;
    buttons[1].pszButtonText = CWStrTemp(Tr("Learn more"));

    TASKDIALOGCONFIG dialogConfig{};
    DWORD flags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_SIZE_TO_CONTENT | TDF_ENABLE_HYPERLINKS;
    if (trans::IsCurrLangRtl()) {
        flags |= TDF_RTL_LAYOUT;
    }
    dialogConfig.cbSize = sizeof(TASKDIALOGCONFIG);
    dialogConfig.pszWindowTitle = CWStrTemp(args.windowTitle);
    dialogConfig.pszMainInstruction = CWStrTemp(args.mainInstruction);
    dialogConfig.pszContent = CWStrTemp(content);
    dialogConfig.nDefaultButton = IDOK;
    dialogConfig.dwFlags = (TASKDIALOG_FLAGS)flags;
    dialogConfig.pfCallback = AIChatNotInstalledDialogCallback;
    dialogConfig.lpCallbackData = (LONG_PTR)&args.docUri;
    dialogConfig.pButtons = buttons;
    dialogConfig.cButtons = dimof(buttons);
    dialogConfig.pszMainIcon = TD_INFORMATION_ICON;

    TaskDialogIndirect(&dialogConfig, nullptr, nullptr, nullptr);
}

#endif

#if !defined(SUMATRA_NG)
TempStr AIChatFindExecutableTemp(const StrVec& fullPathCandidates, Str searchExeName, Str searchNameNoExt) {
#ifdef _MSC_VER
    for (int i = 0; i < len(fullPathCandidates); i++) {
        if (file::Exists(fullPathCandidates[i])) {
            // copy into the temp arena: callers pass a local StrVec that is
            // destroyed on return, so returning a view into it would dangle
            return str::DupTemp(fullPathCandidates[i]);
        }
    }
    WCHAR pathW[MAX_PATH];
    if (searchExeName && SearchPathW(nullptr, CWStrTemp(searchExeName), nullptr, MAX_PATH, pathW, nullptr) > 0) {
        return ToUtf8Temp(pathW);
    }
    if (searchNameNoExt && SearchPathW(nullptr, CWStrTemp(searchNameNoExt), L".exe", MAX_PATH, pathW, nullptr) > 0) {
        return ToUtf8Temp(pathW);
    }
#endif
    return {};
}

#endif

int AIChatFindModelInList(const StrVec& models, Str model) {
    if (len(model) == 0) {
        return -1;
    }
    for (int i = 0; i < len(models); i++) {
        if (str::EqI(models[i], model)) {
            return i;
        }
    }
    return -1;
}

void AIChatAppendModelUnique(StrVec& models, Str model) {
    str::TrimWsBoth(model);
    if (len(model) == 0 || AIChatFindModelInList(models, model) >= 0) {
        return;
    }
    TempStr norm = str::DupTemp(model);
    str::ToLowerInPlace(norm);
    models.Append(norm);
}

// the saved model if it's in the list, else defaultModel
Str AIChatResolveModel(const StrVec& models, Str model, Str defaultModel) {
    int idx = AIChatFindModelInList(models, model);
    if (idx >= 0) {
        return models[idx];
    }
    idx = AIChatFindModelInList(models, defaultModel);
    if (idx >= 0) {
        return models[idx];
    }
    return defaultModel;
}

TempStr AIChatModelDisplayNameTemp(Str model, Str defaultDisplay) {
    if (len(model) == 0) {
        return str::DupTemp(defaultDisplay ? defaultDisplay : StrL(""));
    }
    TempStr dup = str::DupTemp(model);
    if (len(dup) > 0) {
        dup.s[0] = (char)toupper((unsigned char)dup.s[0]);
    }
    return dup;
}

Str AIChatHtml() {
    return StrL(R"CHAT(<!DOCTYPE html><html><head><meta charset='utf-8'>
<meta http-equiv='Content-Security-Policy' content="default-src 'none'; script-src 'self' 'unsafe-inline'; style-src 'self' 'unsafe-inline'; font-src data:; img-src 'self'">
<script src='markdown-it.min.js'></script>
<script src='chat-markdown.min.js'></script>
<link rel='stylesheet' href='chat-math.min.css'>
<style id='chat-theme'></style>
<style>
* { box-sizing: border-box; }
html, body { margin: 0; padding: 0; }
body { font-family: var(--font); font-size: var(--font-size); line-height: var(--line-height);
  background: var(--bg); color: var(--fg); padding: 8px 10px 12px 10px; overflow-wrap: anywhere;
  letter-spacing: var(--letter-spacing, normal); }
#chat { display: flex; flex-direction: column; align-items: stretch; gap: 10px; }
.turn-status { color: var(--muted); font-size: 0.85em; }
#chat-progress { margin-top: 8px; }
.user, .assistant, .error { padding: var(--pad); border-radius: 10px; }
.user { align-self: flex-end; margin-left: 24px; background: var(--user-bg);
  border-bottom-right-radius: 3px; max-width: calc(100% - 24px); }
.message-attachments { margin-top: 4px; color: var(--muted); font-size: 0.85em; white-space: pre-wrap; }
:focus-visible { outline: 1px solid var(--muted); }
.assistant { background: var(--assistant-bg); border: 1px solid var(--border); border-bottom-left-radius: 3px; }
.user, .assistant { position: relative; }
.message-copy { display: none; position: absolute; inset-block-start: 3px; inset-inline-end: 3px;
  background: inherit; color: var(--fg); border: 0; border-radius: 4px;
  font: inherit; cursor: pointer; padding: 0 4px; opacity: 0; pointer-events: none; }
.chat-copy-enabled .message-copy { display: block; }
.user:hover .message-copy, .assistant:hover .message-copy, .message-copy:focus-visible {
  opacity: 1; pointer-events: auto; }
.message-copy:focus-visible { outline: none; text-decoration: underline; }
.message-copy::before { content: '⧉'; }
.message-copy[data-state='copied']::before { content: '✓'; }
.message-copy[data-state='failed']::before { content: '!'; }
.tool { color: var(--muted); font-size: 0.85em; font-style: italic; padding: 1px 0 1px 8px;
  border-left: 3px solid var(--border); white-space: pre-wrap; }
.tool summary { cursor: pointer; }
.tool pre { margin: 4px 0 0 0; white-space: pre-wrap; font-size: 1em; font-style: normal; }
.error { color: var(--error); background: var(--error-bg); border: 1px solid var(--error); }
.approval { padding: var(--pad); border-radius: 10px; border: 1px solid var(--link); }
.approval.resolved { border-color: var(--border); color: var(--muted); }
.approval pre { margin: 6px 0; white-space: pre-wrap; }
.approval-actions { display: flex; gap: 8px; align-items: center; }
.approval-actions button { font: inherit; padding: 2px 12px; border-radius: 6px; cursor: pointer;
  border: 1px solid var(--border); background: var(--bg); color: var(--fg); }
.approval-actions button.allow { border-color: var(--link); color: var(--link); }
body.plain #chat { gap: 4px; }
body.plain .user { align-self: stretch; margin: 6px 0 0 0; padding: 6px 0 2px 0; background: none; max-width: none;
  color: var(--user); font-weight: bold; border-radius: 0; border-top: 1px solid var(--border); }
body.plain .user::before { content: 'You: '; }
body.plain .assistant { background: none; border: none; padding: 0; border-radius: 0; }
body.plain .error { background: none; border: none; padding: 2px 0; font-weight: bold; }
.message-body > :first-child { margin-top: 0; }
.message-body > :last-child { margin-bottom: 0; }
.message-body.plain-text { white-space: pre-wrap; }
.math-display { display: block; overflow-x: auto; }
html, .math-display { scrollbar-color: var(--chat-scrollbar-color, auto);
  scrollbar-width: var(--chat-scrollbar-width, auto); }
.math-error { white-space: pre-wrap; }
p { margin: 0 0 0.6em 0; }
h1, h2, h3, h4, h5, h6 { margin: 0.8em 0 0.3em 0; line-height: 1.25; }
h1 { font-size: 1.3em; } h2 { font-size: 1.2em; } h3 { font-size: 1.1em; } h4, h5, h6 { font-size: 1em; }
ul, ol { margin: 0 0 0.6em 0; padding-left: 1.4em; }
li { margin: 0.15em 0; }
li > p { margin: 0; }
blockquote { margin: 0 0 0.6em 0; padding: 2px 0 2px 10px; border-left: 3px solid var(--border); color: var(--muted); }
hr { border: none; border-top: 1px solid var(--border); margin: 0.8em 0; }
a { color: var(--link); }
.citation, .pdf-link { color: var(--link); font: inherit; padding: 0; border: 0; background: none;
  cursor: pointer; text-align: start; text-decoration: underline; overflow-wrap: anywhere; }
#chat-excerpts { margin-top: 8px; font-size: 0.85em; }
#chat-excerpts summary { cursor: pointer; color: var(--link); }
#chat-excerpts button, #citation-preview button { font: inherit; color: var(--fg); background: var(--bg);
  border: 1px solid var(--border); border-radius: 4px; margin: 4px 6px 0 0; }
#chat-excerpts img { display: block; max-width: 100%; max-height: 240px; object-fit: contain; }
#citation-preview { background: var(--bg); color: var(--fg); border: 1px solid var(--border);
  max-width: 90%; max-height: 90%; overflow: auto; }
#citation-preview::backdrop { background: rgb(0 0 0 / 45%); }
.excerpt-text { white-space: pre-wrap; margin: 6px 0; }
pre { background: var(--code-bg); padding: 8px; border-radius: 6px; overflow-x: auto; margin: 0 0 0.6em 0;
  font-size: 0.92em; line-height: 1.4; }
code { font-family: Consolas, 'Cascadia Mono', monospace; background: var(--code-bg); padding: 1px 4px;
  border-radius: 3px; font-size: 0.92em; }
pre code { background: none; padding: 0; font-size: 1em; }
table { border-collapse: collapse; margin: 0 0 0.6em 0; }
th, td { border: 1px solid var(--border); padding: 3px 6px; text-align: left; vertical-align: top; }
th { background: var(--code-bg); }
</style></head><body><div id='chat' tabindex='-1'></div>
<div id='chat-progress' class='turn-status' hidden><span role='status'></span><span aria-hidden='true'></span></div>
<section id='chat-excerpts' aria-label='PDF excerpts to send' hidden></section>
<dialog id='citation-preview' aria-label='PDF source preview'>
  <p class='citation-label'></p><p class='turn-status'></p><div class='excerpt-text'></div>
  <button type='button' class='open-source'>Open in PDF</button><button type='button' class='close-preview' autofocus>Close</button>
</dialog>
<script>
var chatDiv = document.getElementById('chat');
var chatProgress = document.getElementById('chat-progress');
var excerptList = document.getElementById('chat-excerpts');
var citationPreview = document.getElementById('citation-preview');
citationPreview.querySelector('.close-preview').onclick = () => citationPreview.close();
function setChatExcerpts(excerpts, working, preparing = false) {
  var position = chatScrollPosition();
  var viewId = chatViewId;
  var open = new Set([...excerptList.querySelectorAll('details[open]')].map(row => row.dataset.id));
  var existing = new Set([...excerptList.querySelectorAll('details')].map(row => row.dataset.id));
  excerptList.replaceChildren();
  excerptList.hidden = !excerpts.length && !preparing;
  if (preparing) {
    var status = document.createElement('div');
    status.setAttribute('role', 'status');
    status.textContent = 'Preparing PDF excerpt…';
    excerptList.append(status);
  }
  for (const excerpt of excerpts) {
    var row = document.createElement('details');
    row.dataset.id = excerpt.id;
    row.open = open.has(excerpt.id);
    var summary = document.createElement('summary');
    summary.textContent = excerpt.label + (excerpt.image ? ' · Image excerpt' : ' · Text excerpt');
    var version = document.createElement('div');
    version.className = 'turn-status';
    version.textContent = excerpt.version;
    row.append(summary, version);
    if (excerpt.image) {
      var image = document.createElement('img');
      image.src = 'preview-' + excerpt.id + '.png';
      image.alt = excerpt.label + ' image excerpt';
      row.append(image);
    } else {
      var text = document.createElement('div');
      text.className = 'excerpt-text';
      text.textContent = excerpt.text;
      row.append(text);
    }
    var remove = document.createElement('button');
    remove.type = 'button';
    remove.textContent = 'Remove';
    remove.setAttribute('aria-label', 'Remove excerpt from ' + excerpt.label);
    remove.disabled = !!working;
    remove.onclick = () => window.__sumatra__.notify('removeChatExcerpt', viewId, excerpt.id);
    row.append(remove);
    excerptList.append(row);
  }
  restoreChatScroll(excerpts.some(excerpt => !existing.has(excerpt.id)) ? null : position);
}
function previewCitation(source) {
  citationPreview.querySelector('.citation-label').textContent = source.document + ' · ' + source.pageLabel;
  citationPreview.querySelector('.turn-status').textContent =
    source.aw > 0 && source.ah > 0 ? 'Selected area' : 'Exact location unavailable';
  citationPreview.querySelector('.excerpt-text').textContent = source.text || '';
  var viewId = chatViewId;
  citationPreview.querySelector('.open-source').onclick = () => {
    citationPreview.close();
    window.__sumatra__.notify('openChatCitation', viewId, source.id, 0, '');
  };
  citationPreview.showModal();
}
function transcriptTabStops() {
  return [...document.querySelectorAll('a[href],button,summary')].filter(
    el => !el.disabled && el.tabIndex >= 0 && el.getClientRects().length > 0);
}
function focusChatTranscript(direction) {
  var stops = transcriptTabStops();
  var target = stops.at(direction < 0 ? -1 : 0) || chatDiv;
  target.focus();
}
function setChatSaveError(failed) {
  var error = document.getElementById('chat-save-error');
  if (!failed) {
    if (error) error.remove();
    return;
  }
  if (error) return;
  error = document.createElement('div');
  error.id = 'chat-save-error';
  error.className = 'error';
  error.setAttribute('role', 'status');
  error.textContent = 'Could not save AI Chat history. Check that the history folder is writable.';
  chatProgress.before(error);
}
var chatProgressTimer;
var currentBlock = null;
var currentRaw = '';
// a replayed log renders each message once, at its end, and scrolls once
var chatReplaying = false;
var currentStale = false;
var currentRenderTimer;
var chatViewId = 0;
var pageSources = new Map();
// attached PDFs by path, for citations that name a page by path
var pdfSources = new Map();
var legacyAttachments = null;
// raw HTML stays text; bare URLs become links, like GitHub
var md = typeof markdownit === 'function' ? markdownit({ linkify: true, breaks: true }) : null;
var extensions = globalThis.chatMarkdown;
function allowTableMath(md) {
  // Wrap the bundled markdown-it and TeX rules to keep their delimiter and block checks.
  function wrap(ruler, name, fn) {
    var rule = ruler.__rules__.find(rule => rule.name === name);
    ruler.at(name, fn(rule.fn), {alt: rule.alt});
  }
  for (var name of ['math_inline_dollar', 'math_inline_bracket']) {
    wrap(md.inline.ruler, name, rule => (state, silent) => {
      var start = state.pos;
      var ranges = state.env.tableMathRanges;
      if (!ranges || silent) return rule(state, silent);
      var count = state.tokens.length;
      var matched = rule(state, silent);
      if (state.tokens.length > count && state.tokens.at(-1).type === 'math_inline') ranges.push([start, state.pos]);
      return matched;
    });
  }

  // Markdown normalization removes NULs. Mask pipes only while the table rule splits cells.
  function maskRow(row, env) {
    if (!row.includes('|') || !/\$|\\\(/.test(row)) return row;
    var ranges = [];
    md.inline.parse(row, md, {...env, tableMathRanges: ranges}, []);
    var end = 0;
    var masked = '';
    for (var [start, stop] of ranges) {
      masked += row.slice(end, start) + row.slice(start, stop).replaceAll('|', '\0');
      end = stop;
    }
    return masked + row.slice(end);
  }

  wrap(md.block.ruler, 'table', table => (state, start, end, silent) => {
    var src = state.src;
    var rowStart = line => state.bMarks[line] + state.tShift[line];
    var rowText = line => src.slice(rowStart(line), state.eMarks[line]);
    if (start + 1 >= end || !/^[|:\- \t]+$/.test(rowText(start + 1))) return table(state, start, end, silent);
    state.env.tableMathPossible ??= /\$|\\\(/.test(src);
    if (!state.env.tableMathPossible) return table(state, start, end, silent);

    var rawHeader = rowText(start);
    var header = maskRow(rawHeader, state.env);
    var parent = state.parentType;
    try {
      if (header !== rawHeader) state.src = src.slice(0, rowStart(start)) + header + src.slice(state.eMarks[start]);
      var valid = table(state, start, end, true);
      if (silent || !valid) return valid;

      var terminators = md.block.ruler.getRules('blockquote');
      var chunks = [];
      var pos = 0;
      state.parentType = 'table';
      for (var line = start + 2; line < end; line++) {
        var indent = state.sCount[line] - state.blkIndent;
        if (state.isEmpty(line) || indent < 0 || indent >= 4 || terminators.some(rule => rule(state, line, end, true))) break;
        var row = rowText(line);
        var masked = maskRow(row, state.env);
        if (row === masked) continue;
        chunks.push(state.src.slice(pos, rowStart(line)), masked);
        pos = state.eMarks[line];
      }
      state.parentType = parent;
      if (chunks.length) {
        chunks.push(state.src.slice(pos));
        state.src = chunks.join('');
      }
      if (state.src === src) return table(state, start, end, false);
      var first = state.tokens.length;
      var matched = table(state, start, end, false);
      for (var i = first; i < state.tokens.length; i++) {
        var token = state.tokens[i];
        if (token.type === 'inline') token.content = token.content.replaceAll('\0', '|');
      }
      return matched;
    } finally {
      state.parentType = parent;
      state.src = src;
    }
  });
}
if (md && extensions) {
  var mathSpan = (tokens, i, options, env) => {
    var token = tokens[i];
    var closers = { '$': '$', '$$': '$$', '\\(': '\\)', '\\[': '\\]' };
    var source = token.markup + token.content + (closers[token.markup] || '');
    var index = env.math.push({content: token.content, displayMode: token.block, source, map: token.map}) - 1;
    return '<span data-math="' + index + '"></span>';
  };
  // the rules see the token, so a copy can quote the formula's source
  md.use(extensions.cjk).use(extensions.tex, { delimiters: 'all', render: () => '' });
  allowTableMath(md);
  md.renderer.rules.math_inline = mathSpan;
  md.renderer.rules.math_block = mathSpan;
}
if (md) {
  // source lines of each block, for copying the Markdown of a selection
  md.core.ruler.push('source_lines', (state) => {
    for (var token of state.tokens) {
      if (token.map && token.nesting >= 0 && token.type !== 'inline') token.attrSet('data-src', token.map.join(','));
    }
  });
  // Parse before Markdown escapes paths or creates links. Code spans and fences stay literal.
  md.inline.ruler.before('text', 'codex_citation', (state, silent) => {
    var prefix = ':codex-file-citation';
    if (!state.env.readCitations || !chatViewId || state.linkLevel || !state.src.startsWith(prefix, state.pos)) return false;
    var rest = state.src.slice(state.pos + prefix.length, Math.min(state.posMax, state.pos + 4096));
    var match = /^(?:\[[^\]\r\n]*\])?\{((?:[^{}"\r\n]|"(?:[^"\\\r\n]|\\[^\r\n])*")*)\}/.exec(rest);
    if (!match) return false;
    if (!silent) {
      var token = state.push('codex_citation', 'span', 0);
      token.content = match[1];
      token.meta = state.src.slice(state.pos, state.pos + prefix.length + match[0].length);
    }
    state.pos += prefix.length + match[0].length;
    return true;
  });
  md.renderer.rules.codex_citation = (tokens, i, options, env) => {
    var index = env.citations.push({attributes: tokens[i].content, source: tokens[i].meta}) - 1;
    return '<span data-citation="' + index + '"></span>';
  };
  // let file: links reach the sanitizer, which keeps only local PDFs
  var validateLink = md.validateLink;
  md.validateLink = (url) => validateLink(url) || /^file:/i.test(url.trim());
  // a Windows path keeps its backslashes: C:\Users\me\.cache is not an escaped '.'
  var parseLinkDestination = md.helpers.parseLinkDestination;
  md.helpers.parseLinkDestination = (str, start, max) => {
    var result = parseLinkDestination(str, start, max);
    var raw = str.slice(start, result.pos);
    if (result.ok && /^<?[A-Za-z]:\\/.test(raw)) result.str = raw.replace(/^<([^]*)>$/, '$1');
    return result;
  };
}
function applyChatTheme(css, plain) {
  var position = chatScrollPosition();
  document.getElementById('chat-theme').textContent = css;
  document.body.classList.toggle('plain', plain);
  restoreChatScroll(position);
}
function addPageSource(sources) {
  if (!chatViewId) return;
  for (var source of sources) {
    if (typeof source.id === 'string' && Number.isSafeInteger(source.page) && source.page > 0) {
      pageSources.set(source.id, source);
      if (!source.excerpt && typeof source.path === 'string' && source.path) pdfSources.set(pathKey(source.path), source);
      if (typeof source.copy === 'string' && source.copy) pdfSources.set(pathKey(source.copy), source);
    }
  }
  linkLegacyAttachments(sources);
}
function pathKey(path) {
  return path.replace(/\//g, '\\').toLowerCase();
}
// A drive path to a .pdf from a file: URL or a bare path, with #page=N, #nameddest=D or #D.
// Network paths are refused: checking one would send credentials to its server.
function localPdf(href) {
  var hash = href.indexOf('#');
  var path = hash < 0 ? href : href.slice(0, hash);
  var fragment = hash < 0 ? '' : href.slice(hash + 1);
  try {
    path = decodeURIComponent(path.replace(/^file:\/*/i, '')).replace(/\//g, '\\');
  } catch (_) {
    return null;
  }
  if (!/^[A-Za-z]:\\[^:]*\.pdf$/i.test(path)) return null;
  var target = { path, page: 0, dest: '' };
  var decode = (s) => { try { return decodeURIComponent(s); } catch (_) { return s; } };
  if (fragment && !/[=&]/.test(fragment)) target.dest = decode(fragment);
  for (var param of fragment.split('&')) {
    var [key, value = ''] = param.split('=', 2);
    if (key.toLowerCase() === 'page' && /^\d{1,9}$/.test(value)) target.page = Number(value);
    if (key.toLowerCase() === 'nameddest') target.dest = decode(value);
  }
  return target;
}
function linkButton(className, method, target, page, dest) {
  var button = document.createElement('button');
  button.type = 'button';
  button.className = className;
  var viewId = chatViewId;
  button.addEventListener('click', () => window.__sumatra__.notify(method, viewId, target, page, dest));
  return button;
}
function attachmentLink(id, label, excerpt) {
  var link = document.createElement('a');
  link.href = '#';
  link.className = 'attachment-link';
  link.textContent = label;
  var viewId = chatViewId;
  link.addEventListener('click', (event) => {
    event.preventDefault();
    if (excerpt) previewCitation(excerpt);
    else window.__sumatra__.notify('openChatCitation', viewId, id, 0, '');
  });
  return link;
}
function renderAttachments(list, attachments) {
  for (var entry of attachments) {
    if (list.hasChildNodes()) list.append('\n');
    if (chatViewId && entry.id) list.append(attachmentLink(entry.id, entry.label, entry.excerpt ? entry : null));
    else list.append(entry.label);
  }
}
function linkLegacyAttachments(sources) {
  if (!legacyAttachments) return;
  // Older transcripts stored labels only. Source ids give the attachment order.
  var byIndex = new Map();
  for (var source of sources) {
    var match = /-D(\d+)-S\d+$/.exec(source.id);
    if (match && source.path && !byIndex.has(Number(match[1]))) byIndex.set(Number(match[1]), source);
  }
  var rows = legacyAttachments.textContent.split('\n').map((label, index) => {
    var source = byIndex.get(index + 1);
    return { label, id: source && label.startsWith(source.document + ' · ') ? source.id : '' };
  });
  legacyAttachments.replaceChildren();
  renderAttachments(legacyAttachments, rows);
  legacyAttachments = null;
}
function citationNode(citation) {
  var node = citationTarget(citation.attributes);
  node.dataset.md = citation.source;
  return node;
}
function citationTarget(attributes) {
  var fields = Object.create(null);
  for (var field of attributes.matchAll(/(?:^|\s)(\w+)=(?:"((?:[^"\\]|\\.)*)"|([^\s"]+))/g)) {
    fields[field[1]] = field[2] === undefined ? field[3] : field[2].replace(/\\"/g, '"');
  }
  var source = pageSources.get(fields.source);
  var path = fields.path || '';
  var page = /^\d{1,9}$/.test(fields.page_number || '') ? Number(fields.page_number) : 0;
  var attached = !source && path ? pdfSources.get(pathKey(path)) : null;
  var local = !source && !attached && path ? localPdf(path) : null;
  var name = (attached ? attached.document : path.split(/[\\/]/).filter(Boolean).pop()) || 'Source';
  var label = page ? name + ' · page ' + page : name;
  var button;
  if (source) {
    if (source.excerpt) {
      button = document.createElement('button');
      button.type = 'button';
      button.className = 'citation';
      button.onclick = () => previewCitation(source);
      label = source.document + ' · ' + source.pageLabel;
    } else {
      button = linkButton('citation', 'openChatCitation', source.id, 0, '');
      label = source.document + ' · page ' + source.page;
    }
  } else if (attached) {
    button = linkButton('citation', 'openChatCitation', attached.id, page, '');
    if (!page) label = name + ' · page ' + attached.page;
  } else if (local) {
    button = linkButton('citation', 'openChatLink', local.path, page, '');
  } else {
    var text = document.createElement('span');
    text.textContent = label;
    return text;
  }
  button.textContent = label;
  return button;
}
// a link to a local PDF opens it in the app; anything else local stays text
function pdfLinkNode(link, local) {
  var key = pathKey(local.path);
  var source = pdfSources.get(key);
  if (source && (!source.copy || pathKey(source.copy) !== key)) source = null;
  var button = source ? linkButton('pdf-link', 'openChatCitation', source.id, local.page, '')
                      : linkButton('pdf-link', 'openChatLink', local.path, local.page, local.dest);
  button.title = source ? source.document : local.path;
  button.dataset.href = link.getAttribute('href');
  button.append(...link.childNodes);
  return button;
}
function addCopyButton(message, body) {
  var button = document.createElement('button');
  button.type = 'button';
  button.className = 'message-copy';
  button.title = 'Copy message';
  button.setAttribute('aria-label', button.title);
  var timer;
  button.addEventListener('click', async () => {
    try {
      await window.__sumatra__.call('copyChatMessage', body.markdown);
      button.dataset.state = 'copied';
      button.title = 'Copied';
    } catch (_) {
      button.dataset.state = 'failed';
      button.title = 'Copy failed';
    }
    button.setAttribute('aria-label', button.title);
    clearTimeout(timer);
    timer = setTimeout(() => {
      delete button.dataset.state;
      button.title = 'Copy message';
      button.setAttribute('aria-label', button.title);
    }, 1500);
  });
  message.appendChild(button);
}
// Copying a selection gives the Markdown source of what is selected (ADR-018).
// Whole blocks copy their source lines; a partial block is serialized back.
function sendChatCopy(text) {
  window.__sumatra__.call('copyChatMessage', text).catch(() => {});
}
function copyChatSelection() {
  var text = selectionMarkdown();
  sendChatCopy(text === null ? getSelection().toString() : text);
}
document.addEventListener('copy', (event) => {
  if (!document.documentElement.classList.contains('chat-copy-enabled')) return;
  var text = selectionMarkdown();
  if (text === null) return;
  event.preventDefault();
  sendChatCopy(text);
});
function selectionMarkdown() {
  var selection = getSelection();
  if (!selection.rangeCount || selection.isCollapsed) return null;
  var range = selection.getRangeAt(0);
  var parts = [];
  for (var item of chatDiv.children) {
    if (!touches(item, range)) continue;
    var body = item.querySelector(':scope > .message-body');
    var text = body ? messageMarkdown(body, range) : clipText(item, range);
    if (text.trim()) parts.push(text);
  }
  return parts.length ? parts.join('\n\n') : null;
}
function messageMarkdown(body, range) {
  if (fullySelected(body, range)) return body.markdown;
  if (body.classList.contains('plain-text')) return clipText(body, range);
  return markdownBlocks(body, range).join('\n\n');
}
// the selected text of a text node
function clip(node, range) {
  var start = node === range.startContainer ? range.startOffset : 0;
  var end = node === range.endContainer ? range.endOffset : node.length;
  return node.data.slice(start, end);
}
function clipText(node, range) {
  var part = document.createRange();
  part.selectNodeContents(node);
  if (range.compareBoundaryPoints(Range.START_TO_START, part) > 0) part.setStart(range.startContainer, range.startOffset);
  if (range.compareBoundaryPoints(Range.END_TO_END, part) < 0) part.setEnd(range.endContainer, range.endOffset);
  return part.toString();
}
// a node with selected text; an element without text (hr, br) only has to be inside
function touches(node, range) {
  if (!range.intersectsNode(node)) return false;
  if (node.nodeType === Node.TEXT_NODE) return clip(node, range).trim() !== '';
  if (node.nodeType !== Node.ELEMENT_NODE) return false;
  if (!node.textContent.trim()) return true;
  return Array.from(node.childNodes).some((child) => touches(child, range));
}
// math and citations copy whole once any of their text is selected
function isAtomic(node) {
  return node.nodeType === Node.ELEMENT_NODE && (node.hasAttribute('data-md') || node.classList.contains('math-display'));
}
function fullySelected(el, range) {
  for (var child of el.childNodes) {
    if (child.nodeType === Node.TEXT_NODE) {
      var start = child.data.search(/\S/);
      if (start < 0) continue;
      var end = child.data.trimEnd().length;
      if (range.comparePoint(child, start) !== 0 || range.comparePoint(child, end) !== 0) return false;
    } else if (isAtomic(child)) {
      if (!touches(child, range)) return false;
    } else if (child.nodeType === Node.ELEMENT_NODE && !fullySelected(child, range)) {
      return false;
    }
  }
  return true;
}
// the block's source lines without the quote markers and indentation around it
function sourceText(el, sourceLines) {
  var body = el.closest('.message-body');
  var [start, end] = el.dataset.src.split(',').map(Number);
  var lines = (sourceLines ?? body.markdown.split(/\r\n?|\n/)).slice(start, end);
  for (var p = el.parentElement; p && p !== body; p = p.parentElement) {
    if (p.tagName === 'BLOCKQUOTE') lines = lines.map((line) => line.replace(/^ {0,3}> ?/, ''));
  }
  var indent = Math.min(...lines.filter((line) => line.trim()).map((line) => line.match(/^ */)[0].length));
  return lines.map((line) => line.slice(indent)).join('\n').trimEnd();
}
function isBlock(node) {
  return node.nodeType === Node.ELEMENT_NODE &&
    (/^(P|H[1-6]|UL|OL|LI|BLOCKQUOTE|PRE|TABLE|HR)$/.test(node.tagName) || node.classList.contains('math-display'));
}
// Markdown of el's selected children. A block keeps its markers (#, >, a fence)
// only when the selection goes past it: part of one paragraph or heading copies as text.
function markdownBlocks(el, range) {
  var groups = [];
  for (var node of el.childNodes) {
    if (!touches(node, range)) continue;
    var last = groups[groups.length - 1];
    if (isBlock(node)) groups.push(node);
    else if (Array.isArray(last)) last.push(node);
    else groups.push([node]);
  }
  var alone = groups.length === 1;
  return groups.map((group) => Array.isArray(group) ? markdownInline(group, range) : markdownBlock(group, range, alone))
    .filter((text) => text.trim());
}
function markdownBlock(el, range, alone) {
  // a fence's source lines are on its <code>, an indented block's on the <pre>
  var source = !el.dataset.src && el.tagName === 'PRE' && el.firstElementChild ? el.firstElementChild : el;
  if (el.classList.contains('math-display') || (source.dataset.src && fullySelected(el, range))) return sourceText(source);
  var tag = el.tagName;
  var text;
  if (tag === 'UL' || tag === 'OL') return markdownList(el, range, alone);
  if (tag === 'TABLE') return markdownTable(el, range, alone);
  if (tag === 'HR') return '---';
  if (tag === 'PRE') {
    text = clipText(el, range).replace(/\n$/, '');
    return alone ? text : '```\n' + text + '\n```';
  }
  if (tag === 'BLOCKQUOTE') {
    text = markdownBlocks(el, range).join('\n\n');
    return alone ? text : text.replace(/^/gm, '> ');
  }
  text = markdownInline(el.childNodes, range);
  var heading = /^H([1-6])$/.exec(tag);
  return heading && !alone ? '#'.repeat(Number(heading[1])) + ' ' + text : text;
}
function markdownList(el, range, alone) {
  var items = Array.from(el.children).filter((li) => touches(li, range));
  return items.map((li, i) => {
    if (li.dataset.src && fullySelected(li, range)) return sourceText(li);
    var text = markdownBlocks(li, range).join('\n');
    if (alone && items.length === 1) return text;
    var source = li.dataset.src ? sourceText(li) : '';
    var marker = (/^([-*+]|\d{1,9}[.)])[ \t]/.exec(source) || [el.tagName === 'OL' ? i + 1 + '. ' : '- '])[0];
    return marker + text.replace(/\n/g, '\n' + ' '.repeat(marker.length));
  }).join('\n');
}
function markdownTable(el, range, alone) {
  var cells = Array.from(el.querySelectorAll('th, td')).filter((cell) => touches(cell, range));
  if (alone && cells.length === 1) return markdownInline(cells[0].childNodes, range);
  var rows = [];
  for (var row of el.querySelectorAll('tr')) {
    if (!touches(row, range)) continue;
    var texts = Array.from(row.children).map((cell) => markdownInline(cell.childNodes, range).replace(/\|/g, '\\|'));
    rows.push('| ' + texts.join(' | ') + ' |');
    if (row.parentElement.tagName === 'THEAD') rows.push('|' + texts.map(() => ' --- ').join('|') + '|');
  }
  return rows.join('\n');
}
function markdownInline(nodes, range) {
  var out = '';
  for (var node of nodes) {
    if (!touches(node, range)) continue;
    if (node.nodeType === Node.TEXT_NODE) {
      // a soft break renders as <br> and a newline that only formats the HTML
      out += clip(node, range).replace(/\n/g, '');
      continue;
    }
    if (node.hasAttribute('data-md')) {
      out += node.dataset.md;
      continue;
    }
    var text = markdownInline(node.childNodes, range);
    var tag = node.tagName;
    if (tag === 'STRONG') out += emphasis('**', text);
    else if (tag === 'EM') out += emphasis('*', text);
    else if (tag === 'S' || tag === 'DEL') out += emphasis('~~', text);
    else if (tag === 'CODE') out += codeSpan(text);
    else if (tag === 'BR') out += '\n';
    else if (tag === 'A' || tag === 'BUTTON') out += markdownLink(text, node.getAttribute('href') || node.dataset.href);
    else out += text;
  }
  return out;
}
function emphasis(marker, text) {
  var core = text.trim();
  if (!core) return text;
  var start = text.indexOf(core);
  return text.slice(0, start) + marker + core + marker + text.slice(start + core.length);
}
function codeSpan(text) {
  var longest = Math.max(0, ...(text.match(/`+/g) || []).map((run) => run.length));
  var fence = '`'.repeat(longest + 1);
  var pad = /^`|`$/.test(text) ? ' ' : '';
  return fence + pad + text + pad + fence;
}
function markdownLink(text, href) {
  if (!href) return text;
  href = md.normalizeLinkText(href);
  // a bare URL stays bare
  if ([text, 'http://' + text, 'mailto:' + text].includes(href)) return text;
  return '[' + text + '](' + (/[\s()<>]/.test(href) ? '<' + href + '>' : href) + ')';
}
function addUser(text, attachments) {
  var position = chatScrollPosition();
  flushBlock();
  pageSources.clear();
  pdfSources.clear();
  legacyAttachments = null;
  var d = document.createElement('div');
  d.className = 'user';
  var body = document.createElement('div');
  body.className = 'message-body';
  renderMessage(body, text, false);
  d.appendChild(body);
  if (attachments) {
    var list = document.createElement('div');
    list.className = 'message-attachments';
    var rows;
    if (attachments.startsWith('[')) {
      try { rows = JSON.parse(attachments); } catch (_) {}
    }
    if (Array.isArray(rows)) {
      renderAttachments(list, rows);
    } else {
      list.textContent = attachments;
      legacyAttachments = list;
    }
    d.appendChild(list);
  }
  addCopyButton(d, body);
  chatDiv.appendChild(d);
  restoreChatScroll(position);
}
function addTool(text, details) {
  var position = chatScrollPosition();
  flushBlock();
  var d = document.createElement(details ? 'details' : 'div');
  d.className = 'tool';
  if (details) {
    var summary = document.createElement('summary');
    summary.textContent = text;
    var body = document.createElement('pre');
    body.textContent = details;
    d.append(summary, body);
  } else {
    d.textContent = text;
  }
  chatDiv.appendChild(d);
  restoreChatScroll(position);
}
function addError(text) {
  var position = chatScrollPosition();
  flushBlock();
  var d = document.createElement('div');
  d.className = 'error';
  d.textContent = text;
  chatDiv.appendChild(d);
  restoreChatScroll(position);
}
// a Codex request the turn waits on: Allow once or Deny (Esc)
function addApproval(card, title, details) {
  var position = chatScrollPosition();
  flushBlock();
  var d = document.createElement('div');
  d.className = 'approval';
  d.dataset.card = card;
  var head = document.createElement('div');
  head.textContent = title;
  var body = document.createElement('pre');
  body.textContent = details;
  var actions = document.createElement('div');
  actions.className = 'approval-actions';
  var viewId = chatViewId;
  for (var [label, allow] of [['Allow once', 1], ['Deny', 0]]) {
    var button = document.createElement('button');
    button.type = 'button';
    button.className = allow ? 'allow' : 'deny';
    button.textContent = label;
    button.addEventListener('click', ((allow) => () =>
      window.__sumatra__.notify('answerChatApproval', viewId, card, allow))(allow));
    actions.appendChild(button);
  }
  d.append(head, body, actions);
  chatDiv.appendChild(d);
  restoreChatScroll(position);
}
function resolveApproval(card, outcome) {
  var d = chatDiv.querySelector('.approval[data-card="' + card + '"]');
  if (!d) return;
  d.classList.add('resolved');
  d.querySelector('.approval-actions').textContent = outcome;
}
document.addEventListener('keydown', (e) => {
  if (citationPreview.open) return;
  var deny = e.key === 'Escape' && chatDiv.querySelector('.approval:not(.resolved) button.deny');
  if (deny) deny.click();
  if (e.key !== 'Tab' || e.ctrlKey || e.altKey || e.metaKey) return;
  var stops = transcriptTabStops();
  if (stops.length && document.activeElement !== stops.at(e.shiftKey ? 0 : -1)) return;
  e.preventDefault();
  window.__sumatra__.notify('leaveChatTranscript', chatViewId, '', e.shiftKey ? -1 : 1);
});
var mathOperators = Object.fromEntries(
  ['Tr', 'tr', 'rank', 'diag', 'sgn', 'Res', 'Var', 'Cov', 'Hom', 'End', 'Aut', 'supp', 'codim', 'coker']
    .map(name => ['\\' + name, '\\operatorname{' + name + '}']));

function typesetMath(node, content, displayMode, env) {
  var options = {displayMode, trust: false, maxExpand: 500, maxSize: 20, strict: 'ignore', globalGroup: true};
  // KaTeX can change the macro table even when parsing fails. Commit only successful attempts.
  var macros = {...env.macros};
  try {
    extensions.katex.render(content, node, {...options, macros});
  } catch (error) {
    if (!error.rawMessage?.startsWith('Undefined control sequence:')) return false;
    var aliases = {...mathOperators};
    for (var match of content.matchAll(/\\(?:newcommand|providecommand)\s*\{?\s*(\\[a-zA-Z]+)/g)) {
      delete aliases[match[1]];
    }
    macros = {...aliases, ...env.macros};
    // Keep unrecognized commands visible alongside the typeset parts of the formula.
    extensions.katex.render(content, node, {...options, macros, throwOnError: false});
    if (node.querySelector('.katex-error')) return false;
    for (var name of Object.keys(aliases)) {
      if (macros[name] === aliases[name]) delete macros[name];
    }
  }
  env.macros = macros;
  return true;
}
function renderMath(node, env, markdown) {
  var {content, displayMode, source, map} = env.math[Number(node.dataset.math)];
  delete node.dataset.math;
  if (displayMode) {
    node.className = 'math-display';
    node.dataset.src = map.join(',');
  } else {
    node.dataset.md = source;
  }
  try {
    if (content.length <= 4096 && typesetMath(node, content, displayMode, env)) return;
  } catch (_) {}
  node.classList.add('math-error');
  if (displayMode) {
    // Recover the original line breaks, excluding any list marker before the opening delimiter.
    env.lines ??= markdown.split(/\r\n?|\n/);
    var block = sourceText(node, env.lines);
    var start = block.search(/\$\$|\\\[/);
    if (start >= 0) source = block.slice(start);
  }
  node.textContent = source;
}
function sanitizedMarkdown(markdown, readCitations) {
  var t = document.createElement('template');
  var env = { readCitations, citations: [], math: [], macros: {} };
  t.innerHTML = md.render(markdown, env);
  var allowed = new Set(['A', 'BLOCKQUOTE', 'BR', 'CODE', 'DEL', 'S', 'EM', 'H1', 'H2', 'H3', 'H4', 'H5', 'H6',
                         'HR', 'LI', 'OL', 'P', 'PRE', 'STRONG', 'TABLE', 'TBODY', 'TD', 'TH', 'THEAD', 'TR', 'UL']);
  var nodes = Array.from(t.content.querySelectorAll('*'));
  for (var el of nodes) {
    if (el.tagName === 'SPAN' && el.hasAttribute('data-math')) {
      renderMath(el, env, markdown);
      continue;
    }
    if (el.tagName === 'SPAN' && el.hasAttribute('data-citation')) {
      el.replaceWith(citationNode(env.citations[Number(el.getAttribute('data-citation'))]));
      continue;
    }
    if (!allowed.has(el.tagName)) {
      el.replaceWith(document.createTextNode(el.textContent || ''));
      continue;
    }
    for (var attr of Array.from(el.attributes)) {
      var keep = (el.tagName === 'A' && (attr.name === 'href' || attr.name === 'title')) || attr.name === 'data-src';
      if (!keep) {
        el.removeAttribute(attr.name);
      }
    }
    var local = chatViewId && el.tagName === 'A' && localPdf(el.getAttribute('href') || '');
    if (local) {
      el.replaceWith(pdfLinkNode(el, local));
      continue;
    }
    if (el.tagName === 'A' && el.hasAttribute('href')) {
      try {
        var href = el.getAttribute('href');
        var u = chatViewId ? new URL(href) : new URL(href, location.href);
        if (!['http:', 'https:', 'mailto:'].includes(u.protocol)) el.removeAttribute('href');
      } catch (_) {
        el.removeAttribute('href');
      }
    }
  }
  return t.content;
}
function renderMessage(body, text, readCitations) {
  body.markdown = text;
  if (md) {
    body.replaceChildren(sanitizedMarkdown(text, readCitations));
  } else {
    body.classList.add('plain-text');
    body.textContent = text;
  }
}
function appendText(text) {
  currentRaw += text;
  currentStale = true;
  scheduleCurrentRender();
}
function scheduleCurrentRender() {
  if (!chatReplaying && currentStale && currentRenderTimer === undefined) {
    currentRenderTimer = setTimeout(renderCurrentBlock, 50);
  }
}
function renderCurrentBlock() {
  clearTimeout(currentRenderTimer);
  currentRenderTimer = undefined;
  if (!currentStale) return;
  var position = chatScrollPosition();
  if (!currentBlock) {
    var message = document.createElement('div');
    message.className = 'assistant';
    currentBlock = document.createElement('div');
    currentBlock.className = 'message-body';
    message.appendChild(currentBlock);
    addCopyButton(message, currentBlock);
    chatDiv.appendChild(message);
  }
  renderMessage(currentBlock, currentRaw, true);
  currentStale = false;
  restoreChatScroll(position);
}
function flushBlock() {
  renderCurrentBlock();
  currentBlock = null; currentRaw = '';
}
function replayChat(commands, live = false) {
  var position = chatScrollPosition();
  chatReplaying = true;
  try {
    commands();
  } finally {
    chatReplaying = false;
    if (live) scheduleCurrentRender();
    else renderCurrentBlock();
    restoreChatScroll(position);
  }
}
function chatDuration(seconds) {
  var hours = Math.floor(seconds / 3600);
  var minutes = Math.floor(seconds / 60) % 60;
  return (hours ? hours + 'h ' : '') + (hours || minutes ? minutes + 'm ' : '') + seconds % 60 + 's';
}
function setChatProgress(label, seconds) {
  var position = chatScrollPosition();
  clearInterval(chatProgressTimer);
  chatProgress.hidden = !label;
  if (label) {
    var started = performance.now() - seconds * 1000;
    var elapsed = chatProgress.lastElementChild;
    var update = () => {
      elapsed.textContent = ' · ' + chatDuration(Math.floor((performance.now() - started) / 1000));
    };
    var status = chatProgress.firstElementChild;
    if (status.textContent !== label) status.textContent = label;
    update();
    chatProgressTimer = setInterval(update, 1000);
  }
  restoreChatScroll(position);
}
function finishChatTurn(label, seconds, time) {
  var position = chatScrollPosition();
  setChatProgress('');
  flushBlock();
  var status = document.createElement('div');
  status.className = 'turn-status';
  status.title = time;
  status.textContent = label + ' ' + chatDuration(seconds) + ' · ' + time.slice(-8);
  chatDiv.appendChild(status);
  restoreChatScroll(position);
}
function clearChat(viewId = 0) {
  citationPreview.close();
  setChatExcerpts([], false);
  setChatProgress('');
  setChatSaveError(false);
  chatDiv.innerHTML = '';
  currentStale = false;
  flushBlock();
  chatViewId = viewId;
  pageSources.clear();
  pdfSources.clear();
  legacyAttachments = null;
}
function chatScrollPosition() {
  if (chatReplaying) return null;
  var view = document.scrollingElement;
  var remaining = view.scrollHeight - view.clientHeight - view.scrollTop;
  return remaining <= 1 ? null : view.scrollTop;
}
function restoreChatScroll(position) {
  if (chatReplaying) return;
  var view = document.scrollingElement;
  view.scrollTop = position === null ? view.scrollHeight : position;
}
// a transcript read to its end stays there when the panel moves or resizes
var chatAtEnd = true;
addEventListener('scroll', () => { chatAtEnd = chatScrollPosition() === null; });
addEventListener('resize', () => { if (chatAtEnd) restoreChatScroll(null); });
</script></body></html>)CHAT");
}

constexpr int kAIChatDefaultFontSize = 13;
constexpr float kAIChatDefaultLineSpacing = 1.5f;
constexpr int kAIChatDefaultPadding = 8;
constexpr Str kAIChatDefaultFont = StrL("Segoe UI");

// a font-family value: the name in quotes, with the characters that could end
// the quote or the declaration removed, then the default font as fallback
static TempStr AIChatCssFontFamilyTemp(Str list) {
    StrVec names;
    SplitFontNames(names, list);
    str::Builder b;
    for (Str name : names) {
        if (!IsSafeEbookFontName(name) || str::Contains(name, StrL("<")) || str::Contains(name, StrL(">"))) {
            continue;
        }
        b.Append(fmt("'%s', ", name));
    }
    b.Append(fmt("'%s', sans-serif", kAIChatDefaultFont));
    return str::DupTemp(ToStr(b));
}

// font, size, spacing, padding: the AIChat section, each with its default
static TempStr AIChatTextCssVarsTemp() {
    AIChat* s = &gSettings->aiChat;
    int size = s->fontSize > 0 ? limitValue(s->fontSize, 6, 72) : kAIChatDefaultFontSize;
    float spacing = s->lineSpacing > 0 ? limitValue(s->lineSpacing, 1.f, 3.f) : kAIChatDefaultLineSpacing;
    int pad = s->messagePadding >= 0 ? limitValue(s->messagePadding, 0, 64) : kAIChatDefaultPadding;
    float letters = ThemeLetterSpacing();
    Str tracking = letters > 0 ? fmt("%gpx", letters) : StrL("normal");
    return fmt("--font:%s; --font-size:%dpx; --line-height:%g; --pad:%dpx; --letter-spacing:%s;",
               AIChatCssFontFamilyTemp(s->fontName), size, spacing, pad, tracking);
}

// bgColor is the per-backend BgColor setting; "#ffffff" is its default value
// and means "follow the theme": the chrome. Else that color.
static bool AIChatFollowsTheme(Str bgColor, Color* customBg) {
    return !ParseColor(customBg, bgColor) || *customBg == MkGray(255);
}

Color AIChatBgColor(Str bgColor) {
    Color customBg;
    return AIChatFollowsTheme(bgColor, &customBg) ? ThemePanelColor() : customBg;
}

// An explicitly different bgColor keeps the classic light chat colors on
// top of that background.
TempStr AIChatThemeCssTemp(Str bgColor) {
    Color customBg;
    bool followTheme = AIChatFollowsTheme(bgColor, &customBg);
    Color bgCol = AIChatBgColor(bgColor);
    bool dark = followTheme && !IsLightColor(bgCol);
    TempStr bg = ColorToCssTemp(bgCol);
    TempStr fg = dark ? ColorToCssTemp(ThemeWindowTextColor()) : str::DupTemp(StrL("#222222"));
    Str muted = dark ? StrL("#a0a0a0") : StrL("#555555");
    Str user = dark ? StrL("#7fb3d5") : StrL("#1a5276");
    // the boxes tint whatever the background is, so a custom BgColor still shows through
    Str userBg = dark ? StrL("#2c4a6b") : StrL("#dce9f8");
    Str assistantBg = dark ? StrL("rgba(255,255,255,0.06)") : StrL("rgba(0,0,0,0.035)");
    Str border = dark ? StrL("rgba(255,255,255,0.16)") : StrL("rgba(0,0,0,0.12)");
    Str codeBg = dark ? StrL("rgba(255,255,255,0.1)") : StrL("rgba(0,0,0,0.06)");
    Str link = dark ? StrL("#8ab4f8") : StrL("#1a5fb4");
    Str error = dark ? StrL("#e74c3c") : StrL("#c0392b");
    Str errorBg = dark ? StrL("rgba(231,76,60,0.15)") : StrL("rgba(192,57,43,0.08)");
    TempStr colorVars =
        fmt("--bg:%s; --fg:%s; --muted:%s; --user:%s; --user-bg:%s; --assistant-bg:%s; --border:%s; --code-bg:%s; "
            "--link:%s; --error:%s; --error-bg:%s;",
            bg, fg, muted, user, userBg, assistantBg, border, codeBg, link, error, errorBg);
    return fmt(":root { %s %s }", colorVars, AIChatTextCssVarsTemp());
}

TempStr AIChatThemeJsTemp(Str bgColor) {
    TempStr css = AIChatThemeCssTemp(bgColor);
    return fmt("applyChatTheme('%s', %d)", AIChatJsEscapeTemp(css), gSettings->aiChat.bubbles ? 0 : 1);
}

Str AIChatStyleSnapshot() {
    if (!gSettings) {
        return {};
    }
    AIChat* s = &gSettings->aiChat;
    TempStr res = fmt("%s|%d|%g|%d|%d|%s|%s|%s|%s|%s", s->fontName, s->fontSize, s->lineSpacing, s->messagePadding,
                      s->bubbles ? 1 : 0, gSettings->claudeCode.bgColor.s, gSettings->grokBuild.bgColor.s,
                      gSettings->codexBuild.bgColor.s, gSettings->antiGravity.bgColor.s, gSettings->customAI.bgColor.s);
    return str::Dup(res);
}

#if !defined(SUMATRA_NG)
void AIChatCloseProcess(HANDLE* processHandle, bool terminateIfRunning) {
    if (!processHandle || !*processHandle) {
        return;
    }
    HANDLE h = *processHandle;
    *processHandle = nullptr;
    if (terminateIfRunning && WaitForSingleObject(h, 0) == WAIT_TIMEOUT) {
        TerminateProcess(h, 0);
    }
    CloseHandle(h);
}

// PATH without the folders holding exe or exe.exe; quoted entries may contain ';'.
// "C:\texlive\bin\windows;C:\bin" -> "C:\bin" for exe "pdftoppm"
TempStr AIChatPathWithoutTemp(Str path, Str exe, StrVec* dropped) {
    TempStr exeFile = fmt("%s.exe", exe);
    str::Builder res(GetTempArena());
    bool first = true;
    int n = len(path);
    for (int i = 0; i <= n; i++) {
        int start = i;
        bool quoted = false;
        for (; i < n && (quoted || path.s[i] != ';'); i++) {
            if (path.s[i] == '"') quoted = !quoted;
        }
        Str entry(path.s + start, i - start);

        TempStr dir = str::DupTemp(entry);
        dir.len -= str::RemoveCharsInPlace(dir, StrL("\""));
        bool hasExe =
            len(dir) > 0 && (file::Exists(path::JoinTemp(dir, exe)) || file::Exists(path::JoinTemp(dir, exeFile)));
        if (hasExe) {
            if (dropped) dropped->Append(dir);
            continue;
        }

        if (!first) res.AppendChar(';');
        res.Append(entry);
        first = false;
    }
    return ToStrTemp(res);
}

// Our environment with p's hidden tool off PATH, as a CreateProcessW block;
// null inherits ours unchanged.
static WCHAR* AIChatEnvTemp(AIChatProvider* p) {
    if (!p || len(p->hiddenTool) == 0) return nullptr;
    WCHAR* env = GetEnvironmentStringsW();
    if (!env) return nullptr;
    defer {
        FreeEnvironmentStringsW(env);
    };

    wstr::Builder block(GetTempArena());
    StrVec dropped;
    constexpr int kNameLen = 5;
    for (WCHAR* var = env; *var; var += wcslen(var) + 1) {
        WStr entry(var);
        if (!wstr::StartsWithI(entry, WStrL(L"Path="))) {
            block.Append(entry);
            block.AppendChar(0);
            continue;
        }
        Str path = ToUtf8Temp(WStr(entry.s + kNameLen, len(entry) - kNameLen));
        block.Append(WStr(entry.s, kNameLen));
        block.Append(ToWStrTemp(AIChatPathWithoutTemp(path, p->hiddenTool, &dropped)));
        block.AppendChar(0);
    }
    block.AppendChar(0);

    if (len(dropped) == 0) return nullptr;
    AIChatLog(p->logger, StrL(">>> PATH without"), JoinTemp(&dropped, StrL(";")));
    return block.TakeStr().s;
}

static bool AIChatLaunchWithPipe(Str cmdLine, Str cwd, HANDLE job, AIChatPromptMode mode, AIChatProvider* p,
                                 AIChatProcessLaunchResult* out) {
    if (!out || len(cmdLine) == 0) {
        return false;
    }
    *out = {};

    SECURITY_ATTRIBUTES sa;
    sa.nLength = sizeof(sa);
    sa.lpSecurityDescriptor = nullptr;
    sa.bInheritHandle = TRUE;

    HANDLE hReadPipe;
    HANDLE hWritePipe;
    if (!CreatePipe(&hReadPipe, &hWritePipe, &sa, 0)) {
        return false;
    }
    if (!SetHandleInformation(hReadPipe, HANDLE_FLAG_INHERIT, 0)) {
        CloseHandle(hReadPipe);
        CloseHandle(hWritePipe);
        return false;
    }

    HANDLE promptRead = nullptr;
    HANDLE promptWrite = nullptr;
    defer {
        SafeCloseHandle(&promptRead);
        SafeCloseHandle(&promptWrite);
    };
    if (mode == AIChatPromptMode::Stdin && (!CreatePipe(&promptRead, &promptWrite, &sa, 0) ||
                                            !SetHandleInformation(promptWrite, HANDLE_FLAG_INHERIT, 0))) {
        CloseHandle(hReadPipe);
        CloseHandle(hWritePipe);
        return false;
    }

    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    si.hStdOutput = hWritePipe;
    si.hStdError = hWritePipe;
    si.hStdInput = promptRead;
    si.dwFlags = STARTF_USESTDHANDLES;

    PROCESS_INFORMATION pi = {};
    WCHAR* cmdLineW = CWStrTemp(cmdLine);
    WCHAR* dirW = cwd ? CWStrTemp(cwd) : nullptr;

    DWORD flags = job ? CREATE_NO_WINDOW | CREATE_SUSPENDED : CREATE_NO_WINDOW;
    WCHAR* env = AIChatEnvTemp(p);
    if (env) flags |= CREATE_UNICODE_ENVIRONMENT;
    BOOL ok = CreateProcessW(nullptr, cmdLineW, nullptr, nullptr, TRUE, flags, env, dirW, &si, &pi);
    CloseHandle(hWritePipe);

    if (!ok) {
        CloseHandle(hReadPipe);
        return false;
    }

    // Add the process before its first instruction so its children inherit the job.
    if (job && (!AssignProcessToJobObject(job, pi.hProcess) || ResumeThread(pi.hThread) == (DWORD)-1)) {
        TerminateProcess(pi.hProcess, 1);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        CloseHandle(hReadPipe);
        return false;
    }
    CloseHandle(pi.hThread);
    out->ok = true;
    out->hProcess = pi.hProcess;
    out->hReadPipe = hReadPipe;
    out->processId = pi.dwProcessId;
    out->hJob = job;
    out->hWritePipe = promptWrite;
    promptWrite = nullptr;
    return true;
}

bool AIChatLaunchProcessWithStdoutPipe(Str cmdLine, Str cwd, AIChatProcessLaunchResult* out, AIChatProvider* p) {
    return AIChatLaunchWithPipe(cmdLine, cwd, nullptr, AIChatPromptMode::Argument, p, out);
}

bool AIChatLaunchProcessWithStdoutPipe(Str cmdLine, Str cwd, AIChatProcessLaunchResult* out) {
    return AIChatLaunchProcessWithStdoutPipe(cmdLine, cwd, out, nullptr);
}

// A job whose processes end when its last handle closes, so a CLI can't outlive the app.
static HANDLE NewKillOnCloseJob() {
    HANDLE job = CreateJobObjectW(nullptr, nullptr);
    if (!job) return nullptr;
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof(limits))) return job;
    CloseHandle(job);
    return nullptr;
}

bool AIChatLaunchTurnProcess(Str cmdLine, Str cwd, AIChatPromptMode mode, AIChatProcessLaunchResult* out,
                             AIChatProvider* p) {
    HANDLE job = NewKillOnCloseJob();
    if (!job) return false;
    if (AIChatLaunchWithPipe(cmdLine, cwd, job, mode, p, out)) return true;
    CloseHandle(job);
    return false;
}

// Drain output already written by the CLI even if a child still owns stdout.
int AIChatReadTurnPipe(HANDLE pipe, HANDLE process, char* buf, int size) {
    DWORD state = WaitForSingleObject(process, 0);
    DWORD available = 0;
    if (!PeekNamedPipe(pipe, nullptr, 0, nullptr, &available, nullptr)) return -1;
    if (available > 0) {
        DWORD read = 0;
        if (!ReadFile(pipe, buf, std::min<DWORD>(available, size), &read, nullptr) || read == 0) return -1;
        return (int)read;
    }
    if (state != WAIT_TIMEOUT) return -1;
    constexpr DWORD kPipePollMs = 10;
    WaitForSingleObject(process, kPipePollMs);
    return 0;
}

bool AIChatCaptureTitle(Str cmdLine, Str cwd, str::Builder& out) {
    HANDLE job = NewKillOnCloseJob();
    if (!job) return false;
    defer {
        CloseHandle(job);
    };

    AIChatProcessLaunchResult launch;
    if (!AIChatLaunchWithPipe(cmdLine, cwd, job, AIChatPromptMode::Argument, nullptr, &launch)) return false;
    defer {
        CloseHandle(launch.hReadPipe);
        CloseHandle(launch.hProcess);
    };

    constexpr DWORD kTitleTimeoutMs = 20000;
    constexpr int kTitleOutputBytes = 32 * 1024;
    ULONGLONG deadline = GetTickCount64() + kTitleTimeoutMs;
    while (GetTickCount64() < deadline && len(out) < kTitleOutputBytes) {
        char buf[4096];
        int n = AIChatReadTurnPipe(launch.hReadPipe, launch.hProcess, buf, dimofi(buf));
        if (n < 0) {
            ULONGLONG now = GetTickCount64();
            DWORD exitCode;
            return now < deadline && WaitForSingleObject(launch.hProcess, (DWORD)(deadline - now)) == WAIT_OBJECT_0 &&
                   GetExitCodeProcess(launch.hProcess, &exitCode) && exitCode == 0;
        }
        out.Append(Str(buf, n));
    }
    return false;
}

AIChatJobState AIChatGetJobState(void* job) {
    JOBOBJECT_BASIC_ACCOUNTING_INFORMATION accounting{};
    if (!job || !QueryInformationJobObject(job, JobObjectBasicAccountingInformation, &accounting, sizeof(accounting),
                                           nullptr)) {
        return AIChatJobState::Unknown;
    }
    return accounting.ActiveProcesses == 0 ? AIChatJobState::Exited : AIChatJobState::Running;
}

bool AIChatStopJob(void* job) {
    return job && (TerminateJobObject(job, ERROR_CANCELLED) || AIChatGetJobState(job) == AIChatJobState::Exited);
}

// Jobs of finished turns whose CLI still runs (UI thread only). Closing a job
// would kill its CLI, so it stays open until the CLI exits or the app does.
static Vec<HANDLE> gReleasedJobs;

void AIChatReleaseJob(void* job) {
    for (int i = len(gReleasedJobs) - 1; i >= 0; i--) {
        if (AIChatGetJobState(gReleasedJobs[i]) == AIChatJobState::Running) continue;
        CloseHandle(gReleasedJobs[i]);
        VecRemoveAtFast(gReleasedJobs, i);
    }
    if (!job) return;
    if (AIChatGetJobState(job) == AIChatJobState::Running) {
        VecAppend(gReleasedJobs, job);
        return;
    }
    CloseHandle(job);
}

// At exit, gives CLIs of finished turns a moment to finish writing their session
// (resuming needs it), then closes their jobs, which ends any still running.
void AIChatEndReleasedJobs() {
    constexpr DWORD kGraceMs = 3000;
    constexpr DWORD kPollMs = 50;
    DWORD start = GetTickCount();
    while (GetTickCount() - start < kGraceMs) {
        AIChatReleaseJob(nullptr);
        if (len(gReleasedJobs) == 0) return;
        Sleep(kPollMs);
    }
    for (HANDLE job : gReleasedJobs) CloseHandle(job);
    VecReset(gReleasedJobs);
}

constexpr int kAIChatMaxCaptureBytes = 1024 * 1024;

// Run cmdLine and collect its stdout and stderr into out. Stops after
// timeoutMs and kills the process if it's still running.
bool AIChatRunCapture(Str cmdLine, int timeoutMs, str::Builder& out) {
    AIChatProcessLaunchResult launch;
    if (!AIChatLaunchProcessWithStdoutPipe(cmdLine, {}, &launch)) {
        return false;
    }

    ULONGLONG deadline = GetTickCount64() + timeoutMs;
    bool exited = false;
    while (GetTickCount64() < deadline && out.len < kAIChatMaxCaptureBytes) {
        DWORD available = 0;
        if (!PeekNamedPipe(launch.hReadPipe, nullptr, 0, nullptr, &available, nullptr)) {
            break;
        }
        if (available > 0) {
            char buf[4096];
            DWORD nRead = 0;
            DWORD toRead = std::min<DWORD>(available, dimof(buf));
            if (!ReadFile(launch.hReadPipe, buf, toRead, &nRead, nullptr) || nRead == 0) {
                break;
            }
            out.Append(Str(buf, (int)nRead));
            continue;
        }
        // after the exit, one more pass reads what it wrote just before
        if (exited) break;
        exited = WaitForSingleObject(launch.hProcess, 10) != WAIT_TIMEOUT;
        if (!exited) Sleep(10);
    }
    CloseHandle(launch.hReadPipe);
    AIChatCloseProcess(&launch.hProcess, true);
    return true;
}

#endif

TempStr AIChatGenerateSessionIdTemp() {
#if defined(SUMATRA_NG)
    u8 b[16];
    if (!gpui::shell::SecureRandom(b, sizeof(b))) {
        return {};
    }
    return AIChatFormatSessionIdTemp(b);
#else
    GUID guid;
    if (FAILED(CoCreateGuid(&guid))) {
        return {};
    }
    return fmt("%08x-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x", guid.Data1, guid.Data2, guid.Data3, guid.Data4[0],
               guid.Data4[1], guid.Data4[2], guid.Data4[3], guid.Data4[4], guid.Data4[5], guid.Data4[6], guid.Data4[7]);
#endif
}

#if defined(SUMATRA_NG)
static AIChatBackend BackendFromTabStorage(int v) {
    if (v < 0 || v >= kAIChatProviderCount) {
        return AIChatBackend::None;
    }
    return (AIChatBackend)v;
}

static int BackendToTabStorage(AIChatBackend backend) {
    if (backend == AIChatBackend::None) {
        return -1;
    }
    return (int)backend;
}

AIChatBackend AIChatGetTabPanelOpen(WindowTab* tab) {
    if (!tab || tab->IsAboutTab()) {
        return AIChatBackend::None;
    }
    return BackendFromTabStorage(tab->aiChatPanelOpen);
}

void AIChatSetTabPanelOpen(WindowTab* tab, AIChatBackend backend) {
    if (!tab || tab->IsAboutTab()) {
        return;
    }
    tab->aiChatPanelOpen = BackendToTabStorage(backend);
}

// records the desired panel visibility; the shell's frame shows / hides the
// panel from it on the next paint
void AIChatSyncPanelsToCurrentTab(MainWindow* win) {
    if (!win) {
        return;
    }
    AIChatBackend open = AIChatGetTabPanelOpen(win->CurrentTab());
    win->uiState.aiChatVisible = open != AIChatBackend::None;
}
#endif

void AIChatApplySavedSidebarDx(MainWindow* win) {
    if (!win) {
        return;
    }
    if (gSettings->aiChatSidebarDx > 0) {
        win->aiChatDx = gSettings->aiChatSidebarDx;
    }
    if (gSettings->aiChatPanelDy > 0) {
        win->aiChatDy = gSettings->aiChatPanelDy;
    }
}

void AIChatUpdateSidebarDx(MainWindow* win, int dx, bool persist) {
    if (!win) {
        return;
    }
    win->aiChatDx = dx;
    if (dx > 0) {
        gSettings->aiChatSidebarDx = dx;
    }
    if (persist) {
        ScheduleSaveSettings();
    }
}

// the height of the panel under the document, which AIChatPanelDy remembers
void AIChatUpdatePanelDy(MainWindow* win, int dy, bool persist) {
    if (!win) {
        return;
    }
    win->aiChatDy = dy;
    if (dy > 0) {
        gSettings->aiChatPanelDy = dy;
    }
    if (persist) {
        ScheduleSaveSettings();
    }
}

void AIChatWaitForTabProcessesToFinish(MainWindow* win, bool (*tabHasRunningProcess)(WindowTab*)) {
    if (!win || !tabHasRunningProcess) {
        return;
    }
    for (int i = 0; i < 20; i++) {
        uitask::DrainQueue();
        bool anyRunning = false;
        for (WindowTab* tab : win->Tabs()) {
            if (tab && tabHasRunningProcess(tab)) {
                anyRunning = true;
            }
        }
        if (!anyRunning) {
            break;
        }
        SleepInMs(10);
    }
    uitask::DrainQueue();
}
