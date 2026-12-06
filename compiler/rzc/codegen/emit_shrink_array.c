#include "codegen/codegen.h"

void emit_shrink_array(FunctionContext *context, Expression *call) {
    emit_int(context, LIST_AT(call->call.arguments, Expression, 1));
    Operand length = acquire_temp(context);
    emit(context, "mov %s, rax", length.text);
    emit_array_value(context, LIST_AT(call->call.arguments, Expression, 0));
    emit(context, "mov rcx, %s", length.text);
    emit(context, "cmp rcx, rdx");
    emit(context, "ja .@bounds_failure");
    emit(context, "mov rdx, rcx");
    context->has_bounds_trap = true;
    release_temp(context);
}
