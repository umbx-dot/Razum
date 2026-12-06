#include "codegen/codegen.h"

void emit_array_binding(FunctionContext *context, const Symbol *symbol, Expression *value, bool replaces_owner) {
    emit_array_value(context, value);
    Operand destination = memory_operand(symbol);
    if (replaces_owner) {
        Operand address = acquire_temp(context);
        Operand length = acquire_temp(context);
        emit(context, "mov %s, rax", address.text);
        emit(context, "mov %s, rdx", length.text);
        emit_release_owner(context, symbol);
        emit(context, "mov rax, %s", address.text);
        emit(context, "mov rdx, %s", length.text);
        release_temp(context);
        release_temp(context);
    }
    emit(context, "mov %s, rax", destination.text);
    emit(context, "mov qword [rsp + %s], rdx", symbol->length_label);
}
