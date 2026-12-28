#include "codegen/codegen.h"

void emit_release_owner(FunctionContext *context, const Symbol *symbol) {
    if (symbol->stack_buf_label != NULL) {
        return;
    }
    if (owned_record(symbol->shape)) {
        emit_record_owners(context, symbol, symbol->shape->structure, 0, false);
        return;
    }
    Operand operand = memory_operand(symbol);
    emit(context, "mov rcx, %s", operand.text);
    emit(context, "call rz@release");
}

void emit_owner_drops(FunctionContext *context, const OwnerDrop *drop) {
    for (const OwnerDrop *at = drop; at != NULL; at = at->next) {
        emit_release_owner(context, at->symbol);
    }
}

void emit_owner_return(FunctionContext *context, const Statement *statement) {
    const OwnerDrop *drops = statement->owner_drops;
    if (statement->return_value == NULL) {
        emit_owner_drops(context, drops);
        return;
    }
    ValueType type = context->function->return_type;
    if (type == TYPE_ARRAY) {
        emit_array_value(context, statement->return_value);
        if (drops != NULL) {
            Operand address = acquire_temp(context);
            Operand length = acquire_temp(context);
            emit(context, "mov %s, rax", address.text);
            emit(context, "mov %s, rdx", length.text);
            emit_owner_drops(context, drops);
            emit(context, "mov rax, %s", address.text);
            emit(context, "mov rdx, %s", length.text);
            release_temp(context);
            release_temp(context);
        }
        return;
    }
    emit_value(context, statement->return_value, type);
    const char *move = is_floating(type) ? "movsd" : "mov";
    const char *result = is_floating(type) ? "xmm0" : "rax";
    Operand saved = acquire_temp(context);
    emit(context, "%s %s, %s", move, saved.text, result);
    emit_owner_drops(context, drops);
    emit(context, "%s %s, %s", move, result, saved.text);
    release_temp(context);
}
