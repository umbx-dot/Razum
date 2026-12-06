#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
bool internal_constant(const Expression *value) {
    if (value->kind == EXPRESSION_INT) {
        return true;
    }
    if (value->kind == EXPRESSION_UNARY) {
        return internal_constant(value->unary.operand);
    }
    if (value->kind == EXPRESSION_BINARY) {
        Operator op = value->binary.operator;
        return op != OP_DIVIDE && op != OP_REMAINDER &&
               internal_constant(value->binary.left) && internal_constant(value->binary.right);
    }
    return false;
}
#endif
