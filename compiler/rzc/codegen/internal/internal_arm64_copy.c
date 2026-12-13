#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
void internal_arm64_copy(InternalProgram *program, int size) {
    if (size >= 32) {
        internal_arm64_immediate(program, ENCODER_RDX, (uint64_t)(size / 16));
        internal_instruction(program, ENCODER_ARM64_COPY_BLOCKS, 0, 0);
        size %= 16;
    }
    int offset = 0;
    for (unsigned width = 8; width != 0; width /= 2) {
        while (size - offset >= (int)width) {
            uint32_t format = ((uint32_t)offset << 5) | width;
            internal_instruction_extra(program, ENCODER_ARM64_LOAD_MEMORY, ENCODER_RDX, ENCODER_RCX, format);
            internal_instruction_extra(program, ENCODER_ARM64_STORE_MEMORY, ENCODER_RDX, ENCODER_RAX, format);
            offset += (int)width;
        }
    }
}
#endif
