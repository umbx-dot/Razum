#include "codegen/codegen.h"

#include <stdio.h>

static void call_into(FunctionContext *context, Expression *call, const Symbol *destination) {
    Operand slot = {.is_address = true};
    snprintf(slot.text, sizeof slot.text, "[rsp + %s]", destination->label);
    emit_call_with_record_slot(context, call, &slot);
}

void emit_record_binding(FunctionContext *context, const Symbol *target, Expression *call, bool replaces_owner) {
    if (target != NULL && !replaces_owner) {
        call_into(context, call, target);
        return;
    }
    char label[32];
    snprintf(label, sizeof label, ".@t%d", context->temps_in_use);
    const int slots = (shape_size(call->shape) + 7) / 8;
    Symbol temporary = {.kind = SYMBOL_LOCAL, .type = TYPE_STRUCT, .shape = call->shape, .label = label};
    for (int index = 0; index < slots; index++) {
        acquire_temp(context);
    }
    call_into(context, call, &temporary);
    if (target != NULL) {
        emit_release_owner(context, target);
        Expression from = {.kind = EXPRESSION_NAME, .type = TYPE_STRUCT, .shape = temporary.shape, .name.symbol = &temporary};
        Expression to = {.kind = EXPRESSION_NAME, .type = TYPE_STRUCT, .shape = target->shape, .name.symbol = (Symbol *)target};
        emit_copy(context, &to, &from);
    } else {
        emit_release_owner(context, &temporary);
    }
    for (int index = 0; index < slots; index++) {
        release_temp(context);
    }
}

void emit_record_return(FunctionContext *context, const Statement *statement) {
    Expression *value = statement->return_value;
    if (value->kind == EXPRESSION_CALL) {
        const Operand slot = {.text = "qword [rsp + .@return_slot]"};
        emit_call_with_record_slot(context, value, &slot);
    } else {
        emit_address(context, value);
        emit(context, "mov rcx, rax");
        emit(context, "mov rax, qword [rsp + .@return_slot]");
        emit_copy_bytes(context, shape_size(value->shape));
    }
    emit_owner_drops(context, statement->owner_drops);
}
