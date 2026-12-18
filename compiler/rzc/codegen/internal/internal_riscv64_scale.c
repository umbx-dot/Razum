#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
void internal_riscv64_scale(InternalProgram *program, int reg, int width) {
    if (width > 1) {
        uint32_t shift = width == 8 ? 3 : width == 4 ? 2 : 1;
        internal_instruction(program, ENCODER_RISCV64_SCALE_INDEX, reg, shift);
    }
}
#endif
