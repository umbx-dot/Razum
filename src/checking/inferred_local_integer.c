#include "checking/inferred_local.h"

bool inferred_local_integer(const Expression *expression, int64_t *value) {
    if (expression->kind == EXPRESSION_INT && !expression->int_literal.too_large &&
        (expression->int_literal.literal_type == TYPE_UNKNOWN || expression->int_literal.from_constant)) {
        *value = expression->int_literal.value;
        return true;
    }
    if (expression->kind == EXPRESSION_UNARY && expression->unary.operator == OP_NEGATE) {
        int64_t positive;
        if (inferred_local_integer(expression->unary.operand, &positive) && positive != INT64_MIN) {
            *value = -positive;
            return true;
        }
    }
    return false;
}
