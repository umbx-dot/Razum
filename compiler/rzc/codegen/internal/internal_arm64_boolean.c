#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
bool internal_arm64_boolean(InternalProgram *program, const Expression *value) {
    if (value->kind == EXPRESSION_UNARY) {
        if (value->unary.operator != OP_NOT || !internal_expression(program, value->unary.operand)) {
            return false;
        }
        internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_ARM64_SET_CONDITION, ENCODER_RAX, ENCODER_EQUAL);
        return true;
    }
    Operator op = value->binary.operator;
    if (op == OP_AND || op == OP_OR) {
        if (!internal_expression(program, value->binary.left)) {
            return false;
        }
        int done = internal_label(program);
        internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_JUMP_IF, done, op == OP_AND ? ENCODER_EQUAL : ENCODER_NOT_EQUAL);
        if (!internal_expression(program, value->binary.right)) {
            return false;
        }
        internal_instruction(program, ENCODER_LABEL, done, 0);
        return true;
    }
    int condition = internal_condition(op);
    if (condition < 0 || !internal_arm64_scalar(value->binary.operation) ||
        !internal_pair(program, value->binary.left, value->binary.right)) {
        return false;
    }
    internal_instruction(program, ENCODER_CMP_REG32, ENCODER_RCX, ENCODER_RAX);
    internal_instruction(program, ENCODER_ARM64_SET_CONDITION, ENCODER_RAX, (uint32_t)condition);
    return true;
}
#endif
