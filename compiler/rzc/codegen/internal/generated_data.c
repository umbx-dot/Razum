#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include "common/arena.h"

enum { DATA_LIMIT = INT_MAX - 8192 };

static bool append_zeros(TextBuffer *data, uint64_t count) {
    if (count > DATA_LIMIT - data->length) {
        return false;
    }
    static const char zeros[4096] = {0};
    while (count != 0) {
        size_t chunk = count > sizeof zeros ? sizeof zeros : (size_t)count;
        text_append_bytes(data, zeros, chunk);
        count -= chunk;
    }
    return true;
}

static bool directive(GeneratedAssembly *assembly, char *line) {
    TextBuffer *data = &assembly->program.data;
    if (*line == '_' && generated_binary_marker(line)) {
        const char *bytes;
        size_t length;
        if (!generated_binary_bytes(assembly, line, &bytes, &length) || length > DATA_LIMIT - data->length) {
            return false;
        }
        text_append_bytes(data, bytes, length);
        return true;
    }
    if (strncmp(line, "align", 5) == 0 && (line[5] == ' ' || line[5] == '\t')) {
        unsigned alignment = generated_zero_alignment(line);
        if (alignment == 0) {
            return false;
        }
        if (alignment > 8) {
            internal_instruction(&assembly->program, ENCODER_DATA_ALIGNMENT, (int)alignment, 0);
            assembly->program.extra_code_padding += alignment - 8;
        }
        return append_zeros(data, (alignment - (data->length & (alignment - 1))) & (alignment - 1));
    }
    if (strncmp(line, "dq pe@base + ", 13) == 0) {
        GeneratedSymbol *target = generated_label(assembly, generated_trim(line + 13));
        if (target == NULL) {
            return false;
        }
        size_t offset = data->length;
        if (!append_zeros(data, 8)) {
            return false;
        }
        internal_instruction(&assembly->program, ENCODER_DATA_POINTER, target->value, (uint32_t)offset);
        return true;
    }
    uint64_t count;
    unsigned width;
    char *values = generated_literal_directive(line, &width, &count);
    if (values == NULL) {
        return false;
    }
    if (count == 1) {
        return generated_literal_values(data, values, width, DATA_LIMIT);
    }
    if (strcmp(values, "0") == 0) {
        return count <= DATA_LIMIT / width && append_zeros(data, count * width);
    }
    TextBuffer pattern = {0};
    bool valid = generated_literal_values(&pattern, values, width, DATA_LIMIT) &&
                 (pattern.length == 0 || count <= (DATA_LIMIT - data->length) / pattern.length);
    if (valid) {
        for (uint64_t index = 0; index < count && pattern.length != 0; index++) {
            text_append_bytes(data, pattern.data, pattern.length);
        }
    }
    free(pattern.data);
    return valid;
}

static bool define_data_label(GeneratedAssembly *assembly, const char *label) {
    GeneratedSymbol *symbol = generated_label(assembly, label);
    if (symbol == NULL || symbol->defined || label[0] == '.') {
        return false;
    }
    symbol->defined = true;
    symbol->object_section = -1;
    internal_instruction(&assembly->program, ENCODER_DATA_LABEL, symbol->value, (uint32_t)assembly->program.data.length);
    return true;
}

bool generated_blob(GeneratedAssembly *assembly, const char *label, const unsigned char *bytes, size_t length) {
    if (length > DATA_LIMIT - assembly->program.data.length || !define_data_label(assembly, label)) {
        return false;
    }
    if (length != 0) {
        text_append_bytes(&assembly->program.data, (const char *)bytes, length);
    }
    return append_zeros(&assembly->program.data, (8 - (assembly->program.data.length & 7)) & 7);
}

bool generated_data(GeneratedAssembly *assembly, const char *source, size_t length) {
    if (length == 0) {
        return true;
    }
    char *copy = arena_copy_text(source, length);
    for (char *line = copy; *line != '\0';) {
        char *next = strchr(line, '\n');
        size_t length = next == NULL ? strlen(line) : (size_t)(next - line);
        char *end = line + assembly_visible_length(line, length);
        *end = '\0';
        line = generated_trim(line);
        size_t symbol_length = strcspn(line, ": \t");
        if (line[symbol_length] == ':') {
            line[symbol_length] = '\0';
            if (!define_data_label(assembly, line)) {
                return false;
            }
            line = generated_trim(line + symbol_length + 1);
        }
        if (*line != '\0') {
            assembly_lower_word(line);
            if (!directive(assembly, line)) {
                return false;
            }
        }
        if (next == NULL) {
            break;
        }
        line = next + 1;
    }
    return true;
}
#endif
