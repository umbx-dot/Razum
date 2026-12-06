#include "codegen/codegen.h"

#include <string.h>

static const char *skip_space(const char *text, const char *end) {
    while (text < end && (*text == ' ' || *text == '\t' || *text == '\r')) {
        text++;
    }
    return text;
}

const char *assembly_binary_arguments(const char *line, size_t length) {
    const char *end = line + length;
    line = skip_space(line, end);
    if (end - line < 6 || !assembly_word_matches(line, "incbin", 6)) {
        return NULL;
    }
    const char *arguments = skip_space(line + 6, end);
    return arguments == end || arguments != line + 6 ? arguments : NULL;
}

const char *assembly_binary_line_arguments(const char *line, size_t length, size_t *label_length) {
    *label_length = 0;
    const char *arguments = assembly_binary_arguments(line, length);
    if (arguments != NULL || memchr(line, ':', length) == NULL) {
        return arguments;
    }
    const char *end = line + length;
    const char *start = skip_space(line, end);
    size_t width = assembly_label_width(start, (size_t)(end - start));
    if (width == 0) {
        return NULL;
    }
    const char *statement = start + width + 1;
    arguments = assembly_binary_arguments(statement, (size_t)(end - statement));
    if (arguments != NULL) {
        *label_length = (size_t)(statement - line);
    }
    return arguments;
}

bool assembly_mentions_binary(const char *source) {
    for (const char *line = source; *line != '\0';) {
        size_t length = strcspn(line, "\n");
        size_t label_length;
        if (assembly_binary_line_arguments(line, length, &label_length) != NULL) {
            return true;
        }
        line += length + (line[length] == '\n');
    }
    return false;
}

bool parse_assembly_binary(const char *arguments, const char *end, AssemblyBinary *binary) {
    if (arguments == end || (*arguments != '"' && *arguments != '\'' && *arguments != '`')) {
        return false;
    }
    const char *close = assembly_quote_end(arguments, end);
    if (close == NULL || close - arguments <= 2) {
        return false;
    }
    *binary = (AssemblyBinary){.path = arguments, .path_length = (size_t)(close - arguments)};
    const char *tail = skip_space(close, end);
    if (tail == end) {
        return true;
    }
    if (*tail++ != ',') {
        return false;
    }
    const char *count = memchr(tail, ',', (size_t)(end - tail));
    binary->offset = tail;
    binary->offset_length = (size_t)((count == NULL ? end : count) - tail);
    if (count != NULL) {
        binary->count = count + 1;
        binary->count_length = (size_t)(end - binary->count);
    }
    return true;
}
