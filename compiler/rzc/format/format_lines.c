#include "format/format.h"
#include "format/format_internal.h"

#include <stdlib.h>
#include <string.h>

#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"
#else
#include "common/text_buffer.h"

static void append_indent(TextBuffer *out, int depth) {
    for (int i = 0; i < depth; i++) {
        text_append(out, "    ");
    }
}
#endif

char *format_razum_source(const char *text, size_t length) {
#ifdef RAZUM_NATIVE_FRONTEND
    size_t cap = length * 2 + 64;
    char *buf = malloc(cap);
    if (buf == NULL) {
        return calloc(1, 1);
    }
    int64_t needed = rzc_format_source((uint8_t *)(uintptr_t)text, (int64_t)length, (uint8_t *)buf, (int64_t)cap);
    if ((size_t)needed >= cap) {
        free(buf);
        cap = (size_t)needed + 1;
        buf = malloc(cap);
        if (buf == NULL) {
            return calloc(1, 1);
        }
        (void)rzc_format_source((uint8_t *)(uintptr_t)text, (int64_t)length, (uint8_t *)buf, (int64_t)cap);
    }
    return buf;
#else
    TextBuffer out = {0};
    int brace_depth = 0;
    int import_depth = 0;
    int switch_depths[64];
    int switch_count = 0;
    bool in_asm = false;
    int asm_brace_depth = 0;
    bool in_block_comment = false;
    bool in_raw_string = false;
    int blank_run = 0;
    bool emitted_any = false;

    FmtToken tokens[1024];
    size_t pos = 0;
    while (pos < length) {
        size_t line_start = pos;
        while (pos < length && text[pos] != '\n') {
            pos++;
        }
        size_t line_end = pos;
        if (pos < length && text[pos] == '\n') {
            pos++;
        }
        while (line_end > line_start && (text[line_end - 1] == '\r' || text[line_end - 1] == ' ' || text[line_end - 1] == '\t')) {
            line_end--;
        }

        if (in_raw_string) {
            text_append_bytes(&out, text + line_start, line_end - line_start);
            text_append(&out, "\n");
            for (size_t k = line_start; k < line_end; k++) {
                if (text[k] == '`') {
                    in_raw_string = !in_raw_string;
                }
            }
            emitted_any = true;
            blank_run = 0;
            continue;
        }

        size_t trim_start = line_start;
        while (trim_start < line_end && (text[trim_start] == ' ' || text[trim_start] == '\t')) {
            trim_start++;
        }
        size_t trim_len = line_end - trim_start;

        if (trim_len == 0) {
            if (emitted_any && blank_run == 0) {
                text_append(&out, "\n");
                blank_run = 1;
            }
            continue;
        }
        blank_run = 0;
        emitted_any = true;

        if (in_block_comment) {
            append_indent(&out, brace_depth + import_depth);
            text_append_bytes(&out, text + trim_start, trim_len);
            text_append(&out, "\n");
            for (size_t k = trim_start; k + 1 < line_end; k++) {
                if (text[k] == '*' && text[k + 1] == '/') {
                    in_block_comment = false;
                    break;
                }
            }
            continue;
        }

        if (in_asm) {
            if (trim_len == 1 && text[trim_start] == '}') {
                in_asm = false;
                if (brace_depth > 0) {
                    brace_depth--;
                }
                append_indent(&out, brace_depth);
                text_append(&out, "}\n");
            } else {
                bool is_label = text[line_end - 1] == ':' || strstr(text + trim_start, " equ ") != NULL;
                int base = asm_brace_depth;
                append_indent(&out, is_label ? base : base + 1);
                text_append_bytes(&out, text + trim_start, trim_len);
                text_append(&out, "\n");
            }
            continue;
        }

        int count = format_lex_line(text + trim_start, trim_len, tokens, 1024);
        if (count == 0) {
            continue;
        }

        if (tokens[0].kind == FT_COMMENT && count == 1 && tokens[0].length >= 2 &&
            tokens[0].start[0] == '/' && tokens[0].start[1] == '*' &&
            (tokens[0].length < 4 || tokens[0].start[tokens[0].length - 2] != '*' || tokens[0].start[tokens[0].length - 1] != '/')) {
            in_block_comment = true;
        }

        int leading_closes = 0;
        while (leading_closes < count && (format_tok_eq(tokens[leading_closes], "}") ||
               (import_depth > 0 && format_tok_eq(tokens[leading_closes], ")")))) {
            if (format_tok_eq(tokens[leading_closes], "}")) {
                if (switch_count > 0 && switch_depths[switch_count - 1] == brace_depth) {
                    switch_count--;
                }
                if (brace_depth > 0) {
                    brace_depth--;
                }
            } else if (import_depth > 0) {
                import_depth--;
            }
            leading_closes++;
        }

        bool is_case = count > 0 && (format_tok_eq(tokens[0], "case") || format_tok_eq(tokens[0], "default"));
        bool in_switch = switch_count > 0 && switch_depths[switch_count - 1] == brace_depth;
        int indent = brace_depth + import_depth;
        if (is_case && in_switch && indent > 0) {
            indent--;
        }
        append_indent(&out, indent);

        for (int i = 0; i < count; i++) {
            if (i > 0 && format_needs_space_between(tokens, count, i, is_case, import_depth > 0)) {
                text_append(&out, " ");
            }
            text_append_bytes(&out, tokens[i].start, tokens[i].length);
        }
        text_append(&out, "\n");

        bool starts_switch = false;
        bool starts_asm = false;
        for (int i = 0; i < count; i++) {
            if (tokens[i].kind == FT_STRING && tokens[i].length > 0 && tokens[i].start[0] == '`') {
                if (tokens[i].length == 1 || tokens[i].start[tokens[i].length - 1] != '`') {
                    in_raw_string = true;
                }
            }
            if (format_tok_eq(tokens[i], "switch")) {
                starts_switch = true;
            }
            if (format_tok_eq(tokens[i], "asm")) {
                starts_asm = true;
            }
            if (i >= leading_closes) {
                if (format_tok_eq(tokens[i], "{")) {
                    brace_depth++;
                    if (starts_switch && switch_count < 64) {
                        switch_depths[switch_count++] = brace_depth;
                        starts_switch = false;
                    }
                    if (starts_asm) {
                        in_asm = true;
                        asm_brace_depth = brace_depth - 1;
                        starts_asm = false;
                    }
                } else if (format_tok_eq(tokens[i], "}")) {
                    if (switch_count > 0 && switch_depths[switch_count - 1] == brace_depth) {
                        switch_count--;
                    }
                    if (brace_depth > 0) {
                        brace_depth--;
                    }
                } else if (format_tok_eq(tokens[i], "import") && i + 1 < count && format_tok_eq(tokens[i + 1], "(")) {
                    import_depth++;
                } else if (import_depth > 0 && format_tok_eq(tokens[i], ")")) {
                    import_depth--;
                }
            }
        }
    }

    if (out.data == NULL) {
        return calloc(1, 1);
    }
    return out.data;
#endif
}
