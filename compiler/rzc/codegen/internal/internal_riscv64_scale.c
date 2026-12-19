#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
void internal_riscv64_scale(InternalProgram *program, int reg, int width) {
    if (width == 2 || width == 4 || width == 8) {
        uint32_t shift = width == 8 ? 3 : width == 4 ? 2 : 1;
        internal_instruction(program, ENCODER_RISCV64_SCALE_INDEX, reg, shift);
    } else if (width != 1) {
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RISCV64_ADDRESS, (uint32_t)width);
        internal_instruction(program, ENCODER_MUL_REG64, reg, ENCODER_RISCV64_ADDRESS);
    }
}
#endif
