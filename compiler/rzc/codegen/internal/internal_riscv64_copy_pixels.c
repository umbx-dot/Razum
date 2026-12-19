#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
void internal_riscv64_copy_pixels(InternalProgram *program, int label) {
    int loop = internal_label(program);
    int done = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, label, 0);
    internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RDX, ENCODER_RDX);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RDX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, done, ENCODER_LESS_EQUAL);
    internal_instruction(program, ENCODER_LABEL, loop, 0);
    internal_riscv64_memory(program, true, ENCODER_RCX, ENCODER_RSI, TYPE_UINT);
    internal_riscv64_memory(program, false, ENCODER_RCX, ENCODER_RAX, TYPE_UINT);
    internal_instruction(program, ENCODER_RISCV64_ADD_IMM, ENCODER_RSI, 4);
    internal_instruction(program, ENCODER_RISCV64_ADD_IMM, ENCODER_RAX, 4);
    internal_instruction(program, ENCODER_RISCV64_ADD_IMM, ENCODER_RDX, (uint32_t)-1);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RDX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, loop, ENCODER_NOT_EQUAL);
    internal_instruction(program, ENCODER_LABEL, done, 0);
    internal_instruction(program, ENCODER_RET, 0, 0);
}
#endif
