#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
bool internal_branch_false(InternalProgram *program, const Expression *value, int label) {
    int condition;
    if (value->kind == EXPRESSION_BINARY && value->binary.operation == TYPE_INT) {
        switch (value->binary.operator) {
            case OP_EQUAL: condition = ENCODER_NOT_EQUAL; break;
            case OP_NOT_EQUAL: condition = ENCODER_EQUAL; break;
            case OP_LESS: condition = ENCODER_GREATER_EQUAL; break;
            case OP_LESS_EQUAL: condition = ENCODER_GREATER; break;
            case OP_GREATER: condition = ENCODER_LESS_EQUAL; break;
            case OP_GREATER_EQUAL: condition = ENCODER_LESS; break;
            default: condition = -1; break;
        }
        if (condition >= 0) {
            if (!internal_pair(program, value->binary.left, value->binary.right)) {
                return false;
            }
            internal_instruction(program, ENCODER_CMP_REG32, ENCODER_RCX, ENCODER_RAX);
            internal_instruction(program, ENCODER_JUMP_IF, label, (uint32_t)condition);
            return true;
        }
    }
    if ((value->type != TYPE_INT && value->type != TYPE_BOOL) || !internal_expression(program, value)) {
        return false;
    }
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, label, ENCODER_EQUAL);
    return true;
}
#endif
