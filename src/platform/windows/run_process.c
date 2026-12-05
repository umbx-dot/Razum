#include "platform/process.h"

#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "common/text_buffer.h"

static void append_backslashes(TextBuffer *line, size_t count) {
    for (size_t index = 0; index < count; index++) {
        text_append(line, "\\");
    }
}

static void append_quoted(TextBuffer *line, const char *argument) {
    if (argument[0] != '\0' && strpbrk(argument, " \t\"") == NULL) {
        text_append(line, argument);
        return;
    }
    text_append(line, "\"");
    for (const char *cursor = argument;; cursor++) {
        size_t backslashes = 0;
        while (*cursor == '\\') {
            backslashes++;
            cursor++;
        }
        if (*cursor == '\0') {
            append_backslashes(line, backslashes * 2);
            break;
        }
        if (*cursor == '"') {
            append_backslashes(line, backslashes * 2 + 1);
        } else {
            append_backslashes(line, backslashes);
        }
        text_append_bytes(line, cursor, 1);
    }
    text_append(line, "\"");
}

static uintptr_t start_redirected(const char *const *arguments, const char *directory, const char *output) {
    TextBuffer line = {0};
    for (int index = 0; arguments[index] != NULL; index++) {
        if (index > 0) {
            text_append(&line, " ");
        }
        append_quoted(&line, arguments[index]);
    }
    STARTUPINFOA startup = {0};
    startup.cb = sizeof startup;
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    startup.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    startup.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    char application[MAX_PATH];
    DWORD length = GetFullPathNameA(arguments[0], sizeof application, application, NULL);
    if (length == 0 || length >= sizeof application) {
        free(line.data);
        return 0;
    }
    HANDLE capture = INVALID_HANDLE_VALUE;
    if (output != NULL) {
        SECURITY_ATTRIBUTES inheritable = {sizeof inheritable, NULL, TRUE};
        capture = CreateFileA(output, GENERIC_WRITE, FILE_SHARE_READ, &inheritable, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
        if (capture == INVALID_HANDLE_VALUE) {
            free(line.data);
            return 0;
        }
        startup.hStdOutput = capture;
    }
    PROCESS_INFORMATION process = {0};
    BOOL started = CreateProcessA(application, line.data, NULL, NULL, TRUE, 0, NULL, directory, &startup, &process);
    free(line.data);
    if (capture != INVALID_HANDLE_VALUE) {
        CloseHandle(capture);
    }
    if (!started) {
        return 0;
    }
    CloseHandle(process.hThread);
    return (uintptr_t)process.hProcess;
}

uintptr_t start_process(const char *const *arguments, const char *directory) {
    return start_redirected(arguments, directory, NULL);
}

int finish_process(uintptr_t process) {
    if (process == 0) {
        return -1;
    }
    HANDLE handle = (HANDLE)process;
    DWORD status = 1;
    BOOL exited = WaitForSingleObject(handle, INFINITE) == WAIT_OBJECT_0 && GetExitCodeProcess(handle, &status);
    CloseHandle(handle);
    return exited ? (int)status : -1;
}

int process_worker_count(void) {
    SYSTEM_INFO system;
    GetSystemInfo(&system);
    DWORD processors = system.dwNumberOfProcessors;
    return processors == 0 ? 1 : processors > 64 ? 64 : (int)processors;
}

int run_process_output(const char *const *arguments, const char *directory, const char *output) {
    return finish_process(start_redirected(arguments, directory, output));
}

int run_process(const char *const *arguments, const char *directory) {
    return run_process_output(arguments, directory, NULL);
}
