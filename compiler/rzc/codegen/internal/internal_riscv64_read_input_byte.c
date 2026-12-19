#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
void internal_riscv64_read_input_byte(InternalProgram *program, int label) {
    int retry = internal_label(program);
    int got_byte = internal_label(program);
    int eof = internal_label(program);
    int done = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, label, 0);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 16);
    internal_riscv64_memory(program, true, ENCODER_RDI, ENCODER_RAX, TYPE_LONG);
    internal_instruction(program, ENCODER_LABEL, retry, 0);
    internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RAX, ENCODER_RDI);
    internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RSI, 0);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RDX, 1);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RISCV64_SYSCALL_NUMBER, 63);
    internal_instruction(program, ENCODER_SYSCALL, 0, 0);
    internal_instruction(program, ENCODER_CMP_IMM8, ENCODER_RAX, (uint32_t)-4);
    internal_instruction(program, ENCODER_JUMP_IF, retry, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_CMP_IMM8, ENCODER_RAX, 1);
    internal_instruction(program, ENCODER_JUMP_IF, got_byte, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, eof, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, (uint32_t)-2);
    internal_instruction(program, ENCODER_JUMP, done, 0);
    internal_instruction(program, ENCODER_LABEL, eof, 0);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, (uint32_t)-1);
    internal_instruction(program, ENCODER_JUMP, done, 0);
    internal_instruction(program, ENCODER_LABEL, got_byte, 0);
    internal_riscv64_memory(program, true, ENCODER_RAX, ENCODER_RSP, TYPE_BYTE);
    internal_instruction(program, ENCODER_LABEL, done, 0);
    internal_instruction(program, ENCODER_ADD_RSP, 0, 16);
    internal_instruction(program, ENCODER_RET, 0, 0);
}
#endif
