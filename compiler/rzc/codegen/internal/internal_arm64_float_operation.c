#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
void internal_arm64_float_operation(InternalProgram *program, Arm64FloatBinary operation, int left, int right) {
    internal_instruction_extra(program, ENCODER_ARM64_FLOAT_BINARY, operation, (uint32_t)left, (uint32_t)right);
}
#endif
