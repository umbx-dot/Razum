#include "codegen/assembly_macros.h"

#include <stdlib.h>
#include <string.h>

#include "codegen/codegen.h"
#include "common/arena.h"

static const char *skip_space(const char *line, const char *end) {
    while (line < end && (*line == ' ' || *line == '\t' || *line == '\r')) {
        line++;
    }
    return line;
}

AssemblyMultilineDirective assembly_multiline_directive(const char *line, size_t length) {
    const char *end = line + length;
    line = skip_space(line, end);
    if (line == end || *line != '%') {
        return ASSEMBLY_MULTILINE_NONE;
    }
    size_t word = strcspn(line, " \t\r;\n");
    if (word == 6 && assembly_word_matches(line, "%macro", 6)) {
        return ASSEMBLY_MULTILINE_BEGIN;
    }
    if (word == 7 && assembly_word_matches(line, "%imacro", 7)) {
        return ASSEMBLY_MULTILINE_BEGIN_INSENSITIVE;
    }
    if (word == 9 && assembly_word_matches(line, "%unimacro", 9)) {
        return ASSEMBLY_MULTILINE_REMOVE_INSENSITIVE;
    }
    if (word == 9 && assembly_word_matches(line, "%endmacro", 9)) {
        return ASSEMBLY_MULTILINE_END;
    }
    if (word == 8 && assembly_word_matches(line, "%unmacro", 8)) {
        return ASSEMBLY_MULTILINE_REMOVE;
    }
    return ASSEMBLY_MULTILINE_NONE;
}

static const char *declaration(const char *line, const char *end, AssemblyTokenSpan *name, AssemblyArity *arity) {
    const char *start = skip_space(line, end);
    start += strcspn(start, " \t\r;\n");
    start = skip_space(start, end);
    const char *last = assembly_macro_name_end(start, end);
    if (last == NULL || last == end || skip_space(last, end) == last) {
        return NULL;
    }
    *name = (AssemblyTokenSpan){start, (size_t)(last - start)};
    line = assembly_read_macro_arity(skip_space(last, end), end, arity);
    if (line == NULL) {
        return NULL;
    }
    if (line < end && skip_space(line, end) == line) {
        return NULL;
    }
    return skip_space(line, end);
}

static bool default_arguments(AssemblyDefine *entry, const AssemblyMacros *macros, const char *start, const char *end) {
    if (start == end) {
        return true;
    }
    TextBuffer expanded = {0};
    AssemblyTokenSpan arguments[ASSEMBLY_MACRO_PARAMETERS];
    int count = expand_assembly_tokens(&expanded, macros, start, end, ASSEMBLY_EXPAND_CAPTURE)
        ? assembly_split_arguments(expanded.data, expanded.data + expanded.length, arguments) : -1;
    AssemblyArity range = entry->multiline_arity;
    int maximum = range.maximum < 0 ? ASSEMBLY_MACRO_PARAMETERS : range.maximum;
    bool valid = count >= 0 && count <= maximum - range.minimum;
    if (valid && count != 0) {
        entry->default_count = count;
        entry->parameters = arena_alloc((size_t)count * sizeof *entry->parameters);
        for (int index = 0; index < count; index++) {
            AssemblyTokenSpan span = arguments[index];
            entry->parameters[index] = (AssemblyTokenSpan){arena_copy_text(span.text, span.length), span.length};
        }
    }
    free(expanded.data);
    return valid;
}

static int find_declaration(const PointerList *defines, AssemblyTokenSpan name, AssemblyArity arity, bool insensitive) {
    for (int index = defines->count - 1; index >= 0; index--) {
        const AssemblyDefine *entry = LIST_AT(*defines, AssemblyDefine, index);
        AssemblyArity current = entry->multiline_arity;
        if (entry->multiline && entry->insensitive == insensitive && current.minimum == arity.minimum &&
            current.maximum == arity.maximum && current.greedy == arity.greedy &&
            assembly_define_name_matches(entry, name.text, name.length)) {
            return index;
        }
    }
    return -1;
}

const char *read_assembly_multiline(AssemblyMacros *macros, const char *line, size_t length,
                                    AssemblyMultilineDirective directive) {
    if (directive == ASSEMBLY_MULTILINE_END) {
        return NULL;
    }
    AssemblyTokenSpan name;
    AssemblyArity arity = {0};
    const char *end = line + assembly_visible_length(line, length);
    const char *defaults = declaration(line, end, &name, &arity);
    if (defaults == NULL) {
        return NULL;
    }
    PointerList *defines = &macros->defines;
    bool remove = directive == ASSEMBLY_MULTILINE_REMOVE || directive == ASSEMBLY_MULTILINE_REMOVE_INSENSITIVE;
    bool insensitive = directive == ASSEMBLY_MULTILINE_BEGIN_INSENSITIVE || directive == ASSEMBLY_MULTILINE_REMOVE_INSENSITIVE;
    int existing = find_declaration(defines, name, arity, insensitive);
    const char *next = line + length + (line[length] == '\n');
    if (remove) {
        if (defaults != end) {
            return NULL;
        }
        if (macros->active && existing >= 0) {
            remove_assembly_define(defines, existing);
        }
        return next;
    }
    const char *body = next;
    for (; *next != '\0' && next - body <= 65536;) {
        size_t width = strcspn(next, "\n");
        AssemblyMultilineDirective nested = assembly_multiline_directive(next, width);
        if (nested == ASSEMBLY_MULTILINE_END) {
            const char *finish = next + assembly_visible_length(next, width);
            const char *start = skip_space(next, finish);
            if (skip_space(start + 9, finish) != finish) {
                return NULL;
            }
            if (macros->active) {
                if (assembly_define_index(defines, name.text, name.length) >= 0) {
                    return NULL;
                }
                AssemblyDefine *entry = arena_alloc(sizeof *entry);
                *entry = (AssemblyDefine){.name = name.text, .name_length = name.length, .value = body,
                                          .value_length = (size_t)(next - body), .multiline_arity = arity,
                                          .multiline = true, .insensitive = insensitive};
                if (!default_arguments(entry, macros, defaults, end)) {
                    return NULL;
                }
                if (existing >= 0) {
                    remove_assembly_define(defines, existing);
                }
                list_push(defines, entry);
            }
            return next + width + (next[width] == '\n');
        }
        if (nested != ASSEMBLY_MULTILINE_NONE) {
            return NULL;
        }
        next += width + (next[width] == '\n');
    }
    return NULL;
}
