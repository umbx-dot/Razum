#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <string.h>

#include "common/arena.h"

static bool parse_line(GeneratedAssembly *assembly, char *line) {
    size_t length = strlen(line);
    if (length == 0) {
        return true;
    }
    if (*line == '_' && generated_binary_marker(line)) {
        return generated_code_binary(assembly, line);
    }
    size_t label_length = (line[length - 1] == ':' || line[0] == '.') ? strcspn(line, ": \t") : 0;
    if (label_length != 0 && line[label_length] == ':') {
        line[label_length] = '\0';
        if (line[0] == '.' && line[1] != '@') {
            for (int index = 0; index < assembly->constants.count; index++) {
                if (strcmp(LIST_AT(assembly->constants, GeneratedSymbol, index)->name, line) == 0) {
                    return false;
                }
            }
        }
        GeneratedSymbol *label = generated_label(assembly, line);
        if (label == NULL || label->defined) {
            return false;
        }
        label->defined = true;
        GeneratedObjectSection *section = assembly->current_object_section;
        label->object_section = section == NULL ? 0 : section->index;
        if (line[0] != '.') {
            assembly->scope = label->value + 1;
            assembly->constants.count = 0;
        }
        internal_instruction(&assembly->program, ENCODER_LABEL, label->value, 0);
        line = generated_trim(line + label_length + 1);
        if (*line == '\0') {
            return true;
        }
        length = strlen(line);
    }
    if (*line != '.') {
        assembly_lower_word(line);
    }
    if (length > 2 && line[0] == 'd' && strchr("bwdq", line[1]) != NULL && (line[2] == ' ' || line[2] == '\t')) {
        return generated_code_literals(&assembly->program, line);
    }
    if (strncmp(line, "times", 5) == 0 && (line[5] == ' ' || line[5] == '\t')) {
        return generated_repeated_instruction(assembly, line);
    }
    if (strncmp(line, "align", 5) == 0 && (line[5] == ' ' || line[5] == '\t')) {
        unsigned alignment = generated_zero_alignment(line);
        if (alignment == 0) {
            return false;
        }
        internal_instruction(&assembly->program, ENCODER_CODE_ALIGN, (int)alignment, 0);
        assembly->program.extra_code_padding += alignment > 16 ? alignment - 16 : 0;
        GeneratedObjectSection *section = assembly->current_object_section;
        if (section != NULL && section->attributes.alignment < alignment) {
            section->attributes.alignment = alignment;
        }
        return true;
    }
    char *equ = strstr(line, " equ ");
    if (equ != NULL && line[0] == '.') {
        *equ = '\0';
        uint64_t value;
        if (!generated_integer(equ + 5, &value) || value > INT32_MAX) {
            return false;
        }
        GeneratedSymbol *constant = arena_alloc(sizeof *constant);
        constant->name = arena_copy_text(line, (size_t)(equ - line));
        constant->value = (int)value;
        list_push(&assembly->constants, constant);
        return true;
    }
    return generated_instruction(assembly, line);
}

bool parse_generated_lines(GeneratedAssembly *assembly, const char *source, size_t remaining) {
    if (source == NULL) {
        return remaining == 0;
    }
    while (remaining != 0) {
        const char *newline = memchr(source, '\n', remaining);
        size_t length = newline == NULL ? remaining : (size_t)(newline - source);
        size_t code_length = assembly_visible_length(source, length);
        char line[512];
        if (code_length >= sizeof line) {
            return false;
        }
        memcpy(line, source, code_length);
        line[code_length] = '\0';
        if (!parse_line(assembly, generated_trim(line))) {
            return false;
        }
        size_t consumed = length + (newline != NULL);
        source += consumed;
        remaining -= consumed;
    }
    return true;
}
#endif
