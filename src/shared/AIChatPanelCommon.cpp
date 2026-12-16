/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

#include "base/Base.h"
#include "base/CmdLineArgs.h"
#include "base/File.h"
#include "base/JsonParser.h"
#include "base/UITask.h"
#include "gui/Dpi.h"
#include "gui/UIModels.h"
#include "Settings.h"
#include "DocController.h"
#include "EngineBase.h"
#include "AppSettings.h"
#include "MainWindow.h"
#include "AIChatTypes.h"
#include "WindowTab.h"
#include "SumatraPDF.h"
#include "Translations.h"
#include "Theme.h"
#include "EmbeddedResources.h"
#include "AIChatCommon.h"
#include "AIChatPanel.h"
#include "AIChatPanelCommon.h"
#include "AIChatAPI.h"

// path is host-relative, without a leading slash (e.g. "index.html")
bool AIChatPathIs(Str path, Str name) {
    if (str::EqI(path, name)) {
        return true;
    }
    return path.len > 0 && path.s[0] == '/' && str::EqI(Str(path.s + 1, path.len - 1), name);
}

Str AIChatAssetData(Str path, Str* mime) {
    constexpr Str scripts[] = {StrL("markdown-it.min.js"), StrL("chat-markdown.min.js")};
    constexpr Str css = StrL("chat-math.min.css");
    Str name;
    Str type = StrL("text/javascript");
    for (Str script : scripts) {
        if (AIChatPathIs(path, script)) name = script;
    }
    if (AIChatPathIs(path, css)) {
        name = css;
        type = StrL("text/css");
    }
    if (len(name) == 0) return {};

    int size;
    u8* bytes = GetEmbeddedFileData(name, &size);
    if (mime) *mime = type;
    return Str((char*)bytes, size);
}

// providerId is an AIChatBackend value
AIChatProvider* GetAIChatProvider(int providerId) {
    switch ((AIChatBackend)providerId) {
        case AIChatBackend::Claude:
            return GetClaudeCodeProvider();
        case AIChatBackend::Grok:
            return GetGrokBuildProvider();
        case AIChatBackend::Codex:
            return GetCodexBuildProvider();
        case AIChatBackend::AntiGravity:
            return GetAntiGravityProvider();
        case AIChatBackend::CustomAPI:
            return GetCustomAIProvider();
        default:
            return nullptr;
    }
}

AIChatProvider* CurrentProvider(MainWindow* win) {
    if (!win) {
        return nullptr;
    }
    return GetAIChatProvider(win->aiChatProvider);
}

AIChatApproval GetAIChatApproval(AIChatProvider* p) {
    if (p->backend == AIChatBackend::Claude) return GetClaudeChatPermission();
    bool hasApproval = p->backend == AIChatBackend::Grok || p->backend == AIChatBackend::AntiGravity;
    return hasApproval && p->GetFlag() ? AIChatApproval::Bypass : AIChatApproval::Settings;
}

// the Sandbox chosen applies to every send, whatever it attaches (ADR-022)
AIChatPermissions ResolveAIChatPermissions(AIChatProvider* p, int option) {
    AIChatPermissions permissions;
    permissions.approval = GetAIChatApproval(p);
#if !defined(SUMATRA_NG)
    if (p->backend == AIChatBackend::Codex) {
        permissions.sandbox = CodexSandboxName(option);
        permissions.approvalPolicy = CodexApprovalPolicy(GetCodexApproval());
        permissions.windowsSandbox = gSettings->codexBuild.windowsSandbox;
    }
#endif
    return permissions;
}

#if defined(SUMATRA_NG)
AIChatTabState* GetTabState(WindowTab* tab, int providerId) {
    if (!tab || providerId < 0 || providerId >= kAIChatProviderCount) {
        return nullptr;
    }
    return &tab->aiChat[providerId];
}
#endif

Str kAIChatPendingSessionId() {
    return StrL("pending");
}

Str BgColorForProvider(AIChatProvider* p) {
    Str bg = p->GetBgColor();
    if (len(bg) == 0) {
        return StrL("#ffffff");
    }
    return bg;
}

void WebViewAppendText(MainWindow* win, Str text) {
    TempStr js = fmt("appendText('%s')", AIChatJsEscapeTemp(text));
    WebViewEval(win, js);
}

TempStr AIChatUserJsTemp(Str text, Str attachments) {
    return fmt("addUser('%s','%s')", AIChatJsEscapeTemp(text), AIChatJsEscapeTemp(attachments));
}

void WebViewAddUser(MainWindow* win, Str text, Str attachments) {
#if !defined(SUMATRA_NG)
    if (AIChatTabState* st = CurrentChat(win)) {
        RecordChatEvent(st, len(attachments) ? kChatUserWithPdfs : StrL("user"), text, attachments);
        if (!st->prompts) st->prompts = new StrVec();
        st->prompts->AppendNonEmpty(text);
        st->promptIndex = -1;
    }
#endif
    WebViewEval(win, AIChatUserJsTemp(text, attachments));
}

static TempStr ToolJsTemp(Str text, Str details) {
    constexpr int kMaxToolDetailChars = 4096;
    if (len(details) > kMaxToolDetailChars) {
        Str preview = Utf8SliceByCodepoints(details, 0, kMaxToolDetailChars);
        if (len(preview) < len(details)) details = str::JoinTemp(preview, StrL("\n…"));
    }
    return fmt("addTool(\"%s\",\"%s\")", json::EscapeStrTemp(text), json::EscapeStrTemp(details));
}

void WebViewAddTool(MainWindow* win, Str text) {
    WebViewEval(win, ToolJsTemp(text, {}));
}

void WebViewAddError(MainWindow* win, Str text) {
    AIChatProvider* p = CurrentProvider(win);
    if (p) {
        AIChatLog(p->logger, StrL("error"), text);
    }
    TempStr js = fmt("addError('%s')", AIChatJsEscapeTemp(text));
    WebViewEval(win, js);
}

void WebViewFlushBlock(MainWindow* win) {
    WebViewEval(win, StrL("flushBlock()"));
}

void WebViewClearChat(MainWindow* win, Str nextScript) {
#if defined(SOLOKPDF_PDFIUM) && !defined(SUMATRA_NG)
    Str clear = fmt("clearChat(%d)", ++win->aiChatCitationViewId);
#else
    Str clear = StrL("clearChat()");
#endif
    WebViewEval(win, nextScript ? fmt("%s;\n%s", clear, nextScript) : clear, false);
}

void WebViewShowUnsupportedFileType(MainWindow* win) {
    WebViewClearChat(win);
    AIChatProvider* p = CurrentProvider(win);
    TempStr msg = fmt("%s is only available for PDF and image files.", p ? p->name : StrL("AI chat"));
    TempStr js = fmt("addError('%s')", AIChatJsEscapeTemp(msg));
    WebViewEval(win, js, false);
}

// history replay helpers used by providers
// used by providers to replay session history into the chat
void AIChatHistoryAddUser(MainWindow* win, Str text) {
    WebViewAddUser(win, text);
}

#if !defined(SUMATRA_NG)
static TempStr PageSourceJsTemp(Str source) {
    return fmt("addPageSource(JSON.parse('%s'))", AIChatJsEscapeTemp(source));
}

void AIChatHistoryPageSource(MainWindow* win, Str source) {
    WebViewEval(win, PageSourceJsTemp(source));
}
#endif

void AIChatHistoryAppendText(MainWindow* win, Str text) {
    WebViewAppendText(win, text);
}

void AIChatHistoryAddTool(MainWindow* win, Str text, Str details) {
    WebViewEval(win, ToolJsTemp(text, details));
}

void AIChatHistoryFlushBlock(MainWindow* win) {
    WebViewFlushBlock(win);
}

void SetAIChatWorking(MainWindow* win, bool /*working*/) {
    UpdateAIChatPanelForCurrentTab(win);
}

// Each turn gets a unique id, so a turn's updates reach its tab only. Routing
// by session id mixed up two new sessions (both "pending" until the provider
// names them) and kept delivering a stopped turn's output.
int AIChatNewTurnId() {
    static int gLastTurnId = 0;
    return ++gLastTurnId;
}

#if defined(SUMATRA_NG)
WindowTab* FindAIChatUpdateTab(MainWindow* win, int pid, int turnId) {
    if (turnId == 0) {
        return nullptr;
    }
    for (WindowTab* t : win->Tabs()) {
        AIChatTabState* st = GetTabState(t, pid);
        if (st && st->turnId == turnId) {
            return t;
        }
    }
    return nullptr;
}
#endif

// record a session id the provider assigned mid-stream
void AIChatStreamSetSessionId(AIChatStreamCtx* ctx, Str sessionId) {
    AIChatPostUpdate(ctx, AIChatUpdateType::SessionId, sessionId);
    str::ReplaceWithCopy(&ctx->sessionId, sessionId);
}

TempStr AIChatTestResultTemp(int backend, Str filePath, Str message, int* exitCode) {
    AIChatDebugReset();
    Str text;
    Str err;
    bool ok = RunAIChatSync((AIChatBackend)backend, filePath, message, text, err);
    str::Builder res;
    if (ok) {
        res.Append(StrL("OK\n"));
        res.Append(text);
    } else {
        res.Append(StrL("FAIL: "));
        res.Append(err);
        res.Append(StrL("\n--- debug log ---\n"));
        res.Append(AIChatDebugGetTemp());
    }
    if (exitCode) {
        *exitCode = ok ? 0 : 1;
    }
    str::Free(text);
    str::Free(err);
    return str::DupTemp(ToStr(res));
}

// Inject a canned (user, assistant) turn into the chat webview, taking the exact
// same WebView* path a real turn does (addUser + appendText + flushBlock), so the
// rendering can be debugged fast without a live provider round-trip. Opens the
// grok panel first if it isn't already showing. For the -dbg-control replay test.
TempStr AIChatTestReplayResultTemp(Str userMsg, Str response, int* exitCode) {
    if (len(gWindows) == 0) {
        if (exitCode) {
            *exitCode = 2;
        }
        return str::DupTemp(StrL("NOTREADY no-window"));
    }
    MainWindow* win = gWindows[0];
    AIChatDebugReset();
    bool grokOpen = win->uiState.aiChatVisible && win->aiChatProvider == (int)AIChatBackend::Grok;
    if (!grokOpen) {
        OnAIChatToggle(win, (int)AIChatBackend::Grok);
    }
    WebViewAddUser(win, userMsg);
    WebViewAppendText(win, response);
    WebViewFlushBlock(win);
    if (exitCode) {
        *exitCode = 0;
    }
    return str::DupTemp(StrL("OK replayed"));
}

#if defined(SUMATRA_NG)
static bool AIChatTabHasRunningProcess(WindowTab* tab) {
    if (!tab) {
        return false;
    }
    for (const AIChatTabState& chat : tab->aiChat) {
        if (chat.process) {
            return true;
        }
    }
    return false;
}

void ShutdownAIChatForMainWindow(MainWindow* win) {
    if (!win) {
        return;
    }
    for (WindowTab* tab : win->Tabs()) {
        if (!tab) {
            continue;
        }
        for (AIChatTabState& chat : tab->aiChat) {
            AIChatCancelAPI(&chat);
            chat.CloseProcess(AIChatTabState::ProcessClose::Terminate);
        }
    }
    AIChatWaitForTabProcessesToFinish(win, AIChatTabHasRunningProcess);
}

// Auto-select the most recent session for the current tab if none is set
void AutoSelectRecentSession(MainWindow* win) {
    AIChatProvider* provider = CurrentProvider(win);
    WindowTab* tab = win->CurrentTab();
    AIChatTabState* st = GetTabState(tab, win->aiChatProvider);
    if (!provider || !st || len(tab->filePath) == 0 || st->sessionId) {
        return; // already has a session or no file
    }

    TempStr dir = path::GetDirTemp(tab->filePath);
    Vec<AIChatSessionInfo> sessions;
    provider->CollectSessions(dir, sessions);

    if (len(sessions) > 0) {
        // sessions are sorted by timestamp desc, so [0] is most recent
        str::ReplaceWithCopy(&st->sessionId, sessions[0].sessionId);
        WebViewClearChat(win);
        provider->LoadSessionHistory(win, st->sessionId, dir);
    }

    AIChatFreeSessions(sessions);
}

void StopAIChat(MainWindow* win) {
    AIChatProvider* provider = CurrentProvider(win);
    WindowTab* tab = win->CurrentTab();
    AIChatTabState* st = GetTabState(tab, win->aiChatProvider);
    if (provider && st && (st->process || st->apiRequest)) {
        AIChatLog(provider->logger, StrL("stop"), st->sessionId ? st->sessionId : StrL("(no session)"));
        AIChatCancelAPI(st);
        AIChatCloseProcess(&st->process, true);
        st->turnId = 0;
        WebViewAddError(win, StrL("Stopped by user."));
        SetAIChatWorking(win, false);
    }
}
#endif

struct AIChatUpdateData {
    // the window the update is for: orig finds it by frame, ng holds it
    HWND hwndFrame = nullptr;
    MainWindow* win = nullptr;
    int providerId = 0;
    Str text;
    Str details;
    Str sessionId;
    int turnId = 0;
    AIChatUpdateType updateType = AIChatUpdateType::Text;
};

static void FreeAIChatUpdateData(AIChatUpdateData* data) {
    str::Free(data->text);
    str::Free(data->details);
    str::Free(data->sessionId);
    delete data;
}

static void ApplyAIChatUpdate(MainWindow* win, AIChatProvider* p, AIChatUpdateData* data, AIChatTabState* st,
                              bool isActiveTab) {
#if !defined(SUMATRA_NG)
    if (st->stopDeadline && data->updateType != AIChatUpdateType::SessionId) {
        if (data->updateType == AIChatUpdateType::Finished) {
            st->stopStreamFinished = true;
            if (st->apiRequest) CompleteAIChatStop(win, st, AIChatStopResult::Stopped);
        }
        return;
    }
#endif
    if (!isActiveTab) {
        if (data->updateType == AIChatUpdateType::Text)
            st->chatLog.Append(fmt("appendText('%s')\n", AIChatJsEscapeTemp(data->text)));
        else if (data->updateType == AIChatUpdateType::Tool) {
            st->chatLog.Append(ToolJsTemp(data->text, data->details));
            st->chatLog.AppendChar('\n');
        } else if (data->updateType == AIChatUpdateType::Error)
            st->chatLog.Append(fmt("addError('%s')\n", AIChatJsEscapeTemp(data->text)));
        else if (data->updateType == AIChatUpdateType::Flush || data->updateType == AIChatUpdateType::Finished)
            st->chatLog.Append(StrL("flushBlock()\n"));
    }
    switch (data->updateType) {
        case AIChatUpdateType::Text:
#if !defined(SUMATRA_NG)
            if (data->text) {
                RecordChatEvent(st, StrL("text"), data->text);
                st->turnAnswered = true;
                if (!st->turnGenerating) {
                    st->turnGenerating = true;
                    if (isActiveTab) UpdateChatProgress(win);
                }
            }
#endif
            if (st && st->apiRequest) st->apiReply.Append(data->text);
            if (data->text) {
                AIChatLog(p->logger, StrL("<<< text"), data->text);
            }
            if (isActiveTab) {
                WebViewAppendText(win, data->text);
            }
            break;
        case AIChatUpdateType::Tool:
#if !defined(SUMATRA_NG)
            if (st->turnGenerating) {
                st->turnGenerating = false;
                if (isActiveTab) UpdateChatProgress(win);
            }
#endif
            if (data->text) {
                AIChatLog(p->logger, StrL("<<< tool"), data->text);
            }
            if (isActiveTab) {
                WebViewEval(win, ToolJsTemp(data->text, data->details));
            }
            break;
        case AIChatUpdateType::Error:
#if !defined(SUMATRA_NG)
            st->turnFailed = true;
            RecordChatEvent(st, StrL("error"), data->text);
#endif
            if (st && st->apiRequest) st->apiFailed = true;
            if (isActiveTab) {
                WebViewAddError(win, data->text);
            } else if (data->text) {
                AIChatLog(p->logger, StrL("error"), data->text);
            }
            break;
        case AIChatUpdateType::Flush:
#if !defined(SUMATRA_NG)
            RecordChatEvent(st, StrL("flush"));
#endif
            if (isActiveTab) {
                WebViewFlushBlock(win);
            }
            break;
#if !defined(SUMATRA_NG)
        case AIChatUpdateType::TokenUsage:
            st->usageTokens = ParseInt64(data->text);
            st->contextLimit = ParseInt64(data->details);
            break;
        case AIChatUpdateType::Approval:
            AIChatLog(p->logger, StrL("<<< approval"), data->details);
            ShowChatApproval(win, st, data->text, data->details, isActiveTab);
            break;
        case AIChatUpdateType::PageSource:
            RecordChatEvent(st, StrL("sources"), data->text);
            st->citationSources.Append(data->text);
            if (isActiveTab) {
                AIChatHistoryPageSource(win, data->text);
            } else {
                st->chatLog.Append(PageSourceJsTemp(data->text));
                st->chatLog.AppendChar('\n');
            }
            break;
#endif
        case AIChatUpdateType::SessionId:
            if (data->text) {
                AIChatLog(p->logger, StrL("<<< session"), data->text);
            }
            if (st && data->text) {
#if !defined(SUMATRA_NG)
                SetAIChatSessionId(st, data->text);
#else
                str::ReplaceWithCopy(&st->sessionId, data->text);
#endif
            }
            break;
        case AIChatUpdateType::Finished:
#if !defined(SUMATRA_NG)
            RecordChatEvent(st, StrL("flush"));
#endif
            AIChatLog(p->logger, StrL("finish"), {});
            AIChatFinishAPI(st);
            st->turnId = 0;
            OnAIChatFinished(win, p, st, isActiveTab);
            break;
    }
}

static void OnAIChatUpdate(AIChatUpdateData* data) {
#if defined(SUMATRA_NG)
    MainWindow* win = AIChatUpdateWindow(data->hwndFrame, data->win);
    int pid = data->providerId;
    AIChatProvider* p = GetAIChatProvider(pid);
    if (!IsMainWindowValidAndNotClosing(win) || !AIChatPanelShown(win) || !p) {
        FreeAIChatUpdateData(data);
        return;
    }
    WindowTab* tab = FindAIChatUpdateTab(win, pid, data->turnId);
    if (!tab) {
        FreeAIChatUpdateData(data);
        return;
    }
    bool isActiveTab = IsCurrentTab(win, tab) && win->aiChatProvider == pid;
    ApplyAIChatUpdate(win, p, data, GetTabState(tab, pid), isActiveTab);
    FreeAIChatUpdateData(data);
    AIChatUpdateApplied(win);
#else
    defer {
        FreeAIChatUpdateData(data);
    };
    AIChatTabState* chat = FindChatTurn(data->providerId, data->turnId);
    if (!chat) return;
    MainWindow* win = ChatTurnWindow(chat, data->hwndFrame);
    if (!win) return;
    int from = len(chat->chatLog);
    bool active = CurrentChat(win) == chat && win->uiState.aiChatVisible;
    ApplyAIChatUpdate(win, GetAIChatProvider(chat->provider), data, chat, active);
    SyncChatViews(chat, win, from);
#endif
}

// per stream, not global: a chat streaming on its reader thread while a
// one-shot request parses must keep its own output
void AIChatPostUpdate(AIChatStreamCtx* ctx, AIChatUpdateType type, Str text, Str details) {
    if (type == AIChatUpdateType::Finished) ctx->finished = true;
    if (AIChatCaptureSink* capture = ctx->capture) {
        if (type == AIChatUpdateType::Text) {
            capture->text.Append(text ? text : Str(""));
        } else if (type == AIChatUpdateType::Error) {
            capture->err.Append(text ? text : Str(""));
        } else if (type == AIChatUpdateType::Finished) {
            capture->finished = true;
        }
        return;
    }
    auto* data = new AIChatUpdateData();
    data->hwndFrame = ctx->hwndFrame;
    data->win = ctx->win;
    data->providerId = ctx->providerId;
    data->sessionId = ctx->sessionId ? str::Dup(ctx->sessionId) : Str{};
    data->turnId = ctx->turnId;
    data->text = text ? str::Dup(text) : Str{};
    data->details = details ? str::Dup(details) : Str{};
    data->updateType = type;
    uitask::Post(MkFunc0(OnAIChatUpdate, data), "AIChatUpdate");
}

#if !defined(SUMATRA_NG)
i64 AIChatTokenCount(Str value) {
    if (len(value) == 0 || len(value) > 15) return -1;
    for (int i = 0; i < len(value); i++) {
        if (!str::IsDigit(value.s[i])) return -1;
    }
    return ParseInt64(value);
}

void AIChatPostUsage(AIChatStreamCtx* ctx, i64 tokens, i64 limit) {
    if (tokens >= 0 && !ctx->capture)
        AIChatPostUpdate(ctx, AIChatUpdateType::TokenUsage, fmt("%d", tokens), fmt("%d", limit > 0 ? limit : 0));
}
#endif
