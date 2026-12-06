#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <string.h>

unsigned generated_zero_alignment(char *line) {
    if (strncmp(line, "align", 5) != 0 || (line[5] != ' ' && line[5] != '\t')) {
        return 0;
    }
    char *comma = strchr(line + 6, ',');
    if (comma == NULL) {
        return 0;
    }
    char *fill = generated_trim(comma + 1);
    if (!assembly_word_matches(fill, "db", 2) || (fill[2] != ' ' && fill[2] != '\t')) {
        return 0;
    }
    *comma = '\0';
    uint64_t alignment, value;
    if (!assembly_integer_expression(generated_trim(line + 6), &alignment) ||
        alignment == 0 || alignment > 4096 || (alignment & (alignment - 1)) != 0 ||
        !assembly_integer_expression(generated_trim(fill + 3), &value) || value != 0) {
        return 0;
    }
    return (unsigned)alignment;
}
#endif
