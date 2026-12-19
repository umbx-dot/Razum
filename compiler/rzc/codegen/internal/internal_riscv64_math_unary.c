#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
#include <string.h>

bool internal_riscv64_math_unary(InternalProgram *program, const InternalFunction *entry) {
    static const char MATH_REAL[] = "<rzc>/libraries/math/real/";
    const Function *function = entry->function;
    if (!function->is_library || strncmp(function->source_path, MATH_REAL, sizeof MATH_REAL - 1) != 0) {
        return false;
    }
    const char *path = function->source_path + sizeof MATH_REAL - 1;
    if (strcmp(path, "sqrt.rz") == 0) {
        internal_instruction(program, ENCODER_LABEL, entry->label, 0);
        internal_riscv64_float_op(program, RISCV64_FP_SQRT, ENCODER_RISCV64_FLOAT0, ENCODER_RISCV64_FLOAT0, ENCODER_RISCV64_ZERO);
        internal_instruction(program, ENCODER_RET, 0, 0);
        return true;
    }
    Riscv64FloatOp operation;
    if (strcmp(path, "floor/native-arm64/floor.rz") == 0) {
        operation = RISCV64_FP_TO_FLOOR;
    } else if (strcmp(path, "ceil.rz") == 0) {
        operation = RISCV64_FP_TO_CEIL;
    } else if (strcmp(path, "trunc.rz") == 0) {
        operation = RISCV64_FP_TO_SIGNED;
    } else {
        return false;
    }
    int done = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, entry->label, 0);
    internal_riscv64_float_op(program, RISCV64_FP_DOUBLE_TO_BITS, ENCODER_RAX, ENCODER_RISCV64_FLOAT0, ENCODER_RISCV64_ZERO);
    internal_instruction_extra(program, ENCODER_MOV_LITERAL, ENCODER_RCX, UINT32_C(0xffffffff), UINT32_C(0x7fffffff));
    internal_instruction(program, ENCODER_RISCV64_INT_BINARY, RISCV64_INT_AND, 1);
    internal_instruction_extra(program, ENCODER_MOV_LITERAL, ENCODER_RCX, 0, UINT32_C(0x43300000));
    internal_instruction(program, ENCODER_CMP_REG64, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_JUMP_IF, done, ENCODER_ABOVE_EQUAL);
    internal_riscv64_float_op(program, operation, ENCODER_RAX, ENCODER_RISCV64_FLOAT0, ENCODER_RISCV64_ZERO);
    internal_riscv64_float_op(program, RISCV64_FP_FROM_SIGNED, ENCODER_RISCV64_FLOAT1, ENCODER_RAX, ENCODER_RISCV64_ZERO);
    internal_riscv64_float_op(program, RISCV64_FP_COPY_SIGN, ENCODER_RISCV64_FLOAT0, ENCODER_RISCV64_FLOAT1, ENCODER_RISCV64_FLOAT0);
    internal_instruction(program, ENCODER_LABEL, done, 0);
    internal_instruction(program, ENCODER_RET, 0, 0);
    return true;
}
#endif
