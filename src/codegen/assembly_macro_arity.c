#include "codegen/assembly_macros.h"

#include <stdlib.h>
#include <string.h>

static const char *skip_space(const char *line, const char *end) {
    while (line < end && (*line == ' ' || *line == '\t' || *line == '\r')) {
        line++;
    }
    return line;
}

static int maximum_arity(AssemblyArity arity) {
    return arity.greedy || arity.maximum < 0 ? ASSEMBLY_MACRO_PARAMETERS : arity.maximum;
}

int assembly_multiline_index(const PointerList *defines, const char *name, size_t length, int arity) {
    for (int index = defines->count - 1; index >= 0; index--) {
        const AssemblyDefine *entry = LIST_AT(*defines, AssemblyDefine, index);
        AssemblyArity range = entry->multiline_arity;
        if (entry->multiline && assembly_define_name_matches(entry, name, length) &&
            (arity < 0 || (arity >= range.minimum && arity <= maximum_arity(range)))) {
            return index;
        }
    }
    return -1;
}

static const char *read_count(const char *line, const char *end, int *count) {
    if (line == end || *line < '0' || *line > '9') {
        return NULL;
    }
    *count = 0;
    for (; line < end && *line >= '0' && *line <= '9'; line++) {
        *count = *count * 10 + *line - '0';
        if (*count > ASSEMBLY_MACRO_PARAMETERS) {
            return NULL;
        }
    }
    return line;
}

const char *assembly_read_macro_arity(const char *line, const char *end, AssemblyArity *arity) {
    line = read_count(line, end, &arity->minimum);
    if (line == NULL) {
        return NULL;
    }
    arity->maximum = arity->minimum;
    if (line < end && *line == '-') {
        if (++line < end && *line == '*') {
            arity->maximum = -1;
            line++;
        } else {
            line = read_count(line, end, &arity->maximum);
            if (line == NULL || arity->maximum < arity->minimum) {
                return NULL;
            }
        }
    }
    if (line < end && *line == '+') {
        if (arity->maximum <= 0) {
            return NULL;
        }
        arity->greedy = true;
        line++;
    }
    return line;
}

static bool range_is_defined(const PointerList *defines, AssemblyTokenSpan name, AssemblyArity range) {
    for (int index = 0; index < defines->count; index++) {
        const AssemblyDefine *entry = LIST_AT(*defines, AssemblyDefine, index);
        AssemblyArity current = entry->multiline_arity;
        if (entry->multiline && entry->name_length == name.length && memcmp(entry->name, name.text, name.length) == 0 &&
            range.minimum <= maximum_arity(current) && current.minimum <= maximum_arity(range)) {
            return true;
        }
    }
    return false;
}

bool evaluate_assembly_macro_range(const AssemblyMacros *macros, const char *line, const char *end, bool *matches) {
    const PointerList *defines = &macros->defines;
    const char *name = assembly_macro_name_end(line, end);
    if (name == NULL) {
        return false;
    }
    AssemblyTokenSpan span = {line, (size_t)(name - line)};
    if (name == end) {
        *matches = range_is_defined(defines, span, (AssemblyArity){.maximum = -1});
        return true;
    }
    const char *arguments = skip_space(name, end);
    if (arguments == name) {
        return false;
    }
    TextBuffer expanded = {0};
    AssemblyArity range = {0};
    bool valid = expand_assembly_tokens(&expanded, macros, arguments, end, ASSEMBLY_EXPAND_USE);
    if (valid) {
        const char *limit = expanded.data + expanded.length;
        const char *tail = assembly_read_macro_arity(skip_space(expanded.data, limit), limit, &range);
        valid = tail != NULL && skip_space(tail, limit) == limit;
    }
    *matches = valid && range_is_defined(defines, span, range);
    free(expanded.data);
    return valid;
}

bool evaluate_assembly_macro_names(const AssemblyMacros *macros, const char *line, const char *end, bool aliases, bool *matches) {
    *matches = false;
    while (line < end) {
        const char *name = assembly_macro_name_end(line, end);
        if (name == NULL || (name < end && strchr(".$@#~?", *name) != NULL)) {
            return false;
        }
        AssemblyTokenSpan symbol = {line, (size_t)(name - line)};
        if (!aliases && macros->aliases.count != 0 && !resolve_assembly_alias(macros, &symbol)) {
            return false;
        }
        const PointerList *definitions = aliases ? &macros->aliases : &macros->defines;
        if ((!aliases || !macros->aliases_disabled) && assembly_define_index(definitions, symbol.text, symbol.length) >= 0) {
            *matches = true;
            return true;
        }
        line = skip_space(name, end);
    }
    return true;
}
