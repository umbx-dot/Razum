#include "checking/ownership.h"

#include "common/diagnostics.h"

void owner_raw_expression(Ownership *check, OwnerState state, Expression *value) {
    bool raw = value->kind == EXPRESSION_ADDRESS || value->kind == EXPRESSION_NEW ||
               value->kind == EXPRESSION_FUNCTION || value->type == TYPE_FUNCTION ||
               (value->kind == EXPRESSION_CAST && (value->type == TYPE_POINTER || value->cast.operand->type == TYPE_POINTER));
    if (check->report && !check->unsafe_region && raw) {
        compile_error(value->line, value->column, "raw pointer operations require an unsafe block");
    }
    if (value->kind == EXPRESSION_UNARY || value->kind == EXPRESSION_ADDRESS) {
        owner_expression(check, state, value->unary.operand, value->kind == EXPRESSION_ADDRESS);
    } else if (value->kind == EXPRESSION_CAST) {
        owner_expression(check, state, value->cast.operand, false);
    } else if (value->kind == EXPRESSION_NEW) {
        owner_expression(check, state, value->allocation.count, false);
    }
}
