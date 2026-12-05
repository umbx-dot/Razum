#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <string.h>

bool generated_word(InternalProgram *program, const char *name, GeneratedOperand left, GeneratedOperand right) {
    if ((left.kind != GENERATED_REGISTER && left.kind != GENERATED_MEMORY) ||
        (left.width != 0 && left.width != 2) || (right.width != 0 && right.width != 2)) {
        return false;
    }
    static const struct {
        const char *name;
        int opcode;
        int group;
        bool compact_immediate;
    } operations[] = {
        {"mov", 0x89, 0, false}, {"and", 0x21, 4, false}, {"or", 0x09, 1, false}, {"cmp", 0x39, 7, false},
        {"add", 0x01, 0, true}, {"adc", 0x11, 2, true}, {"sbb", 0x19, 3, true},
        {"sub", 0x29, 5, true}, {"xor", 0x31, 6, true}, {"test", 0x85, 0, false},
    };
    const int prefix = 3 << 9;
    for (size_t index = 0; index < sizeof operations / sizeof *operations; index++) {
        if (strcmp(name, operations[index].name) != 0) {
            continue;
        }
        int opcode = operations[index].opcode;
        if (left.width == 2 && right.kind == GENERATED_IMMEDIATE) {
            uint16_t value = (uint16_t)right.immediate;
            bool compact = operations[index].compact_immediate && (value <= INT8_MAX || value >= UINT16_MAX - INT8_MAX);
            int immediate_opcode = opcode == 0x89 ? 0xc7 : opcode == 0x85 ? 0xf7 : compact ? 0x83 : 0x81;
            generated_modrm(program, prefix | immediate_opcode, operations[index].group, left, compact ? 1 : 2, value);
            return true;
        }
        if (right.kind == GENERATED_REGISTER) {
            generated_modrm(program, prefix | opcode, right.reg, left, 0, 0);
            return true;
        }
        if (left.kind == GENERATED_REGISTER && right.kind == GENERATED_MEMORY) {
            generated_modrm(program, prefix | (opcode == 0x85 ? opcode : opcode + 2), left.reg, right, 0, 0);
            return true;
        }
        return false;
    }
    return false;
}
#endif
