#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
void internal_riscv64_copy(InternalProgram *program, int size, bool aligned) {
    if (size <= 0) {
        return;
    }
    if (aligned && size >= 8) {
        int block = size & -8;
        if (block > 32) {
            int loop = internal_label(program);
            internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RDX, (uint32_t)block);
            internal_instruction(program, ENCODER_ADD_REG64, ENCODER_RDX, ENCODER_RCX);
            internal_instruction(program, ENCODER_LABEL, loop, 0);
            internal_riscv64_memory(program, true, ENCODER_RSI, ENCODER_RCX, TYPE_LONG);
            internal_riscv64_memory(program, false, ENCODER_RSI, ENCODER_RAX, TYPE_LONG);
            internal_instruction(program, ENCODER_RISCV64_ADD_IMM, ENCODER_RCX, 8);
            internal_instruction(program, ENCODER_RISCV64_ADD_IMM, ENCODER_RAX, 8);
            internal_instruction(program, ENCODER_CMP_REG64, ENCODER_RCX, ENCODER_RDX);
            internal_instruction(program, ENCODER_JUMP_IF, loop, ENCODER_NOT_EQUAL);
            size -= block;
        }
        while (size > 0) {
            ValueType type = size >= 8 ? TYPE_LONG : size >= 4 ? TYPE_INT : size >= 2 ? TYPE_USHORT : TYPE_BYTE;
            int step = type_info(type)->size;
            internal_riscv64_memory(program, true, ENCODER_RSI, ENCODER_RCX, type);
            internal_riscv64_memory(program, false, ENCODER_RSI, ENCODER_RAX, type);
            size -= step;
            if (size > 0) {
                internal_instruction(program, ENCODER_RISCV64_ADD_IMM, ENCODER_RCX, (uint32_t)step);
                internal_instruction(program, ENCODER_RISCV64_ADD_IMM, ENCODER_RAX, (uint32_t)step);
            }
        }
        return;
    }
    if (size > 8) {
        int loop = internal_label(program);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RDX, (uint32_t)size);
        internal_instruction(program, ENCODER_ADD_REG64, ENCODER_RDX, ENCODER_RCX);
        internal_instruction(program, ENCODER_LABEL, loop, 0);
        internal_riscv64_memory(program, true, ENCODER_RSI, ENCODER_RCX, TYPE_BYTE);
        internal_riscv64_memory(program, false, ENCODER_RSI, ENCODER_RAX, TYPE_BYTE);
        internal_instruction(program, ENCODER_RISCV64_ADD_IMM, ENCODER_RCX, 1);
        internal_instruction(program, ENCODER_RISCV64_ADD_IMM, ENCODER_RAX, 1);
        internal_instruction(program, ENCODER_CMP_REG64, ENCODER_RCX, ENCODER_RDX);
        internal_instruction(program, ENCODER_JUMP_IF, loop, ENCODER_NOT_EQUAL);
        return;
    }
    for (int step = 0; step < size; step++) {
        internal_riscv64_memory(program, true, ENCODER_RSI, ENCODER_RCX, TYPE_BYTE);
        internal_riscv64_memory(program, false, ENCODER_RSI, ENCODER_RAX, TYPE_BYTE);
        if (step + 1 < size) {
            internal_instruction(program, ENCODER_RISCV64_ADD_IMM, ENCODER_RCX, 1);
            internal_instruction(program, ENCODER_RISCV64_ADD_IMM, ENCODER_RAX, 1);
        }
    }
}
#endif
