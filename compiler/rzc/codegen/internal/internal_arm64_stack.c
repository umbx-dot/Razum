#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
void internal_arm64_stack(InternalProgram *program, bool load, int reg, int offset, unsigned size, bool sign) {
    uint32_t format = size | (sign ? 16U : 0U);
    if ((uint32_t)offset % size == 0 && (uint32_t)offset / size <= 4095) {
        internal_instruction_extra(program, load ? ENCODER_ARM64_LOAD_STACK : ENCODER_ARM64_STORE_STACK, reg,
                                   (uint32_t)offset, format);
    } else {
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_ARM64_SCRATCH, (uint32_t)offset);
        internal_instruction_extra(program, load ? ENCODER_ARM64_LOAD_MEMORY : ENCODER_ARM64_STORE_MEMORY,
                                   reg, ENCODER_ARM64_SCRATCH, format);
    }
}
#endif
