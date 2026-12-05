#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <string.h>

#include "common/arena.h"

static unsigned reserve_width(const char *line) {
    if (strcspn(line, " \t") != 4 || memcmp(line, "res", 3) != 0) {
        return 0;
    }
    switch (line[3]) {
        case 'b': return 1;
        case 'w': return 2;
        case 'd': return 4;
        case 'q': return 8;
        default: return 0;
    }
}

bool generated_bss(GeneratedAssembly *assembly, const TextBuffer *bss) {
    if (bss->length == 0) {
        return true;
    }
    uint32_t size = 0;
    uint32_t alignment = assembly->section_alignment[ASSEMBLY_SECTION_BSS];
    if (alignment < 8) {
        alignment = 8;
    }
    char *line = arena_copy_text(bss->data, bss->length);
    while (*line != '\0') {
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
            internal_instruction(&assembly->program, ENCODER_BSS_LABEL, label->value, size);
        } else {
            assembly_lower_word(line);
            uint64_t count;
            if (strncmp(line, "alignb", 6) == 0 && (line[6] == ' ' || line[6] == '\t')) {
                if (!assembly_integer_expression(generated_trim(line + 7), &count) || count == 0 ||
                    count > 4096 || (count & (count - 1)) != 0) {
                    return false;
                }
                uint32_t requested = (uint32_t)count;
                uint32_t aligned_size = (size + requested - 1) & ~(requested - 1);
                if (aligned_size > INT32_MAX) {
                    return false;
                }
                size = aligned_size;
                if (requested > alignment) {
                    alignment = requested;
                }
            } else {
                unsigned width = reserve_width(line);
                if (width == 0 || !assembly_integer_expression(generated_trim(line + 4), &count) ||
                    count > ((uint32_t)INT32_MAX - size) / width) {
                    return false;
                }
                size += (uint32_t)count * width;
            }
        }
        line = end + 1;
    }
    if (size == 0) {
        return false;
    }
    internal_instruction_extra(&assembly->program, ENCODER_BSS_SIZE, 0, size, alignment);
    return true;
}
#endif
