#include "codegen/assembly_macros.h"

#include <stdlib.h>
#include <string.h>

#include "codegen/codegen.h"

static bool token_character(char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
            (c != '\0' && strchr("_.$@#~?", c) != NULL);
}

bool assembly_define_name_matches(const AssemblyDefine *entry, const char *name, size_t length) {
    if (entry->name_length != length) {
        return false;
    }
    if (!entry->insensitive) {
        return memcmp(entry->name, name, length) == 0;
    }
    for (size_t index = 0; index < length; index++) {
        if (assembly_ascii_lower(entry->name[index]) != assembly_ascii_lower(name[index])) {
            return false;
        }
    }
    return true;
}

void remove_assembly_define(PointerList *defines, int index) {
    int tail = --defines->count - index;
    memmove(defines->items + index, defines->items + index + 1, (size_t)tail * sizeof *defines->items);
}

static int find_define(const PointerList *defines, const char *name, size_t length, int arity) {
    for (int index = defines->count - 1; index >= 0; index--) {
        const AssemblyDefine *entry = LIST_AT(*defines, AssemblyDefine, index);
        if (!entry->multiline && (arity == -2 || arity == entry->arity) && assembly_define_name_matches(entry, name, length)) {
            return index;
        }
    }
    return -1;
}

int assembly_define_index(const PointerList *defines, const char *name, size_t length) {
    return find_define(defines, name, length, -2);
}

int assembly_define_arity(const PointerList *defines, const char *name, size_t length, int arity) {
    return find_define(defines, name, length, arity);
}

static bool whitespace(char c) {
    return c == ' ' || c == '\t' || c == '\r';
}

static const char *read_arguments(const char *line, const char *end, AssemblyTokenSpan *arguments, int *arity, unsigned *spacing) {
    const char *start = ++line;
    size_t nested = 0;
    size_t brackets = 0;
    bool leading_space = false;
    *arity = 0;
    *spacing = 0;
    for (; line < end; line++) {
        if (*line == '\'' || *line == '"' || *line == '`') {
            const char *after = assembly_quote_end(line, end);
            if (after == NULL) {
                return NULL;
            }
            line = after - 1;
        } else if (*line == '[') {
            brackets++;
        } else if (*line == ']') {
            if (brackets == 0) {
                return NULL;
            }
            brackets--;
        } else if (*line == '(') {
            nested++;
        } else if (*line == ')' && nested != 0) {
            nested--;
        } else if (nested == 0 && brackets == 0 && (*line == ',' || *line == ')')) {
            const char *last = line;
            while (start < last && whitespace(*start)) {
                start++;
            }
            while (last > start && whitespace(last[-1])) {
                last--;
            }
            if (start == last) {
                return *arity == 0 && *line == ')' ? line + 1 : NULL;
            }
            if (*arity == ASSEMBLY_MACRO_PARAMETERS) {
                return NULL;
            }
            if (leading_space) {
                *spacing |= 1u << *arity;
            }
            arguments[(*arity)++] = (AssemblyTokenSpan){start, (size_t)(last - start)};
            leading_space = last < line;
            if (*line == ')') {
                return line + 1;
            }
            start = line + 1;
        } else if (*line == '%' && end - line > 1 && line[1] == '$') {
            line++;
        } else if (strchr(");{}%\\", *line) != NULL) {
            return NULL;
        }
    }
    return NULL;
}

enum { MACRO_EXPANSION_LIMIT = 65536, MACRO_EXPANSION_DEPTH = 32 };

static int formal_index(const AssemblyDefine *entry, AssemblyTokenSpan token) {
    if (entry->captured) {
        int index = (unsigned char)*token.text - ASSEMBLY_FORMAL_FIRST;
        return token.length == 1 && index >= 0 && index < entry->arity ? index : -1;
    }
    for (int index = 0; index < entry->arity; index++) {
        AssemblyTokenSpan formal = entry->parameters[index];
        if (formal.length == token.length && memcmp(formal.text, token.text, token.length) == 0) {
            return index;
        }
    }
    return -1;
}

static bool substitute_arguments(TextBuffer *body, const AssemblyDefine *entry, const AssemblyTokenSpan *arguments,
                                 unsigned spacing, bool padded) {
    const char *end = entry->value + entry->value_length;
    for (const char *line = entry->value; line < end;) {
        const char *start = line++;
        if (*start == '\'' || *start == '"' || *start == '`') {
            line = assembly_quote_end(start, end);
            if (line == NULL) {
                return false;
            }
        } else if (token_character(*start)) {
            while (line < end && token_character(*line)) {
                line++;
            }
        }
        AssemblyTokenSpan token = {start, (size_t)(line - start)};
        int index = formal_index(entry, token);
        if (index >= 0) {
            token = arguments[index];
            if (padded || (spacing & (1u << index)) != 0) {
                if (body->length == MACRO_EXPANSION_LIMIT) {
                    return false;
                }
                text_append_bytes(body, " ", 1);
            }
            if (padded) {
                if (token.length + 1 > MACRO_EXPANSION_LIMIT - body->length) {
                    return false;
                }
                text_append_bytes(body, token.text, token.length);
                token = (AssemblyTokenSpan){" ", 1};
            }
        }
        if (token.length > MACRO_EXPANSION_LIMIT - body->length) {
            return false;
        }
        text_append_bytes(body, token.text, token.length);
    }
    return true;
}

typedef struct {
    const AssemblyMacros *macros;
    AssemblyTokenExpansion mode;
    const AssemblyTokenSpan *formals;
    int arity;
    const AssemblyDefine *stack[MACRO_EXPANSION_DEPTH];
} TokenExpansion;

static bool expand_tokens(TextBuffer *expanded, TokenExpansion *expansion, const char *line, const char *end,
                          size_t depth, size_t limit);

static bool expand_token_span(TextBuffer *expanded, TokenExpansion *expansion, const char *line, const char *end,
                              size_t depth, size_t limit) {
    const PointerList *defines = &expansion->macros->defines;
    const char *unchanged = line;
    while (line < end && *line != ';') {
        char c = *line++;
        if (c == '"' || c == '\'' || c == '`') {
            while (line < end && *line != c) {
                line += c == '`' && *line == '\\' && line + 1 < end ? 2 : 1;
            }
            line += line < end;
        } else if (token_character(c)) {
            const char *start = line - 1;
            while (line < end && token_character(*line)) {
                line++;
            }
            AssemblyTokenSpan symbol = {start, (size_t)(line - start)};
            if (expansion->macros->aliases.count != 0 && !resolve_assembly_alias(expansion->macros, &symbol)) {
                return false;
            }
            bool aliased = symbol.text != start;
            int index = assembly_define_index(defines, symbol.text, symbol.length);
            if (aliased && (index < 0 || LIST_AT(*defines, AssemblyDefine, index)->arity >= 0)) {
                text_append_bytes(expanded, unchanged, (size_t)(start - unchanged));
                text_append_bytes(expanded, symbol.text, symbol.length);
                unchanged = line;
                continue;
            }
            if (index >= 0) {
                const AssemblyDefine *entry = LIST_AT(*defines, AssemblyDefine, index);
                AssemblyTokenSpan arguments[ASSEMBLY_MACRO_PARAMETERS];
                unsigned spacing = 0;
                if (entry->arity >= 0) {
                    const char *open = line;
                    while (open < end && whitespace(*open)) {
                        open++;
                    }
                    if (open == end || *open != '(') {
                        continue;
                    }
                    int arity;
                    const char *after = read_arguments(open, end, arguments, &arity, &spacing);
                    index = after == NULL ? -1 : assembly_define_arity(defines, start, (size_t)(line - start), arity);
                    if (index < 0) {
                        return false;
                    }
                    entry = LIST_AT(*defines, AssemblyDefine, index);
                    line = after;
                }
                if (depth == MACRO_EXPANSION_DEPTH) {
                    return false;
                }
                for (size_t ancestor = 0; ancestor < depth; ancestor++) {
                    if (expansion->stack[ancestor] == entry) {
                        return false;
                    }
                }
                TextBuffer body = {0};
                bool padded = expansion->mode == ASSEMBLY_EXPAND_USE;
                if (entry->arity >= 0 && !substitute_arguments(&body, entry, arguments, spacing, padded)) {
                    free(body.data);
                    return false;
                }
                const char *replacement = entry->arity < 0 ? entry->value : body.data;
                size_t length = entry->arity < 0 ? entry->value_length : body.length;
                text_append_bytes(expanded, unchanged, (size_t)(start - unchanged));
                if (padded) {
                    text_append_bytes(expanded, " ", 1);
                }
                expansion->stack[depth] = entry;
                bool valid = length == 0 || expand_tokens(expanded, expansion, replacement, replacement + length,
                                                          depth + 1, limit);
                free(body.data);
                if (!valid) {
                    return false;
                }
                if (padded) {
                    text_append_bytes(expanded, " ", 1);
                }
                if (expanded->length > limit) {
                    return false;
                }
                unchanged = line;
            }
        }
    }
    text_append_bytes(expanded, unchanged, (size_t)(end - unchanged));
    return expanded->length <= limit;
}

static bool expand_tokens(TextBuffer *expanded, TokenExpansion *expansion, const char *line, const char *end,
                          size_t depth, size_t limit) {
    if (memchr(line, '%', (size_t)(end - line)) == NULL) {
        return expand_token_span(expanded, expansion, line, end, depth, limit);
    }
    TextBuffer localized = {0};
    bool valid = localize_assembly_context_symbols(expansion->macros, &localized, line, end, expansion->mode);
    if (valid) {
        if (localized.data != NULL) {
            line = localized.data;
            end = localized.data + localized.length;
        }
        valid = expand_token_span(expanded, expansion, line, end, depth, limit);
    }
    free(localized.data);
    return valid;
}

static bool expand_and_paste(TextBuffer *expanded, TokenExpansion *expansion, const char *line, const char *end) {
    size_t start = expanded->length;
    if (!expand_tokens(expanded, expansion, line, end, 0, start + MACRO_EXPANSION_LIMIT)) {
        return false;
    }
    if (strstr(expanded->data + start, "%+") == NULL) {
        return true;
    }
    TextBuffer rescanned = {0};
    bool valid = false;
    for (size_t pass = 0; pass < MACRO_EXPANSION_DEPTH; pass++) {
        bool pasted;
        if (!paste_assembly_tokens(expanded, start, expansion->formals, expansion->arity, &pasted)) {
            break;
        }
        if (!pasted) {
            valid = true;
            break;
        }
        rescanned.length = 0;
        if (!expand_tokens(&rescanned, expansion, expanded->data + start, expanded->data + expanded->length,
                           0, MACRO_EXPANSION_LIMIT)) {
            break;
        }
        expanded->length = start;
        text_append_bytes(expanded, rescanned.data, rescanned.length);
    }
    free(rescanned.data);
    return valid;
}

bool expand_assembly_tokens(TextBuffer *expanded, const AssemblyMacros *macros, const char *line, const char *end,
                            AssemblyTokenExpansion mode) {
    TokenExpansion expansion = {.macros = macros, .mode = mode};
    return expand_and_paste(expanded, &expansion, line, end);
}

bool expand_assembly_capture(TextBuffer *expanded, const AssemblyMacros *macros, const AssemblyDefine *definition) {
    const char *line = definition->value;
    if (definition->arity <= 0 || definition->value_length == 0) {
        return expand_assembly_tokens(expanded, macros, line, line + definition->value_length, ASSEMBLY_EXPAND_CAPTURE);
    }
    char markers[ASSEMBLY_MACRO_PARAMETERS];
    AssemblyTokenSpan arguments[ASSEMBLY_MACRO_PARAMETERS];
    for (int index = 0; index < definition->arity; index++) {
        markers[index] = (char)(ASSEMBLY_FORMAL_FIRST + index);
        arguments[index] = (AssemblyTokenSpan){&markers[index], 1};
    }
    TextBuffer body = {0};
    TokenExpansion expansion = {.macros = macros, .mode = ASSEMBLY_EXPAND_CAPTURE,
                                .formals = definition->parameters, .arity = definition->arity};
    bool valid = substitute_arguments(&body, definition, arguments, 0, false) &&
                 expand_and_paste(expanded, &expansion, body.data, body.data + body.length);
    free(body.data);
    return valid;
}

bool evaluate_macro_expression(const AssemblyMacros *macros, const char *line, const char *end, uint64_t *value) {
    TextBuffer expanded = {0};
    bool valid = expand_assembly_tokens(&expanded, macros, line, end, ASSEMBLY_EXPAND_USE) &&
                 assembly_integer_expression(expanded.data, value);
    free(expanded.data);
    return valid;
}

bool assembly_macros_overlap(const PointerList *defines, const char *text) {
    if (defines->count == 0) {
        return false;
    }
    const char *end = text + strlen(text);
    while (text < end) {
        char value = *text;
        if (value == '\'' || value == '"' || value == '`') {
            text = assembly_quote_end(text, end);
            if (text == NULL) {
                return true;
            }
        } else if (value == ';') {
            text += strcspn(text, "\n");
        } else if (token_character(value)) {
            const char *start = text++;
            while (text < end && token_character(*text)) {
                text++;
            }
            size_t length = (size_t)(text - start);
            for (int index = 0; index < defines->count; index++) {
                const AssemblyDefine *entry = LIST_AT(*defines, AssemblyDefine, index);
                if (assembly_define_name_matches(entry, start, length)) {
                    return true;
                }
            }
        } else {
            text++;
        }
    }
    return false;
}
