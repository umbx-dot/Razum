#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
void internal_arm64_clear(InternalProgram *program, int offset, int size) {
    if (size >= 32) {
        int blocks = size / 16;
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, (uint32_t)offset);
        internal_arm64_immediate(program, ENCODER_RDX, (uint64_t)blocks);
        internal_instruction(program, ENCODER_ARM64_CLEAR_BLOCKS, 0, 0);
        offset += blocks * 16;
        size %= 16;
    }
    if (size == 0) {
        return;
    }
    internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RDX, 0);
    for (unsigned width = 8; width != 0; width /= 2) {
        while (size >= (int)width) {
            internal_arm64_stack(program, false, ENCODER_RDX, offset, width, false);
            size -= (int)width;
            offset += (int)width;
        }
    }
}
#endif
