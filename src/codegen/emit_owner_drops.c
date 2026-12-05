#include "codegen/codegen.h"

void emit_release_owner(FunctionContext *context, const Symbol *symbol) {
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
    emit_value(context, statement->return_value, type);
    const char *move = is_floating(type) ? "movsd" : "mov";
    const char *result = is_floating(type) ? "xmm0" : "rax";
    Operand saved = acquire_temp(context);
    emit(context, "%s %s, %s", move, saved.text, result);
    emit_owner_drops(context, drops);
    emit(context, "%s %s, %s", move, result, saved.text);
    release_temp(context);
}
