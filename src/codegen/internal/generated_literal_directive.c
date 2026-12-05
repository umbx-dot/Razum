#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <string.h>

static int data_width(const char *text, size_t length) {
    if (length != 2 || assembly_ascii_lower(text[0]) != 'd') {
        return 0;
    }
    switch (assembly_ascii_lower(text[1])) {
        case 'b': return 1;
        case 'w': return 2;
        case 'd': return 4;
        case 'q': return 8;
        default: return 0;
    }
}

char *generated_literal_directive(char *line, unsigned *width, uint64_t *count) {
    *count = 1;
    size_t length = strcspn(line, " \t");
    if (length == 5 && memcmp(line, "times", 5) == 0) {
        line = (char *)assembly_integer_prefix(line + length, count);
        if (line == NULL || *count > INT32_MAX) {
            return NULL;
        }
        length = strcspn(line, " \t");
    }
    int size = data_width(line, length);
    if (size == 0 || line[length] == '\0') {
        return NULL;
    }
    *width = (unsigned)size;
    return generated_trim(line + length);
}
#endif
