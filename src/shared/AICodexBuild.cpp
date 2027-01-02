/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

// OpenAI Codex provider for the AI chat sidebar (see AIChatPanel.cpp)
// Model discovery also reads the CLI cache on platforms without app-server pipes.

#include "base/Base.h"
#include "base/CmdLineArgs.h"
#include "base/DirScan.h"
#include "base/File.h"
#include "base/JsonParser.h"
#if OS_WIN
#include "base/Win.h"
#endif

#include "gui/UIModels.h"

#include "Version.h"
#include "Settings.h"
#include "AppSettings.h"
#if !defined(SUMATRA_NG)
#include "AppTools.h"
#include "SumatraPDF.h"
#endif
#include "Translations.h"

#include "AIChatTypes.h"
#include "AIChatCommon.h"
#include "AIChatPanel.h"

#include "SumatraLog.h"

static bool gCodexExecutableSearched = false;
static Str gCodexExecutablePath;

static TempStr FindCodexExecutableTemp() {
    if (gCodexExecutableSearched) {
        return gCodexExecutablePath;
    }
    gCodexExecutableSearched = true;
#if OS_WIN && !defined(SUMATRA_NG)
    ChatStartupSpan detection(StrL("codex-executable-search"));
#endif

    StrVec candidates;
    TempStr userProfile = AIChatHomeDirTemp();
    if (len(userProfile) > 0) {
#if OS_WIN
        candidates.Append(fmt("%s\\.codex\\bin\\codex.exe", userProfile));
        candidates.Append(fmt("%s\\.local\\bin\\codex.exe", userProfile));
#else
        candidates.Append(path::JoinTemp(userProfile, StrL(".codex/bin/codex")));
        candidates.Append(path::JoinTemp(userProfile, StrL(".local/bin/codex")));
#endif
    }
    gCodexExecutablePath = str::Dup(AIChatFindExecutableTemp(candidates, StrL("codex.exe"), StrL("codex")));
    return gCodexExecutablePath;
}

static Mutex gCodexBuildLogMutex;
static AIChatLogger gCodexBuildLogger = {&gCodexBuildLogMutex, StrL("gpt-5.5-log.txt"), StrL("gpt-5.5")};
static bool gTriedCodexModels = false;

struct CodexCatalog {
    StrVec models;
    StrVec effortModels;
    StrVec efforts;
};

enum class CatalogSource {
    Cache,
    AppServer
};

static CodexCatalog gCodexCatalog;
static CodexCatalog gCodexAppServerCatalog;

static bool ParseCodexCatalog(Str data, CatalogSource source, CodexCatalog& catalog) {
    bool cache = source == CatalogSource::Cache;
    bool reply = cache;
    bool visible = !cache;
    int index = -1;
    Str model;
    StrVec efforts;
    CodexCatalog parsed;

    auto addModel = [&] {
        if (!visible || len(model) == 0) return;
        AIChatAppendModelUnique(parsed.models, model);
        for (int i = 0; i < len(efforts); i++) {
            parsed.effortModels.Append(model);
            parsed.efforts.Append(efforts[i]);
        }
    };

    json::Reader reader(data);
    for (json::Value& v : reader) {
        StrNode* row = v.path;
        if (cache) {
            if (!row || !str::Eq(row->s, StrL("/models"))) continue;
            row = row->next;
        } else {
            if (v.type == json::Type::Number && json::PathMatch(v.path, StrL("/id"))) {
                reply = str::Eq(v.value, StrL("2"));
            }
            if (!row || !str::Eq(row->s, StrL("/result")) || !row->next || !str::Eq(row->next->s, StrL("/data")))
                continue;
            row = row->next->next;
        }

        int current = json::PathSegIndex(row);
        if (current < 0) continue;
        if (current != index) {
            addModel();
            index = current;
            model = {};
            visible = !cache;
            efforts.Reset();
        }
        StrNode* field = row->next;
        if (v.type == json::Type::String && json::PathMatch(field, cache ? StrL("/slug") : StrL("/model"))) {
            model = v.value;
        } else if (cache && v.type == json::Type::String && json::PathMatch(field, StrL("/visibility"))) {
            visible = str::Eq(v.value, StrL("list"));
        } else if (!cache && v.type == json::Type::Bool && json::PathMatch(field, StrL("/hidden"))) {
            visible = str::Eq(v.value, StrL("false"));
        } else if (v.type == json::Type::String && v.value &&
                   json::PathMatch(field,
                                   cache ? StrL("/supported_reasoning_levels") : StrL("/supportedReasoningEfforts"),
                                   StrL("*"), StrL("/effort"))) {
            efforts.Append(v.value);
        }
    }
    addModel();
    if (!reader.Ok() || !reply || len(parsed.models) == 0) return false;
    catalog = parsed;
    return true;
}

// the line that answers the model-list request (id 2) with its models
static bool ParseCodexModelsResponse(Str output, CodexCatalog& catalog) {
    Str rest = output;
    Str line;
    while (str::NextLine(rest, line, rest)) {
        if (ParseCodexCatalog(line, CatalogSource::AppServer, catalog)) return true;
    }
    return false;
}

#if OS_WIN
constexpr Str kCodexClientInfo =
    StrL("\"clientInfo\":{\"name\":\"" kAppName "\",\"version\":\"" CURR_VERSION_STRA "\"}");

// Ask the authenticated Codex CLI for the same model catalog used by its picker.
// The app-server API is experimental, so every failure leaves the built-in list in use.
static bool QueryCodexModels(Str exePath, CodexCatalog& catalog) {
#if !defined(SUMATRA_NG)
    ChatStartupSpan query(StrL("codex-model-query"));
#endif
    SECURITY_ATTRIBUTES sa = {sizeof(sa), nullptr, TRUE};
    HANDLE hStdoutRead = nullptr;
    HANDLE hStdoutWrite = nullptr;
    HANDLE hStdinRead = nullptr;
    HANDLE hStdinWrite = nullptr;
    auto closeHandle = [](HANDLE& h) {
        if (h) {
            CloseHandle(h);
            h = nullptr;
        }
    };
    if (!CreatePipe(&hStdoutRead, &hStdoutWrite, &sa, 0) ||
        !SetHandleInformation(hStdoutRead, HANDLE_FLAG_INHERIT, 0) || !CreatePipe(&hStdinRead, &hStdinWrite, &sa, 0) ||
        !SetHandleInformation(hStdinWrite, HANDLE_FLAG_INHERIT, 0)) {
        closeHandle(hStdinRead);
        closeHandle(hStdinWrite);
        closeHandle(hStdoutRead);
        closeHandle(hStdoutWrite);
        return false;
    }

    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    si.hStdInput = hStdinRead;
    si.hStdOutput = hStdoutWrite;
    si.hStdError = hStdoutWrite;
    si.dwFlags = STARTF_USESTDHANDLES;

    PROCESS_INFORMATION pi = {};
    TempStr cmdLine = fmt("%s app-server --stdio", QuoteCmdLineArgTemp(exePath));
#if !defined(SUMATRA_NG)
    ChatStartupSpan launch(StrL("codex-process-create"));
#endif
    BOOL created = CreateProcessW(nullptr, CWStrTemp(cmdLine), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr,
                                  nullptr, &si, &pi);
#if !defined(SUMATRA_NG)
    launch.Finish();
#endif
    if (!created) {
        closeHandle(hStdinRead);
        closeHandle(hStdinWrite);
        closeHandle(hStdoutRead);
        closeHandle(hStdoutWrite);
        return false;
    }
    CloseHandle(pi.hThread);
    closeHandle(hStdinRead);
    closeHandle(hStdoutWrite);

    Str request =
        fmt("{\"method\":\"initialize\",\"id\":1,\"params\":{%s}}\n"
            "{\"method\":\"initialized\"}\n"
            "{\"method\":\"model/list\",\"id\":2,\"params\":{\"limit\":100,\"includeHidden\":false}}\n",
            kCodexClientInfo);
#if !defined(SUMATRA_NG)
    ChatStartupSpan protocol(StrL("codex-model-protocol"));
#endif
    DWORD nWritten = 0;
    DWORD requestLen = (DWORD)request.len;
    bool wroteRequest = WriteFile(hStdinWrite, request.s, requestLen, &nWritten, nullptr) && nWritten == requestLen;
    if (!wroteRequest) {
        closeHandle(hStdinWrite);
        TerminateProcess(pi.hProcess, 0);
        CloseHandle(pi.hProcess);
        closeHandle(hStdoutRead);
        return false;
    }

    str::Builder output;
    u64 deadline = GetTickCount64() + 3000;
    while (GetTickCount64() < deadline && output.len < 1024 * 1024) {
        DWORD available = 0;
        if (!PeekNamedPipe(hStdoutRead, nullptr, 0, nullptr, &available, nullptr)) {
            break;
        }
        if (available > 0) {
            char buf[4096];
            DWORD nRead = 0;
            DWORD toRead = std::min<DWORD>(available, dimof(buf));
            if (!ReadFile(hStdoutRead, buf, toRead, &nRead, nullptr) || nRead == 0) {
                break;
            }
            output.Append(Str(buf, (int)nRead));
            if (ParseCodexModelsResponse(ToStr(output), catalog)) {
#if !defined(SUMATRA_NG)
                protocol.Finish();
                ChatStartupMark(StrL("codex-model-received"));
#endif
                closeHandle(hStdinWrite);
                TerminateProcess(pi.hProcess, 0);
                CloseHandle(pi.hProcess);
                closeHandle(hStdoutRead);
                return true;
            }
            continue;
        }
        if (WaitForSingleObject(pi.hProcess, 10) != WAIT_TIMEOUT) {
            break;
        }
        SleepInMs(10);
    }
#if !defined(SUMATRA_NG)
    protocol.Finish();
#endif
    closeHandle(hStdinWrite);
    if (WaitForSingleObject(pi.hProcess, 0) == WAIT_TIMEOUT) {
        TerminateProcess(pi.hProcess, 0);
    }
    CloseHandle(pi.hProcess);
    closeHandle(hStdoutRead);
    return false;
}
#else
static bool QueryCodexModels(Str, CodexCatalog&) {
    return false;
}
#endif

// $CODEX_HOME, ~/.codex by default
static TempStr CodexHomeTemp() {
#if OS_WIN
    TempStr configured = GetEnvVariableTemp(StrL("CODEX_HOME"));
#else
    const char* env = getenv("CODEX_HOME");
    TempStr configured = env ? str::DupTemp(Str(env)) : TempStr();
#endif
    if (len(configured) > 0) {
        return configured;
    }
    return path::JoinTemp(AIChatHomeDirTemp(), StrL(".codex"));
}

// the models the CLI lists, from the catalog it caches
static bool ReadCodexModelsCache(CodexCatalog& catalog) {
    Str data = file::ReadFile(path::JoinTemp(CodexHomeTemp(), StrL("models_cache.json")));
    bool ok = ParseCodexCatalog(data, CatalogSource::Cache, catalog);
    str::Free(data);
    return ok;
}

// turn.failed's error.message, which can itself be the API's JSON error:
// {"type":"error","status":400,"error":{"message":"The 'x' model is not supported"}}
static TempStr CodexErrorMessageTemp(Str line) {
    TempStr message;
    json::Reader reader(line);
    for (json::Value& v : reader) {
        if (v.type == json::Type::String && json::PathMatch(v.path, StrL("/error"), StrL("/message"))) {
            message = str::DupTemp(v.value);
        }
    }
    if (len(message) > 0 && message.s[0] == '{') {
        json::Reader inner(message);
        for (json::Value& v : inner) {
            if (v.type == json::Type::String && json::PathMatch(v.path, StrL("/error"), StrL("/message"))) {
                return str::DupTemp(v.value);
            }
        }
    }
    if (len(message) == 0) {
        return str::DupTemp(StrL("Codex failed without an error message"));
    }
    return message;
}

#if !defined(SUMATRA_NG)
enum class CodexRequest {
    Initialize = 1,
    Thread,
    Turn,
    Interrupt
};

struct CodexChatPipe {
    HANDLE read;
    HANDLE write;
    HANDLE interrupt;
    HANDLE process;
    // null when Codex runs with approval_policy=never
    HANDLE allow = nullptr;
    HANDLE deny = nullptr;
    str::Builder pending;
    bool connected = true;

    bool Send(Str message) {
        DWORD written = 0;
        return WriteFile(write, message.s, len(message), &written, nullptr) && written == (DWORD)len(message);
    }

    bool Request(CodexRequest id, Str method, Str params) {
        return Send(fmt("{\"id\":%d,\"method\":\"%s\",\"params\":%s}\n", (int)id, method, params));
    }

    bool IsInterrupted() const { return WaitForSingleObject(interrupt, 0) == WAIT_OBJECT_0; }

    TempStr ReadLineTemp() {
        Str line;
        if (!str::CutChar(ToStr(pending), '\n', &line, nullptr)) {
            constexpr int kMaxReplyBytes = 8 * 1024 * 1024;
            char buf[4096];
            if (len(pending) >= kMaxReplyBytes) {
                connected = false;
                return {};
            }
            int n = AIChatReadTurnPipe(read, process, buf, sizeofi(buf));
            if (n < 0) {
                connected = false;
                return str::DupTemp(ToStr(pending));
            }
            if (n == 0) return {};
            pending.Append(Str(buf, n));
            if (!str::CutChar(ToStr(pending), '\n', &line, nullptr)) return {};
        }
        Str copy = str::DupTemp(line);
        pending.RemoveAt(0, len(line) + 1);
        return copy;
    }
};

static Str CodexRpcValue(Str line, Str a, Str b = {}, Str c = {}, Str d = {}) {
    json::Reader reader(line);
    for (const auto& v : reader) {
        if (json::PathMatch(v.path, a, b, c, d)) return v.value;
    }
    return {};
}

static Str ReadCodexReply(CodexChatPipe& pipe, CodexRequest id) {
    constexpr u32 kStartupMs = 5000;
    u64 deadline = GetTickCount64() + kStartupMs;
    Str wanted = fmt("%d", (int)id);
    while (pipe.connected && !pipe.IsInterrupted() && GetTickCount64() < deadline) {
        AutoArenaSavepoint saved;
        Str line = pipe.ReadLineTemp();
        if (line && str::Eq(CodexRpcValue(line, StrL("/id")), wanted) &&
            len(CodexRpcValue(line, StrL("/method"))) == 0) {
            return str::Dup(line);
        }
    }
    return {};
}

// " -c windows.sandbox=..." when the user chose a mode; app-server and exec both take it
TempStr CodexConfigArgsTemp(const AIChatPermissions& permissions) {
    if (len(permissions.windowsSandbox) == 0) return str::DupTemp(StrL(""));
    return fmt(" -c %s", QuoteCmdLineArgTemp(fmt("windows.sandbox=\"%s\"", permissions.windowsSandbox)));
}

// Console output as UTF-8: wsl.exe writes UTF-16LE, cmd.exe the OEM code page.
static TempStr ConsoleTextTemp(Str out) {
    // only UTF-16 text has NUL bytes
    if (memchr(out.s, 0, len(out))) return ConsoleTextTemp(ToUtf8Temp(WStr((WCHAR*)out.s, len(out) / 2)));
    bool utf8 = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, out.s, len(out), nullptr, 0) > 0;
    TempStr text = utf8 ? str::DupTemp(out) : strconv::StrToUtf8Temp(out, CP_OEMCP);
    str::TrimWsBoth(text);
    return len(text) ? text : str::DupTemp(StrL("(no output)"));
}

// Runs whoami, wsl -l -v and a read of pdfPath in Codex's sandbox with the
// chat's settings, so the user sees what a turn's commands could reach.
TempStr CodexAccessReportTemp(Str exePath, const AIChatPermissions& permissions, Str pdfPath) {
    constexpr int kTimeoutMs = 60 * 1000;
    TempStr sandbox =
        fmt("%s sandbox -c %s%s --", QuoteCmdLineArgTemp(exePath),
            QuoteCmdLineArgTemp(fmt("sandbox_mode=\"%s\"", permissions.sandbox)), CodexConfigArgsTemp(permissions));
    Str mode = permissions.windowsSandbox ? permissions.windowsSandbox : StrL("Codex config.toml");
    str::Builder report;
    report.Append(fmt("Sandbox: %s, Windows sandbox: %s\n", permissions.sandbox, mode));

    struct Check {
        Str label;
        TempStr command;
    };
    Check checks[] = {
        {StrL("whoami"), StrL("whoami.exe")},
        {StrL("wsl -l -v"), StrL("wsl.exe -l -v")},
        {fmt("read %s", pdfPath), fmt("cmd.exe /d /c copy /b %s NUL", QuoteCmdLineArgTemp(pdfPath))},
    };
    for (const Check& check : checks) {
        if (len(pdfPath) == 0 && str::StartsWith(check.label, StrL("read"))) {
            report.Append(StrL("\nread: no PDF open\n"));
            continue;
        }
        str::Builder out;
        bool ran = AIChatRunCapture(fmt("%s %s", sandbox, check.command), kTimeoutMs, out);
        Str result = ran ? ConsoleTextTemp(ToStr(out)) : StrL("Codex could not be started");
        report.Append(fmt("\n%s:\n%s\n", check.label, result));
    }

    bool wsl = str::StartsWithI(pdfPath, StrL("\\\\wsl.localhost\\")) || str::StartsWithI(pdfPath, StrL("\\\\wsl$\\"));
    if (wsl && str::Eq(permissions.approvalPolicy, kCodexExecApprovalPolicy)) {
        report.Append(
            StrL("\nCodex's sandbox can't read \\\\wsl.localhost. Choose Ask on request: Codex then asks to read "
                 "the PDF outside the sandbox.\n"));
    }
    return ToStrTemp(report);
}

TempStr CodexChatCommandTemp(const AIChatCmdArgs& args) {
    return fmt("%s app-server%s", QuoteCmdLineArgTemp(args.exePath), CodexConfigArgsTemp(args.permissions));
}

static bool InitCodexChat(CodexChatPipe& pipe) {
    if (!pipe.Request(CodexRequest::Initialize, StrL("initialize"),
                      fmt("{%s,\"capabilities\":{\"experimentalApi\":true}}", kCodexClientInfo)))
        return false;
    Str reply = ReadCodexReply(pipe, CodexRequest::Initialize);
    defer {
        str::Free(reply);
    };
    return reply && CodexRpcValue(reply, StrL("/result"), StrL("/userAgent")) &&
           pipe.Send(StrL("{\"method\":\"initialized\"}\n"));
}

constexpr Str kCodexApprovals[] = {StrL("never"), StrL("on-request")};
constexpr Str kCodexUserReviewer = StrL("user");

CodexApproval GetCodexApproval() {
    bool ask = str::Eq(gSettings->codexBuild.approval, kCodexApprovals[(int)CodexApproval::OnRequest]);
    return ask ? CodexApproval::OnRequest : CodexApproval::Never;
}

void SetCodexApproval(CodexApproval approval) {
    str::ReplaceWithCopy(&gSettings->codexBuild.approval, CodexApprovalPolicy(approval));
}

Str CodexApprovalPolicy(CodexApproval approval) {
    return kCodexApprovals[(int)approval];
}

Str CodexSandboxName(int option) {
    constexpr Str names[] = {StrL("read-only"), StrL("workspace-write"), StrL("danger-full-access")};
    if (option < 0 || option >= (int)dimof(names)) return names[0];
    return names[option];
}

static bool StartCodexThread(CodexChatPipe& pipe, const AIChatCmdArgs& args) {
    str::Builder params;
    Str policy = args.permissions.approvalPolicy;
    params.Append(fmt("{\"model\":\"%s\",\"cwd\":\"%s\",\"approvalPolicy\":\"%s\",\"sandbox\":\"%s\"",
                      json::EscapeStrTemp(args.model), json::EscapeStrTemp(args.dir), policy,
                      args.permissions.sandbox));
    // the user answers in the chat, not a reviewer the user's config.toml may name
    if (!str::Eq(policy, kCodexExecApprovalPolicy)) {
        params.Append(fmt(",\"approvalsReviewer\":\"%s\"", kCodexUserReviewer));
    }
    if (args.isNewSession) {
        params.Append(StrL(",\"historyMode\":\"legacy\""));
    } else {
        params.Append(fmt(",\"threadId\":\"%s\",\"excludeTurns\":true", json::EscapeStrTemp(args.sessionId)));
    }
    params.AppendChar('}');
    Str method = args.isNewSession ? StrL("thread/start") : StrL("thread/resume");
    return pipe.Request(CodexRequest::Thread, method, ToStr(params));
}

static bool StartCodexTurn(CodexChatPipe& pipe, Str threadId, const AIChatCmdArgs& args, Str prompt) {
    str::Builder params;
    params.Append(fmt("{\"threadId\":\"%s\",\"input\":[{\"type\":\"text\",\"text\":\"%s\",\"text_elements\":[]}",
                      json::EscapeStrTemp(threadId), json::EscapeStrTemp(prompt)));
    if (args.imagePaths) {
        for (Str path : *args.imagePaths) {
            params.Append(fmt(",{\"type\":\"localImage\",\"path\":\"%s\"}", json::EscapeStrTemp(path)));
        }
    }
    params.AppendChar(']');
    if (args.effort) params.Append(fmt(",\"effort\":\"%s\"", json::EscapeStrTemp(args.effort)));
    params.AppendChar('}');
    return pipe.Request(CodexRequest::Turn, StrL("turn/start"), ToStr(params));
}

// the request's id as sent: a number or a JSON string
static TempStr CodexRequestIdTemp(Str line) {
    json::Reader reader(line);
    for (const auto& v : reader) {
        if (!json::PathMatch(v.path, StrL("/id"))) continue;
        if (v.type == json::Type::String) return fmt("\"%s\"", json::EscapeStrTemp(v.value));
        return str::DupTemp(v.value);
    }
    return {};
}

// The JSON object after key, as sent, e.g. {"fileSystem":{...}} after "permissions":.
// Inside a JSON string that key's quotes would be escaped, so the first match is structural.
static Str CodexObjectAfter(Str line, Str key) {
    Str rest;
    if (!str::Cut(line, key, nullptr, &rest) || len(rest) == 0 || rest.s[0] != '{') return {};
    int depth = 0;
    bool quoted = false;
    for (int i = 0; i < len(rest); i++) {
        char c = rest.s[i];
        if (quoted) {
            if (c == '\\')
                i++;
            else if (c == '"')
                quoted = false;
            continue;
        }
        if (c == '"') quoted = true;
        if (c == '{') depth++;
        if (c == '}' && --depth == 0) return Str(rest.s, i + 1);
    }
    return {};
}

// "read: \\wsl.localhost\...", one line per path a permissions request names
static TempStr CodexPermissionLinesTemp(Str line) {
    str::Builder out;
    Str access;
    json::Reader reader(line);
    for (const auto& v : reader) {
        StrNode* at = v.path;
        if (json::PathMatch(at, StrL("/params"), StrL("/permissions"), StrL("/network"), StrL("/enabled")) &&
            str::Eq(v.value, StrL("true"))) {
            out.Append(StrL("network access\n"));
            continue;
        }
        Str key[6];
        for (int i = 0; i < 6; i++) key[i] = json::PathSegKey(json::PathNth(at, i));
        if (!str::Eq(key[0], StrL("params")) || !str::Eq(key[1], StrL("permissions"))) continue;
        if (!str::Eq(key[2], StrL("fileSystem")) || v.type != json::Type::String) continue;
        // legacy lists: "read": ["C:\\a"], "write": [...]
        if (str::Eq(key[3], StrL("read")) || str::Eq(key[3], StrL("write"))) {
            out.Append(fmt("%s: %s\n", key[3], v.value));
            continue;
        }
        // entries: [{"access":"read","path":{"type":"path","path":"C:\\a"}}], access first
        if (!str::Eq(key[3], StrL("entries"))) continue;
        if (str::Eq(key[5], StrL("access"))) access = v.value;
        bool pathValue =
            str::Eq(key[5], StrL("path")) && !str::Eq(json::PathSegKey(json::PathNth(at, 6)), StrL("type"));
        if (pathValue) out.Append(fmt("%s: %s\n", access ? access : StrL("access"), v.value));
    }
    return ToStrTemp(out);
}

enum class CodexAnswer {
    Allow,
    Deny,
    Cancel,
};

// waits for the user's answer in the chat; Stop or Codex exiting cancels
static CodexAnswer WaitCodexAnswer(CodexChatPipe& pipe) {
    if (!pipe.allow || !pipe.deny) return CodexAnswer::Deny;
    HANDLE handles[] = {pipe.allow, pipe.deny, pipe.interrupt, pipe.process};
    DWORD res = WaitForMultipleObjects(dimof(handles), handles, FALSE, INFINITE);
    if (res == WAIT_OBJECT_0) return CodexAnswer::Allow;
    if (res == WAIT_OBJECT_0 + 1) return CodexAnswer::Deny;
    return CodexAnswer::Cancel;
}

// Codex asks before running a command, changing files or reading beyond its
// sandbox (approval_policy=on-request): the chat shows the request and the
// turn waits for Allow once or Deny. Requests SolokPDF can't answer are refused.
static void AnswerCodexRequest(CodexChatPipe& pipe, Str line, Str method, AIChatStreamCtx& stream) {
    TempStr id = CodexRequestIdTemp(line);
    bool command = str::Eq(method, StrL("item/commandExecution/requestApproval"));
    bool files = str::Eq(method, StrL("item/fileChange/requestApproval"));
    bool permissions = str::Eq(method, StrL("item/permissions/requestApproval"));
    if (!command && !files && !permissions) {
        pipe.Send(fmt("{\"id\":%s,\"error\":{\"code\":-32601,\"message\":\"SolokPDF can't answer %s\"}}\n", id,
                      json::EscapeStrTemp(method)));
        return;
    }

    str::Builder details;
    Str reason = CodexRpcValue(line, StrL("/params"), StrL("/reason"));
    Str title;
    if (command) {
        title = StrL("Codex asks to run a command");
        details.Append(fmt("%s\n", CodexRpcValue(line, StrL("/params"), StrL("/command"))));
        if (Str cwd = CodexRpcValue(line, StrL("/params"), StrL("/cwd"))) details.Append(fmt("in %s\n", cwd));
    } else if (files) {
        title = StrL("Codex asks to change files");
        if (Str root = CodexRpcValue(line, StrL("/params"), StrL("/grantRoot")))
            details.Append(fmt("write: %s\n", root));
    } else {
        title = StrL("Codex asks for more access");
        details.Append(CodexPermissionLinesTemp(line));
    }
    if (reason) details.Append(fmt("Reason: %s\n", reason));
    Str shown = ToStr(details);
    str::TrimWsBoth(shown);
    AIChatPostUpdate(&stream, AIChatUpdateType::Approval, title, shown);

    CodexAnswer answer = WaitCodexAnswer(pipe);
    if (permissions) {
        Str granted = answer == CodexAnswer::Allow ? CodexObjectAfter(line, StrL("\"permissions\":")) : Str{};
        pipe.Send(fmt("{\"id\":%s,\"result\":{\"permissions\":%s,\"scope\":\"turn\"}}\n", id,
                      granted ? granted : StrL("{}")));
        return;
    }
    constexpr Str decisions[] = {StrL("accept"), StrL("decline"), StrL("cancel")};
    pipe.Send(fmt("{\"id\":%s,\"result\":{\"decision\":\"%s\"}}\n", id, decisions[(int)answer]));
}

static bool IsCodexReply(Str line, CodexRequest id) {
    return str::Eq(CodexRpcValue(line, StrL("/id")), fmt("%d", (int)id));
}

static void CollectCodexTurn(CodexChatPipe& pipe, Str threadId, AIChatStreamCtx& stream) {
    Str turnId;
    defer {
        str::Free(turnId);
    };
    bool interruptSent = false;
    bool streamedText = false;
    while (pipe.connected) {
        AutoArenaSavepoint saved;
        if (turnId && !interruptSent && pipe.IsInterrupted()) {
            Str params = fmt("{\"threadId\":\"%s\",\"turnId\":\"%s\"}", json::EscapeStrTemp(threadId),
                             json::EscapeStrTemp(turnId));
            interruptSent = pipe.Request(CodexRequest::Interrupt, StrL("turn/interrupt"), params);
            if (!interruptSent) break;
        }
        Str line = pipe.ReadLineTemp();
        if (len(line) == 0) continue;
        Str method = CodexRpcValue(line, StrL("/method"));
        if (len(method) > 0 && CodexRpcValue(line, StrL("/id"))) {
            AnswerCodexRequest(pipe, line, method, stream);
            continue;
        }
        if (len(method) == 0 && IsCodexReply(line, CodexRequest::Turn)) {
            if (CodexRpcValue(line, StrL("/error"), StrL("/code"))) {
                AIChatPostUpdate(&stream, AIChatUpdateType::Error, CodexErrorMessageTemp(line));
                return;
            }
            if (len(turnId) == 0) turnId = str::Dup(CodexRpcValue(line, StrL("/result"), StrL("/turn"), StrL("/id")));
            continue;
        }
        if (!str::Eq(threadId, CodexRpcValue(line, StrL("/params"), StrL("/threadId")))) continue;
        if (str::Eq(method, StrL("thread/tokenUsage/updated")) && turnId &&
            str::Eq(turnId, CodexRpcValue(line, StrL("/params"), StrL("/turnId")))) {
            i64 used = AIChatTokenCount(
                CodexRpcValue(line, StrL("/params"), StrL("/tokenUsage"), StrL("/last"), StrL("/totalTokens")));
            i64 limit = AIChatTokenCount(
                CodexRpcValue(line, StrL("/params"), StrL("/tokenUsage"), StrL("/modelContextWindow")));
            if (limit > 0) AIChatPostUsage(&stream, used, limit);
            continue;
        }
        if (str::Eq(method, StrL("turn/started")) && len(turnId) == 0) {
            turnId = str::Dup(CodexRpcValue(line, StrL("/params"), StrL("/turn"), StrL("/id")));
        } else if (str::Eq(method, StrL("turn/completed")) &&
                   str::Eq(turnId, CodexRpcValue(line, StrL("/params"), StrL("/turn"), StrL("/id")))) {
            Str error = CodexRpcValue(line, StrL("/params"), StrL("/turn"), StrL("/error"), StrL("/message"));
            if (error) AIChatPostUpdate(&stream, AIChatUpdateType::Error, error);
            AIChatPostUpdate(&stream, AIChatUpdateType::Flush, {});
            return;
        } else if (str::Eq(turnId, CodexRpcValue(line, StrL("/params"), StrL("/turnId"))) && turnId) {
            if (str::Eq(method, StrL("item/agentMessage/delta"))) {
                Str delta = CodexRpcValue(line, StrL("/params"), StrL("/delta"));
                if (delta) {
                    streamedText = true;
                    AIChatPostUpdate(&stream, AIChatUpdateType::Text, delta);
                }
            } else if (str::Eq(method, StrL("item/completed"))) {
                Str type = CodexRpcValue(line, StrL("/params"), StrL("/item"), StrL("/type"));
                if (str::Eq(type, StrL("agentMessage"))) {
                    Str text = CodexRpcValue(line, StrL("/params"), StrL("/item"), StrL("/text"));
                    if (!streamedText && text) AIChatPostUpdate(&stream, AIChatUpdateType::Text, text);
                    streamedText = false;
                } else if (str::Eq(type, StrL("commandExecution"))) {
                    Str command = CodexRpcValue(line, StrL("/params"), StrL("/item"), StrL("/command"));
                    AIChatPostUpdate(&stream, AIChatUpdateType::Tool, StrL("Tool: Shell command"), command);
                }
            }
        }
    }
    AIChatPostUpdate(&stream, AIChatUpdateType::Error, StrL("Codex disconnected before completing the response."));
}

CodexChatResult RunCodexChat(const AIChatProcessLaunchResult& process, HANDLE interrupt, CodexAnswerEvents answers,
                             const AIChatCmdArgs& args, Str prompt, AIChatStreamCtx& stream, Func0 publishPages) {
    CodexChatPipe pipe{process.hReadPipe, process.hWritePipe, interrupt, process.hProcess, answers.allow, answers.deny};
    if (!InitCodexChat(pipe)) return CodexChatResult::Unavailable;
    if (pipe.IsInterrupted()) return CodexChatResult::Finished;
    Str reply;
    if (StartCodexThread(pipe, args)) reply = ReadCodexReply(pipe, CodexRequest::Thread);
    defer {
        str::Free(reply);
    };
    if (pipe.IsInterrupted()) return CodexChatResult::Finished;

    Str threadId = CodexRpcValue(reply, StrL("/result"), StrL("/thread"), StrL("/id"));
    if (len(threadId) == 0) {
        Str code = CodexRpcValue(reply, StrL("/error"), StrL("/code"));
        if (str::Eq(code, StrL("-32601"))) return CodexChatResult::Unavailable;
        AIChatPostUpdate(&stream, AIChatUpdateType::Error,
                         reply ? CodexErrorMessageTemp(reply) : StrL("Codex did not open the conversation."));
        return CodexChatResult::Finished;
    }
    if (pipe.IsInterrupted()) return CodexChatResult::Finished;
    if (!str::Eq(args.permissions.approvalPolicy, kCodexExecApprovalPolicy) &&
        (!str::Eq(CodexRpcValue(reply, StrL("/result"), StrL("/approvalPolicy")), args.permissions.approvalPolicy) ||
         !str::Eq(CodexRpcValue(reply, StrL("/result"), StrL("/approvalsReviewer")), kCodexUserReviewer))) {
        AIChatPostUpdate(
            &stream, AIChatUpdateType::Error,
            StrL("Codex did not confirm Ask on request with you as the reviewer. Check its configuration."));
        return CodexChatResult::Finished;
    }
    AIChatStreamSetSessionId(&stream, threadId);
    publishPages.Call();
    // Once submitted, only this connection can finish the turn. Never resend it via exec.
    if (StartCodexTurn(pipe, threadId, args, prompt)) {
        CollectCodexTurn(pipe, threadId, stream);
    } else {
        AIChatPostUpdate(&stream, AIChatUpdateType::Error, StrL("Could not send the question to Codex."));
    }
    return CodexChatResult::Finished;
}
#endif

// --- Session history ---

static TempStr CodexSessionsRootTemp() {
    return path::JoinTemp(CodexHomeTemp(), StrL("sessions"));
}

static bool CodexPathsEqual(Str a, Str b) {
    TempStr na = AIChatDocPathTemp(a);
    TempStr nb = AIChatDocPathTemp(b);
    if (len(na) == 0 || len(nb) == 0) {
        return false;
    }
    return path::IsSame(na, nb);
}

static bool IsCodexRolloutFileName(Str name) {
    return name && str::StartsWith(name, StrL("rollout-")) && str::EndsWithI(name, StrL(".jsonl"));
}

static Str GetCodexSessionDescription(Str sessionId) {
    TempStr historyPath = path::JoinTemp(CodexHomeTemp(), StrL("history.jsonl"));
    Str data = file::ReadFile(historyPath);
    if (len(data) == 0) {
        return str::Dup(StrL("(no description)"));
    }
    Str result = AIChatFindHistoryPrompt(data, sessionId, StrL("text"));
    str::Free(data);
    return result ? result : str::Dup(StrL("(no description)"));
}

#if !defined(SUMATRA_NG)
constexpr int kCodexTitleLength = 50;

static TempStr CodexTitleTemp(Str text) {
    str::Builder clean;
    for (int i = 0; i < len(text); i++) {
        char c = text.s[i];
        if ((u8)c >= ' ' && !str::IsWs(c)) {
            clean.AppendChar(c);
        } else if (len(clean) && clean.LastChar() != ' ') {
            clean.AppendChar(' ');
        }
    }
    Str title = ToStr(clean);
    str::TrimWSInPlace(title, str::TrimOpt::Both);
    return len(title) > 0 ? ShortenStringUtf8Temp(str::DupTemp(title), kCodexTitleLength) : TempStr{};
}

static TempStr CodexSessionFileTemp(Str id, Str suffix) {
    return AIChatSessionFileTemp(StrL("codex-sessions"), id, suffix);
}

void RecordCodexSession(Str id, Str document, Str question) {
    TempStr dst = CodexSessionFileTemp(id, StrL(".json"));
    if (len(dst) == 0 || file::Exists(dst) || !HasPermission(Perm::SavePreferences)) {
        return;
    }
    TempStr title = CodexTitleTemp(question);
    TempStr data =
        fmt("{\"document\":\"%s\",\"title\":\"%s\"}\n", json::EscapeStrTemp(document), json::EscapeStrTemp(title));
    if (!AIChatSaveSessionFile(dst, data)) {
        logf("Could not save Codex session\n");
    }
}

bool RenameCodexSession(Str id, Str name) {
    TempStr title = CodexTitleTemp(name);
    return len(title) > 0 && AIChatSaveSessionFile(CodexSessionFileTemp(id, StrL(".name")), title);
}

struct CodexSessionDoc {
    Str path;
    Str title;
};

static CodexSessionDoc ReadCodexSessionDoc(Str id) {
    TempStr path = CodexSessionFileTemp(id, StrL(".json"));
    if (len(path) == 0) {
        return {};
    }
    Str data = file::ReadFile(path);
    json::Reader reader(data);
    CodexSessionDoc doc;
    for (json::Value& v : reader) {
        if (v.type != json::Type::String) continue;
        if (json::PathMatch(v.path, StrL("/document"))) doc.path = v.value;
        if (json::PathMatch(v.path, StrL("/title"))) doc.title = v.value;
    }
    str::Free(data);
    return reader.Ok() ? doc : CodexSessionDoc{};
}
#endif

static bool ParseCodexRolloutMeta(Str line, Str& id, Str& cwd) {
    Str type;
    json::Reader reader(line);
    for (json::Value& v : reader) {
        if (v.type != json::Type::String) continue;
        if (json::PathMatch(v.path, StrL("/type"))) type = v.value;
        if (json::PathMatch(v.path, StrL("/payload"), StrL("/id"))) id = v.value;
        if (json::PathMatch(v.path, StrL("/payload"), StrL("/cwd"))) cwd = v.value;
    }
    return reader.Ok() && str::Eq(type, StrL("session_meta")) && len(id) > 0;
}

// Listing needs only the metadata and, for an unnamed match, the first question.
class CodexRolloutReader : NonCopyable {
    FILE* stream;
    char buffer[4096];
    Str rest;
    str::Builder record;

  public:
    explicit CodexRolloutReader(Str path) : stream(file::OpenFILE(path)) {}
    ~CodexRolloutReader() {
        if (stream) fclose(stream);
    }

    bool Next(Str& line) {
        record.Reset();
        while (stream) {
            if (len(rest) == 0) {
                int n = (int)fread(buffer, 1, sizeof(buffer), stream);
                if (n == 0) {
                    line = ToStr(record);
                    return len(line) > 0 && !ferror(stream);
                }
                rest = Str(buffer, n);
            }
            int available = len(rest);
            Str part;
            str::NextLine(rest, part, rest);
            bool complete = len(part) < available;
            if ((!complete || len(record) > 0) && (len(record) > INT_MAX - len(part) || !record.Append(part))) {
                return false;
            }
            if (!complete) continue;
            line = len(record) > 0 ? ToStr(record) : part;
            if (len(line) > 0) return true;
        }
        return false;
    }
};

#if !defined(SUMATRA_NG)
static TempStr CodexManualTitleTemp(Str id) {
    TempStr path = CodexSessionFileTemp(id, StrL(".name"));
    if (len(path) == 0) {
        return {};
    }
    Str name = file::ReadFile(path);
    TempStr title = CodexTitleTemp(name);
    str::Free(name);
    return title;
}

TempStr CodexSavedTitleTemp(Str id) {
    TempStr title = CodexManualTitleTemp(id);
    return len(title) > 0 ? title : ReadCodexSessionDoc(id).title;
}

static TempStr CodexProviderTitleTemp(Str names, Str id) {
    Str title;
    Str line;
    while (str::NextLine(names, line, names)) {
        if (!str::Contains(line, id)) continue;
        Str rowId;
        Str rowTitle;
        json::Reader reader(line);
        for (json::Value& v : reader) {
            if (v.type != json::Type::String) continue;
            if (json::PathMatch(v.path, StrL("/id"))) rowId = v.value;
            if (json::PathMatch(v.path, StrL("/thread_name"))) rowTitle = v.value;
        }
        if (reader.Ok() && str::Eq(rowId, id)) title = rowTitle;
    }
    return CodexTitleTemp(title);
}

static TempStr ExtractCodexRolloutUserTextTemp(Str line, Str* source = nullptr);

static TempStr CodexFirstQuestionTemp(CodexRolloutReader& rollout) {
    Str line;
    while (rollout.Next(line)) {
        TempStr text = ExtractCodexRolloutUserTextTemp(line);
        if (len(text) == 0) continue;
        if (str::StartsWith(text, StrL("The user is currently reading the file: "))) {
            str::Cut(text, StrL("\n\n"), nullptr, &text);
        }
        return CodexTitleTemp(text);
    }
    return {};
}

static TempStr CodexSessionDateTemp(const FILETIME& ft) {
    FILETIME local;
    SYSTEMTIME time;
    if (!FileTimeToLocalFileTime(&ft, &local) || !FileTimeToSystemTime(&local, &time)) {
        return StrL("Conversation date unavailable");
    }
    return fmt("%04d-%02d-%02d %02d:%02d", time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute);
}

static Str CodexDocSessionTitle(Str id, Str names, Str recordedTitle, CodexRolloutReader& rollout, const FILETIME& ft) {
    TempStr title = CodexManualTitleTemp(id);
    if (len(title) == 0) title = CodexProviderTitleTemp(names, id);
    if (len(title) == 0) title = recordedTitle;
    if (len(title) == 0) title = CodexFirstQuestionTemp(rollout);
    if (len(title) == 0) {
        Str prompt = GetCodexSessionDescription(id);
        if (!str::Eq(prompt, StrL("(no description)"))) title = CodexTitleTemp(prompt);
        str::Free(prompt);
    }
    return str::Dup(len(title) > 0 ? title : CodexSessionDateTemp(ft));
}
#endif

static void TryAddCodexSession(Str rolloutPath, const FILETIME& ft, Str matchDir, Vec<AIChatSessionInfo>& sessions,
                               Str document, Str names) {
    CodexRolloutReader rollout(rolloutPath);
    Str line;
    Str sessionId;
    Str cwd;
    if (!rollout.Next(line) || !ParseCodexRolloutMeta(line, sessionId, cwd)) {
        return;
    }
    bool folderHistory = false;
#if !defined(SUMATRA_NG)
    CodexSessionDoc doc = document ? ReadCodexSessionDoc(sessionId) : CodexSessionDoc{};
    folderHistory = document && len(doc.path) == 0;
    if (doc.path) {
        if (!str::Eq(AIChatDocPathTemp(doc.path), AIChatDocPathTemp(document))) return;
    } else
#endif
        if (!CodexPathsEqual(cwd, matchDir)) {
        return;
    }

    i64 ts = AIChatFileTimeToMs(ft);
    for (int i = 0; i < len(sessions); i++) {
        if (str::Eq(sessions[i].sessionId, sessionId)) {
            sessions[i].timestamp = std::max(ts, sessions[i].timestamp);
            return;
        }
    }
    AIChatSessionInfo si;
    si.sessionId = str::Dup(sessionId);
#if !defined(SUMATRA_NG)
    si.display = document ? CodexDocSessionTitle(sessionId, names, doc.title, rollout, ft)
                          : GetCodexSessionDescription(sessionId);
#else
    (void)document;
    (void)names;
    si.display = GetCodexSessionDescription(sessionId);
#endif
    si.project = str::Dup(matchDir);
    si.timestamp = ts;
    si.folderHistory = folderHistory;
    VecAppend(sessions, si);
}

// Walk ~/.codex/sessions/YYYY/MM/DD/ for a rollout file whose name ends with sessionId.jsonl
static TempStr FindCodexRolloutPathTemp(Str sessionId) {
    TempStr root = CodexSessionsRootTemp();
    if (len(root) == 0 || len(sessionId) == 0) {
        return {};
    }
    TempStr suffix = fmt("%s.jsonl", sessionId);
    DirIter di(root);
    di.includeFiles = true;
    di.includeDirs = false;
    di.recurse = true;
    for (DirIterEntry* de : di) {
        if (str::EndsWithI(de->name, suffix)) {
            return str::DupTemp(de->filePath);
        }
    }
    return {};
}

// Scan ~/.codex/sessions/YYYY/MM/DD/rollout-*.jsonl for sessions with matching cwd
static void CollectCodexSessions(Str dir, Vec<AIChatSessionInfo>& sessions, Str document = {}) {
    TempStr root = CodexSessionsRootTemp();
    if (len(root) == 0 || !dir::Exists(root)) {
        return;
    }

    Str names = document ? file::ReadFile(path::JoinTemp(CodexHomeTemp(), StrL("session_index.jsonl"))) : Str{};
    DirIter di(root);
    di.includeFiles = true;
    di.includeDirs = false;
    di.recurse = true;
    for (DirIterEntry* de : di) {
        if (!IsCodexRolloutFileName(de->name)) {
            continue;
        }
        AutoArenaSavepoint saved;
        TryAddCodexSession(de->filePath, de->modificationTime, dir, sessions, document, names);
    }
    str::Free(names);

    AIChatSortSessionsByTimestampDesc(sessions);
}

static bool IsCodexInjectedUserText(Str text) {
    if (len(text) == 0) {
        return true;
    }
    if (str::Contains(text, StrL("# AGENTS.md"))) {
        return true;
    }
    if (str::Contains(text, StrL("<environment_context>"))) {
        return true;
    }
    if (str::Contains(text, StrL("<turn_aborted>"))) {
        return true;
    }
    return str::Contains(text, StrL("<INSTRUCTIONS>"));
}

static TempStr ExtractCodexRolloutUserTextTemp(Str line, Str* source) {
    if (source) *source = {};
    if (!str::Contains(line, StrL("\"type\":\"response_item\""))) {
        return {};
    }
    if (!str::Contains(line, StrL("\"role\":\"user\""))) {
        return {};
    }
    Str inputText;
    if (!str::Cut(line, StrL("\"input_text\""), nullptr, &inputText)) {
        return {};
    }
    TempStr text = AIChatJsonStrTemp(inputText, StrL("text"));
#if !defined(SUMATRA_NG)
    text = AIChatQuestionTemp(text, source);
#endif
    if (len(text) == 0 || IsCodexInjectedUserText(text)) {
        return {};
    }
    str::TrimWSInPlace(text, str::TrimOpt::Both);
    return len(text) > 0 ? text : TempStr();
}

static TempStr ExtractCodexRolloutAssistantTextTemp(Str line) {
    if (!str::Contains(line, StrL("\"type\":\"response_item\""))) {
        return {};
    }
    if (!str::Contains(line, StrL("\"role\":\"assistant\""))) {
        return {};
    }
    Str outputText;
    if (!str::Cut(line, StrL("\"output_text\""), nullptr, &outputText)) {
        return {};
    }
    return AIChatJsonStrTemp(outputText, StrL("text"));
}

static void AppendCodexRolloutTools(MainWindow* win, Str line) {
    if (!str::Contains(line, StrL("function_call")) && !str::Contains(line, StrL("custom_tool_call"))) return;
    json::Reader reader(line);
    Str event, type, name, args, input;
    for (const auto& value : reader) {
        if (value.type != json::Type::String) continue;
        if (json::PathMatch(value.path, StrL("/type"))) event = value.value;
        if (json::PathMatch(value.path, StrL("/payload"), StrL("/type"))) type = value.value;
        if (json::PathMatch(value.path, StrL("/payload"), StrL("/name"))) name = value.value;
        if (json::PathMatch(value.path, StrL("/payload"), StrL("/arguments"))) args = value.value;
        if (json::PathMatch(value.path, StrL("/payload"), StrL("/input"))) input = value.value;
    }
    if (reader.Ok() && name && str::Eq(event, StrL("response_item")) &&
        (str::Eq(type, StrL("function_call")) || str::Eq(type, StrL("custom_tool_call")))) {
        AIChatHistoryAddTool(win, fmt("Tool: %s", name), args ? args : input);
    }
}

// Load conversation history from Codex rollout JSONL
static void LoadCodexSessionHistory(MainWindow* win, Str sessionId, Str /*dir*/) {
    TempStr sessionPath = FindCodexRolloutPathTemp(sessionId);
    if (len(sessionPath) == 0) {
        return;
    }
    AIChatJsonlReader jsonl(sessionPath);
    Str line;
    while (jsonl.Next(line)) {
        Str source;
        TempStr userText = ExtractCodexRolloutUserTextTemp(line, &source);
        if (userText) {
            AIChatHistoryAddUser(win, userText);
#if !defined(SUMATRA_NG)
            if (source) AIChatHistoryPageSource(win, source);
#endif
        } else {
            TempStr assistantText = ExtractCodexRolloutAssistantTextTemp(line);
            if (len(assistantText) > 0) {
                AIChatHistoryAppendText(win, assistantText);
                AIChatHistoryFlushBlock(win);
            } else {
                AppendCodexRolloutTools(win, line);
            }
        }
    }
}

// --- The provider ---

struct CodexBuildProvider : AIChatProvider {
    CodexBuildProvider() {
        backend = AIChatBackend::Codex;
        logger = &gCodexBuildLogger;
        name = StrL("OpenAI Codex");
        exeName = StrL("codex");
        virtualHost = StrL("https://sumatrapdf.codex/");
        docUri = StrL("/AI-Chat-with-document#openai-codex");
        defaultModel = StrL("gpt-5.5");
        optionItems = "Read-only\0Workspace write\0Full access\0";
        optionCount = 3;
        optionDefault = 1;
        checkboxLabel = StrL("Skip Sandbox");
    }

    TempStr TitleTemp() override { return str::DupTemp(Tr("Codex chat")); }

    TempStr NotInstalledInstructionTemp() override {
        return str::DupTemp(Tr("OpenAI Codex CLI must be installed for this functionality"));
    }

    TempStr FindExecutableTemp() override { return FindCodexExecutableTemp(); }

    void BuildModelsList(StrVec& models) override {
        // Re-read the CLI-owned cache so a CLI refresh reaches an open viewer.
#if OS_WIN && !defined(SUMATRA_NG)
        ChatStartupSpan cache(StrL("codex-model-cache"));
#endif
        bool cached = ReadCodexModelsCache(gCodexCatalog);
#if OS_WIN && !defined(SUMATRA_NG)
        cache.Finish();
#endif
        if (!cached) {
            if (!gTriedCodexModels) {
                gTriedCodexModels = true;
                TempStr exePath = FindCodexExecutableTemp();
                if (exePath) QueryCodexModels(exePath, gCodexAppServerCatalog);
            }
            gCodexCatalog = gCodexAppServerCatalog;
        }
        models = gCodexCatalog.models;
        if (len(models) == 0) {
            AIChatAppendModelUnique(models, StrL("gpt-5.5"));
            AIChatAppendModelUnique(models, StrL("gpt-5.4"));
            AIChatAppendModelUnique(models, StrL("o3"));
        }
        defaultModel = len(gCodexCatalog.models) > 0 ? gCodexCatalog.models[0] : StrL("gpt-5.5");
        AIChatAppendModels(models, gSettings->codexBuild.models);
    }

    void BuildEffortList(Str model, StrVec& efforts) override {
        efforts.Reset();
        for (int i = 0; i < len(gCodexCatalog.efforts); i++) {
            Str effort = gCodexCatalog.efforts[i];
            if (str::EqI(model, gCodexCatalog.effortModels[i]) && efforts.Find(effort) < 0) {
                efforts.Append(effort);
            }
        }
    }

    Str GetModel() override { return gSettings->codexBuild.model; }
    void SetModel(Str model) override { str::ReplaceWithCopy(&gSettings->codexBuild.model, model); }
    Str GetEffort() override { return gSettings->codexBuild.effort; }
    void SetEffort(Str effort) override { str::ReplaceWithCopy(&gSettings->codexBuild.effort, effort); }
    int GetOption() override { return gSettings->codexBuild.sandbox; }
    void SetOption(int option) override { gSettings->codexBuild.sandbox = option; }
    bool GetFlag() override { return gSettings->codexBuild.skipSandbox; }
    void SetFlag(bool flag) override { gSettings->codexBuild.skipSandbox = flag; }
    Str GetBgColor() override { return gSettings->codexBuild.bgColor.s; }

    void CollectSessions(Str dir, Vec<AIChatSessionInfo>& sessions) override { CollectCodexSessions(dir, sessions); }

#if !defined(SUMATRA_NG)
    void CollectDocSessions(Str document, Vec<AIChatSessionInfo>& sessions) override {
        CollectCodexSessions(path::GetDirTemp(document), sessions, document);
    }
#endif

    void LoadSessionHistory(MainWindow* win, Str sessionId, Str dir) override {
        LoadCodexSessionHistory(win, sessionId, dir);
    }

    TempStr BuildCmdLineTemp(const AIChatCmdArgs& args) override {
        TempStr command = QuoteCmdLineArgTemp(args.exePath);
#if !defined(SUMATRA_NG)
        command =
            fmt("%s -c %s%s", command, QuoteCmdLineArgTemp(fmt("approval_policy=\"%s\"", kCodexExecApprovalPolicy)),
                CodexConfigArgsTemp(args.permissions));
#else
        Str sandboxes[] = {StrL("read-only"), StrL("workspace-write"), StrL("danger-full-access")};
        Str skipFlag = args.skipSandbox ? StrL("--dangerously-bypass-approvals-and-sandbox") : Str{};
#endif
        if (args.effort) {
            TempStr config = fmt("model_reasoning_effort=\"%s\"", json::EscapeStrTemp(args.effort));
            command = fmt("%s -c %s", command, QuoteCmdLineArgTemp(config));
        }
        Str prompt = StrL("-");
        if (args.promptMode == AIChatPromptMode::Argument) {
            prompt = fmt("The user is currently reading the file: %s\n\n%s", args.filePath, args.escapedInput);
        }
        Str promptArgs = QuoteCmdLineArgTemp(prompt);
#if !defined(SUMATRA_NG)
        if (args.imagePaths) {
            str::Builder withImages;
            withImages.Append(promptArgs);
            for (Str path : *args.imagePaths) {
                withImages.Append(fmt(" --image=%s", QuoteCmdLineArgTemp(path)));
            }
            promptArgs = ToStrTemp(withImages);
        }
        command = fmt("%s exec --sandbox %s -C %s", command, args.permissions.sandbox, QuoteCmdLineArgTemp(args.dir));
        Str resume = args.isNewSession ? Str{} : fmt("resume %s", QuoteCmdLineArgTemp(args.sessionId));
        return fmt("%s --json --skip-git-repo-check -m %s %s %s", command, QuoteCmdLineArgTemp(args.model), resume,
                   promptArgs);
#else
        if (args.isNewSession) {
            return fmt("%s exec --json -C %s --skip-git-repo-check -m %s -s %s %s %s", command,
                       QuoteCmdLineArgTemp(args.dir), QuoteCmdLineArgTemp(args.model), sandboxes[args.option], skipFlag,
                       promptArgs);
        }
        return fmt("%s exec resume --json --skip-git-repo-check -m %s %s %s %s", command,
                   QuoteCmdLineArgTemp(args.model), skipFlag, QuoteCmdLineArgTemp(args.sessionId), promptArgs);
#endif
    }

#if !defined(SUMATRA_NG)
    TempStr MakeTitleTemp(Str exe, Str cwd, Str question) override {
        Str cmd =
            fmt("%s exec --ephemeral --ignore-user-config --ignore-rules --skip-git-repo-check --json --color never "
                "--model gpt-6-luna --sandbox read-only --disable shell_tool --disable hooks --disable plugins "
                "--disable apps --disable multi_agent --disable goals -c approval_policy='never' "
                "-c web_search='disabled' "
                "-c model_reasoning_effort='low' -c project_doc_max_bytes=0 %s",
                QuoteCmdLineArgTemp(exe), QuoteCmdLineArgTemp(question));
        str::Builder out;
        if (!AIChatCaptureTitle(cmd, cwd, out)) return {};

        StrVec lines;
        Split(&lines, ToStr(out), StrL("\n"), true);
        Str title;
        for (Str line : lines) {
            str::TrimWsBoth(line);
            Str event = AIChatJsonTopStrTemp(line, StrL("type"));
            if (str::Eq(event, StrL("turn.failed"))) return {};
            if (str::Eq(event, StrL("turn.completed"))) return title;
            if (!str::Eq(event, StrL("item.completed"))) continue;
            json::Reader reader(line);
            Str kind, message;
            for (const auto& value : reader) {
                if (value.type != json::Type::String) continue;
                if (json::PathMatch(value.path, StrL("/item"), StrL("/type"))) kind = value.value;
                if (json::PathMatch(value.path, StrL("/item"), StrL("/text"))) message = value.value;
            }
            if (reader.Ok() && str::Eq(kind, StrL("agent_message"))) title = str::DupTemp(message);
        }
        return {};
    }
#endif

    void ParseStreamLine(Str line, AIChatStreamCtx* ctx) override {
        str::TrimWsBoth(line);
        if (len(line) == 0) {
            return;
        }
        // stderr, e.g. "error: unexpected argument" from an older CLI
        if (line.s[0] != '{') {
            if (str::StartsWithI(line, StrL("error:"))) {
                AIChatPostUpdate(
                    ctx, AIChatUpdateType::Error,
                    fmt("%s\nCheck that the installed Codex CLI supports the selected model and command options.",
                        line));
            }
            return;
        }
        TempStr eventType = AIChatJsonTopStrTemp(line, StrL("type"));
        // a failed turn sends "error" then "turn.failed" with the same message;
        // "error" also reports retries ("Reconnecting... 2/5"), so only the last counts
        if (eventType && str::Eq(eventType, StrL("turn.failed"))) {
            TempStr message = CodexErrorMessageTemp(line);
            AIChatPostUpdate(ctx, AIChatUpdateType::Error,
                             fmt("%s\nCheck that the installed Codex CLI supports the selected model.", message));
#if !defined(SUMATRA_NG)
            AIChatPostUpdate(ctx, AIChatUpdateType::Finished, {});
#endif
            return;
        }

        if (eventType && str::Eq(eventType, StrL("thread.started"))) {
            TempStr threadId = AIChatJsonTopStrTemp(line, StrL("thread_id"));
            if (threadId) {
                AIChatStreamSetSessionId(ctx, threadId);
            }
        } else if (eventType && str::Eq(eventType, StrL("item.completed"))) {
            Str p;
            if (str::Cut(line, StrL("\"type\":\"agent_message\""), nullptr, &p)) {
                TempStr text = AIChatJsonStrTemp(p, StrL("text"));
                if (len(text) > 0) {
                    AIChatPostUpdate(ctx, AIChatUpdateType::Text, text);
                }
            } else if (str::Contains(line, StrL("command_execution"))) {
                json::Reader reader(line);
                Str type, command;
                for (const auto& value : reader) {
                    if (value.type != json::Type::String) continue;
                    if (json::PathMatch(value.path, StrL("/item"), StrL("/type"))) type = value.value;
                    if (json::PathMatch(value.path, StrL("/item"), StrL("/command"))) command = value.value;
                }
                if (reader.Ok() && command && str::Eq(type, StrL("command_execution"))) {
                    AIChatPostUpdate(ctx, AIChatUpdateType::Tool, StrL("Tool: Shell command"), command);
                }
            }
        } else if (eventType && str::Eq(eventType, StrL("turn.completed"))) {
            AIChatPostUpdate(ctx, AIChatUpdateType::Flush, {});
#if !defined(SUMATRA_NG)
            AIChatPostUpdate(ctx, AIChatUpdateType::Finished, {});
#endif
        }
    }
};

static CodexBuildProvider gCodexBuildProvider;

AIChatProvider* GetCodexBuildProvider() {
    return &gCodexBuildProvider;
}
