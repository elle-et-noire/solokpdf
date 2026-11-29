#include <stdio.h>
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

int main(int argc, char** argv) {
    if (argc > 1 && strcmp(argv[1], "--hold-child") == 0) {
        Sleep(INFINITE);
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "app-server") == 0) {
        char line[1024];
        while (fgets(line, sizeof(line), stdin)) {
            if (!strstr(line, "model/list")) continue;
            puts("{\"id\":2,\"result\":{\"data\":[{\"model\":\"gpt-6.1-sol\",\"hidden\":false,"
                 "\"supportedReasoningEfforts\":[{\"effort\":\"high\"}]}]}}");
            fflush(stdout);
        }
        return 1;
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
    if (claude && strstr(prompt, "reject page image")) {
        puts(
            "{\"type\":\"result\",\"subtype\":\"error_during_execution\",\"is_error\":true,"
            "\"errors\":[\"The selected model cannot read images\"]}");
        return 1;
    }
    if (strstr(prompt, "check page citations")) {
        char file[MAX_PATH];
        char reply[4096];
        DWORD fileLen = GetEnvironmentVariableA("SOLOKPDF_CITATION_PROMPT", file, sizeof(file));
        DWORD replyLen = GetEnvironmentVariableA("SOLOKPDF_CITATION_REPLY", reply, sizeof(reply));
        if (fileLen == 0 || fileLen >= sizeof(file) || replyLen == 0 || replyLen >= sizeof(reply)) return 1;
        FILE* out = fopen(file, "wb");
        if (!out) return 1;
        fputs(prompt, out);
        fclose(out);
        if (claude) {
            puts("{\"type\":\"assistant\",\"message\":{\"content\":[{\"type\":\"tool_use\",\"name\":\"Bash\","
                 "\"input\":{\"command\":\"echo '<img src=x>'\\nsecond line\"}}]}}");
            printf("{\"type\":\"assistant\",\"message\":{\"content\":[{\"type\":\"text\",\"text\":%s}]}}\n", reply);
            puts("{\"type\":\"result\",\"subtype\":\"success\"}");
        } else {
            puts("{\"type\":\"item.completed\",\"item\":{\"type\":\"command_execution\","
                 "\"command\":\"echo '<img src=x>'\\nsecond line\"}}");
            printf("{\"type\":\"item.completed\",\"item\":{\"type\":\"agent_message\",\"text\":%s}}\n", reply);
        }
        return 0;
    }
    if (strstr(prompt, "check page context")) {
        const char* result = "invalid PDF context";
        if (strcmp(prompt, "check page context") == 0) {
            result = "question only";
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
