#include "codegen/assembly_macros.h"

#include <stdlib.h>
#include <string.h>

#include "codegen/codegen.h"

enum { MULTILINE_DEPTH = 16 };

static const char *skip_space(const char *line, const char *end) {
    while (line < end && (*line == ' ' || *line == '\t' || *line == '\r')) {
        line++;
    }
    return line;
}

typedef struct {
    TextBuffer *output;
    AssemblyMacros *macros;
    AssemblyTokenSpan *arguments;
    int arity;
    unsigned depth;
    size_t expansion;
    size_t limit;
    size_t *steps;
} MacroExpansion;

static bool expand_line(TextBuffer *output, AssemblyMacros *macros, const char *line, const char *end,
                        unsigned depth, size_t limit, size_t *steps);

static bool expansion_expression(MacroExpansion *frame, const char *start, const char *end, uint64_t *value) {
    TextBuffer replacement = {0};
    bool valid = substitute_assembly_macro(&replacement, start, (size_t)(end - start), frame->arguments,
                                            frame->arity, frame->expansion) && replacement.length != 0 &&
                 evaluate_macro_expression(frame->macros, replacement.data,
                                           replacement.data + replacement.length, value);
    free(replacement.data);
    return valid;
}

static bool rotate_arguments(MacroExpansion *frame, const char *start, const char *end) {
    uint64_t amount;
    if (frame->arity == 0 || !expansion_expression(frame, start, end, &amount)) {
        return false;
    }
    bool negative = amount >> 63 != 0;
    int shift = (int)((negative ? 0 - amount : amount) % (uint64_t)frame->arity);
    shift = negative ? frame->arity - shift : shift;
    AssemblyTokenSpan rotated[ASSEMBLY_MACRO_PARAMETERS];
    for (int index = 0; index < frame->arity; index++) {
        rotated[index] = frame->arguments[(index + shift) % frame->arity];
    }
    memcpy(frame->arguments, rotated, (size_t)frame->arity * sizeof rotated[0]);
    return true;
}

static bool expand_body(MacroExpansion *frame, const char *line, const char *end, unsigned repeat_depth, bool *exit_repeat) {
    bool active_on_entry = frame->macros->active;
    size_t base_depth = frame->macros->depth;
    for (; line < end;) {
        if (*frame->steps == 0) {
            return false;
        }
        (*frame->steps)--;
        const char *newline = memchr(line, '\n', (size_t)(end - line));
        const char *next = newline == NULL ? end : newline + 1;
        size_t length = (size_t)((newline == NULL ? end : newline) - line);
        size_t width = assembly_visible_length(line, length);
        const char *arguments;
        AssemblyRepeatDirective directive = assembly_repeat_command(line, width, &arguments);
        if (directive == ASSEMBLY_REPEAT_BEGIN) {
            AssemblyTokenSpan body;
            const char *after = read_assembly_repeat(next, end, &body);
            if (after == NULL || repeat_depth == MULTILINE_DEPTH) {
                return false;
            }
            if (frame->macros->active) {
                uint64_t count;
                if (!expansion_expression(frame, arguments, line + width, &count) || count > ASSEMBLY_REPEAT_LIMIT) {
                    return false;
                }
                bool stop = false;
                for (uint64_t index = 0; index < count && body.length != 0 && !stop; index++) {
                    if (!expand_body(frame, body.text, body.text + body.length, repeat_depth + 1, &stop)) {
                        return false;
                    }
                }
            }
            line = after;
            continue;
        }
        if (directive == ASSEMBLY_REPEAT_EXIT) {
            if (arguments != line + width || exit_repeat == NULL) {
                return false;
            }
            if (frame->macros->active) {
                frame->macros->active = active_on_entry;
                frame->macros->depth = base_depth;
                *exit_repeat = true;
                return true;
            }
        } else if (directive == ASSEMBLY_REPEAT_ROTATE) {
            if (frame->macros->active && !rotate_arguments(frame, arguments, line + width)) {
                return false;
            }
        } else if (directive != ASSEMBLY_REPEAT_NONE) {
            return false;
        } else {
            const char *directive_arguments = assembly_body_directive_arguments(line, width);
            const char *include = assembly_include_arguments(line, width);
            TextBuffer replacement = {0};
            bool valid = true;
            if (directive_arguments != NULL) {
                size_t prefix = (size_t)(directive_arguments - line);
                text_append_bytes(&replacement, line, prefix);
                valid = substitute_assembly_macro(&replacement, directive_arguments, width - prefix, frame->arguments,
                                                  frame->arity, frame->expansion) &&
                        preprocess_assembly_line(frame->macros, frame->output, replacement.data, replacement.length, base_depth);
            } else if (frame->macros->active && include != NULL) {
                valid = substitute_assembly_macro(&replacement, include, (size_t)(line + width - include),
                                                  frame->arguments, frame->arity, frame->expansion) &&
                        replacement.length != 0 &&
                        expand_assembly_include(frame->macros, frame->output, replacement.data,
                                                replacement.data + replacement.length) &&
                        frame->output->length <= frame->limit;
            } else if (frame->macros->active && width != 0) {
                valid = substitute_assembly_macro(&replacement, line, width, frame->arguments, frame->arity, frame->expansion) &&
                        expand_line(frame->output, frame->macros, replacement.data, replacement.data + replacement.length,
                                    frame->depth + 1, frame->limit, frame->steps);
            }
            free(replacement.data);
            if (!valid) {
                return false;
            }
        }
        line = next;
    }
    return frame->macros->depth == base_depth;
}

static bool expand_localized_line(TextBuffer *output, AssemblyMacros *macros, const char *line, const char *end,
                                  unsigned depth, size_t limit, size_t *steps) {
    bool binary;
    if (!expand_assembly_binary_line(macros, output, line, (size_t)(end - line), &binary)) {
        return false;
    }
    if (binary) {
        return output->length <= limit;
    }
    const PointerList *defines = &macros->defines;
    const char *start = skip_space(line, end);
    const char *name = assembly_macro_name_end(start, end);
    size_t length = name == NULL ? 0 : (size_t)(name - start);
    if (length == 0 || (assembly_multiline_index(defines, start, length, -1) < 0 &&
                        assembly_define_index(defines, start, length) < 0 &&
                        (macros->aliases_disabled || assembly_define_index(&macros->aliases, start, length) < 0))) {
        if (!expand_assembly_tokens(output, macros, line, end, ASSEMBLY_EXPAND_USE)) {
            return false;
        }
        text_append_bytes(output, "\n", 1);
        return output->length <= limit;
    }
    TextBuffer expanded = {0};
    bool valid = expand_assembly_tokens(&expanded, macros, line, end, ASSEMBLY_EXPAND_USE);
    if (!valid) {
        free(expanded.data);
        return false;
    }
    const char *visible = expanded.data + assembly_visible_length(expanded.data, expanded.length);
    start = skip_space(expanded.data, visible);
    name = assembly_macro_name_end(start, visible);
    length = name == NULL ? 0 : (size_t)(name - start);
    if (length == 0 || assembly_multiline_index(defines, start, length, -1) < 0) {
        text_append_bytes(output, expanded.data, expanded.length);
        text_append_bytes(output, "\n", 1);
        free(expanded.data);
        return output->length <= limit;
    }
    AssemblyTokenSpan arguments[ASSEMBLY_MACRO_PARAMETERS];
    int arity = assembly_split_arguments(name, visible, arguments);
    int index = arity < 0 ? -1 : assembly_multiline_index(defines, start, length, arity);
    valid = index >= 0 && depth < MULTILINE_DEPTH && macros->macro_expansions < SIZE_MAX;
    if (valid) {
        size_t expansion = macros->macro_expansions++;
        const AssemblyDefine *entry = LIST_AT(*defines, AssemblyDefine, index);
        if (entry->multiline_arity.greedy && arity > entry->multiline_arity.maximum) {
            const AssemblyTokenSpan last = arguments[arity - 1];
            arity = entry->multiline_arity.maximum;
            AssemblyTokenSpan *tail = &arguments[arity - 1];
            tail->length = (size_t)(last.text + last.length - tail->text);
        }
        for (int optional = arity - entry->multiline_arity.minimum; optional < entry->default_count; optional++) {
            arguments[arity++] = entry->parameters[optional];
        }
        MacroExpansion frame = {output, macros, arguments, arity, depth, expansion, limit, steps};
        valid = expand_body(&frame, entry->value, entry->value + entry->value_length, 0, NULL);
    }
    free(expanded.data);
    return valid;
}

static bool expand_line(TextBuffer *output, AssemblyMacros *macros, const char *line, const char *end,
                        unsigned depth, size_t limit, size_t *steps) {
    if (memchr(line, '%', (size_t)(end - line)) == NULL) {
        return expand_localized_line(output, macros, line, end, depth, limit, steps);
    }
    TextBuffer localized = {0};
    bool valid = localize_assembly_context_symbols(macros, &localized, line, end, ASSEMBLY_EXPAND_USE);
    if (valid) {
        if (localized.data != NULL) {
            line = localized.data;
            end = localized.data + localized.length;
        }
        valid = expand_localized_line(output, macros, line, end, depth, limit, steps);
    }
    free(localized.data);
    return valid;
}

bool expand_assembly_multiline(TextBuffer *output, AssemblyMacros *macros, const char *line, size_t length) {
    size_t steps = ASSEMBLY_REPEAT_LIMIT;
    return expand_line(output, macros, line, line + length, 0, output->length + ASSEMBLY_MACRO_BYTES + 1, &steps);
}
