#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
bool internal_riscv64_float_integer(InternalProgram *program, const Expression *value, ValueType type) {
    if (!internal_riscv64_scalar(type) || !internal_riscv64_float(program, value, false)) {
        return false;
    }
    int signed_value = internal_label(program);
    int overflow = internal_label(program);
    int done = internal_label(program);
    int fp = ENCODER_RISCV64_FLOAT0;
    int limit = ENCODER_RISCV64_FLOAT1;
    internal_riscv64_float_literal(program, limit, 9223372036854775808.0, false);
    internal_riscv64_float_op(program, RISCV64_FP_LESS, ENCODER_RAX, fp, limit);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, signed_value, ENCODER_NOT_EQUAL);
    if (type == TYPE_ULONG) {
        int too_large = internal_label(program);
        internal_riscv64_float_op(program, RISCV64_FP_EQUAL, ENCODER_RAX, fp, fp);
        internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_JUMP_IF, overflow, ENCODER_EQUAL);
        internal_riscv64_float_literal(program, limit, 18446744073709551616.0, false);
        internal_riscv64_float_op(program, RISCV64_FP_LESS, ENCODER_RAX, fp, limit);
        internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_JUMP_IF, too_large, ENCODER_EQUAL);
        internal_riscv64_float_op(program, RISCV64_FP_TO_UNSIGNED, ENCODER_RAX, fp, ENCODER_RISCV64_ZERO);
        internal_instruction(program, ENCODER_JUMP, done, 0);
        internal_instruction(program, ENCODER_LABEL, too_large, 0);
        internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_JUMP, done, 0);
    }
    internal_instruction(program, ENCODER_LABEL, overflow, 0);
    internal_instruction_extra(program, ENCODER_MOV_LITERAL, ENCODER_RAX, 0, UINT32_C(0x80000000));
    internal_instruction(program, ENCODER_JUMP, done, 0);
    internal_instruction(program, ENCODER_LABEL, signed_value, 0);
    internal_riscv64_float_op(program, RISCV64_FP_TO_SIGNED, ENCODER_RAX, fp, ENCODER_RISCV64_ZERO);
    internal_instruction(program, ENCODER_LABEL, done, 0);
    if (type == TYPE_BOOL) {
        internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RCX, 0);
        return internal_arithmetic(program, OP_NOT_EQUAL, TYPE_LONG);
    }
    if (!internal_riscv64_wide(type)) {
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RAX, ENCODER_RAX);
    }
    return true;
}
#endif
