#include "codegen/codegen.h"

#include <inttypes.h>

#include "checking/checking.h"

static void emit_array_allocation(FunctionContext *context, Expression *value) {
    Expression *count = value->allocation.count;
    if (value->allocation.stack_symbol != NULL) {
        const Symbol *sym = value->allocation.stack_symbol;
        const Expression *lit = try_fold_integer(count);
        emit_zero_stack_buf(context, sym->stack_buf_label, sym->stack_buf_size);
        emit(context, "mov rdx, %" PRId64, lit->int_literal.value);
        return;
    }
    emit_int(context, count);
    emit(context, "cmp rax, 2147483647");
    emit(context, "ja .@bounds_failure");
    Operand length = acquire_temp(context);
    emit(context, "mov %s, rax", length.text);
    int size = shape_size(value->allocation.element);
    if (size != 1) {
        emit(context, "imul rax, rax, %d", size);
    }
    emit(context, "mov rcx, rax");
    emit(context, "call rz@allocate");
    emit(context, "test rax, rax");
    emit(context, "jz .@bounds_failure");
    emit(context, "mov rdx, %s", length.text);
    context->has_bounds_trap = true;
    release_temp(context);
}

static void emit_array_slice(FunctionContext *context, Expression *value) {
    Expression *array = LIST_AT(value->call.arguments, Expression, 0);
    emit_int(context, LIST_AT(value->call.arguments, Expression, 1));
    Operand start = acquire_temp(context);
    emit(context, "mov %s, rax", start.text);
    emit_int(context, LIST_AT(value->call.arguments, Expression, 2));
    if (array->kind == EXPRESSION_FIELD) {
        Operand length = acquire_temp(context);
        emit(context, "mov %s, rax", length.text);
        emit_array_value(context, array);
        emit(context, "mov r8, rdx");
        emit(context, "mov rdx, %s", length.text);
        release_temp(context);
        emit(context, "mov rcx, %s", start.text);
    } else {
        emit(context, "mov rdx, rax");
        emit(context, "mov rcx, %s", start.text);
        if (array->shape->count >= 0) {
            emit(context, "mov r8d, %d", array->shape->count);
        } else {
            emit(context, "mov r8, qword [rsp + %s]", array->name.symbol->length_label);
        }
    }
    release_temp(context);
    emit(context, "cmp rcx, r8");
    emit(context, "ja .@bounds_failure");
    emit(context, "sub r8, rcx");
    emit(context, "cmp rdx, r8");
    emit(context, "ja .@bounds_failure");
    context->has_bounds_trap = true;
    if (array->kind != EXPRESSION_FIELD) {
        emit_address(context, array);
    }
    int size = shape_size(array->shape->element);
    if (size != 1) {
        emit(context, "imul rcx, rcx, %d", size);
    }
    emit(context, "add rax, rcx");
}

void emit_array_value(FunctionContext *context, Expression *value) {
    switch (value->kind) {
        case EXPRESSION_NEW:
            emit_array_allocation(context, value);
            return;
        case EXPRESSION_LIST:
            emit_slice_literal(context, value);
            return;
        case EXPRESSION_CALL:
            if (value->call.is_slice) {
                emit_array_slice(context, value);
            } else if (value->call.is_append) {
                emit_append_call(context, value);
            } else {
                emit_call(context, value);
            }
            return;
        case EXPRESSION_FIELD:
            emit_address(context, value);
            if (managed_array(value->shape)) {
                emit(context, "mov rdx, qword [rax + 8]");
                emit(context, "mov rax, qword [rax]");
            } else {
                emit(context, "mov edx, %d", value->shape->count);
            }
            return;
        case EXPRESSION_CONDITIONAL: {
            const char *otherwise = new_label(context, "array_else");
            const char *end = new_label(context, "array_end");
            jump_if(context, value->conditional.condition, otherwise, false);
            emit_array_value(context, value->conditional.when_true);
            emit(context, "jmp %s", end);
            emit_label(context, otherwise);
            emit_array_value(context, value->conditional.when_false);
            emit_label(context, end);
            return;
        }
        default:
            emit_address(context, value);
            if (value->shape->count >= 0) {
                emit(context, "mov edx, %d", value->shape->count);
            } else {
                emit(context, "mov rdx, qword [rsp + %s]", value->name.symbol->length_label);
                if (value->name.moves_owner) {
                    emit(context, "mov %s, 0", memory_operand(value->name.symbol).text);
                }
            }
            return;
    }
}
