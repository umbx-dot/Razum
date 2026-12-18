#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
bool internal_riscv64_value(InternalProgram *program, const Expression *value, ValueType type) {
    if (is_floating(type)) {
        return internal_riscv64_float(program, value, type == TYPE_FLOAT);
    }
    if (is_floating(value->type)) {
        return internal_riscv64_float_integer(program, value, type);
    }
    if (!internal_riscv64_scalar(type) || !internal_riscv64_expression(program, value)) {
        return false;
    }
    if (type == TYPE_BOOL && value->type != TYPE_BOOL) {
        internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RCX, 0);
        return internal_arithmetic(program, OP_NOT_EQUAL, value->type);
    }
    if (!internal_riscv64_wide(type) && internal_riscv64_wide(value->type)) {
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RAX, ENCODER_RAX);
    } else if (internal_riscv64_wide(type) && value->type == TYPE_UINT) {
        internal_instruction(program, ENCODER_RISCV64_EXTEND_UNSIGNED, ENCODER_RAX, 0);
    }
    return true;
}
#endif
