#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
void internal_arm64_parameter(InternalProgram *program, int location, int offset, unsigned size, bool length) {
    int reg = location;
    if (location < 0) {
        reg = ENCODER_ARM64_ADDRESS;
        internal_arm64_stack(program, true, reg, program->frame + 16 - location - 1, size, false);
    }
    if (length) {
        internal_arm64_immediate(program, ENCODER_ARM64_SCRATCH, INT32_MAX);
        internal_arm64_bounds(program, reg, ENCODER_ARM64_SCRATCH, ENCODER_ABOVE);
    }
    internal_arm64_stack(program, false, reg, offset, size, false);
}
#endif
