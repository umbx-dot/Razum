#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <string.h>

static bool quote(char value) {
    return value == '"' || value == '\'' || value == '`';
}

static bool append_value(TextBuffer *data, char *line, unsigned width, size_t limit) {
    const char *end = quote(*line) ? line + strlen(line) : NULL;
    if (end != NULL && assembly_quote_end(line, end) == end) {
        size_t start = data->length;
        if ((size_t)(end - line - 2) > limit - start || assembly_data_bytes(data, line) == NULL) {
            return false;
        }
        size_t padding = (0 - (data->length - start)) & (width - 1);
        if (padding > limit - data->length) {
            return false;
        }
        if (padding != 0) {
            const char zeros[8] = {0};
            text_append_bytes(data, zeros, padding);
        }
        return true;
    }
    uint64_t value;
    if (!assembly_integer_expression(line, &value) || width > limit - data->length) {
        return false;
    }
    unsigned char bytes[8];
    for (unsigned index = 0; index < width; index++) {
        bytes[index] = (unsigned char)(value >> (8 * index));
    }
    text_append_bytes(data, (const char *)bytes, width);
    return true;
}

bool generated_literal_values(TextBuffer *data, char *line, unsigned width, size_t limit) {
    while (data->length <= limit) {
        char *separator = assembly_operand_comma(line);
        if (separator == NULL) {
            return append_value(data, generated_trim(line), width, limit);
        }
        *separator = '\0';
        bool valid = append_value(data, generated_trim(line), width, limit);
        *separator = ',';
        if (!valid) {
            return false;
        }
        line = separator + 1;
    }
    return false;
}
#endif
