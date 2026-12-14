#include "codegen/codegen.h"

void emit_array_bounds(FunctionContext *context, const Expression *access) {
    const Expression *array = access->index.base;
    int count = array->shape->count;
    if (index_range_covers(context->index_range, access)) {
        return;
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
