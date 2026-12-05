#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <stdlib.h>
#include <string.h>

static bool quoted_code_literals(InternalProgram *program, char *line, unsigned width, uint64_t count) {
    TextBuffer data = {0};
    size_t limit = (size_t)65536 * width;
    bool valid = generated_literal_values(&data, line, width, limit) &&
                 (data.length == 0 || count <= limit / data.length);
    if (valid && data.length != 0) {
        for (uint64_t repeat = 0; repeat < count; repeat++) {
            for (size_t index = 0; index < data.length; index += width) {
                uint64_t value = 0;
                for (unsigned byte = 0; byte < width; byte++) {
                    value |= (uint64_t)(unsigned char)data.data[index + byte] << (8 * byte);
                }
                internal_instruction_extra(program, ENCODER_CODE_LITERAL, (int)width, (uint32_t)value, (uint32_t)(value >> 32));
            }
        }
    }
    free(data.data);
    return valid;
}

bool generated_code_literals(InternalProgram *program, char *line) {
    uint64_t count;
    unsigned width;
    char *item = generated_literal_directive(line, &width, &count);
    if (item == NULL) {
        return false;
    }
    if (strpbrk(item, "\"'`") != NULL) {
        return quoted_code_literals(program, item, width, count);
    }
    uint64_t values[256];
    size_t used = 0;
    do {
        char *next = strchr(item, ',');
        if (next != NULL) {
            *next++ = '\0';
        }
        if (used == sizeof values / sizeof values[0] ||
            !assembly_integer_expression(generated_trim(item), &values[used])) {
            return false;
        }
        used++;
        item = next;
    } while (item != NULL);
    if (count > 65536 / used) {
        return false;
    }
    for (uint64_t repeat = 0; repeat < count; repeat++) {
        for (size_t index = 0; index < used; index++) {
            uint64_t value = values[index];
            internal_instruction_extra(program, ENCODER_CODE_LITERAL, (int)width, (uint32_t)value, (uint32_t)(value >> 32));
        }
    }
    return true;
}
#endif
