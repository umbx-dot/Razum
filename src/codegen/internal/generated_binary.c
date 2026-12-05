#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <stdio.h>
#include <string.h>

bool generated_binary_marker(const char *line) {
    return strncmp(line, ASSEMBLY_BINARY_MARKER, sizeof ASSEMBLY_BINARY_MARKER - 1) == 0;
}

bool generated_binary_bytes(const GeneratedAssembly *assembly, const char *line, const char **bytes, size_t *length) {
    unsigned long long index, offset, count;
    char extra;
    if (sscanf(line + sizeof ASSEMBLY_BINARY_MARKER - 1, "%llu %llu %llu %c", &index, &offset, &count, &extra) != 3 ||
        index >= (unsigned long long)assembly->inputs->count) {
        return false;
    }
    const AssemblyInclude *input = LIST_AT(*assembly->inputs, AssemblyInclude, (int)index);
    if (offset > input->length || count > input->length - (size_t)offset) {
        return false;
    }
    *bytes = input->text + (size_t)offset;
    *length = (size_t)count;
    return true;
}

bool generated_code_binary(GeneratedAssembly *assembly, const char *line) {
    const char *bytes;
    size_t length;
    if (!generated_binary_bytes(assembly, line, &bytes, &length)) {
        return false;
    }
    for (size_t offset = 0; offset < length;) {
        size_t remaining = length - offset;
        unsigned width = remaining >= 8 ? 8 : remaining >= 4 ? 4 : remaining >= 2 ? 2 : 1;
        uint64_t value = 0;
        for (unsigned index = 0; index < width; index++) {
            value |= (uint64_t)(unsigned char)bytes[offset + index] << (8 * index);
        }
        internal_instruction_extra(&assembly->program, ENCODER_CODE_LITERAL, (int)width, (uint32_t)value, (uint32_t)(value >> 32));
        offset += width;
    }
    return true;
}
#endif
