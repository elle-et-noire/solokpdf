#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

static int hold_turn(char label) {
    char exe[MAX_PATH];
    DWORD len = GetModuleFileNameA(NULL, exe, sizeof(exe));
    if (len == 0 || len == sizeof(exe)) return 1;
    char cmd[MAX_PATH + 32];
    snprintf(cmd, sizeof(cmd), "\"%s\" --hold-child", exe);
    STARTUPINFOA startup = {sizeof(startup)};
    PROCESS_INFORMATION child = {0};
    if (!CreateProcessA(exe, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &startup, &child)) return 1;
    CloseHandle(child.hThread);
    CloseHandle(child.hProcess);
    printf("{\"type\":\"item.completed\",\"item\":{\"type\":\"agent_message\",\"text\":\"partial %c child=%lu\"}}\n",
           label, child.dwProcessId);
    fflush(stdout);
    Sleep(INFINITE);
    return 0;
}

static int exit_with_stdout_child(void) {
    char exe[MAX_PATH];
    DWORD len = GetModuleFileNameA(NULL, exe, sizeof(exe));
    if (len == 0 || len == sizeof(exe)) return 1;
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    if (!SetHandleInformation(output, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT)) return 1;
    char cmd[MAX_PATH + 32];
    snprintf(cmd, sizeof(cmd), "\"%s\" --stdout-child", exe);
    STARTUPINFOA startup = {sizeof(startup)};
    PROCESS_INFORMATION child = {0};
    if (!CreateProcessA(exe, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &startup, &child)) return 1;
    CloseHandle(child.hThread);
    CloseHandle(child.hProcess);
    printf("{\"type\":\"item.completed\",\"item\":{\"type\":\"agent_message\",\"text\":\"last reply without newline\"}}");
    return 0;
}

static void wait_for_probe(const char* trace, const char* suffix) {
    char path[MAX_PATH + 16];
    snprintf(path, sizeof(path), "%s%s", trace, suffix);
    const DWORD deadline = GetTickCount() + 15000;
    while (GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES && (LONG)(deadline - GetTickCount()) > 0) {
        Sleep(20);
    }
}

static void read_pdf_probe(const char* trace) {
    char name[MAX_PATH + 16];
    snprintf(name, sizeof(name), "%s.pdf-path", trace);
    FILE* request = fopen(name, "rb");
    if (!request) return;
    char path[MAX_PATH * 4];
    size_t length = fread(path, 1, sizeof(path) - 1, request);
    fclose(request);
    path[length] = 0;
    DeleteFileA(name);
    FILE* pdf = fopen(path, "rb");
    if (!pdf) return;
    snprintf(name, sizeof(name), "%s.pdf-read", trace);
    FILE* capture = fopen(name, "wb");
    if (capture) {
        char bytes[4096];
        size_t n;
        while ((n = fread(bytes, 1, sizeof(bytes), pdf)) != 0) fwrite(bytes, 1, n, capture);
        fclose(capture);
    }
    fclose(pdf);
}

static void perf_reply(void) {
    char path[MAX_PATH];
    DWORD len = GetEnvironmentVariableA("SOLOKPDF_CHAT_PERF_MOCK", path, sizeof(path));
    if (!len || len >= sizeof(path)) return;
    LARGE_INTEGER now;
    if (!QueryPerformanceCounter(&now)) return;
    FILE* report = fopen(path, "ab");
    if (!report) return;
    fprintf(report, "%lu %lld\n", GetCurrentProcessId(), now.QuadPart);
    fclose(report);
}

static int app_server(void) {
    const char* thread = "10000000-0000-4000-8000-000000000005";
    char trace[MAX_PATH];
    DWORD traceLen = GetEnvironmentVariableA("SOLOKPDF_NATIVE_CHAT_TRACE", trace, sizeof(trace));
    int native = traceLen > 0 && traceLen < sizeof(trace);
    if (native) {
        char forceExec[MAX_PATH + 8];
        snprintf(forceExec, sizeof(forceExec), "%s.exec", trace);
        native = GetFileAttributesA(forceExec) == INVALID_FILE_ATTRIBUTES;
        char cmdTrace[MAX_PATH + 8];
        snprintf(cmdTrace, sizeof(cmdTrace), "%s.cmd", trace);
        FILE* cmd = fopen(cmdTrace, "wb");
        if (cmd) {
            fputs(GetCommandLineA(), cmd);
            fclose(cmd);
        }
    }
    static char line[256 * 1024];
    while (fgets(line, sizeof(line), stdin)) {
        if (strstr(line, "\"method\":\"initialize\"")) {
            if (native)
                puts("{\"id\":1,\"result\":{\"userAgent\":\"mock-codex\"}}");
            else
                puts("{\"id\":1,\"error\":{\"code\":-32601,\"message\":\"Mock uses exec\"}}");
        } else if (strstr(line, "model/list")) {
            puts("{\"id\":2,\"result\":{\"data\":[{\"model\":\"gpt-6.1-sol\",\"hidden\":false,"
                 "\"supportedReasoningEfforts\":[{\"effort\":\"high\"}]}]}}");
        } else if (native) {
            FILE* log = fopen(trace, "ab");
            if (!log) return 1;
            fputs(line, log);
            fclose(log);
            if (strstr(line, "thread/start") || strstr(line, "thread/resume")) {
                char never[MAX_PATH + 8];
                snprintf(never, sizeof(never), "%s.never", trace);
                int ask = strstr(line, "\"approvalPolicy\":\"on-request\"") &&
                          GetFileAttributesA(never) == INVALID_FILE_ATTRIBUTES;
                printf("{\"id\":2,\"result\":{\"thread\":{\"id\":\"%s\"},\"approvalPolicy\":\"%s\","
                       "\"approvalsReviewer\":\"user\"}}\n", thread, ask ? "on-request" : "never");
            } else if (strstr(line, "turn/start")) {
                printf("{\"id\":3,\"result\":{\"turn\":{\"id\":\"turn-1\"}}}\n");
                wait_for_probe(trace, ".hold-files");
                read_pdf_probe(trace);
                // ask like Codex does with approval_policy=on-request, then report the answer
                int askCommand = strstr(line, "needs approval") != NULL;
                int askAccess = strstr(line, "needs access") != NULL;
                if (askCommand || askAccess) {
                    if (askCommand) {
                        printf("{\"id\":0,\"method\":\"item/commandExecution/requestApproval\",\"params\":{"
                               "\"threadId\":\"%s\",\"turnId\":\"turn-1\",\"itemId\":\"c1\",\"command\":\"type "
                               "probe.txt\",\"cwd\":\"C:\\\\probe\",\"reason\":\"read outside the sandbox\"}}\n",
                               thread);
                    } else {
                        printf("{\"id\":\"p-1\",\"method\":\"item/permissions/requestApproval\",\"params\":{"
                               "\"threadId\":\"%s\",\"turnId\":\"turn-1\",\"itemId\":\"p1\",\"cwd\":\"C:\\\\probe\","
                               "\"permissions\":{\"fileSystem\":{\"entries\":[{\"access\":\"read\",\"path\":{"
                               "\"type\":\"path\",\"path\":\"C:\\\\probe\\\\a.pdf\"}}]},\"network\":null}}}\n",
                               thread);
                    }
                    fflush(stdout);
                    if (!fgets(line, sizeof(line), stdin)) return 0;
                    log = fopen(trace, "ab");
                    if (!log) return 1;
                    fputs(line, log);
                    fclose(log);
                    const char* answer = strstr(line, "\"accept\"")        ? "accepted"
                                         : strstr(line, "\"decline\"")     ? "declined"
                                         : strstr(line, "\"read\"")        ? "granted"
                                         : strstr(line, "\"permissions\"") ? "refused"
                                                                           : "cancelled";
                    if (strcmp(answer, "cancelled") == 0) {
                        fflush(stdout);
                        continue;
                    }
                    printf("{\"method\":\"item/agentMessage/delta\",\"params\":{\"threadId\":\"%s\","
                           "\"turnId\":\"turn-1\",\"delta\":\"approval %s\"}}\n", thread, answer);
                    printf("{\"method\":\"turn/completed\",\"params\":{\"threadId\":\"%s\","
                           "\"turn\":{\"id\":\"turn-1\",\"status\":\"completed\"}}}\n", thread);
                    fflush(stdout);
                    continue;
                }
                const char* reply = strstr(line, "hold native turn") ? "native partial" : "native follow-up";
                printf("{\"method\":\"item/agentMessage/delta\",\"params\":{\"threadId\":\"%s\","
                       "\"turnId\":\"turn-1\",\"delta\":\"%s\"}}\n", thread, reply);
                perf_reply();
                if (strstr(line, "hold native turn")) {
                    fflush(stdout);
                    continue;
                }
                printf("{\"method\":\"thread/tokenUsage/updated\",\"params\":{\"threadId\":\"%s\",\"turnId\":\"turn-1\","
                       "\"tokenUsage\":{\"last\":{\"totalTokens\":48000},\"total\":{\"totalTokens\":93000},"
                       "\"modelContextWindow\":200000}}}\n", thread);
                printf("{\"method\":\"turn/completed\",\"params\":{\"threadId\":\"%s\","
                       "\"turn\":{\"id\":\"turn-1\",\"status\":\"completed\"}}}\n", thread);
            } else if (strstr(line, "turn/interrupt")) {
                puts("{\"id\":4,\"result\":{}}");
                printf("{\"method\":\"turn/completed\",\"params\":{\"threadId\":\"%s\","
                       "\"turn\":{\"id\":\"turn-1\",\"status\":\"interrupted\"}}}\n", thread);
            }
        }
        fflush(stdout);
    }
    if (native) wait_for_probe(trace, ".keep-job");
    return 0;
}

static const char* flag_value(int argc, char** argv, const char* flag) {
    for (int i = 1; i + 1 < argc; i++) {
        if (strcmp(argv[i], flag) == 0) return argv[i + 1];
    }
    return "";
}

static int make_title(int argc, char** argv, int claude) {
    char trace[MAX_PATH];
    DWORD len = GetEnvironmentVariableA("SOLOKPDF_TITLE_TRACE", trace, sizeof(trace));
    if (len == 0 || len >= sizeof(trace)) return 1;
    FILE* out = fopen(trace, "ab");
    if (!out) return 1;
    fprintf(out, "%s\n", GetCommandLineA());
    fclose(out);

    const char* model = flag_value(argc, argv, "--model");
    const char* prompt = argv[argc - 1];
    if (!strstr(prompt, "Question: ")) return 1;
    if (claude) {
        if (strcmp(model, "haiku") || strcmp(flag_value(argc, argv, "--output-format"), "json")) return 1;
        puts("{\"type\":\"result\",\"is_error\":false,\"result\":\"Page\\n citations\"}");
    } else {
        if (strcmp(model, "gpt-6-luna") || strcmp(flag_value(argc, argv, "--sandbox"), "read-only")) return 1;
        puts("{\"type\":\"item.completed\",\"item\":{\"type\":\"agent_message\",\"text\":\"PDF comparison\"}}");
        puts("{\"type\":\"turn.completed\"}");
    }
    return 0;
}

int main(int argc, char** argv) {
    if (argc > 1 && strcmp(argv[1], "--stdout-child") == 0) {
        Sleep(15000);
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "--hold-child") == 0) {
        Sleep(INFINITE);
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "app-server") == 0) return app_server();
    for (int i = 2; i < argc; i++) {
        if (strcmp(argv[i], "--no-session-persistence") == 0) return make_title(argc, argv, 1);
        if (strcmp(argv[i], "--ephemeral") == 0) return make_title(argc, argv, 0);
    }
    char cmdTrace[MAX_PATH];
    DWORD cmdTraceLen = GetEnvironmentVariableA("SOLOKPDF_NATIVE_CHAT_TRACE", cmdTrace, MAX_PATH - 8);
    if (cmdTraceLen > 0 && cmdTraceLen < MAX_PATH - 8) {
        strcat(cmdTrace, ".cmd");
        FILE* cmd = fopen(cmdTrace, "wb");
        if (cmd) {
            fputs(GetCommandLineA(), cmd);
            fclose(cmd);
        }
    }
    char pathTrace[MAX_PATH];
    DWORD pathTraceLen = GetEnvironmentVariableA("SOLOKPDF_PATH_TRACE", pathTrace, sizeof(pathTrace));
    if (pathTraceLen > 0 && pathTraceLen < sizeof(pathTrace)) {
        FILE* out = fopen(pathTrace, "wb");
        if (!out) return 1;
        const char* path = getenv("PATH");
        fputs(path ? path : "", out);
        fclose(out);
    }
    for (int i = 1; i < argc; i++) {
        if (!strstr(argv[i], "check approval flag")) continue;
        char path[MAX_PATH];
        DWORD len = GetEnvironmentVariableA("SOLOKPDF_APPROVAL_TRACE", path, sizeof(path));
        if (len == 0 || len >= sizeof(path)) return 1;
        FILE* trace = fopen(path, "wb");
        if (!trace) return 1;
        fputs(GetCommandLineA(), trace);
        return fclose(trace);
    }
    const char* prompt = argc > 1 ? argv[argc - 1] : "";
    int claude = argc > 1 && strcmp(argv[1], "-p") == 0;
    int piped = claude;
    int streamInput = 0;
    int imageCount = 0;
    char copyDir[MAX_PATH];
    DWORD copyLen = GetEnvironmentVariableA("SOLOKPDF_IMAGE_COPY_DIR", copyDir, sizeof(copyDir));
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-") == 0) piped = 1;
        if (strcmp(argv[i], "--input-format") == 0 && i + 1 < argc && strcmp(argv[i + 1], "stream-json") == 0)
            streamInput = 1;
        const char arg[] = "--image=";
        if (strncmp(argv[i], arg, sizeof(arg) - 1) != 0) continue;
        imageCount++;
        const char* path = argv[i] + sizeof(arg) - 1;
        const char* name = strrchr(path, '\\');
        char dest[MAX_PATH];
        if (!name || copyLen == 0 || copyLen >= sizeof(copyDir)) return 1;
        snprintf(dest, sizeof(dest), "%s%s", copyDir, name);
        if (!CopyFileA(path, dest, FALSE)) return 1;
    }
    static char input[256 * 1024];
    if (streamInput) {
        if (!fgets(input, sizeof(input), stdin)) return 1;
        prompt = input;
    } else if (piped) {
        size_t bytes = fread(input, 1, sizeof(input) - 1, stdin);
        input[bytes] = 0;
        prompt = input;
    }
    if (claude && strstr(prompt, "hold claude turn")) {
        puts("{\"type\":\"assistant\",\"message\":{\"content\":[{\"type\":\"text\",\"text\":\"Claude partial\"}]}}");
        fflush(stdout);
        char control[512];
        if (!fgets(control, sizeof(control), stdin) || !strstr(control, "\"type\":\"control_request\"") ||
            !strstr(control, "\"subtype\":\"interrupt\"")) return 1;
        char trace[MAX_PATH];
        DWORD traceLen = GetEnvironmentVariableA("SOLOKPDF_CLAUDE_STOP_TRACE", trace, sizeof(trace));
        if (traceLen == 0 || traceLen >= sizeof(trace)) return 1;
        FILE* out = fopen(trace, "wb");
        if (!out) return 1;
        fputs(control, out);
        fclose(out);
        puts("{\"type\":\"result\",\"subtype\":\"success\"}");
        return 0;
    }
    if (claude && strstr(prompt, "reject page image")) {
        puts(
            "{\"type\":\"result\",\"subtype\":\"error_during_execution\",\"is_error\":true,"
            "\"errors\":[\"The selected model cannot read images\"]}");
        return 1;
    }
    int links = strstr(prompt, "check pdf links") != NULL;
    if (links || strstr(prompt, "check page citations")) {
        char file[MAX_PATH];
        char reply[4096];
        const char* replyVar = links ? "SOLOKPDF_LINK_REPLY" : "SOLOKPDF_CITATION_REPLY";
        DWORD fileLen = GetEnvironmentVariableA("SOLOKPDF_CITATION_PROMPT", file, sizeof(file));
        DWORD replyLen = GetEnvironmentVariableA(replyVar, reply, sizeof(reply));
        if (fileLen == 0 || fileLen >= sizeof(file) || replyLen == 0 || replyLen >= sizeof(reply)) return 1;
        FILE* out = fopen(file, "wb");
        if (!out) return 1;
        fputs(prompt, out);
        fclose(out);
        if (claude) {
            puts("{\"type\":\"assistant\",\"message\":{\"content\":[{\"type\":\"tool_use\",\"name\":\"Bash\","
                 "\"input\":{\"command\":\"echo '<img src=x>'\\nsecond line\"}}]}}");
            printf("{\"type\":\"assistant\",\"message\":{\"content\":[{\"type\":\"text\",\"text\":%s}],"
                   "\"usage\":{\"input_tokens\":23,\"cache_read_input_tokens\":100,"
                   "\"cache_creation_input_tokens\":2}}}\n", reply);
            // the CLI's own "type" comes after nested ones
            puts("{\"usage\":{\"iterations\":[{\"type\":\"message\"}]},\"is_error\":false,"
                 "\"subtype\":\"success\",\"type\":\"result\"}");
        } else {
            puts("{\"type\":\"item.completed\",\"item\":{\"type\":\"command_execution\","
                 "\"command\":\"echo '<img src=x>'\\nsecond line\"}}");
            printf("{\"type\":\"item.completed\",\"item\":{\"type\":\"agent_message\",\"text\":%s}}\n", reply);
        }
        return 0;
    }
    if (strstr(prompt, "check page context")) {
        const char* result = "invalid PDF context";
        if (imageCount == 0 && !strstr(prompt, "\"source\":") &&
            (strstr(prompt, "\"document\":\"a.pdf\",\"page\":2,\"path\":\"") ||
             strstr(prompt, "\"document\":\"restricted.pdf\",\"page\":1,\"path\":\""))) {
            result = "PDF reference only";
        } else if (strstr(prompt, "\"document\":\"a.pdf\",\"page\":2") &&
                   strstr(prompt, "page 2 top") && !strstr(prompt, "page 1 top")) {
            result = "page 2 only";
        } else if (strstr(prompt, "\"document\":\"redaction.pdf\",\"page\":1") &&
                   strstr(prompt, "TEXT_TO_REDACT")) {
            result = "original page text";
        } else if (strstr(prompt, "\"document\":\"redaction.pdf\",\"page\":1") && imageCount == 1 &&
                   strstr(prompt, "\"text\":\"\",\"image\":1")) {
            result = "redacted page image only";
        }
        printf("{\"type\":\"item.completed\",\"item\":{\"type\":\"agent_message\",\"text\":\"%s\"}}\n", result);
        return 0;
    }
    if (strstr(prompt, "hold-turn A")) return hold_turn('A');
    if (strstr(prompt, "hold-turn B")) return hold_turn('B');
    if (strstr(prompt, "exit-with-stdout-child")) return exit_with_stdout_child();
    if (strstr(prompt, "complete-before-exit")) {
        puts("{\"type\":\"item.completed\",\"item\":{\"type\":\"agent_message\",\"text\":\"reply before exit\"}}");
        puts("{\"type\":\"turn.completed\"}");
        fflush(stdout);
        Sleep(15000);
        return 0;
    }
    if (strstr(prompt, "First question about A")) {
        puts("{\"type\":\"thread.started\",\"thread_id\":\"10000000-0000-4000-8000-000000000001\"}");
    } else if (strstr(prompt, "First question about B")) {
        puts("{\"type\":\"thread.started\",\"thread_id\":\"10000000-0000-4000-8000-000000000002\"}");
    }
    if (strstr(prompt, "codex-turn-failed")) {
        puts("{\"type\":\"turn.failed\",\"error\":{\"message\":\"Selected model requires a newer CLI\"}}");
        return 1;
    }
    if (strstr(prompt, "effort-reject")) {
        puts("{\"type\":\"turn.failed\",\"error\":{\"message\":\"Requested reasoning effort is unavailable\"}}");
        return 1;
    }
    if (strstr(prompt, "codex-error")) {
        // like codex 0.x: a retry, then the error twice, the second time in turn.failed
        const char* api = "{\\\"type\\\":\\\"error\\\",\\\"status\\\":400,\\\"error\\\":{\\\"message\\\":"
                          "\\\"Selected model is unavailable\\\"}}";
        puts("{\"type\":\"error\",\"message\":\"Reconnecting... 1/5\"}");
        printf("{\"type\":\"error\",\"message\":\"%s\"}\n", api);
        printf("{\"type\":\"turn.failed\",\"error\":{\"message\":\"%s\"}}\n", api);
        return 1;
    }
    if (strstr(prompt, "codex-plain-error")) {
        fputs("error: unexpected argument '--json'\n", stderr);
        return 1;
    }
    const char* model = "missing";
    const char* effort = "default";
    int effortLen = (int)strlen(effort);
    const char effortKey[] = "model_reasoning_effort=\"";
    for (int i = 1; i + 1 < argc; i++) {
        if (strcmp(argv[i], "-m") == 0) model = argv[i + 1];
        if (strcmp(argv[i], "-c") == 0 && strncmp(argv[i + 1], effortKey, sizeof(effortKey) - 1) == 0) {
            const char* value = argv[i + 1] + sizeof(effortKey) - 1;
            int valueLen = (int)strlen(value);
            if (valueLen && value[valueLen - 1] == '"') {
                effort = value;
                effortLen = valueLen - 1;
            }
        }
    }
    printf("{\"type\":\"item.completed\",\"item\":{\"type\":\"agent_message\",\"text\":\"%s effort=%.*s\"}}\n",
           model, effortLen, effort);
    return 0;
}
