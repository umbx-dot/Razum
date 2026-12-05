#include "codegen/assembly_macros.h"
#include "codegen/codegen.h"

#include <string.h>

static const char *skip_space(const char *line, const char *end) {
    while (line < end && (*line == ' ' || *line == '\t' || *line == '\r')) {
        line++;
    }
    return line;
}

int assembly_split_arguments(const char *line, const char *end, AssemblyTokenSpan *arguments) {
    line = skip_space(line, end);
    if (line == end) {
        return 0;
    }
    const char *start = line;
    unsigned parentheses = 0;
    unsigned brackets = 0;
    int count = 0;
    for (; line <= end; line++) {
        if (line == end || (*line == ',' && parentheses == 0 && brackets == 0)) {
            const char *last = line;
            while (last > start && (last[-1] == ' ' || last[-1] == '\t' || last[-1] == '\r')) {
                last--;
            }
            if (start == last || count == ASSEMBLY_MACRO_PARAMETERS || parentheses != 0 || brackets != 0) {
                return -1;
            }
            arguments[count++] = (AssemblyTokenSpan){start, (size_t)(last - start)};
            if (line == end) {
                return count;
            }
            start = skip_space(line + 1, end);
            line = start - 1;
        } else if (*line == '\'' || *line == '"' || *line == '`') {
            const char *after = assembly_quote_end(line, end);
            if (after == NULL) {
                return -1;
            }
            line = after - 1;
        } else if (*line == '(') {
            parentheses++;
        } else if (*line == '[') {
            brackets++;
        } else if (*line == ')') {
            if (parentheses == 0) {
                return -1;
            }
            parentheses--;
        } else if (*line == ']') {
            if (brackets == 0) {
                return -1;
            }
            brackets--;
        } else if (*line == '%' && end - line > 1 && line[1] == '$') {
            line++;
        } else if (strchr("{}%\\", *line) != NULL) {
            return -1;
        }
    }
    return -1;
}

static const char *read_parameter(const char *line, const char *end, int *index) {
    if (line == end || *line < '0' || *line > '9') {
        return NULL;
    }
    *index = 0;
    for (; line < end && *line >= '0' && *line <= '9'; line++) {
        *index = *index * 10 + *line - '0';
        if (*index > ASSEMBLY_MACRO_PARAMETERS) {
            return NULL;
        }
    }
    return line;
}

const char *assembly_braced_arguments(const char *line, const char *end, int *first, int *last) {
    line = read_parameter(line + 1, end, first);
    if (line == NULL) {
        return NULL;
    }
    *last = -1;
    if (line < end && *line == ':') {
        line = read_parameter(line + 1, end, last);
        if (line == NULL || *first == 0 || *last == 0) {
            return NULL;
        }
    }
    return line < end && *line == '}' ? line + 1 : NULL;
}
