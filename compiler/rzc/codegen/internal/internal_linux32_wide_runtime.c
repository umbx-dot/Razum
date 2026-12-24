#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
static void emit_add_sub64(InternalProgram *program, int label, bool sub) {
    int saved = internal_linux32_call_saved(program->cpu);
    int no_carry = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, label, 0);
    internal_instruction(program, ENCODER_PUSH, ENCODER_LINK_REGISTER, 0);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 16);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RCX, 4);
    if (!sub) {
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, (uint32_t)(16 + saved));
        internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 8);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, (uint32_t)(16 + saved + 4));
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 4);
        internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 12);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 8);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, (uint32_t)(16 + saved));
        internal_instruction_extra(program, ENCODER_CMP_REG32, ENCODER_RCX, ENCODER_RAX, 1);
        internal_instruction(program, ENCODER_JUMP_IF, no_carry, ENCODER_ABOVE_EQUAL);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 12);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 1);
        internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 12);
    } else {
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, (uint32_t)(16 + saved));
        internal_instruction(program, ENCODER_SUB_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RCX, 8);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, (uint32_t)(16 + saved + 4));
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 4);
        internal_instruction(program, ENCODER_SUB_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RCX, 12);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, (uint32_t)(16 + saved));
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 0);
        internal_instruction_extra(program, ENCODER_CMP_REG32, ENCODER_RCX, ENCODER_RAX, 1);
        internal_instruction(program, ENCODER_JUMP_IF, no_carry, ENCODER_ABOVE_EQUAL);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 12);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 1);
        internal_instruction(program, ENCODER_SUB_REG32, ENCODER_RAX, ENCODER_RCX);
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 12);
    }
    internal_instruction(program, ENCODER_LABEL, no_carry, 0);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 8);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 12);
    internal_instruction(program, ENCODER_ADD_RSP, 0, 16);
    internal_instruction(program, ENCODER_POP, ENCODER_LINK_REGISTER, 0);
    internal_instruction(program, ENCODER_RET, 0, 0);
}

static void emit_mul64(InternalProgram *program) {
    int saved = internal_linux32_call_saved(program->cpu);
    uint32_t alo = (uint32_t)(48 + saved);
    uint32_t ahi = (uint32_t)(48 + saved + 4);
    internal_instruction(program, ENCODER_LABEL, program->linux32_mul64_label, 0);
    internal_instruction(program, ENCODER_PUSH, ENCODER_LINK_REGISTER, 0);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 48);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RCX, 4);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, alo);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 65535);
    internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_AND, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 8);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, alo);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 16);
    internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_SHR, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 12);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 0);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 65535);
    internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_AND, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 16);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 0);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 16);
    internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_SHR, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 20);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 8);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 16);
    internal_instruction(program, ENCODER_MUL_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 24);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 8);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 20);
    internal_instruction(program, ENCODER_MUL_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 28);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 12);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 16);
    internal_instruction(program, ENCODER_MUL_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 32);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 12);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 20);
    internal_instruction(program, ENCODER_MUL_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 36);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 24);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 16);
    internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_SHR, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 40);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 28);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 65535);
    internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_AND, 0);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 40);
    internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 40);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 32);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 65535);
    internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_AND, 0);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 40);
    internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 40);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 40);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 16);
    internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_SHR, 0);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 36);
    internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 36);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 28);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 16);
    internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_SHR, 0);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 36);
    internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 36);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 32);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 16);
    internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_SHR, 0);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 36);
    internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 36);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, alo);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 4);
    internal_instruction(program, ENCODER_MUL_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 36);
    internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 36);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, ahi);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 0);
    internal_instruction(program, ENCODER_MUL_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 36);
    internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 36);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 24);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 65535);
    internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_AND, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 44);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 40);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 16);
    internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_SHL, 0);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 44);
    internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_OR, 0);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 36);
    internal_instruction(program, ENCODER_ADD_RSP, 0, 48);
    internal_instruction(program, ENCODER_POP, ENCODER_LINK_REGISTER, 0);
    internal_instruction(program, ENCODER_RET, 0, 0);
}

static void emit_shift64(InternalProgram *program, int label, int kind) {
    int saved = internal_linux32_call_saved(program->cpu);
    uint32_t alo = (uint32_t)(16 + saved);
    uint32_t ahi = (uint32_t)(16 + saved + 4);
    int zero = internal_label(program);
    int wide = internal_label(program);
    int done = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, label, 0);
    internal_instruction(program, ENCODER_PUSH, ENCODER_LINK_REGISTER, 0);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 16);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 63);
    internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_AND, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, zero, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 0);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 32);
    internal_instruction_extra(program, ENCODER_CMP_REG32, ENCODER_RCX, ENCODER_RAX, 1);
    internal_instruction(program, ENCODER_JUMP_IF, wide, ENCODER_ABOVE_EQUAL);
    if (kind == 0) {
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, ahi);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_SHL, 0);
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 4);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 32);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_SUB_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RAX, ENCODER_RCX);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, alo);
        internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_SHR, 0);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 4);
        internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_OR, 0);
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 8);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, alo);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_SHL, 0);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 8);
    } else {
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, alo);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_SHR, 0);
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 4);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 32);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_SUB_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RAX, ENCODER_RCX);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, ahi);
        internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_SHL, 0);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 4);
        internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_OR, 0);
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 8);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, ahi);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_LINUX_BINARY, kind == 2 ? LINUX32_SAR : LINUX32_SHR, 0);
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 8);
    }
    internal_instruction(program, ENCODER_JUMP, done, 0);
    internal_instruction(program, ENCODER_LABEL, wide, 0);
    if (kind == 0) {
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, alo);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_SHL, 0);
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
    } else {
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, ahi);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_LINUX_BINARY, kind == 2 ? LINUX32_SAR : LINUX32_SHR, 0);
        if (kind == 2) {
            internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 8);
            internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, ahi);
            internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 31);
            internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_SAR, 0);
            internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
            internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 8);
        } else {
            internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RCX, 0);
        }
    }
    internal_instruction(program, ENCODER_JUMP, done, 0);
    internal_instruction(program, ENCODER_LABEL, zero, 0);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, alo);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, ahi);
    internal_instruction(program, ENCODER_LABEL, done, 0);
    internal_instruction(program, ENCODER_ADD_RSP, 0, 16);
    internal_instruction(program, ENCODER_POP, ENCODER_LINK_REGISTER, 0);
    internal_instruction(program, ENCODER_RET, 0, 0);
}

void internal_linux32_wide_runtime(InternalProgram *program) {
    if (program->linux32_add64_label) {
        emit_add_sub64(program, program->linux32_add64_label, false);
    }
    if (program->linux32_sub64_label) {
        emit_add_sub64(program, program->linux32_sub64_label, true);
    }
    if (program->linux32_mul64_label) {
        emit_mul64(program);
    }
    if (program->linux32_shl64_label) {
        emit_shift64(program, program->linux32_shl64_label, 0);
    }
    if (program->linux32_shr64_label) {
        emit_shift64(program, program->linux32_shr64_label, 1);
    }
    if (program->linux32_sar64_label) {
        emit_shift64(program, program->linux32_sar64_label, 2);
    }
    internal_linux32_wide_divmod(program);
}
#endif
