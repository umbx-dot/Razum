#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
void internal_riscv64_text_length(InternalProgram *program) {
    int loop = internal_label(program);
    int done = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, program->riscv64_text_length_label, 0);
    internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RSI, ENCODER_RAX);
    internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, done, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_LABEL, loop, 0);
    internal_riscv64_memory(program, true, ENCODER_RCX, ENCODER_RAX, TYPE_CHAR);
    internal_instruction(program, ENCODER_RISCV64_ADD_IMM, ENCODER_RAX, 1);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RCX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, loop, ENCODER_NOT_EQUAL);
    internal_instruction(program, ENCODER_SUB_REG64, ENCODER_RAX, ENCODER_RSI);
    internal_instruction(program, ENCODER_RISCV64_ADD_IMM, ENCODER_RAX, (uint32_t)-1);
    internal_instruction(program, ENCODER_LABEL, done, 0);
    internal_instruction(program, ENCODER_RET, 0, 0);
}
#endif
