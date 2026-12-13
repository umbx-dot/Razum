#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
bool internal_arm64_float_binary(InternalProgram *program, const Expression *value) {
    const Expression *right = value->binary.right;
    bool simple = program->optimize &&
                  (right->kind == EXPRESSION_NAME || right->kind == EXPRESSION_DOUBLE || right->kind == EXPRESSION_INT);
    if ((!simple && program->spills == 32) || !internal_arm64_double(program, value->binary.left)) {
        return false;
    }
    if (simple) {
        internal_arm64_float_unary(program, ARM64_FLOAT_MOVE, ENCODER_ARM64_FLOAT2, ENCODER_ARM64_FLOAT0);
    } else {
        internal_instruction(program, ENCODER_PUSH, ENCODER_ARM64_FLOAT0, 0);
        program->spills++;
    }
    bool supported = internal_arm64_double(program, right);
    program->spills -= !simple;
    if (!supported) {
        return false;
    }
    internal_arm64_float_unary(program, ARM64_FLOAT_MOVE, ENCODER_ARM64_FLOAT1, ENCODER_ARM64_FLOAT0);
    if (simple) {
        internal_arm64_float_unary(program, ARM64_FLOAT_MOVE, ENCODER_ARM64_FLOAT0, ENCODER_ARM64_FLOAT2);
    } else {
        internal_instruction(program, ENCODER_POP, ENCODER_ARM64_FLOAT0, 0);
    }
    Operator op = value->binary.operator;
    int condition = internal_condition(op);
    if (condition < 0) {
        return internal_arm64_float_arithmetic(program, op);
    }
    if (op == OP_LESS) {
        condition = ENCODER_BELOW;
    } else if (op == OP_LESS_EQUAL) {
        condition = ENCODER_BELOW_EQUAL;
    }
    internal_arm64_float_operation(program, ARM64_FLOAT_COMPARE, ENCODER_ARM64_FLOAT0, ENCODER_ARM64_FLOAT1);
    internal_instruction(program, ENCODER_ARM64_SET_CONDITION, ENCODER_RAX, (uint32_t)condition);
    return true;
}
#endif
