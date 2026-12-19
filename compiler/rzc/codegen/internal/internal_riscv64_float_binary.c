#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
bool internal_riscv64_float_binary(InternalProgram *program, const Expression *value) {
    const Expression *right = value->binary.right;
    bool simple = program->optimize && (right->kind == EXPRESSION_NAME || right->kind == EXPRESSION_DOUBLE || right->kind == EXPRESSION_INT);
    if ((!simple && program->spills == 32) || !internal_riscv64_float(program, value->binary.left, false)) {
        return false;
    }
    int saved = simple ? ENCODER_RISCV64_FLOAT2 : ENCODER_RISCV64_FLOAT0;
    if (simple) {
        internal_riscv64_float_op(program, RISCV64_FP_MOVE, saved, ENCODER_RISCV64_FLOAT0, ENCODER_RISCV64_ZERO);
    } else {
        internal_instruction(program, ENCODER_PUSH, saved, 0);
        program->spills++;
    }
    bool supported = internal_riscv64_float(program, right, false);
    program->spills -= !simple;
    if (!supported) {
        return false;
    }
    internal_riscv64_float_op(program, RISCV64_FP_MOVE, ENCODER_RISCV64_FLOAT1, ENCODER_RISCV64_FLOAT0, ENCODER_RISCV64_ZERO);
    if (simple) {
        internal_riscv64_float_op(program, RISCV64_FP_MOVE, ENCODER_RISCV64_FLOAT0, saved, ENCODER_RISCV64_ZERO);
    } else {
        internal_instruction(program, ENCODER_POP, saved, 0);
    }
    Operator op = value->binary.operator;
    Riscv64FloatOp comparison;
    switch (op) {
        case OP_EQUAL: case OP_NOT_EQUAL: comparison = RISCV64_FP_EQUAL; break;
        case OP_LESS: case OP_GREATER: comparison = RISCV64_FP_LESS; break;
        case OP_LESS_EQUAL: case OP_GREATER_EQUAL: comparison = RISCV64_FP_LESS_EQUAL; break;
        default: return internal_riscv64_float_arithmetic(program, op);
    }
    bool swap = op == OP_GREATER || op == OP_GREATER_EQUAL;
    int left = swap ? ENCODER_RISCV64_FLOAT1 : ENCODER_RISCV64_FLOAT0;
    int right_reg = swap ? ENCODER_RISCV64_FLOAT0 : ENCODER_RISCV64_FLOAT1;
    if (comparison == RISCV64_FP_LESS || comparison == RISCV64_FP_LESS_EQUAL) {
        int unordered = internal_label(program);
        int done = internal_label(program);
        internal_riscv64_float_op(program, RISCV64_FP_EQUAL, ENCODER_RAX, left, left);
        internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, ENCODER_RAX);
        internal_instruction(program, ENCODER_JUMP_IF, unordered, ENCODER_EQUAL);
        internal_riscv64_float_op(program, RISCV64_FP_EQUAL, ENCODER_RAX, right_reg, right_reg);
        internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, ENCODER_RAX);
        internal_instruction(program, ENCODER_JUMP_IF, unordered, ENCODER_EQUAL);
        internal_riscv64_float_op(program, comparison, ENCODER_RAX, left, right_reg);
        internal_instruction(program, ENCODER_JUMP, done, 0);
        internal_instruction(program, ENCODER_LABEL, unordered, 0);
        internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_LABEL, done, 0);
        return true;
    }
    internal_riscv64_float_op(program, comparison, ENCODER_RAX, left, right_reg);
    if (op == OP_NOT_EQUAL) {
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 1);
        return internal_arithmetic(program, OP_BIT_XOR, TYPE_INT);
    }
    return true;
}
#endif
