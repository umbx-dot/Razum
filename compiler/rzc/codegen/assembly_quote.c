#include "codegen/codegen.h"

#include <string.h>

const char *assembly_quote_end(const char *start, const char *end) {
    char quote = *start++;
    for (; start < end; start++) {
        if (*start == quote) {
            return start + 1;
        }
        if (quote == '`' && *start == '\\' && start + 1 < end) {
            start++;
        }
    }
    return NULL;
}

size_t assembly_visible_length(const char *line, size_t length) {
    const char *comment = memchr(line, ';', length);
    if (comment == NULL) {
        return length;
    }
    const char *end = line + length;
    for (const char *at = line; at < end;) {
        if (*at == ';') {
            return (size_t)(at - line);
        }
        if (*at == '\'' || *at == '"' || *at == '`') {
            at = assembly_quote_end(at, end);
            if (at == NULL) {
                return length;
            }
        } else {
            at++;
        }
    }
    return length;
}

char *assembly_operand_comma(char *line) {
    char *next = strpbrk(line, ",\"'`");
    if (next == NULL || *next == ',') {
        return next;
    }
    const char *end = next + strlen(next);
    do {
        const char *after = assembly_quote_end(next, end);
        if (after == NULL) {
            return NULL;
        }
        next = (char *)strpbrk(after, ",\"'`");
    } while (next != NULL && *next != ',');
    return next;
}
