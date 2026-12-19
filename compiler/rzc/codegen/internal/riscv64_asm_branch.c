#include "codegen/internal/riscv64_assembly.h"

#ifdef RAZUM_RISCV64_ENCODER
#include <string.h>

bool riscv64_asm_branch(InternalProgram *program, const Riscv64AsmInstruction *instruction, const char *scope, const char *path, int line) {
    const char *name = instruction->name;
    if (instruction->count == 1 && (strcmp(name, "j") == 0 || strcmp(name, "call") == 0 || strcmp(name, "jal") == 0)) {
        int label = arm64_asm_label(program, instruction->operands[0], scope, path, line, ARM64_ASM_REFERENCE);
        if (label < 0) {
            return false;
        }
        internal_instruction(program, name[0] == 'j' && name[1] == '\0' ? ENCODER_JUMP : ENCODER_CALL, label, 0);
        return true;
    }
    if (instruction->count != 3) {
        return false;
    }
    uint32_t condition = 0;
    if (strcmp(name, "beq") == 0) {
        condition = ENCODER_EQUAL;
    } else if (strcmp(name, "bne") == 0) {
        condition = ENCODER_NOT_EQUAL;
    } else if (strcmp(name, "blt") == 0) {
        condition = ENCODER_LESS;
    } else if (strcmp(name, "bge") == 0) {
        condition = ENCODER_GREATER_EQUAL;
    } else if (strcmp(name, "bltu") == 0) {
        condition = ENCODER_BELOW;
    } else if (strcmp(name, "bgeu") == 0) {
        condition = ENCODER_ABOVE_EQUAL;
    } else {
        return false;
    }
    Riscv64AsmRegister left;
    Riscv64AsmRegister right;
    if (!riscv64_asm_register(instruction->operands[0], &left) || left.floating ||
        !riscv64_asm_register(instruction->operands[1], &right) || right.floating) {
        return false;
    }
    int ir_left = riscv64_asm_ir_register(left.number);
    int ir_right = riscv64_asm_ir_register(right.number);
    if (ir_left < 0 || ir_right < 0) {
        return false;
    }
    int label = arm64_asm_label(program, instruction->operands[2], scope, path, line, ARM64_ASM_REFERENCE);
    if (label < 0) {
        return false;
    }
    internal_instruction(program, ENCODER_CMP_REG64, ir_left, (uint32_t)ir_right);
    internal_instruction(program, ENCODER_JUMP_IF, label, condition);
    return true;
}
#endif
