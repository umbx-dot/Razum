#include "checking/prune_unused_internal.h"

bool prune_unused_is_pure_expression(const Expression *expr) {
    if (expr == NULL) {
        return true;
    }
    switch (expr->kind) {
        case EXPRESSION_INT:
        case EXPRESSION_DOUBLE:
        case EXPRESSION_STRING:
        case EXPRESSION_NAME:
        case EXPRESSION_SIZEOF:
        case EXPRESSION_FUNCTION:
            return true;
        case EXPRESSION_UNARY:
        case EXPRESSION_ADDRESS:
            return prune_unused_is_pure_expression(expr->unary.operand);
        case EXPRESSION_CAST:
            return prune_unused_is_pure_expression(expr->cast.operand);
        case EXPRESSION_BINARY:
            return prune_unused_is_pure_expression(expr->binary.left) &&
                   prune_unused_is_pure_expression(expr->binary.right);
        case EXPRESSION_FIELD:
            return prune_unused_is_pure_expression(expr->field.base);
        case EXPRESSION_CONDITIONAL:
            return prune_unused_is_pure_expression(expr->conditional.condition) &&
                   prune_unused_is_pure_expression(expr->conditional.when_true) &&
                   prune_unused_is_pure_expression(expr->conditional.when_false);
        case EXPRESSION_LIST:
            for (int i = 0; i < expr->list.count; i++) {
                if (!prune_unused_is_pure_expression(LIST_AT(expr->list, Expression, i))) {
                    return false;
                }
            }
            return true;
        default:
            return false;
    }
}
