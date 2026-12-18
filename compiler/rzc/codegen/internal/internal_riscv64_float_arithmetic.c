#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
bool internal_riscv64_float_arithmetic(InternalProgram *program, Operator op) {
    Riscv64FloatOp code;
    switch (op) {
        case OP_ADD: code = RISCV64_FP_ADD; break;
        case OP_SUBTRACT: code = RISCV64_FP_SUBTRACT; break;
        case OP_MULTIPLY: code = RISCV64_FP_MULTIPLY; break;
        case OP_DIVIDE: code = RISCV64_FP_DIVIDE; break;
        default: return false;
    }
    internal_riscv64_float_op(program, code, ENCODER_RISCV64_FLOAT0, ENCODER_RISCV64_FLOAT0, ENCODER_RISCV64_FLOAT1);
    return true;
}
#endif
