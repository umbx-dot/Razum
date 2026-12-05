#include "codegen/assembly_macros.h"

#include <stdio.h>

#include "codegen/codegen.h"

static bool append_parameter(TextBuffer *line, const AssemblyTokenSpan *arguments, int arity, int index, bool padded) {
    char count[4];
    AssemblyTokenSpan replacement;
    if (index == 0) {
        int digits = snprintf(count, sizeof count, "%d", arity);
        replacement = (AssemblyTokenSpan){count, (size_t)digits};
    } else {
        replacement = index <= arity ? arguments[index - 1] : (AssemblyTokenSpan){"", 0};
    }
    size_t margin = padded ? 2 : 0;
    if (replacement.length + margin > ASSEMBLY_MACRO_BYTES - line->length) {
        return false;
    }
    if (padded) {
        text_append_bytes(line, " ", 1);
    }
    text_append_bytes(line, replacement.text, replacement.length);
    if (padded) {
        text_append_bytes(line, " ", 1);
    }
    return true;
}

static bool append_range(TextBuffer *line, const AssemblyTokenSpan *arguments, int arity, int first, int last) {
    if (last < 0) {
        return append_parameter(line, arguments, arity, first, false);
    }
    if (first > arity || last > arity) {
        return false;
    }
    int step = first <= last ? 1 : -1;
    for (int index = first;; index += step) {
        if (!append_parameter(line, arguments, arity, index, false)) {
            return false;
        }
        if (index == last) {
            return true;
        }
        if (line->length == ASSEMBLY_MACRO_BYTES) {
            return false;
        }
        text_append_bytes(line, ",", 1);
    }
}

bool substitute_assembly_macro(TextBuffer *line, const char *start, size_t width, const AssemblyTokenSpan *arguments, int arity, size_t expansion) {
    const char *end = start + width;
    for (const char *at = start; at < end;) {
        const char *literal = at;
        while (literal < end && *literal != '%') {
            if (*literal == '\'' || *literal == '"' || *literal == '`') {
                literal = assembly_quote_end(literal, end);
                if (literal == NULL) {
                    return false;
                }
            } else {
                literal++;
            }
        }
        size_t bytes = (size_t)(literal - at);
        if (bytes > ASSEMBLY_MACRO_BYTES - line->length) {
            return false;
        }
        text_append_bytes(line, at, bytes);
        if (literal == end) {
            break;
        }
        at = literal + 1;
        if (at < end && *at == '$') {
            if (line->length == ASSEMBLY_MACRO_BYTES) {
                return false;
            }
            text_append_bytes(line, literal, 1);
            continue;
        }
        if (at < end && *at == '%') {
            const char *name = ++at;
            at = assembly_macro_name_end(name, end);
            if (at == NULL) {
                return false;
            }
            char prefix[64];
            size_t prefix_length = (size_t)snprintf(prefix, sizeof prefix, "%s%zu_", ASSEMBLY_MACRO_LOCAL_PREFIX, expansion);
            size_t name_length = (size_t)(at - name);
            if (prefix_length >= sizeof prefix || prefix_length + name_length > ASSEMBLY_MACRO_BYTES - line->length) {
                return false;
            }
            text_append_bytes(line, prefix, prefix_length);
            text_append_bytes(line, name, name_length);
            continue;
        }
        if (at < end && *at == '+' && (at + 1 == end || at[1] < '0' || at[1] > '9')) {
            if (ASSEMBLY_MACRO_BYTES - line->length < 2) {
                return false;
            }
            text_append_bytes(line, literal, 2);
            at++;
            continue;
        }
        if (at < end && *at == '{') {
            int first, last;
            at = assembly_braced_arguments(at, end, &first, &last);
            if (at == NULL || !append_range(line, arguments, arity, first, last)) {
                return false;
            }
            continue;
        }
        if (at == end || *at < '0' || *at > '9') {
            return false;
        }
        int index = 0;
        for (; at < end && *at >= '0' && *at <= '9'; at++) {
            index = index * 10 + *at - '0';
            if (index > ASSEMBLY_MACRO_PARAMETERS) {
                return false;
            }
        }
        if (at < end && assembly_macro_name_end(at, end) != NULL) {
            return false;
        }
        if (!append_parameter(line, arguments, arity, index, true)) {
            return false;
        }
    }
    return true;
}
