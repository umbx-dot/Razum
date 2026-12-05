#include "codegen/codegen.h"

#include <inttypes.h>

#include "checking/checking.h"

void emit_new(FunctionContext *context, Expression *expression) {
    int size = shape_size(expression->allocation.element);
    Expression *count = expression->allocation.count;
    if (count == NULL) {
        emit(context, "mov ecx, %d", size);
        emit(context, "call rz@allocate");
        return;
    }
    uint64_t max_count = ((uint64_t)INT64_MAX - 4095 - 16) / (uint64_t)(size == 0 ? 1 : size);
    const Expression *literal = try_fold_integer(count);
    if (literal != NULL && literal->kind == EXPRESSION_INT) {
        uint64_t elements = (uint64_t)literal->int_literal.value;
        if (elements > max_count) {
            emit(context, "xor eax, eax");
        } else {
            emit(context, "mov rcx, %" PRIu64, elements * (uint64_t)size);
            emit(context, "call rz@allocate");
        }
        return;
    }

    emit_int(context, count);
    const TypeInfo *type = type_info(count->type);
    const char *invalid = NULL;
    if (type->size == 8 || type->is_signed) {
        invalid = new_label(context, "alloc_invalid");
        if (type->size == 8) {
            emit(context, "mov rcx, %" PRIu64, max_count);
            emit(context, "cmp rax, rcx");
            emit(context, "ja %s", invalid);
        } else {
            emit(context, "test rax, rax");
            emit(context, "js %s", invalid);
        }
    }
    if (size != 1) {
        emit(context, "imul rax, rax, %d", size);
    }
    emit(context, "mov rcx, rax");
    emit(context, "call rz@allocate");
    if (invalid != NULL) {
        const char *end = new_label(context, "alloc_end");
        emit(context, "jmp %s", end);
        emit_label(context, invalid);
        emit(context, "xor eax, eax");
        emit_label(context, end);
    }
}
