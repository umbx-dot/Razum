#include "codegen/codegen.h"

#include "analysis/analysis.h"

static bool index_type(ValueType type) {
    return type == TYPE_BYTE || type == TYPE_SBYTE || type == TYPE_SHORT || type == TYPE_USHORT ||
           type == TYPE_INT || type == TYPE_UINT || type == TYPE_LONG;
}

static bool nonnegative_start(const Expression *start, const IndexRange *outer) {
    if (start->kind == EXPRESSION_INT) {
        return !start->int_literal.too_large && start->int_literal.value >= 0 && start->int_literal.value <= INT32_MAX;
    }
    const Symbol *symbol = NULL;
    int64_t offset = 0;
    if (start->kind == EXPRESSION_NAME) {
        symbol = start->name.symbol;
    } else if (start->kind == EXPRESSION_BINARY && start->binary.operator == OP_ADD &&
               index_type(start->binary.operation) && start->binary.left->kind == EXPRESSION_NAME &&
               start->binary.right->kind == EXPRESSION_INT && !start->binary.right->int_literal.too_large &&
               start->binary.right->int_literal.value >= 0 && start->binary.right->int_literal.value <= INT32_MAX) {
        symbol = start->binary.left->name.symbol;
        offset = start->binary.right->int_literal.value;
    } else {
        return false;
    }
    for (; outer != NULL; outer = outer->outer) {
        if (outer->index == symbol && outer->limit >= 0 && outer->limit <= INT32_MAX - offset) {
            return true;
        }
    }
    return false;
}

bool plan_index_range(IndexRange *range, const Statement *loop, const IndexRange *outer) {
    const Statement *init = loop->for_statement.initial;
    const Statement *step = loop->for_statement.step;
    const Expression *condition = loop->for_statement.condition;
    if (init == NULL || init->kind != STATEMENT_DECLARATION || init->declaration.initial == NULL ||
        step == NULL || step->kind != STATEMENT_INCREMENT || !step->increment.is_increment ||
        condition == NULL || condition->kind != EXPRESSION_BINARY || condition->binary.operator != OP_LESS ||
        !index_type(condition->binary.operation)) {
        return false;
    }
    const Symbol *index = init->declaration.symbol;
    const Expression *start = init->declaration.initial;
    const Expression *offset = condition->binary.left;
    const Expression *target = step->increment.target;
    if (!index_type(index->type) || index->address_taken || !nonnegative_start(start, outer) ||
        offset->kind != EXPRESSION_NAME || offset->name.symbol != index ||
        target->kind != EXPRESSION_NAME || target->name.symbol != index) {
        return false;
    }
    const Expression *bound = condition->binary.right;
    if (bound->kind == EXPRESSION_INT && !bound->int_literal.too_large &&
        bound->int_literal.value >= 0 && bound->int_literal.value <= INT32_MAX) {
        range->limit = (int)bound->int_literal.value;
    } else if (bound->kind == EXPRESSION_FIELD && bound->field.is_length &&
               bound->field.base->kind == EXPRESSION_NAME) {
        range->array = bound->field.base->name.symbol;
        if (managed_array(range->array->shape) && statement_writes_symbol(loop->for_statement.body, range->array)) {
            return false;
        }
        range->limit = range->array->shape->count;
    } else {
        return false;
    }
    if (statement_writes_symbol(loop->for_statement.body, index)) {
        return false;
    }
    range->index = index;
    return true;
}
