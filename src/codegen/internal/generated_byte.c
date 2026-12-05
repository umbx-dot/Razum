#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <string.h>

bool generated_byte(InternalProgram *program, const char *name, GeneratedOperand left, GeneratedOperand right) {
    if ((left.kind != GENERATED_REGISTER && left.kind != GENERATED_MEMORY) || left.width > 1 || right.width > 1) {
        return false;
    }
    static const struct {
        const char *name;
        int opcode;
        int group;
    } operations[] = {
        {"mov", 0x88, 0}, {"add", 0x00, 0}, {"or", 0x08, 1}, {"adc", 0x10, 2}, {"sbb", 0x18, 3}, {"and", 0x20, 4},
        {"sub", 0x28, 5}, {"xor", 0x30, 6}, {"cmp", 0x38, 7}, {"test", 0x84, 0},
    };
    for (size_t index = 0; index < sizeof operations / sizeof *operations; index++) {
        if (strcmp(name, operations[index].name) != 0) {
            continue;
        }
        int opcode = operations[index].opcode;
        if (right.kind == GENERATED_IMMEDIATE && left.width == 1) {
            if (opcode == 0x88 && left.kind == GENERATED_REGISTER &&
                (left.reg & (GENERATED_BYTE_HIGH | GENERATED_BYTE_REX)) != 0) {
                uint32_t bytes = (uint32_t)(0xb0 | (left.reg & 7)) | ((uint32_t)(uint8_t)right.immediate << 8);
                if ((left.reg & GENERATED_BYTE_REX) != 0) {
                    internal_instruction_extra(program, ENCODER_CODE_LITERAL, 1, 0x40, 0);
                }
                internal_instruction_extra(program, ENCODER_CODE_LITERAL, 2, bytes, 0);
                return true;
            }
            int immediate_opcode = opcode == 0x88 ? 0xc6 : opcode == 0x84 ? 0xf6 : 0x80;
            generated_modrm(program, immediate_opcode, operations[index].group, left, 1, (uint8_t)right.immediate);
            return true;
        }
        if (right.kind == GENERATED_REGISTER) {
            generated_modrm(program, opcode, right.reg, left, 0, 0);
            return true;
        }
        if (left.kind == GENERATED_REGISTER && right.kind == GENERATED_MEMORY) {
            generated_modrm(program, opcode == 0x84 ? opcode : opcode + 2, left.reg, right, 0, 0);
            return true;
        }
        return false;
    }
    return false;
}
#endif
