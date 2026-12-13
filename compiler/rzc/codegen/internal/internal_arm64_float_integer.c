#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
bool internal_arm64_float_integer(InternalProgram *program, const Expression *value, ValueType type) {
    if (!internal_arm64_double(program, value)) {
        return false;
    }
    internal_arm64_float_literal(program, ENCODER_ARM64_FLOAT1, 9223372036854775808.0);
    internal_arm64_float_operation(program, ARM64_FLOAT_COMPARE, ENCODER_ARM64_FLOAT0, ENCODER_ARM64_FLOAT1);
    int convert = internal_label(program);
    int done = internal_label(program);
    internal_instruction(program, ENCODER_JUMP_IF, convert, ENCODER_BELOW);
    if (type == TYPE_ULONG) {
        int unordered = internal_label(program);
        internal_instruction(program, ENCODER_JUMP_IF, unordered, ENCODER_LESS);
        internal_arm64_float_operation(program, ARM64_FLOAT_SUBTRACT, ENCODER_ARM64_FLOAT0, ENCODER_ARM64_FLOAT1);
        internal_arm64_float_operation(program, ARM64_FLOAT_COMPARE, ENCODER_ARM64_FLOAT0, ENCODER_ARM64_FLOAT1);
        int large = internal_label(program);
        internal_instruction(program, ENCODER_JUMP_IF, large, ENCODER_BELOW);
        internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_JUMP, done, 0);
        internal_instruction(program, ENCODER_LABEL, large, 0);
        internal_arm64_float_unary(program, ARM64_FLOAT_TO_SIGNED, ENCODER_RAX, ENCODER_ARM64_FLOAT0);
        internal_arm64_immediate(program, ENCODER_RCX, UINT64_C(1) << 63);
        internal_instruction(program, ENCODER_ADD_REG64, ENCODER_RAX, ENCODER_RCX);
        internal_instruction(program, ENCODER_JUMP, done, 0);
        internal_instruction(program, ENCODER_LABEL, unordered, 0);
    }
    internal_arm64_immediate(program, ENCODER_RAX, UINT64_C(1) << 63);
    internal_instruction(program, ENCODER_JUMP, done, 0);
    internal_instruction(program, ENCODER_LABEL, convert, 0);
    internal_arm64_float_unary(program, ARM64_FLOAT_TO_SIGNED, ENCODER_RAX, ENCODER_ARM64_FLOAT0);
    internal_instruction(program, ENCODER_LABEL, done, 0);
    if (type == TYPE_BOOL) {
        internal_instruction(program, ENCODER_ARM64_EXTEND, ENCODER_RAX, 1);
    } else {
        internal_arm64_narrow(program, type);
    }
    return true;
}
#endif
