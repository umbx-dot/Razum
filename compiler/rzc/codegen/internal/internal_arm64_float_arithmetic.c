#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
bool internal_arm64_float_arithmetic(InternalProgram *program, Operator op) {
    Arm64FloatBinary operation;
    switch (op) {
        case OP_ADD: operation = ARM64_FLOAT_ADD; break;
        case OP_SUBTRACT: operation = ARM64_FLOAT_SUBTRACT; break;
        case OP_MULTIPLY: operation = ARM64_FLOAT_MULTIPLY; break;
        case OP_DIVIDE: operation = ARM64_FLOAT_DIVIDE; break;
        default: return false;
    }
    internal_arm64_float_operation(program, operation, ENCODER_ARM64_FLOAT0, ENCODER_ARM64_FLOAT1);
    return true;
}
#endif
