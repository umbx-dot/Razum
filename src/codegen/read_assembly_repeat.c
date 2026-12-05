#include "codegen/assembly_macros.h"
#include "codegen/codegen.h"

#include <string.h>

static const char *skip_space(const char *text, const char *end) {
    while (text < end && (*text == ' ' || *text == '\t' || *text == '\r')) {
        text++;
    }
    return text;
}

AssemblyRepeatDirective assembly_repeat_command(const char *line, size_t length, const char **arguments) {
    const char *end = line + length;
    line = skip_space(line, end);
    if (line == end || *line != '%') {
        return ASSEMBLY_REPEAT_NONE;
    }
    const char *word = line;
    while (line < end && *line != ' ' && *line != '\t' && *line != '\r') {
        line++;
    }
    size_t width = (size_t)(line - word);
    *arguments = skip_space(line, end);
    if (width == 4 && assembly_word_matches(word, "%rep", 4)) {
        return ASSEMBLY_REPEAT_BEGIN;
    }
    if (width == 7 && assembly_word_matches(word, "%endrep", 7)) {
        return ASSEMBLY_REPEAT_END;
    }
    if (width == 8 && assembly_word_matches(word, "%exitrep", 8)) {
        return ASSEMBLY_REPEAT_EXIT;
    }
    if (width == 7 && assembly_word_matches(word, "%rotate", 7)) {
        return ASSEMBLY_REPEAT_ROTATE;
    }
    return ASSEMBLY_REPEAT_NONE;
}

const char *read_assembly_repeat(const char *start, const char *end, AssemblyTokenSpan *body) {
    unsigned depth = 1;
    for (const char *line = start; line < end;) {
        const char *newline = memchr(line, '\n', (size_t)(end - line));
        size_t length = newline == NULL ? (size_t)(end - line) : (size_t)(newline - line);
        size_t visible = assembly_visible_length(line, length);
        const char *arguments;
        AssemblyRepeatDirective directive = assembly_repeat_command(line, visible, &arguments);
        if (directive == ASSEMBLY_REPEAT_BEGIN) {
            if (++depth > ASSEMBLY_CONDITIONAL_LIMIT) {
                return NULL;
            }
        } else if (directive == ASSEMBLY_REPEAT_END) {
            if (arguments != line + visible) {
                return NULL;
            }
            if (--depth == 0) {
                *body = (AssemblyTokenSpan){start, (size_t)(line - start)};
                return newline == NULL ? end : newline + 1;
            }
        }
        line = newline == NULL ? end : newline + 1;
    }
    return NULL;
}
