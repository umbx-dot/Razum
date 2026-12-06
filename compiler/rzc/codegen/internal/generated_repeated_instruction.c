#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <string.h>

#include "common/arena.h"

bool generated_repeated_instruction(GeneratedAssembly *assembly, char *line) {
    uint64_t count;
    char *statement = (char *)assembly_integer_prefix(line + 6, &count);
    if (statement == NULL || *statement == '\0') {
        return false;
    }
    assembly_lower_word(statement);
    if (statement[0] == 'd' && statement[1] != '\0' && strchr("bwdq", statement[1]) != NULL &&
        (statement[2] == ' ' || statement[2] == '\t')) {
        return generated_code_literals(&assembly->program, line);
    }
    if (count > 65536) {
        return false;
    }
    TextBuffer *instructions = &assembly->program.instructions;
    size_t start = instructions->length;
    if (!generated_instruction(assembly, statement)) {
        return false;
    }
    if (count == 0) {
        instructions->length = start;
        if (instructions->data != NULL) {
            instructions->data[start] = '\0';
        }
        return true;
    }
    while (start < instructions->length) {
        const EncoderInstruction *instruction = (const EncoderInstruction *)(instructions->data + start);
        if (instruction->operation != ENCODER_LABEL) {
            break;
        }
        start += sizeof *instruction;
    }
    size_t length = instructions->length - start;
    if (count > 1 && length != 0) {
        const char *pattern = arena_copy_text(instructions->data + start, length);
        for (uint64_t repeat = 1; repeat < count; repeat++) {
            text_append_bytes(instructions, pattern, length);
        }
    }
    return true;
}
#endif
