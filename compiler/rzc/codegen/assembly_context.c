#include "codegen/assembly_macros.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "codegen/codegen.h"
#include "common/arena.h"

typedef struct {
    AssemblyTokenSpan name;
    size_t id;
} AssemblyContext;

size_t assembly_qualified_context_key(AssemblyTokenSpan name) {
    size_t index = sizeof ASSEMBLY_MACRO_LOCAL_PREFIX - 1;
    if (name.length <= index || memcmp(name.text, ASSEMBLY_MACRO_LOCAL_PREFIX, index) != 0) {
        return 0;
    }
    size_t key = 0;
    for (; index < name.length && name.text[index] >= '0' && name.text[index] <= '9'; index++) {
        unsigned digit = (unsigned)(name.text[index] - '0');
        if (key > (SIZE_MAX - 1 - digit) / 10) {
            return 0;
        }
        key = key * 10 + digit;
    }
    return index < name.length && name.text[index] == '_' ? key + 1 : 0;
}

static bool matching_name(const AssemblyTokenSpan *context, const char *name, size_t length) {
    if (context->length != length) {
        return false;
    }
    for (size_t index = 0; index < length; index++) {
        if (assembly_ascii_lower(context->text[index]) != assembly_ascii_lower(name[index])) {
            return false;
        }
    }
    return true;
}

static void discard_context_macros(PointerList *defines, size_t context_key) {
    for (int index = 0; index < defines->count;) {
        if (LIST_AT(*defines, AssemblyDefine, index)->context_key == context_key) {
            remove_assembly_define(defines, index);
        } else {
            index++;
        }
    }
}

bool apply_assembly_context(AssemblyMacros *macros, AssemblyContextChange change, const char *name, const char *end) {
    if ((name != end && assembly_macro_name_end(name, end) != end) ||
        (change != ASSEMBLY_CONTEXT_PUSH && macros->contexts.count == 0)) {
        return false;
    }
    size_t length = (size_t)(end - name);
    int top = macros->contexts.count - 1;
    if (change == ASSEMBLY_CONTEXT_POP) {
        const AssemblyContext *context = LIST_AT(macros->contexts, AssemblyContext, top);
        if (length != 0 && !matching_name(&context->name, name, length)) {
            return false;
        }
        discard_context_macros(&macros->defines, context->id + 1);
        discard_context_macros(&macros->aliases, context->id + 1);
        macros->contexts.count--;
        return true;
    }
    if (change == ASSEMBLY_CONTEXT_PUSH && macros->macro_expansions == SIZE_MAX) {
        return false;
    }
    AssemblyContext *context = arena_alloc(sizeof *context);
    context->name = (AssemblyTokenSpan){arena_copy_text(name, length), length};
    if (change == ASSEMBLY_CONTEXT_PUSH) {
        context->id = macros->macro_expansions++;
        list_push(&macros->contexts, context);
    } else {
        context->id = LIST_AT(macros->contexts, AssemblyContext, top)->id;
        macros->contexts.items[top] = context;
    }
    return true;
}

bool evaluate_assembly_context(const AssemblyMacros *macros, const char *line, const char *end, bool *matches) {
    *matches = false;
    const AssemblyContext *context = macros->contexts.count == 0 ? NULL :
        LIST_AT(macros->contexts, AssemblyContext, macros->contexts.count - 1);
    while (line < end) {
        const char *name = assembly_macro_name_end(line, end);
        if (name == NULL || (name < end && strchr(".$@#~?", *name) != NULL)) {
            return false;
        }
        if (context != NULL && matching_name(&context->name, line, (size_t)(name - line))) {
            *matches = true;
            return true;
        }
        line = name;
        while (line < end && (*line == ' ' || *line == '\t' || *line == '\r')) {
            line++;
        }
    }
    return true;
}

typedef struct {
    const AssemblyContext *context;
    const char *name;
    const char *after;
} ContextReference;

static ContextReference context_reference(const AssemblyMacros *macros, const char *start, const char *end) {
    const char *name = start + 1;
    int index = macros->contexts.count;
    while (name < end && *name == '$' && index >= 0) {
        name++;
        index--;
    }
    const char *after = assembly_macro_name_end(name, end);
    if (index < 0 || after == NULL) {
        return (ContextReference){0};
    }
    return (ContextReference){LIST_AT(macros->contexts, AssemblyContext, index), name, after};
}

static bool append_context_symbol(TextBuffer *output, ContextReference reference) {
    char prefix[64];
    size_t length = (size_t)snprintf(prefix, sizeof prefix, "%s%zu_", ASSEMBLY_MACRO_LOCAL_PREFIX, reference.context->id);
    size_t name_length = (size_t)(reference.after - reference.name);
    if (length >= sizeof prefix || length + name_length > ASSEMBLY_MACRO_BYTES - output->length) {
        return false;
    }
    text_append_bytes(output, prefix, length);
    text_append_bytes(output, reference.name, name_length);
    return true;
}

bool define_assembly_context_macro(AssemblyMacros *macros, AssemblyDefinition command, const char *name, const char *end) {
    ContextReference reference = context_reference(macros, name, end);
    TextBuffer definition = {0};
    bool valid = reference.context != NULL && append_context_symbol(&definition, reference);
    if (valid) {
        text_append_bytes(&definition, reference.after, (size_t)(end - reference.after));
        const char *saved = arena_copy_text(definition.data, definition.length);
        valid = define_assembly_macro(macros, command, saved, saved + definition.length, reference.context->id + 1);
    }
    free(definition.data);
    return valid;
}

bool localize_assembly_context_symbols(const AssemblyMacros *macros, TextBuffer *output, const char *line, const char *end,
                                       AssemblyTokenExpansion mode) {
    const char *unchanged = line;
    while (line < end) {
        if (*line == '\'' || *line == '"' || *line == '`') {
            line = assembly_quote_end(line, end);
            if (line == NULL) {
                return false;
            }
        } else if (*line == ';') {
            break;
        } else if (*line == '%' && end - line > 1 && line[1] == '$') {
            ContextReference reference = context_reference(macros, line, end);
            if (reference.context == NULL) {
                return false;
            }
            if (mode != ASSEMBLY_EXPAND_USE) {
                TextBuffer symbol = {0};
                bool valid = append_context_symbol(&symbol, reference);
                int index = valid ? assembly_define_index(&macros->defines, symbol.data, symbol.length) : -1;
                if (valid && index < 0 && !macros->aliases_disabled) {
                    index = assembly_define_index(&macros->aliases, symbol.data, symbol.length);
                }
                free(symbol.data);
                if (!valid) {
                    return false;
                }
                if (index < 0) {
                    line = reference.after;
                    continue;
                }
            }
            size_t before = (size_t)(line - unchanged);
            if (before > ASSEMBLY_MACRO_BYTES - output->length) {
                return false;
            }
            text_append_bytes(output, unchanged, before);
            if (!append_context_symbol(output, reference)) {
                return false;
            }
            unchanged = line = reference.after;
        } else {
            line++;
        }
    }
    if (output->data != NULL) {
        if ((size_t)(end - unchanged) > ASSEMBLY_MACRO_BYTES - output->length) {
            return false;
        }
        text_append_bytes(output, unchanged, (size_t)(end - unchanged));
    }
    return true;
}
