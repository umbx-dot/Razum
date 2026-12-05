#include "checking/inferred_local.h"

bool inferred_local_adjustment(const Expression *value, const char *name) {
    if (value->kind != EXPRESSION_BINARY || !inferred_local_is_name(value->binary.left, name)) {
        return false;
    }
    Operator operation = value->binary.operator;
    int64_t step;
    return (operation == OP_ADD || operation == OP_SUBTRACT) &&
           inferred_local_integer(value->binary.right, &step);
}
