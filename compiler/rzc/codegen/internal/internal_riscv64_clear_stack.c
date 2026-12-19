#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
void internal_riscv64_clear_stack(InternalProgram *program, int offset, int size) {
    while (size > 0 && (offset & 7) != 0) {
        internal_riscv64_stack_value(program, false, ENCODER_RISCV64_ZERO, offset++, TYPE_BYTE);
        size--;
    }
    int block = size & -8;
    if (block > 32) {
        int loop = internal_label(program);
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RCX, (uint32_t)offset);
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RDX, (uint32_t)(offset + block));
        internal_instruction(program, ENCODER_LABEL, loop, 0);
        internal_riscv64_memory(program, false, ENCODER_RISCV64_ZERO, ENCODER_RCX, TYPE_LONG);
        internal_instruction(program, ENCODER_RISCV64_ADD_IMM, ENCODER_RCX, 8);
        internal_instruction(program, ENCODER_CMP_REG64, ENCODER_RCX, ENCODER_RDX);
        internal_instruction(program, ENCODER_JUMP_IF, loop, ENCODER_NOT_EQUAL);
        offset += block;
        size -= block;
    }
    while (size > 0) {
        ValueType type = size >= 8 ? TYPE_LONG : size >= 4 ? TYPE_INT : size >= 2 ? TYPE_USHORT : TYPE_BYTE;
        internal_riscv64_stack_value(program, false, ENCODER_RISCV64_ZERO, offset, type);
        offset += type_info(type)->size;
        size -= type_info(type)->size;
    }
}
#endif
