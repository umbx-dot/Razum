#include "codegen/internal/arm64_assembly.h"

#ifdef RAZUM_ARM64_ENCODER
#include <string.h>

bool arm64_asm_branch(InternalProgram *program, const Arm64AsmInstruction *instruction, const char *scope, const char *path, int line) {
    const char *name = instruction->name;
    if (instruction->count != 1 || name[0] != 'b') {
        return false;
    }
    EncoderOperation operation;
    uint32_t condition = 0;
    if (strcmp(name, "b") == 0) {
        operation = ENCODER_JUMP;
    } else if (strcmp(name, "bl") == 0) {
        operation = ENCODER_CALL;
    } else {
        static const struct {
            const char *name;
            uint32_t condition;
        } conditions[] = {
            {"b.eq", ENCODER_EQUAL}, {"b.ne", ENCODER_NOT_EQUAL},
            {"b.lo", ENCODER_BELOW}, {"b.hs", ENCODER_ABOVE_EQUAL}, {"b.hi", ENCODER_ABOVE}, {"b.ls", ENCODER_BELOW_EQUAL},
            {"b.lt", ENCODER_LESS}, {"b.ge", ENCODER_GREATER_EQUAL}, {"b.gt", ENCODER_GREATER}, {"b.le", ENCODER_LESS_EQUAL},
        };
        for (size_t index = 0; index < sizeof conditions / sizeof conditions[0]; index++) {
            if (strcmp(name, conditions[index].name) == 0) {
                condition = conditions[index].condition;
                break;
            }
        }
        if (condition == 0) {
            return false;
        }
        operation = ENCODER_JUMP_IF;
    }
    int label = arm64_asm_label(program, instruction->operands[0], scope, path, line, ARM64_ASM_REFERENCE);
    if (label < 0) {
        return false;
    }
    internal_instruction(program, operation, label, condition);
    return true;
}
#endif
