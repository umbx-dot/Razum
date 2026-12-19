#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
void internal_riscv64_json_ascii_end(InternalProgram *program, int label) {
    int loop = internal_label(program);
    int done = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, label, 0);
    internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RSI, ENCODER_RSI);
    internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RDX, ENCODER_RDX);
    internal_instruction(program, ENCODER_LABEL, loop, 0);
    internal_instruction(program, ENCODER_CMP_REG64, ENCODER_RDX, ENCODER_RSI);
    internal_instruction(program, ENCODER_JUMP_IF, done, ENCODER_GREATER_EQUAL);
    internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RCX, ENCODER_RAX);
    internal_instruction(program, ENCODER_ADD_REG64, ENCODER_RCX, ENCODER_RDX);
    internal_riscv64_memory(program, true, ENCODER_RDI, ENCODER_RCX, TYPE_SBYTE);
    internal_instruction(program, ENCODER_CMP_IMM8, ENCODER_RDI, 0x20);
    internal_instruction(program, ENCODER_JUMP_IF, done, ENCODER_LESS);
    internal_instruction(program, ENCODER_CMP_IMM8, ENCODER_RDI, 0x22);
    internal_instruction(program, ENCODER_JUMP_IF, done, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_CMP_IMM8, ENCODER_RDI, 0x5c);
    internal_instruction(program, ENCODER_JUMP_IF, done, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_RISCV64_ADD_IMM, ENCODER_RDX, 1);
    internal_instruction(program, ENCODER_JUMP, loop, 0);
    internal_instruction(program, ENCODER_LABEL, done, 0);
    internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RAX, ENCODER_RDX);
    internal_instruction(program, ENCODER_RET, 0, 0);
}
#endif
