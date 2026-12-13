#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
void internal_arm64_float_unary(InternalProgram *program, Arm64FloatUnary operation, int target, int source) {
    internal_instruction_extra(program, ENCODER_ARM64_FLOAT_UNARY, operation, (uint32_t)target, (uint32_t)source);
}
#endif
