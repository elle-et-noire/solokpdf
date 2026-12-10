/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

// Claude Code provider for the AI chat sidebar (see AIChatPanel.cpp)

#include "base/Base.h"
#include "base/CmdLineArgs.h"
#include "base/File.h"
#include "base/JsonParser.h"

#include "gui/UIModels.h"

#include "Settings.h"
#include "AppSettings.h"
#if !defined(SUMATRA_NG)
#include "SumatraPDF.h"
#endif
#include "Translations.h"

#include "AIChatTypes.h"
#include "AIChatCommon.h"
#include "AIChatPanel.h"

#include "SumatraLog.h"

static bool gClaudeExecutableSearched = false;
static Str gClaudeExecutablePath;

static TempStr FindClaudeExecutableTemp() {
    if (gClaudeExecutableSearched) {
        return gClaudeExecutablePath;
    }
    gClaudeExecutableSearched = true;

    StrVec candidates;
    TempStr userProfile = AIChatHomeDirTemp();
    if (len(userProfile) > 0) {
#if OS_WIN
        candidates.Append(fmt("%s\\.local\\bin\\claude.exe", userProfile));
        candidates.Append(fmt("%s\\AppData\\Local\\Programs\\claude-code\\claude.exe", userProfile));
        candidates.Append(fmt("%s\\AppData\\Roaming\\npm\\claude.cmd", userProfile));
#else
        candidates.Append(path::JoinTemp(userProfile, StrL(".local/bin/claude")));
#endif
    }
    gClaudeExecutablePath = str::Dup(AIChatFindExecutableTemp(candidates, StrL("claude.exe"), StrL("claude")));
    return gClaudeExecutablePath;
}

static Mutex gClaudeCodeLogMutex;
static AIChatLogger gClaudeCodeLogger = {&gClaudeCodeLogMutex, StrL("claude-code-log.txt"), StrL("claude-code")};

// --- Session history ---

// Compute the encoded project dir path that Claude uses:
// E:\foo_bar -> E--foo-bar (: removed, \ -> -, _ -> -)
TempStr AIChatEncodeSessionDirTemp(Str dir) {
    str::Builder buf;
    for (int i = 0; i < len(dir); i++) {
        char c = dir.s[i];
        if (c == ':' || c == '\\' || c == '/' || c == '_' || c == ' ') {
            buf.AppendChar('-');
        } else {
            buf.AppendChar(c);
        }
    }
    // remove trailing dash if present
    if (len(buf) > 0 && buf.LastChar() == '-') {
        buf.RemoveLast();
    }
    return ToStrTemp(buf);
}

// Extract user message text from a JSON line.
// Handles both "content":"string" and "content":[{"type":"text","text":"..."}] formats.
TempStr AIChatExtractUserTextTemp(Str line) {
    if (!str::Contains(line, StrL("\"role\":\"user\""))) {
        return {};
    }
    // skip tool_result messages (they have role:user but contain tool output, not user text)
    if (str::Contains(line, StrL("\"tool_result\""))) {
        return {};
    }
    // try string format: "content":"text"
    if (str::Contains(line, StrL("\"content\":\""))) {
        TempStr content = AIChatJsonStrTemp(line, StrL("content"));
        if (!str::Contains(content, StrL("<command-"))) {
            return content;
        }
    }
    // try array format: "content":[{"type":"text","text":"..."}]
    if (str::Contains(line, StrL("\"content\":["))) {
        // find the text field inside the first text block
        bool hasText =
            str::Contains(line, StrL("\"type\":\"text\",\"text\":\"")) || str::Contains(line, StrL("\"text\":\""));
        if (hasText) {
            TempStr text = AIChatJsonStrTemp(line, StrL("text"));
            if (!str::Contains(text, StrL("<command-"))) {
                return text;
            }
        }
    }
    return {};
}

// Read the first user message from a session JSONL as description
Str AIChatSessionDescription(Str sessionPath) {
    AIChatJsonlReader jsonl(sessionPath);
    if (jsonl.IsEmpty()) {
        return str::Dup(StrL("(empty)"));
    }
    Str line;
    while (jsonl.Next(line)) {
        TempStr userText = AIChatExtractUserTextTemp(line);
        if (userText) {
#if !defined(SUMATRA_NG)
            userText = AIChatQuestionTemp(userText, nullptr);
#endif
            return str::Dup(userText);
        }
    }
    return str::Dup(StrL("(no description)"));
}

static TempStr ClaudeToolLabelTemp(Str line, Str& details) {
    Str tool;
    if (!str::Cut(line, StrL("\"type\":\"tool_use\""), nullptr, &tool)) return {};
    TempStr name = AIChatJsonStrTemp(tool, StrL("name"));
    if (len(name) == 0) return {};
    details = AIChatJsonStrTemp(tool, StrL("file_path"));
    if (len(details) == 0) details = AIChatJsonStrTemp(tool, StrL("command"));
    if (len(details) == 0) details = AIChatJsonStrTemp(tool, StrL("pattern"));
    return fmt("Tool: %s", name);
}

static TempStr ClaudeErrorTemp(Str line) {
    json::Reader reader(line);
    Str message;
    for (json::Value& v : reader) {
        if (v.type != json::Type::String) continue;
        if (json::PathMatch(v.path, StrL("/errors"), StrL("i0"))) return v.value;
        if (json::PathMatch(v.path, StrL("/error")) || json::PathMatch(v.path, StrL("/result"))) message = v.value;
    }
    return message ? message : StrL("Claude Code could not complete the response. Check the Claude Code CLI log.");
}

#if !defined(SUMATRA_NG)
static void ClaudePostUsage(Str line, AIChatStreamCtx* ctx) {
    json::Reader reader(line);
    i64 context = -1, limit = -1, input = -1, cached = 0;
    for (auto& value : reader) {
        if (value.type == json::Type::String && json::PathMatch(value.path, StrL("/parent_tool_use_id"))) return;
        if (value.type != json::Type::Number) continue;
        if (json::PathMatch(value.path, StrL("/context_usage"), StrL("/total_tokens")))
            context = AIChatTokenCount(value.value);
        if (json::PathMatch(value.path, StrL("/context_usage"), StrL("/raw_max_tokens")))
            limit = AIChatTokenCount(value.value);
        if (json::PathMatch(value.path, StrL("/message"), StrL("/usage"), StrL("/input_tokens")))
            input = AIChatTokenCount(value.value);
        if (json::PathMatch(value.path, StrL("/message"), StrL("/usage"), StrL("/cache_read_input_tokens")) ||
            json::PathMatch(value.path, StrL("/message"), StrL("/usage"), StrL("/cache_creation_input_tokens"))) {
            i64 tokens = AIChatTokenCount(value.value);
            if (tokens > 0) cached += tokens;
        }
    }
    if (!reader.Ok()) return;
    if (limit > 0 && context >= 0)
        AIChatPostUsage(ctx, context, limit);
    else if (input >= 0)
        AIChatPostUsage(ctx, input + cached);
}
#endif

// Load conversation history from a session's JSONL file
void AIChatLoadSessionHistory(MainWindow* win, Str sessionPath) {
    AIChatJsonlReader jsonl(sessionPath);
    Str line;
    while (jsonl.Next(line)) {
        TempStr userText = AIChatExtractUserTextTemp(line);
        if (userText) {
#if !defined(SUMATRA_NG)
            Str sources;
            userText = AIChatQuestionTemp(userText, &sources);
#endif
            AIChatHistoryAddUser(win, userText);
#if !defined(SUMATRA_NG)
            if (sources) AIChatHistoryPageSource(win, sources);
#endif
            continue;
        }
        if (!str::Contains(line, StrL("\"role\":\"assistant\"")) ||
            str::Contains(line, StrL("\"type\":\"thinking\""))) {
            continue;
        }
        if (str::Contains(line, StrL("\"type\":\"text\""))) {
            TempStr text = AIChatJsonStrTemp(line, StrL("text"));
            if (len(text) > 0) {
                AIChatHistoryAppendText(win, text);
                AIChatHistoryFlushBlock(win);
            }
        }
        Str details;
        Str label = ClaudeToolLabelTemp(line, details);
        if (label) AIChatHistoryAddTool(win, label, details);
    }
}

static const Str kClaudeSessionRoots[] = {StrL(".claude/projects")};

#if !defined(SUMATRA_NG)
static TempStr ClaudeDocFileTemp(Str id) {
    return AIChatSessionFileTemp(StrL("claude-sessions"), id, StrL(".document"));
}

static TempStr ClaudeTitleFileTemp(Str id) {
    return AIChatSessionFileTemp(StrL("claude-sessions"), id, StrL(".name"));
}

TempStr ClaudeSavedTitleTemp(Str id) {
    Str path = ClaudeTitleFileTemp(id);
    if (len(path) == 0) return {};
    Str saved = file::ReadFile(path);
    TempStr title = str::DupTemp(saved);
    str::Free(saved);
    return title;
}

void RecordClaudeSession(Str id, Str document, Str title) {
    Str path = ClaudeDocFileTemp(id);
    if (len(path) == 0 || file::Exists(path) || !HasPermission(Perm::SavePreferences)) return;
    if (!AIChatSaveSessionFile(path, AIChatDocKeyTemp(document))) {
        logf("Could not save Claude Code session\n");
        return;
    }
    if (title && !AIChatSaveSessionFile(ClaudeTitleFileTemp(id), title)) {
        logf("Could not save Claude Code session title\n");
    }
}

void AppendClaudeChatImage(str::Builder& blocks, Str png) {
    blocks.Append(
        StrL(",{\"type\":\"image\",\"source\":{\"type\":\"base64\",\"media_type\":\"image/png\",\"data\":\""));
    str::AppendBase64(blocks, (const u8*)png.s, len(png));
    blocks.Append(StrL("\"}}"));
}

void BuildClaudeChatPrompt(str::Builder& out, Str prompt, Str blocks) {
    out.Append(StrL("{\"type\":\"user\",\"parent_tool_use_id\":null,\"message\":{\"role\":\"user\",\"content\":["));
    out.Append(fmt("{\"type\":\"text\",\"text\":\"%s\"}", json::EscapeStrTemp(prompt)));
    out.Append(blocks);
    out.Append(StrL("]}}"));
}

TempStr ClaudeInterruptTemp() {
    return fmt("{\"type\":\"control_request\",\"request_id\":\"%s\",\"request\":{\"subtype\":\"interrupt\"}}\n",
               AIChatGenerateSessionIdTemp());
}
#endif

static constexpr Str kClaudePermissionModes[] = {StrL("settings"), StrL("auto"), StrL("bypassPermissions")};

AIChatApproval GetClaudeChatPermission() {
    const auto& settings = gSettings->claudeCode;
    if (len(settings.permissionMode) == 0 && settings.skipPermissions) return AIChatApproval::Bypass;
    for (int i = 0; i < dimof(kClaudePermissionModes); i++) {
        if (str::Eq(settings.permissionMode, kClaudePermissionModes[i])) return (AIChatApproval)i;
    }
    return AIChatApproval::Settings;
}

void SetClaudeChatPermission(AIChatApproval mode) {
    auto& settings = gSettings->claudeCode;
    str::ReplaceWithCopy(&settings.permissionMode, kClaudePermissionModes[(int)mode]);
    settings.skipPermissions = mode == AIChatApproval::Bypass;
}

// --- The provider ---

struct ClaudeCodeProvider : AIChatProvider {
    ClaudeCodeProvider() {
        backend = AIChatBackend::Claude;
        logger = &gClaudeCodeLogger;
        name = StrL("Claude Code");
        exeName = StrL("claude");
        virtualHost = StrL("https://sumatrapdf.claude/");
        docUri = StrL("/AI-Chat-with-document#claude-code");
        defaultModel = StrL("opus");
        optionItems = "Low\0Medium\0High\0XHigh\0Max\0";
        optionCount = 5;
        optionDefault = 1;
        checkboxLabel = StrL("Skip Permissions");
        generatesSessionId = true;
        // claude emits result before the process exits; don't wait for EOF
        terminateOnFinish = true;
#if !defined(SUMATRA_NG)
        // Claude's Read reports readable PDFs as password-protected when it renders them with pdftoppm
        hiddenTool = StrL("pdftoppm");
#endif
    }

    TempStr TitleTemp() override { return str::DupTemp(Tr("Claude chat")); }

    TempStr NotInstalledInstructionTemp() override {
        return str::DupTemp(Tr("Install Claude Code to use this feature."));
    }

    TempStr FindExecutableTemp() override { return FindClaudeExecutableTemp(); }

    void BuildModelsList(StrVec& models) override {
        models.Reset();
        AIChatAppendModelUnique(models, StrL("default"));
        AIChatAppendModelUnique(models, StrL("best"));
        AIChatAppendModelUnique(models, StrL("sonnet"));
        AIChatAppendModelUnique(models, StrL("opus"));
        AIChatAppendModelUnique(models, StrL("haiku"));
        AIChatAppendModelUnique(models, StrL("sonnet[1m]"));
        AIChatAppendModelUnique(models, StrL("opus[1m]"));
        AIChatAppendModelUnique(models, StrL("opusplan"));
        AIChatAppendModels(models, gSettings->claudeCode.models);
    }

    Str GetModel() override { return gSettings->claudeCode.model; }
    void SetModel(Str model) override { str::ReplaceWithCopy(&gSettings->claudeCode.model, model); }
    // Max was saved as 3 before XHigh was added to the menu.
    static int SwapEffortOrder(int option) {
        constexpr int kOldMax = 3;
        constexpr int kNewMax = 4;
        if (option == kOldMax) return kNewMax;
        if (option == kNewMax) return kOldMax;
        return option;
    }
    int GetOption() override { return SwapEffortOrder(gSettings->claudeCode.effort); }
    void SetOption(int option) override { gSettings->claudeCode.effort = SwapEffortOrder(option); }
    bool GetFlag() override { return GetClaudeChatPermission() == AIChatApproval::Bypass; }
    void SetFlag(bool flag) override {
        if (flag != GetFlag()) {
            SetClaudeChatPermission(flag ? AIChatApproval::Bypass : AIChatApproval::Settings);
        }
    }
    Str GetBgColor() override { return gSettings->claudeCode.bgColor.s; }

    void CollectSessions(Str dir, Vec<AIChatSessionInfo>& sessions) override {
        AIChatCollectProjectSessions(dir, kClaudeSessionRoots, dimof(kClaudeSessionRoots), sessions);
    }

#if !defined(SUMATRA_NG)
    void CollectDocSessions(Str document, Vec<AIChatSessionInfo>& sessions) override {
        Str dir = AIChatPageWorkDirTemp(document);
        CollectSessions(dir, sessions);
        CollectSessions(path::GetDirTemp(document), sessions);

        Str documentKey = AIChatDocKeyTemp(document);
        for (int i = len(sessions) - 1; i >= 0; i--) {
            AIChatSessionInfo& session = sessions[i];
            Str path = ClaudeDocFileTemp(session.sessionId);
            Str key = path ? file::ReadFile(path) : Str{};
            bool hasKey = len(key) > 0;
            bool matches = str::Eq(key, documentKey);
            str::Free(key);
            if (hasKey && !matches) {
                session.Free();
                VecRemoveAt(sessions, i);
                continue;
            }
            // The attachment-only working directory is already specific to this PDF.
            session.folderHistory = !hasKey && !path::IsSame(session.project, dir);
            if (Str title = ClaudeSavedTitleTemp(session.sessionId)) {
                str::ReplaceWithCopy(&session.display, title);
            }
        }
    }

    bool LoadPageSessionHistory(MainWindow* win, Str id, Str document) override {
        Str path = PageSessionPathTemp(id, AIChatPageWorkDirTemp(document));
        if (len(path) == 0) return false;
        AIChatLoadSessionHistory(win, path);
        return true;
    }

    static TempStr PageSessionPathTemp(Str id, Str dir) {
        return AIChatFindProjectSessionTemp(dir, id, kClaudeSessionRoots, dimof(kClaudeSessionRoots));
    }
#endif

    void LoadSessionHistory(MainWindow* win, Str sessionId, Str dir) override {
        TempStr path = AIChatFindProjectSessionTemp(dir, sessionId, kClaudeSessionRoots, dimof(kClaudeSessionRoots));
        if (path) {
            AIChatLoadSessionHistory(win, path);
        }
    }

    TempStr BuildCmdLineTemp(const AIChatCmdArgs& args) override {
        Str efforts[] = {StrL("low"), StrL("medium"), StrL("high"), StrL("xhigh"), StrL("max")};
        Str permsFlag;
        if (args.permissions.approval == AIChatApproval::Auto) permsFlag = StrL("--permission-mode auto");
        if (args.permissions.approval == AIChatApproval::Bypass) permsFlag = StrL("--dangerously-skip-permissions");
        Str sessionName = args.filePath ? path::GetBaseNameTemp(args.filePath) : StrL("SolokPDF conversation");
        bool pageContext = args.promptMode == AIChatPromptMode::Stdin;
        Str sysPrompt = pageContext
                            ? StrL(
                                  "Use the PDF pages supplied by SolokPDF when available. "
                                  "If more pages are needed, ask the user to attach them. "
                                  "If no pages are attached, use the supplied PDF path when available and permitted.")
                            : fmt("The user is currently reading the file: %s", args.filePath);
        Str prompt = pageContext ? Str{} : QuoteCmdLineArgTemp(args.escapedInput);
        Str resume = args.sessionId;
#if !defined(SUMATRA_NG)
        if (pageContext) prompt = StrL("--input-format stream-json");
        if (pageContext && !args.isNewSession && args.filePath) {
            Str other = args.pageContextOnly ? path::GetDirTemp(args.filePath) : AIChatPageWorkDirTemp(args.filePath);
            if (Str transcript = PageSessionPathTemp(resume, other)) resume = transcript;
        }
#endif
        if (args.isNewSession) {
            return fmt(
                "%s -p --verbose --model %s --effort %s --output-format stream-json %s --session-id %s "
                "--name %s --append-system-prompt %s %s",
                QuoteCmdLineArgTemp(args.exePath), QuoteCmdLineArgTemp(args.model), efforts[args.option], permsFlag,
                args.sessionId, QuoteCmdLineArgTemp(sessionName), QuoteCmdLineArgTemp(sysPrompt), prompt);
        }
        return fmt(
            "%s -p --verbose --model %s --effort %s --output-format stream-json %s --resume %s "
            "--append-system-prompt %s %s",
            QuoteCmdLineArgTemp(args.exePath), QuoteCmdLineArgTemp(args.model), efforts[args.option], permsFlag,
            QuoteCmdLineArgTemp(resume), QuoteCmdLineArgTemp(sysPrompt), prompt);
    }

#if !defined(SUMATRA_NG)
    TempStr MakeTitleTemp(Str exe, Str cwd, Str question) override {
        Str cmd =
            fmt("%s -p --safe-mode --model haiku --tools \"\" --disallowedTools \"*\" --strict-mcp-config "
                "--no-session-persistence --max-turns 1 --output-format json %s",
                QuoteCmdLineArgTemp(exe), QuoteCmdLineArgTemp(question));
        str::Builder out;
        if (!AIChatCaptureTitle(cmd, cwd, out)) return {};
        Str result = ToStr(out);
        if (AIChatJsonTopIsTrue(result, StrL("is_error"))) return {};
        return AIChatJsonTopStrTemp(result, StrL("result"));
    }
#endif

    void ParseStreamLine(Str line, AIChatStreamCtx* ctx) override {
        str::TrimWsBoth(line);
        if (str::StartsWithI(line, StrL("error:"))) {
            AIChatPostUpdate(ctx, AIChatUpdateType::Error, line);
            return;
        }
        TempStr eventType = AIChatJsonTopStrTemp(line, StrL("type"));
        if (len(eventType) == 0) {
            return;
        }
        if (str::Eq(eventType, StrL("assistant"))) {
#if !defined(SUMATRA_NG)
            ClaudePostUsage(line, ctx);
#endif
            if (str::Contains(line, StrL("\"type\":\"text\""))) {
                TempStr text = AIChatJsonStrTemp(line, StrL("text"));
                if (len(text) > 0) {
                    AIChatPostUpdate(ctx, AIChatUpdateType::Text, text);
                }
            }
            Str details;
            Str label = ClaudeToolLabelTemp(line, details);
            if (label) AIChatPostUpdate(ctx, AIChatUpdateType::Tool, label, details);
            return;
        }
        if (str::Eq(eventType, StrL("user"))) {
            if (str::Contains(line, StrL("\"tool_use_result\""))) {
                TempStr fp = AIChatJsonStrTemp(line, StrL("filePath"));
                if (fp) {
                    AIChatPostUpdate(ctx, AIChatUpdateType::Tool, StrL("Tool result"), fp);
                }
            }
            return;
        }
        if (str::Eq(eventType, StrL("result"))) {
            TempStr sub = AIChatJsonTopStrTemp(line, StrL("subtype"));
            if (str::StartsWith(sub, StrL("error")) || AIChatJsonTopIsTrue(line, StrL("is_error"))) {
                AIChatPostUpdate(ctx, AIChatUpdateType::Error, ClaudeErrorTemp(line));
            }
            // claude emits result before the process exits; don't wait for EOF
            AIChatPostUpdate(ctx, AIChatUpdateType::Flush, {});
            AIChatPostUpdate(ctx, AIChatUpdateType::Finished, {});
        }
    }
};

static ClaudeCodeProvider gClaudeCodeProvider;

AIChatProvider* GetClaudeCodeProvider() {
    return &gClaudeCodeProvider;
}
