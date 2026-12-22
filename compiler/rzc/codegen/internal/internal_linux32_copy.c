#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
void internal_linux32_clear(InternalProgram *program, int offset, int size) {
    if (size <= 0) {
        return;
    }
    if ((offset & 3) == 0 && (size & 3) == 0 && size <= 64) {
        internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
        for (int at = 0; at < size; at += 4) {
            internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, (uint32_t)(offset + at));
        }
        return;
    }
    int step = (offset & 3) == 0 && (size & 3) == 0 ? 4 : 1;
    int count = size / step;
    int loop = internal_label(program);
    internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, (uint32_t)offset);
    internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, (uint32_t)count);
    internal_instruction(program, ENCODER_LABEL, loop, 0);
    internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 8);
    internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RCX, 0);
    internal_instruction(program, ENCODER_LINUX_STORE, 0, (uint32_t)step);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, (uint32_t)step);
    internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 8);
    internal_instruction(program, ENCODER_POP, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 1);
    internal_instruction(program, ENCODER_SUB_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, loop, ENCODER_NOT_EQUAL);
    internal_instruction(program, ENCODER_ADD_RSP, 0, 8);
}

void internal_linux32_copy(InternalProgram *program, int size, bool word_aligned) {
    if (size <= 0) {
        return;
    }
    int step = word_aligned && (size & 3) == 0 ? 4 : 1;
    int count = size / step;
    int loop = internal_label(program);
    internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RCX, 4);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, (uint32_t)count);
    internal_instruction(program, ENCODER_LABEL, loop, 0);
    internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 12);
    internal_instruction(program, ENCODER_LINUX_LOAD, 0, (uint32_t)step);
    internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 8);
    internal_instruction(program, ENCODER_LINUX_STORE, 0, (uint32_t)step);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, (uint32_t)step);
    internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 8);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 12);
    internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 12);
    internal_instruction(program, ENCODER_POP, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 1);
    internal_instruction(program, ENCODER_SUB_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, loop, ENCODER_NOT_EQUAL);
    internal_instruction(program, ENCODER_ADD_RSP, 0, 8);
}
#endif
