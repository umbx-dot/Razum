#include "codegen/codegen.h"

static void emit_store_elem(FunctionContext *context, ValueType elem_type, Expression *item, const char *base_reg, int64_t byte_off) {
    if (is_floating(elem_type)) {
        emit_value(context, item, elem_type);
        emit(context, "mov r8, %s", base_reg);
        if (byte_off != 0) {
            emit(context, "add r8, %lld", (long long)byte_off);
        }
        emit_store_to(context, elem_type, "r8", false);
        return;
    }
    if (item->kind == EXPRESSION_STRING) {
        Operand addr = string_address(context, item->string.bytes, item->string.length);
        emit(context, "lea rax, %s", addr.text);
    } else {
        emit_int(context, item);
    }
    emit(context, "mov r8, %s", base_reg);
    if (byte_off != 0) {
        emit(context, "add r8, %lld", (long long)byte_off);
    }
    emit_store_to(context, elem_type, "r8", false);
}

void emit_slice_literal_at(FunctionContext *context, Expression *value, const char *stack_label) {
    int count = value->list.count;
    const Shape *elem = value->shape->element;
    int elem_size = shape_size(elem);
    int64_t bytes = (int64_t)count * (int64_t)elem_size;
    if (stack_label != NULL) {
        emit(context, "lea rax, [rsp + %s]", stack_label);
    } else {
        emit(context, "mov rcx, %lld", (long long)(bytes > 0 ? bytes : 1));
        emit(context, "call rz@allocate");
        emit(context, "test rax, rax");
        emit(context, "jz .@bounds_failure");
        context->has_bounds_trap = true;
    }
    Operand ptr = acquire_temp(context);
    emit(context, "mov %s, rax", ptr.text);
    for (int i = 0; i < count; i++) {
        Expression *item = LIST_AT(value->list, Expression, i);
        emit_store_elem(context, elem->kind, item, ptr.text, (int64_t)i * (int64_t)elem_size);
    }
    emit(context, "mov rax, %s", ptr.text);
    emit(context, "mov edx, %d", count);
    release_temp(context);
}

void emit_slice_literal(FunctionContext *context, Expression *value) {
    emit_slice_literal_at(context, value, NULL);
}

void emit_append_call(FunctionContext *context, Expression *value) {
    Expression *base = LIST_AT(value->call.arguments, Expression, 0);
    const Shape *elem = value->shape->element;
    int elem_size = shape_size(elem);
    int added = value->call.arguments.count - 1;

    emit_array_value(context, base);
    Operand old_ptr = acquire_temp(context);
    Operand old_len = acquire_temp(context);
    emit(context, "mov %s, rax", old_ptr.text);
    emit(context, "mov %s, rdx", old_len.text);

    emit(context, "mov rax, %s", old_len.text);
    emit(context, "add rax, %d", added);
    emit(context, "cmp rax, 2147483647");
    emit(context, "ja .@bounds_failure");
    Operand new_len = acquire_temp(context);
    emit(context, "mov %s, rax", new_len.text);
    if (elem_size != 1) {
        emit(context, "imul rax, rax, %d", elem_size);
    }
    emit(context, "mov rcx, rax");
    emit(context, "call rz@allocate");
    emit(context, "test rax, rax");
    emit(context, "jz .@bounds_failure");
    context->has_bounds_trap = true;
    Operand new_ptr = acquire_temp(context);
    emit(context, "mov %s, rax", new_ptr.text);

    const char *skip_copy = new_label(context, "appcopy");
    emit(context, "mov rcx, %s", old_len.text);
    emit(context, "test rcx, rcx");
    emit(context, "jz %s", skip_copy);
    bool qword_copy = (elem_size % 8) == 0;
    int copy_scale = qword_copy ? elem_size / 8 : elem_size;
    if (copy_scale != 1) {
        emit(context, "imul rcx, rcx, %d", copy_scale);
    }
    emit(context, "mov r8, %s", new_ptr.text);
    emit(context, "mov r9, %s", old_ptr.text);
    emit(context, "push rsi");
    emit(context, "push rdi");
    emit(context, "mov rdi, r8");
    emit(context, "mov rsi, r9");
    emit(context, "cld");
    emit(context, qword_copy ? "rep movsq" : "rep movsb");
    emit(context, "pop rdi");
    emit(context, "pop rsi");
    emit_label(context, skip_copy);

    Operand tail_ptr = acquire_temp(context);
    emit(context, "mov rax, %s", old_len.text);
    if (elem_size != 1) {
        emit(context, "imul rax, rax, %d", elem_size);
    }
    emit(context, "add rax, %s", new_ptr.text);
    emit(context, "mov %s, rax", tail_ptr.text);
    for (int j = 0; j < added; j++) {
        Expression *item = LIST_AT(value->call.arguments, Expression, j + 1);
        emit_store_elem(context, elem->kind, item, tail_ptr.text, (int64_t)j * (int64_t)elem_size);
    }
    emit(context, "mov rax, %s", new_ptr.text);
    emit(context, "mov rdx, %s", new_len.text);
    release_temp(context);
    release_temp(context);
    release_temp(context);
    release_temp(context);
    release_temp(context);
}
