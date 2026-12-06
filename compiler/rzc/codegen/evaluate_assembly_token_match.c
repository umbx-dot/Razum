#include "codegen/assembly_macros.h"
#include "codegen/codegen.h"

#include <stdlib.h>
#include <string.h>

static bool quoted(char value) {
    return value == '"' || value == '\'' || value == '`';
}

static bool identifier_character(char value) {
    char lower = assembly_ascii_lower(value);
    return (lower >= 'a' && lower <= 'z') || (value >= '0' && value <= '9') ||
           (value != '\0' && strchr("_.$@#~?", value) != NULL);
}

static bool paired_operator(char left, char right) {
    switch (left) {
        case '<': return right == '<' || right == '=' || right == '>';
        case '>': return right == '>' || right == '=';
        case '=':
        case '!': return right == '=';
        case '&':
        case '|':
        case '^':
        case '/':
        case '%': return right == left;
        default: return false;
    }
}

static const char *skip_space(const char *text, const char *end) {
    while (text < end && (*text == ' ' || *text == '\t' || *text == '\r')) {
        text++;
    }
    return text;
}

static const char *token(const char *start, const char *end, AssemblyTokenSpan *span, bool *string) {
    const char *next = start + 1;
    *string = quoted(*start);
    if (*string) {
        next = assembly_quote_end(start, end);
        if (next == NULL) {
            return NULL;
        }
        *span = (AssemblyTokenSpan){start + 1, (size_t)(next - start - 2)};
    } else {
        if (identifier_character(*start)) {
            while (next < end && identifier_character(*next)) {
                next++;
            }
        } else if (next < end && paired_operator(*start, *next)) {
            next++;
        }
        *span = (AssemblyTokenSpan){start, (size_t)(next - start)};
    }
    return next;
}

static bool matching_bytes(AssemblyTokenSpan first, AssemblyTokenSpan second, bool insensitive) {
    if (first.length != second.length) {
        return false;
    }
    for (size_t index = 0; index < first.length; index++) {
        char a = first.text[index];
        char b = second.text[index];
        if (insensitive ? assembly_ascii_lower(a) != assembly_ascii_lower(b) : a != b) {
            return false;
        }
    }
    return true;
}

static bool decode_string(AssemblyTokenSpan *span, TextBuffer *decoded) {
    if (span->text[-1] != '`' || memchr(span->text, '\\', span->length) == NULL) {
        return true;
    }
    if (assembly_data_bytes(decoded, span->text - 1) != span->text + span->length + 1) {
        return false;
    }
    *span = (AssemblyTokenSpan){decoded->data, decoded->length};
    return true;
}

static bool compare_strings(AssemblyTokenSpan first, AssemblyTokenSpan second, bool insensitive, bool *matches) {
    TextBuffer first_bytes = {0};
    TextBuffer second_bytes = {0};
    bool valid = decode_string(&first, &first_bytes) && decode_string(&second, &second_bytes);
    *matches = valid && matching_bytes(first, second, insensitive);
    free(first_bytes.data);
    free(second_bytes.data);
    return valid;
}

static bool compare_tokens(const char *left, const char *middle, const char *right, const char *end,
                           bool insensitive, bool *matches) {
    bool equal = true;
    for (;;) {
        left = skip_space(left, middle);
        right = skip_space(right, end);
        if (left == middle || right == end) {
            *matches = equal && left == middle && right == end;
            return true;
        }
        AssemblyTokenSpan first, second;
        bool first_string, second_string;
        left = token(left, middle, &first, &first_string);
        right = token(right, end, &second, &second_string);
        if (left == NULL || right == NULL) {
            return false;
        }
        if (first_string != second_string) {
            equal = false;
        } else if (first_string) {
            bool matches;
            if (!compare_strings(first, second, insensitive, &matches)) {
                return false;
            }
            equal &= matches;
        } else {
            equal &= matching_bytes(first, second, insensitive);
        }
    }
}

bool evaluate_assembly_token_match(const AssemblyMacros *macros, const char *line, const char *end,
                                   bool insensitive, bool *matches) {
    TextBuffer expanded = {0};
    if (!expand_assembly_tokens(&expanded, macros, line, end, ASSEMBLY_EXPAND_USE)) {
        free(expanded.data);
        return false;
    }
    end = expanded.data + expanded.length;
    const char *separator = NULL;
    bool valid = true;
    for (const char *at = expanded.data; at < end;) {
        if (quoted(*at)) {
            at = assembly_quote_end(at, end);
            if (at == NULL) {
                valid = false;
                break;
            }
        } else if (*at++ == ',') {
            if (separator != NULL) {
                valid = false;
                break;
            }
            separator = at - 1;
        }
    }
    valid = valid && separator != NULL && compare_tokens(expanded.data, separator, separator + 1, end, insensitive, matches);
    free(expanded.data);
    return valid;
}
