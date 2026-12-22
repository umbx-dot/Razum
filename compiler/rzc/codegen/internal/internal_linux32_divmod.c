#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
static void emit_udiv(InternalProgram *program) {
    int repeat = internal_label(program);
    int skip = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, program->linux32_udiv_label, 0);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 32);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RCX, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 4);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, program->divide_fault_label, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 8);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 12);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 32);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 16);
    internal_instruction(program, ENCODER_LABEL, repeat, 0);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 0);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 31);
    internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_SHR, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 20);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 12);
    internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RAX);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 20);
    internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_OR, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 12);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RAX);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 8);
    internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RAX);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 8);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 12);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 4);
    internal_instruction_extra(program, ENCODER_CMP_REG32, ENCODER_RCX, ENCODER_RAX, 1);
    internal_instruction(program, ENCODER_JUMP_IF, skip, ENCODER_BELOW);
    internal_instruction(program, ENCODER_SUB_REG32, ENCODER_RCX, ENCODER_RAX);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RCX, 12);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 8);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 1);
    internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_OR, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 8);
    internal_instruction(program, ENCODER_LABEL, skip, 0);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 16);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 1);
    internal_instruction(program, ENCODER_SUB_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 16);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, repeat, ENCODER_NOT_EQUAL);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 8);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 12);
    internal_instruction(program, ENCODER_ADD_RSP, 0, 32);
    internal_instruction(program, ENCODER_RET, 0, 0);
}

static void emit_sdiv(InternalProgram *program) {
    internal_instruction(program, ENCODER_LABEL, program->linux32_sdiv_label, 0);
    internal_instruction(program, ENCODER_PUSH, ENCODER_LINK_REGISTER, 0);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 32);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RCX, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 4);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, program->divide_fault_label, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 0);
    internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_XOR, 0);
    internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 31);
    internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_SAR, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 8);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 0);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 31);
    internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_SAR, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 12);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 0);
    internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_XOR, 0);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 12);
    internal_instruction(program, ENCODER_SUB_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 4);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 31);
    internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_SAR, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 16);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 4);
    internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_XOR, 0);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 16);
    internal_instruction(program, ENCODER_SUB_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 0);
    internal_call(program, program->linux32_udiv_label);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RCX, 0);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 8);
    internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_XOR, 0);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 8);
    internal_instruction(program, ENCODER_SUB_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 4);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 12);
    internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_XOR, 0);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 12);
    internal_instruction(program, ENCODER_SUB_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 4);
    internal_instruction(program, ENCODER_ADD_RSP, 0, 32);
    internal_instruction(program, ENCODER_POP, ENCODER_LINK_REGISTER, 0);
    internal_instruction(program, ENCODER_RET, 0, 0);
}

void internal_linux32_divmod(InternalProgram *program) {
    if (program->linux32_udiv_label) {
        emit_udiv(program);
    }
    if (program->linux32_sdiv_label) {
        emit_sdiv(program);
    }
    if (program->divide_fault_label) {
        internal_instruction(program, ENCODER_LABEL, program->divide_fault_label, 0);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 136);
        internal_instruction(program, ENCODER_LINUX_EXIT, 0, 0);
    }
}
#endif
