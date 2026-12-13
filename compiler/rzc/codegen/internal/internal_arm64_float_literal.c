#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
#include "codegen/codegen.h"

void internal_arm64_float_literal(InternalProgram *program, int reg, double value) {
    internal_arm64_immediate(program, ENCODER_ARM64_SCRATCH, double_bits(value));
    internal_arm64_float_unary(program, ARM64_FLOAT_FROM_BITS, reg, ENCODER_ARM64_SCRATCH);
}
#endif
