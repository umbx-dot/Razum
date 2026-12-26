#include "common/diagnostics.h"
#include "platform/process.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *diagnostic_source_path = "<input>";
bool diagnostic_silent = false;

typedef struct {
    const char *path;
    const char *text;
} DiagnosticSource;

static DiagnosticSource *sources = NULL;
static int source_count = 0;
static int source_capacity = 0;

void register_diagnostic_source(const char *path, const char *text) {
    if (path == NULL || text == NULL) {
        return;
    }
    for (int i = 0; i < source_count; i++) {
        if (strcmp(sources[i].path, path) == 0) {
            sources[i].text = text;
            return;
        }
    }
    if (source_count == source_capacity) {
        int next = source_capacity == 0 ? 32 : source_capacity * 2;
        DiagnosticSource *grown = realloc(sources, (size_t)next * sizeof *grown);
        if (grown == NULL) {
            return;
        }
        sources = grown;
        source_capacity = next;
    }
    sources[source_count++] = (DiagnosticSource){path, text};
}

void clear_diagnostic_sources(void) {
    free(sources);
    sources = NULL;
    source_count = 0;
    source_capacity = 0;
}

static const char *find_source_text(const char *path) {
    if (path == NULL) {
        return NULL;
    }
    for (int i = source_count - 1; i >= 0; i--) {
        if (strcmp(sources[i].path, path) == 0) {
            return sources[i].text;
        }
    }
    return NULL;
}

static bool rich_diagnostics_enabled(void) {
    const char *mode = getenv("RZ_DIAGNOSTICS");
    if (mode != NULL) {
        if (strcmp(mode, "plain") == 0) {
            return false;
        }
        if (strcmp(mode, "rich") == 0) {
            return true;
        }
    }
    return stderr_is_tty();
}

static bool use_color(void) {
    if (getenv("NO_COLOR") != NULL) {
        return false;
    }
    const char *mode = getenv("RZ_DIAGNOSTICS");
    if (mode != NULL && strcmp(mode, "rich") == 0) {
        return true;
    }
    return stderr_is_tty();
}

static bool is_ident_char(char ch) {
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_';
}

static void print_source_snippet(const char *text, int line, int column, bool color, bool warning) {
    if (text == NULL || line < 1) {
        return;
    }
    const char *cursor = text;
    int current = 1;
    while (*cursor != '\0' && current < line) {
        if (*cursor == '\n') {
            current++;
        }
        cursor++;
    }
    if (current != line) {
        return;
    }
    const char *end = cursor;
    while (*end != '\0' && *end != '\n' && *end != '\r') {
        end++;
    }
    int len = (int)(end - cursor);
    int col = column > 0 ? column : 1;
    if (col > len + 1) {
        col = len + 1;
    }
    int span = 1;
    if (col <= len && is_ident_char(cursor[col - 1])) {
        while (col - 1 + span < len && is_ident_char(cursor[col - 1 + span])) {
            span++;
        }
    }
    char num_buf[16];
    int width = snprintf(num_buf, sizeof num_buf, "%d", line);
    if (width < 3) {
        width = 3;
    }
    if (color) {
        fprintf(stderr, "\033[1;34m%*d |\033[0m %.*s\n", width, line, len, cursor);
        fprintf(stderr, "\033[1;34m%*s |\033[0m ", width, "");
    } else {
        fprintf(stderr, "%*d | %.*s\n", width, line, len, cursor);
        fprintf(stderr, "%*s | ", width, "");
    }
    for (int i = 0; i < col - 1; i++) {
        fputc(cursor[i] == '\t' ? '\t' : ' ', stderr);
    }
    if (color) {
        fputs(warning ? "\033[1;33m^" : "\033[1;31m^", stderr);
        for (int i = 1; i < span; i++) {
            fputc('~', stderr);
        }
        fputs("\033[0m\n", stderr);
    } else {
        fputc('^', stderr);
        for (int i = 1; i < span; i++) {
            fputc('~', stderr);
        }
        fputc('\n', stderr);
    }
}

void compile_warning(int line, int column, const char *format, ...) {
    if (diagnostic_silent) {
        return;
    }
    bool rich = rich_diagnostics_enabled();
    bool color = rich && use_color();
    va_list arguments;
    va_start(arguments, format);
    if (color) {
        fprintf(stderr, "\033[1m%s:%d:%d:\033[0m \033[1;33mwarning:\033[0m ", diagnostic_source_path, line, column);
    } else {
        fprintf(stderr, "%s:%d:%d: warning: ", diagnostic_source_path, line, column);
    }
    vfprintf(stderr, format, arguments);
    fputc('\n', stderr);
    va_end(arguments);
    if (rich) {
        print_source_snippet(find_source_text(diagnostic_source_path), line, column, color, true);
    }
}

noreturn void compile_error(int line, int column, const char *format, ...) {
    if (!diagnostic_silent) {
        bool rich = rich_diagnostics_enabled();
        bool color = rich && use_color();
        va_list arguments;
        va_start(arguments, format);
        if (color) {
            fprintf(stderr, "\033[1m%s:%d:%d:\033[0m \033[1;31merror:\033[0m ", diagnostic_source_path, line, column);
        } else {
            fprintf(stderr, "%s:%d:%d: error: ", diagnostic_source_path, line, column);
        }
        vfprintf(stderr, format, arguments);
        fputc('\n', stderr);
        va_end(arguments);
        if (rich) {
            print_source_snippet(find_source_text(diagnostic_source_path), line, column, color, false);
        }
    }
    diagnostic_count++;
    if (diagnostic_recovery == NULL || diagnostic_count >= DIAGNOSTIC_LIMIT) {
        if (!diagnostic_silent && diagnostic_count >= DIAGNOSTIC_LIMIT) {
            fprintf(stderr, "%s: stopping after %d errors\n", diagnostic_source_path, diagnostic_count);
        }
        exit(1);
    }
    longjmp(*diagnostic_recovery, 1);
}
