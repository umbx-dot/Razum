#include "codegen/codegen.h"

#include <stdlib.h>
#include <string.h>

#include "codegen/assembly_macros.h"

enum { INCLUDE_DEPTH = 64, INCLUDED_BYTES = 16 * 1024 * 1024 };

static const char *skip_space(const char *text, const char *end) {
    while (text < end && (*text == ' ' || *text == '\t' || *text == '\r')) {
        text++;
    }
    return text;
}

const char *assembly_include_arguments(const char *line, size_t length) {
    const char *end = line + length;
    line = skip_space(line, end);
    if (end - line <= 8 || !assembly_word_matches(line, "%include", 8)) {
        return NULL;
    }
    const char *argument = skip_space(line + 8, end);
    return argument == line + 8 ? NULL : argument;
}

static const char *include_path(const char *argument, const char *end, size_t *path_length) {
    if (argument == end || (*argument != '"' && *argument != '\'' && *argument != '`')) {
        return NULL;
    }
    const char *close = assembly_quote_end(argument, end);
    if (close == NULL || close - argument <= 2 || memchr(argument, '\r', (size_t)(close - argument)) != NULL ||
        skip_space(close, end) != end) {
        return NULL;
    }
    *path_length = (size_t)(close - argument);
    return argument;
}

static const AssemblyInclude *load_include(AssemblyMacros *macros, const char *argument, const char *end) {
    argument = skip_space(argument, end);
    size_t path_length;
    TextBuffer expanded = {0};
    const char *path = include_path(argument, end, &path_length);
    if (path == NULL && expand_assembly_tokens(&expanded, macros, argument, end, ASSEMBLY_EXPAND_USE)) {
        const char *limit = expanded.data + expanded.length;
        path = include_path(skip_space(expanded.data, limit), limit, &path_length);
    }
    const AssemblyInclude *input = path == NULL ? NULL :
        load_assembly_input(macros->inputs, path, path_length, macros->available_bytes);
    free(expanded.data);
    return input;
}

static bool expand(const char *source, const char *end, TextBuffer *expanded, AssemblyMacros *macros, bool *exit_repeat);

static bool expand_nested(AssemblyMacros *macros, TextBuffer *output, AssemblyTokenSpan source, bool *exit_repeat) {
    if (macros->source_depth == INCLUDE_DEPTH) {
        return false;
    }
    macros->source_depth++;
    bool valid = expand(source.text, source.text + source.length, output, macros, exit_repeat);
    macros->source_depth--;
    return valid;
}

bool expand_assembly_include(AssemblyMacros *macros, TextBuffer *output, const char *arguments, const char *end) {
    if (macros->source_depth == INCLUDE_DEPTH) {
        return false;
    }
    const AssemblyInclude *input = load_include(macros, arguments, end);
    if (input == NULL || memchr(input->text, '\0', input->length) != NULL ||
        !native_user_assembly_syntax(input->text, false, ASSEMBLY_INPUT_MACROS)) {
        return false;
    }
    macros->available_bytes -= input->length;
    return expand_nested(macros, output, (AssemblyTokenSpan){input->text, input->length}, NULL);
}

static bool expand(const char *source, const char *end, TextBuffer *expanded, AssemblyMacros *macros, bool *exit_repeat) {
    bool active_on_entry = macros->active;
    size_t base_depth = macros->depth;
    for (const char *line = source; line < end;) {
        const char *newline = memchr(line, '\n', (size_t)(end - line));
        const char *next = newline == NULL ? end : newline + 1;
        size_t length = (size_t)((newline == NULL ? end : newline) - line);
        size_t visible = assembly_visible_length(line, length);
        const char *arguments;
        AssemblyRepeatDirective repetition = assembly_repeat_command(line, visible, &arguments);
        if (repetition == ASSEMBLY_REPEAT_BEGIN) {
            AssemblyTokenSpan body;
            const char *after = read_assembly_repeat(next, end, &body);
            if (after == NULL || macros->source_depth == INCLUDE_DEPTH) {
                return false;
            }
            if (macros->active) {
                uint64_t count;
                if (!evaluate_macro_expression(macros, arguments, line + visible, &count) ||
                    count > ASSEMBLY_REPEAT_LIMIT || (body.length != 0 && count > macros->available_bytes / body.length)) {
                    return false;
                }
                if (body.length != 0) {
                    macros->available_bytes -= (size_t)count * body.length;
                    bool stop = false;
                    for (uint64_t index = 0; index < count && !stop; index++) {
                        if (!expand_nested(macros, expanded, body, &stop)) {
                            return false;
                        }
                    }
                }
            }
            line = after;
            continue;
        }
        if (repetition == ASSEMBLY_REPEAT_EXIT) {
            if (arguments != line + visible || exit_repeat == NULL) {
                return false;
            }
            if (macros->active) {
                macros->active = active_on_entry;
                macros->depth = base_depth;
                *exit_repeat = true;
                return true;
            }
            line = next;
            continue;
        }
        if (repetition != ASSEMBLY_REPEAT_NONE) {
            return false;
        }
        AssemblyMultilineDirective multiline = assembly_multiline_directive(line, length);
        if (multiline != ASSEMBLY_MULTILINE_NONE) {
            line = read_assembly_multiline(macros, line, length, multiline);
            if (line == NULL || line > end) {
                return false;
            }
            continue;
        }
        bool binary;
        if (!expand_assembly_binary_line(macros, expanded, line, visible, &binary)) {
            return false;
        }
        if (binary) {
            line = next;
            continue;
        }
        const char *include = assembly_include_arguments(line, visible);
        if (include == NULL) {
            size_t content = macros->source_depth == 0 ? length : visible;
            if (!preprocess_assembly_line(macros, expanded, line, content, base_depth)) {
                return false;
            }
        } else if (macros->active && !expand_assembly_include(macros, expanded, include, line + visible)) {
            return false;
        }
        line = next;
    }
    return macros->depth == base_depth;
}

bool preprocess_assembly(const TextBuffer *source, TextBuffer *result, AssemblyResolution *resolution) {
    PointerList *defines = &resolution->defines;
    AssemblyMacros macros = {.inputs = resolution->inputs, .available_bytes = INCLUDED_BYTES,
                             .macro_expansions = resolution->macro_expansions, .active = true,
                             .aliases_disabled = resolution->aliases_disabled};
    for (int index = 0; index < defines->count; index++) {
        list_push(&macros.defines, defines->items[index]);
    }
    for (int index = 0; index < resolution->contexts.count; index++) {
        list_push(&macros.contexts, resolution->contexts.items[index]);
    }
    for (int index = 0; index < resolution->aliases.count; index++) {
        list_push(&macros.aliases, resolution->aliases.items[index]);
    }
    if (!expand(source->data, source->data + source->length, result, &macros, NULL)) {
        free(macros.defines.items);
        free(macros.aliases.items);
        free(macros.contexts.items);
        free(result->data);
        *result = (TextBuffer){0};
        return false;
    }
    free(defines->items);
    free(resolution->aliases.items);
    free(resolution->contexts.items);
    *defines = macros.defines;
    resolution->aliases = macros.aliases;
    resolution->aliases_disabled = macros.aliases_disabled;
    resolution->contexts = macros.contexts;
    resolution->macro_expansions = macros.macro_expansions;
    if (result->data == NULL) {
        text_append_bytes(result, "", 0);
    }
    return true;
}
