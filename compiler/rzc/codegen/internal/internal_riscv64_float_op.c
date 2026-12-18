#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
void internal_riscv64_float_op(InternalProgram *program, Riscv64FloatOp op, int reg, int left, int right) {
    uint32_t registers = (uint32_t)reg | ((uint32_t)left << 8) | ((uint32_t)right << 16);
    internal_instruction(program, ENCODER_RISCV64_FP, op, registers);
}
#endif
