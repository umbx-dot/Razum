#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
void internal_riscv64_find_byte(InternalProgram *program, int label) {
    int loop = internal_label(program);
    int found = internal_label(program);
    int missing = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, label, 0);
    internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RSI, 0);
    internal_instruction(program, ENCODER_JUMP_IF, missing, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RCX, ENCODER_RAX);
    internal_instruction(program, ENCODER_ADD_REG64, ENCODER_RSI, ENCODER_RAX);
    internal_instruction(program, ENCODER_LABEL, loop, 0);
    internal_riscv64_memory(program, true, ENCODER_RDI, ENCODER_RCX, TYPE_CHAR);
    internal_instruction(program, ENCODER_CMP_REG64, ENCODER_RDI, ENCODER_RDX);
    internal_instruction(program, ENCODER_JUMP_IF, found, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_RISCV64_ADD_IMM, ENCODER_RCX, 1);
    internal_instruction(program, ENCODER_CMP_REG64, ENCODER_RCX, ENCODER_RSI);
    internal_instruction(program, ENCODER_JUMP_IF, loop, ENCODER_NOT_EQUAL);
    internal_instruction(program, ENCODER_LABEL, missing, 0);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, UINT32_MAX);
    internal_instruction(program, ENCODER_RET, 0, 0);
    internal_instruction(program, ENCODER_LABEL, found, 0);
    internal_instruction(program, ENCODER_SUB_REG64, ENCODER_RCX, ENCODER_RAX);
    internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_RET, 0, 0);
}
#endif
