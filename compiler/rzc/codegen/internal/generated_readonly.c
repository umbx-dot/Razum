#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <string.h>

#include "common/arena.h"

bool generated_readonly(GeneratedAssembly *assembly, const TextBuffer *readonly) {
    if (readonly->length == 0) {
        return true;
    }
    assembly->program.readonly = true;
    char *line = arena_copy_text(readonly->data, readonly->length);
    unsigned alignment = assembly->section_alignment[ASSEMBLY_SECTION_READONLY];
    internal_instruction(&assembly->program, ENCODER_READONLY_START, (int)alignment, 0);
    if (alignment > 8) {
        assembly->program.extra_code_padding += alignment - 8;
    }
    for (; *line != '\0';) {
        char *end = strchr(line, '\n');
        if (end == NULL || end == line) {
            return false;
        }
        *end = '\0';
        if (end[-1] == ':') {
            end[-1] = '\0';
            GeneratedSymbol *label = generated_label(assembly, line);
            if (label == NULL || label->defined || line[0] == '.') {
                return false;
            }
            label->defined = true;
            label->object_section = -1;
            internal_instruction(&assembly->program, ENCODER_READONLY_LABEL, label->value, 0);
        } else {
            assembly_lower_word(line);
            if (*line == '_' && generated_binary_marker(line)) {
                if (!generated_code_binary(assembly, line)) {
                    return false;
                }
            } else if (strncmp(line, "align", 5) == 0 && (line[5] == ' ' || line[5] == '\t')) {
                unsigned alignment = generated_zero_alignment(line);
                if (alignment == 0) {
                    return false;
                }
                internal_instruction(&assembly->program, ENCODER_READONLY_ALIGN, (int)alignment, 0);
                assembly->program.extra_code_padding += (size_t)2 * (alignment - 1);
            } else if (!generated_code_literals(&assembly->program, line)) {
                return false;
            }
        }
        line = end + 1;
    }
    return true;
}
#endif
