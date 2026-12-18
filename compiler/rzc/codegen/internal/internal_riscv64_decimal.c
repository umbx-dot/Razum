#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
void internal_riscv64_decimal(InternalProgram *program) {
    int unsigned_value = internal_label(program);
    int digits = internal_label(program);
    int write = internal_label(program);
    int end = ENCODER_R8;
    int radix = ENCODER_R9;
    int negative = ENCODER_RDI;
    int digit = ENCODER_RCX;
    int start = ENCODER_RSI;
    internal_instruction(program, ENCODER_LABEL, program->decimal_label, 0);
    internal_instruction(program, ENCODER_PUSH, ENCODER_LINK_REGISTER, 0);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 32);
    internal_instruction(program, ENCODER_ADDRESS_STACK, end, 32);
    internal_instruction(program, ENCODER_ZERO_REG32, negative, 0);
    internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RSI, 0);
    internal_instruction(program, ENCODER_JUMP_IF, unsigned_value, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, unsigned_value, ENCODER_GREATER_EQUAL);
    internal_instruction(program, ENCODER_MOV_IMM, negative, 1);
    internal_instruction(program, ENCODER_ZERO_REG32, digit, 0);
    internal_instruction(program, ENCODER_SUB_REG64, digit, ENCODER_RAX);
    internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RAX, digit);
    internal_instruction(program, ENCODER_LABEL, unsigned_value, 0);
    internal_instruction(program, ENCODER_MOV_IMM, radix, 10);
    internal_instruction(program, ENCODER_MOV_REG64, start, end);
    internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RDX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, digits, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_RISCV64_ADD_IMM, start, (uint32_t)-1);
    internal_instruction_extra(program, ENCODER_RISCV64_STORE_MEMORY, radix, (uint32_t)start, 2);
    internal_instruction(program, ENCODER_LABEL, digits, 0);
    internal_instruction_extra(program, ENCODER_RISCV64_UNSIGNED_DIVMOD, ENCODER_RAX, (uint32_t)radix, (uint32_t)digit);
    internal_instruction(program, ENCODER_RISCV64_ADD_IMM, digit, 48);
    internal_instruction(program, ENCODER_RISCV64_ADD_IMM, start, (uint32_t)-1);
    internal_instruction_extra(program, ENCODER_RISCV64_STORE_MEMORY, digit, (uint32_t)start, 2);
    internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, digits, ENCODER_NOT_EQUAL);
    internal_instruction(program, ENCODER_TEST_REG64, negative, 0);
    internal_instruction(program, ENCODER_JUMP_IF, write, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_MOV_IMM, digit, 45);
    internal_instruction(program, ENCODER_RISCV64_ADD_IMM, start, (uint32_t)-1);
    internal_instruction_extra(program, ENCODER_RISCV64_STORE_MEMORY, digit, (uint32_t)start, 2);
    internal_instruction(program, ENCODER_LABEL, write, 0);
    internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RDX, (uint32_t)end);
    internal_instruction(program, ENCODER_SUB_REG64, ENCODER_RDX, (uint32_t)start);
    internal_call(program, ENCODER_WRITE_LABEL);
    internal_instruction(program, ENCODER_ADD_RSP, 0, 32);
    internal_instruction(program, ENCODER_POP, ENCODER_LINK_REGISTER, 0);
    internal_instruction(program, ENCODER_RET, 0, 0);
}
#endif
