#include "checking/inferred_local.h"

bool inferred_local_address(const Expression *value, const char *name) {
    if (value == NULL) {
        return false;
    }
    switch (value->kind) {
        case EXPRESSION_ADDRESS:
            return inferred_local_is_name(value->unary.operand, name) || inferred_local_address(value->unary.operand, name);
        case EXPRESSION_DEREF:
        case EXPRESSION_UNARY:
            return inferred_local_address(value->unary.operand, name);
        case EXPRESSION_FUNCTION:
            return value->is_func_literal;
        case EXPRESSION_BINARY:
            return inferred_local_address(value->binary.left, name) || inferred_local_address(value->binary.right, name);
        case EXPRESSION_CAST:
            return inferred_local_address(value->cast.operand, name);
        case EXPRESSION_INDEX:
            return inferred_local_address(value->index.base, name) || inferred_local_address(value->index.index, name);
        case EXPRESSION_FIELD:
            return inferred_local_address(value->field.base, name);
        case EXPRESSION_NEW:
            return inferred_local_address(value->allocation.count, name);
        case EXPRESSION_CONDITIONAL:
            return inferred_local_address(value->conditional.condition, name) ||
                   inferred_local_address(value->conditional.when_true, name) ||
                   inferred_local_address(value->conditional.when_false, name);
        case EXPRESSION_CALL:
        case EXPRESSION_LIST: {
            if (value->kind == EXPRESSION_CALL && inferred_local_address(value->call.callee, name)) {
                return true;
            }
            PointerList values = value->kind == EXPRESSION_CALL ? value->call.arguments : value->list;
            for (int index = 0; index < values.count; index++) {
                if (inferred_local_address(LIST_AT(values, Expression, index), name)) {
                    return true;
                }
            }
            return false;
        }
        default:
            return false;
    }
}
