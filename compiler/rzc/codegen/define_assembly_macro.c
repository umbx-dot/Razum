#include "codegen/assembly_macros.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "codegen/codegen.h"
#include "common/arena.h"

static bool identifier_start(char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_';
}

static bool digit(char c) {
    return c >= '0' && c <= '9';
}

static bool horizontal_space(char c) {
    return c == ' ' || c == '\t' || c == '\r';
}

const char *assembly_macro_name_end(const char *line, const char *end) {
    size_t prefix = sizeof ASSEMBLY_MACRO_LOCAL_PREFIX - 1;
    if ((size_t)(end - line) > prefix && memcmp(line, ASSEMBLY_MACRO_LOCAL_PREFIX, prefix) == 0) {
        line += prefix;
        const char *start = line;
        while (line < end && digit(*line)) {
            line++;
        }
        if (line == start || line == end || *line != '_') {
            return NULL;
        }
        line++;
    }
    if (line == end || !identifier_start(*line)) {
        return NULL;
    }
    const char *name = line;
    while (line < end && (identifier_start(*line) || digit(*line))) {
        line++;
    }
    size_t name_length = (size_t)(line - name);
    if (name_length >= 2 && name[0] == '_' && name[1] == '_') {
        return NULL;
    }
    return line;
}

static const char *formal_parameters(const char *line, const char *end, AssemblyTokenSpan *parameters, int *arity) {
    *arity = 0;
    for (line++; line < end;) {
        while (line < end && horizontal_space(*line)) {
            line++;
        }
        if (line < end && *line == ')' && *arity == 0) {
            return line + 1;
        }
        const char *last = assembly_macro_name_end(line, end);
        if (last == NULL || *arity == ASSEMBLY_MACRO_PARAMETERS) {
            return NULL;
        }
        size_t length = (size_t)(last - line);
        for (int index = 0; index < *arity; index++) {
            if (parameters[index].length == length && memcmp(parameters[index].text, line, length) == 0) {
                return NULL;
            }
        }
        parameters[(*arity)++] = (AssemblyTokenSpan){line, length};
        while (last < end && horizontal_space(*last)) {
            last++;
        }
        if (last == end || (*last != ',' && *last != ')')) {
            return NULL;
        }
        if (*last == ')') {
            return last + 1;
        }
        line = last + 1;
    }
    return NULL;
}

bool define_assembly_macro(AssemblyMacros *macros, AssemblyDefinition command, const char *name, const char *end, size_t context_key) {
    PointerList *defines = &macros->defines;
    const char *line = assembly_macro_name_end(name, end);
    if (line == NULL) {
        return false;
    }
    AssemblyTokenSpan symbol = {name, (size_t)(line - name)};
    if (command.kind == ASSEMBLY_DEFALIAS || command.kind == ASSEMBLY_UNDEFALIAS) {
        return define_assembly_alias(macros, command, symbol, line, end, context_key);
    }
    if (macros->aliases.count != 0 && !resolve_assembly_alias(macros, &symbol)) {
        return false;
    }
    if (name != symbol.text) {
        context_key = assembly_qualified_context_key(symbol);
    }
    name = symbol.text;
    size_t name_length = symbol.length;
    AssemblyTokenSpan parameters[ASSEMBLY_MACRO_PARAMETERS];
    int arity = -1;
    if (line < end && *line == '(' && (command.kind == ASSEMBLY_DEFINE || command.kind == ASSEMBLY_XDEFINE)) {
        line = formal_parameters(line, end, parameters, &arity);
        if (line == NULL) {
            return false;
        }
    } else if (line < end && !horizontal_space(*line)) {
        return false;
    }
    while (line < end && horizontal_space(*line)) {
        line++;
    }
    if (macros->aliases_disabled && macros->aliases.count != 0) {
        remove_assembly_aliases(macros, symbol);
    }
    int index = assembly_define_index(defines, name, name_length);
    if (command.kind == ASSEMBLY_UNDEF) {
        if (line != end) {
            return false;
        }
        while (index >= 0) {
            remove_assembly_define(defines, index);
            index = assembly_define_index(defines, name, name_length);
        }
        return true;
    }
    if (assembly_multiline_index(defines, name, name_length, -1) >= 0) {
        return false;
    }
    if (index >= 0 && (LIST_AT(*defines, AssemblyDefine, index)->arity < 0) != (arity < 0)) {
        return false;
    }
    size_t value_length = (size_t)(end - line);
    if (command.kind == ASSEMBLY_ASSIGN) {
        uint64_t value;
        if (!evaluate_macro_expression(macros, line, end, &value)) {
            return false;
        }
        bool negative = value >> 63 != 0;
        char number[32];
        value_length = (size_t)snprintf(number, sizeof number, "%s%" PRIu64, negative ? "-" : "",
                                        negative ? 0 - value : value);
        line = arena_copy_text(number, value_length);
    } else {
        for (const char *token = line; token < end; token++) {
            if (*token == '\'' || *token == '"' || *token == '`') {
                const char *after = assembly_quote_end(token, end);
                if (after == NULL) {
                    return false;
                }
                token = after - 1;
                continue;
            }
            if (*token == '%' && end - token >= 2 && (token[1] == '+' || token[1] == '$')) {
                token++;
                continue;
            }
            unsigned byte = (unsigned char)*token;
            if ((byte >= ASSEMBLY_FORMAL_FIRST && byte < ASSEMBLY_FORMAL_FIRST + ASSEMBLY_MACRO_PARAMETERS) ||
                strchr("%{}\\", *token) != NULL) {
                return false;
            }
        }
        if (command.kind == ASSEMBLY_XDEFINE) {
            AssemblyDefine definition = {.value = line, .value_length = value_length, .arity = arity, .parameters = parameters};
            line = capture_assembly_replacement(macros, &definition, &value_length);
            if (line == NULL) {
                return false;
            }
        }
    }
    AssemblyDefine *entry = arena_alloc(sizeof *entry);
    entry->name = name;
    entry->name_length = name_length;
    for (int existing = defines->count - 1; existing >= 0; existing--) {
        const AssemblyDefine *previous = LIST_AT(*defines, AssemblyDefine, existing);
        if (!previous->multiline && previous->arity == arity && previous->insensitive == command.insensitive &&
            assembly_define_name_matches(previous, name, name_length)) {
            remove_assembly_define(defines, existing);
            break;
        }
    }
    list_push(defines, entry);
    entry->value = line;
    entry->value_length = value_length;
    entry->arity = arity;
    if (arity > 0 && command.kind != ASSEMBLY_XDEFINE) {
        entry->parameters = arena_alloc((size_t)arity * sizeof *entry->parameters);
        memcpy(entry->parameters, parameters, (size_t)arity * sizeof *entry->parameters);
    }
    entry->captured = command.kind == ASSEMBLY_XDEFINE;
    entry->insensitive = command.insensitive;
    entry->context_key = context_key;
    return true;
}
