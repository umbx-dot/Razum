#include "codegen/codegen.h"

void emit_array_bounds(FunctionContext *context, const Expression *access) {
    const Expression *array = access->index.base;
    const Expression *index = access->index.index;
    int count = array->shape->count;
    if (index->kind == EXPRESSION_NAME) {
        for (const IndexRange *range = context->index_range; range != NULL; range = range->outer) {
            if (range->index == index->name.symbol &&
                ((range->array != NULL && array->kind == EXPRESSION_NAME && range->array == array->name.symbol) ||
                 (range->limit >= 0 && count >= range->limit))) {
                return;
            }
        }
    }
    if (count >= 0) {
        emit(context, "cmp rcx, %d", count);
    } else if (array->kind == EXPRESSION_FIELD) {
        emit(context, "cmp rcx, qword [rax + 8]");
    } else {
        emit(context, "cmp rcx, qword [rsp + %s]", array->name.symbol->length_label);
    }
    emit(context, "jae .@bounds_failure");
    context->has_bounds_trap = true;
}
