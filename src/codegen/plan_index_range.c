#include "codegen/codegen.h"

#include "analysis/analysis.h"

bool plan_index_range(IndexRange *range, const Statement *loop) {
    const Statement *init = loop->for_statement.initial;
    const Statement *step = loop->for_statement.step;
    const Expression *condition = loop->for_statement.condition;
    if (init == NULL || init->kind != STATEMENT_DECLARATION || init->declaration.initial == NULL ||
        step == NULL || step->kind != STATEMENT_INCREMENT || !step->increment.is_increment ||
        condition == NULL || condition->kind != EXPRESSION_BINARY || condition->binary.operator != OP_LESS ||
        condition->binary.operation != TYPE_INT) {
        return false;
    }
    const Symbol *index = init->declaration.symbol;
    const Expression *start = init->declaration.initial;
    const Expression *offset = condition->binary.left;
    const Expression *target = step->increment.target;
    if (index->type != TYPE_INT || index->address_taken || start->kind != EXPRESSION_INT ||
        start->int_literal.value < 0 || start->int_literal.value > INT32_MAX ||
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
