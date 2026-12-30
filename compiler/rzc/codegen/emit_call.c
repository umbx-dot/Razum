#include "codegen/codegen.h"

#include <stdio.h>
#include <string.h>

#include "common/arena.h"

static const char *const INT_REGISTERS[] = {"rcx", "rdx", "r8", "r9"};
static const char *const SYSV_INT_REGISTERS[] = {"rdi", "rsi", "rdx", "rcx", "r8", "r9"};
static bool sysv_extern_abi = false;

void emit_call_set_sysv_abi(bool enabled);

void emit_call_set_sysv_abi(bool enabled) {
    sysv_extern_abi = enabled;
}

typedef struct {
    Operand operand;
    bool is_floating;
    bool is_float32;
} Argument;

static bool emit_single_scalar_call(FunctionContext *context, Expression *call) {
    Function *target = call->call.target;
    if (!context->program->optimize || target == NULL || target->extern_dll != NULL || call->call.arguments.count != 1) {
        return false;
    }
    const Parameter *parameter = LIST_AT(target->parameters, Parameter, 0);
    if (is_aggregate(parameter->type)) {
        return false;
    }
    Expression *argument = LIST_AT(call->call.arguments, Expression, 0);
    if (target->is_library && target->source_path != NULL) {
        if (strcmp(target->source_path, "<rzc>/libraries/math/real/sqrt.rz") == 0) {
            emit_value(context, argument, TYPE_DOUBLE);
            emit(context, "sqrtsd xmm0, xmm0");
            return true;
        }
        if (strcmp(target->source_path, "<rzc>/libraries/threads/atomic/atomic_load.rz") == 0) {
            Operand operand;
            if (int_operand(argument, &operand)) {
                emit(context, "mov rcx, %s", operand.text);
            } else if (!emit_wide_tree(context, argument, "rcx")) {
                emit_int(context, argument);
                emit(context, "mov rcx, rax");
            }
            emit(context, "mov rax, qword [rcx]");
            return true;
        }
    }
    Operand operand;
    if (is_floating(parameter->type)) {
        emit_value(context, argument, parameter->type);
    } else if (argument->kind == EXPRESSION_STRING) {
        operand = string_address(context, argument->string.bytes, argument->string.length);
        emit(context, "lea rcx, %s", operand.text);
    } else if (int_operand(argument, &operand)) {
        emit(context, "mov rcx, %s", operand.text);
    } else if (!emit_wide_tree(context, argument, "rcx")) {
        emit_int(context, argument);
        emit(context, "mov rcx, rax");
    }
    emit(context, "call %s%s", function_label_prefix(context->program), target->name);
    return true;
}

static Operand into_temp(FunctionContext *context, const char *instruction, const char *source, int *temps) {
    Operand operand = acquire_temp(context);
    (*temps)++;
    emit(context, "%s %s, %s", instruction, operand.text, source);
    return operand;
}

static Operand address_operand(FunctionContext *context, Expression *argument, int *temps) {
    Operand operand = {0};
    char place[OPERAND_SIZE - 2];
    if (place_text(argument, place, sizeof place)) {
        operand.is_address = true;
        snprintf(operand.text, sizeof operand.text, "[%s]", place);
        return operand;
    }
    emit_address(context, argument);
    return into_temp(context, "mov", "rax", temps);
}

static Operand length_operand(const Expression *argument) {
    Operand operand = {0};
    if (argument->shape->count >= 0) {
        snprintf(operand.text, sizeof operand.text, "%d", argument->shape->count);
    } else {
        snprintf(operand.text, sizeof operand.text, "qword [rsp + %s]", argument->name.symbol->length_label);
    }
    return operand;
}

static Operand scalar_operand(FunctionContext *context, Expression *argument, ValueType parameter_type, int *temps) {
    Operand operand = {0};
    if (argument->kind == EXPRESSION_STRING) {
        return string_address(context, argument->string.bytes, argument->string.length);
    }
    if (managed_array(argument->shape)) {
        emit_array_value(context, argument);
        return into_temp(context, "mov", "rax", temps);
    }
    if (is_aggregate(argument->type)) {
        return address_operand(context, argument, temps);
    }
    if (is_floating(parameter_type)) {
        if (argument->type == parameter_type && argument->kind == EXPRESSION_NAME) {
            return memory_operand(argument->name.symbol);
        }
        if (argument->type == TYPE_DOUBLE && parameter_type == TYPE_DOUBLE && double_operand(context->program, argument, &operand)) {
            return operand;
        }
        emit_value(context, argument, parameter_type);
        return into_temp(context, "movsd", "xmm0", temps);
    }
    if (int_operand(argument, &operand)) {
        return operand;
    }
    emit_int(context, argument);
    return into_temp(context, "mov", "rax", temps);
}

static void store_stack_argument(FunctionContext *context, int position, const Operand *operand) {
    int offset = 32 + 8 * (position - 4);
    if (is_immediate(operand)) {
        emit(context, "mov qword [rsp + %d], %s", offset, operand->text);
        return;
    }
    if (strncmp(operand->text, "xmm", 3) == 0) {
        emit(context, "movsd qword [rsp + %d], %s", offset, operand->text);
        return;
    }
    emit(context, "%s rax, %s", operand->is_address ? "lea" : "mov", operand->text);
    emit(context, "mov qword [rsp + %d], rax", offset);
}

static void load_register_argument(FunctionContext *context, int position, const Argument *argument) {
    if (argument->is_floating) {
        emit(context, "movsd xmm%d, %s", position, argument->operand.text);
    } else {
        emit(context, "%s %s, %s", argument->operand.is_address ? "lea" : "mov", INT_REGISTERS[position], argument->operand.text);
    }
}

void emit_call(FunctionContext *context, Expression *call) {
    if (owned_record(call->shape)) {
        emit_record_binding(context, NULL, call, false);
        return;
    }
    emit_call_with_record_slot(context, call, NULL);
}

static Operand materialize_sysv(FunctionContext *context, Operand operand, bool is_fp, bool is_f32, int *temps) {
    if (operand.is_address) {
        if (strncmp(operand.text, "[str@", 5) == 0) {
            return operand;
        }
        emit(context, "lea rax, %s", operand.text);
        return into_temp(context, "mov", "rax", temps);
    }
    if (is_immediate(&operand) || strncmp(operand.text, "qword [", 7) == 0 ||
        strncmp(operand.text, "dword [", 7) == 0) {
        return operand;
    }
    if (is_fp && is_f32) {
        Operand slot = acquire_temp(context);
        (*temps)++;
        Operand dw = {0};
        snprintf(dw.text, sizeof dw.text, "dword %.54s", slot.text + 6);
        emit(context, "movss %s, %s", dw.text, operand.text);
        return dw;
    }
    return into_temp(context, is_fp ? "movsd" : "mov", operand.text, temps);
}

static void emit_sysv_extern_call(FunctionContext *context, Expression *call, const Operand *record_slot) {
    Function *target = call->call.target;
    int count = call->call.arguments.count;
    Argument *arguments = arena_alloc(sizeof *arguments * (size_t)(count + 1));
    int positions = 0;
    int temps = 0;
    for (int index = 0; index < count; index++) {
        const Shape *shape = LIST_AT(target->parameters, Parameter, index)->shape;
        Expression *argument = LIST_AT(call->call.arguments, Expression, index);
        bool is_fp = is_floating(shape->kind);
        bool is_f32 = shape->kind == TYPE_FLOAT;
        Operand op = {0};
        if (argument->kind == EXPRESSION_STRING) {
            op = string_address(context, argument->string.bytes, argument->string.length);
        } else if (managed_array(shape) || (shape->kind == TYPE_ARRAY && managed_array(argument->shape))) {
            emit_array_value(context, argument);
            op = into_temp(context, "mov", "rax", &temps);
        } else if (shape->kind == TYPE_ARRAY && argument->type == TYPE_POINTER && argument->shape == NULL) {
            snprintf(op.text, sizeof op.text, "0");
        } else if (is_aggregate(shape->kind) && argument->type == TYPE_POINTER) {
            op = scalar_operand(context, argument, TYPE_POINTER, &temps);
        } else if (is_aggregate(shape->kind)) {
            op = address_operand(context, argument, &temps);
        } else if (is_f32 && argument->kind == EXPRESSION_NAME && argument->type == TYPE_FLOAT) {
            op = sized_operand(argument->name.symbol, "dword");
        } else if (is_f32) {
            emit_value(context, argument, TYPE_FLOAT);
            Operand slot = acquire_temp(context);
            temps++;
            snprintf(op.text, sizeof op.text, "dword %.54s", slot.text + 6);
            emit(context, "movss %s, xmm0", op.text);
        } else {
            op = scalar_operand(context, argument, shape->kind, &temps);
        }
        op = materialize_sysv(context, op, is_fp, is_f32, &temps);
        arguments[positions++] = (Argument){.operand = op, .is_floating = is_fp, .is_float32 = is_f32};
    }
    if (record_slot != NULL) {
        Operand op = materialize_sysv(context, *record_slot, false, false, &temps);
        arguments[positions++] = (Argument){.operand = op, .is_floating = false, .is_float32 = false};
    }
    bool save_rsi = context->saved_count > 1;
    bool save_rdi = context->saved_count > 2;
    int save_vecs = context->saved_vector_count;
    Operand rsi_slot = {0};
    Operand rdi_slot = {0};
    Operand *vec_slots = save_vecs > 0 ? arena_alloc((size_t)save_vecs * sizeof *vec_slots) : NULL;
    if (save_rsi) {
        rsi_slot = into_temp(context, "mov", "rsi", &temps);
    }
    if (save_rdi) {
        rdi_slot = into_temp(context, "mov", "rdi", &temps);
    }
    for (int v = 0; v < save_vecs; v++) {
        Operand lo = acquire_temp(context);
        (void)acquire_temp(context);
        temps += 2;
        vec_slots[v] = lo;
        emit(context, "movups %s, %s", lo.text + 6, context->saved_vectors[v]);
    }
    int int_idx = 0;
    int fp_idx = 0;
    int stack_idx = 0;
    int *dst_slot = arena_alloc((size_t)(positions > 0 ? positions : 1) * sizeof *dst_slot);
    bool *is_stack = arena_alloc((size_t)(positions > 0 ? positions : 1) * sizeof *is_stack);
    for (int i = 0; i < positions; i++) {
        if (arguments[i].is_floating) {
            if (fp_idx < 8) {
                is_stack[i] = false;
                dst_slot[i] = fp_idx++;
            } else {
                is_stack[i] = true;
                dst_slot[i] = stack_idx++;
            }
        } else {
            if (int_idx < 6) {
                is_stack[i] = false;
                dst_slot[i] = int_idx++;
            } else {
                is_stack[i] = true;
                dst_slot[i] = stack_idx++;
            }
        }
    }
    if (stack_idx > context->stack_argument_count) {
        context->stack_argument_count = stack_idx;
    }
    for (int i = 0; i < positions; i++) {
        if (!is_stack[i]) {
            continue;
        }
        int offset = 8 * dst_slot[i];
        const Operand *op = &arguments[i].operand;
        if (arguments[i].is_floating) {
            if (arguments[i].is_float32) {
                emit(context, "movss xmm0, %s", op->text);
                emit(context, "movss dword [rsp + %d], xmm0", offset);
            } else {
                emit(context, "movsd xmm0, %s", op->text);
                emit(context, "movsd qword [rsp + %d], xmm0", offset);
            }
        } else if (is_immediate(op)) {
            emit(context, "mov qword [rsp + %d], %s", offset, op->text);
        } else {
            emit(context, "%s rax, %s", op->is_address ? "lea" : "mov", op->text);
            emit(context, "mov qword [rsp + %d], rax", offset);
        }
    }
    for (int i = 0; i < positions; i++) {
        if (is_stack[i]) {
            continue;
        }
        const Operand *op = &arguments[i].operand;
        if (arguments[i].is_floating) {
            emit(context, "%s xmm%d, %s", arguments[i].is_float32 ? "movss" : "movsd", dst_slot[i], op->text);
        } else {
            emit(context, "%s %s, %s", op->is_address ? "lea" : "mov", SYSV_INT_REGISTERS[dst_slot[i]], op->text);
        }
    }
    if (fp_idx == 0) {
        emit(context, "xor eax, eax");
    } else {
        emit(context, "mov eax, %d", fp_idx);
    }
    emit(context, "call [iat@%s@%s]", target->extern_dll, target->name);
    ValueType rt = target->return_type;
    if (rt == TYPE_BOOL || (is_integer(rt) && type_info(rt)->size < 8)) {
        emit_narrow(context, rt);
    }
    for (int v = 0; v < save_vecs; v++) {
        emit(context, "movups %s, %s", context->saved_vectors[v], vec_slots[v].text + 6);
    }
    if (save_rsi) {
        emit(context, "mov rsi, %s", rsi_slot.text);
    }
    if (save_rdi) {
        emit(context, "mov rdi, %s", rdi_slot.text);
    }
    for (int index = 0; index < temps; index++) {
        release_temp(context);
    }
}

void emit_call_with_record_slot(FunctionContext *context, Expression *call, const Operand *record_slot) {
    if (call->call.shrinks_array) {
        emit_shrink_array(context, call);
        return;
    }
    if (call->call.map_keys != NULL) {
        emit_map_lookup(context, call);
        return;
    }
    if (call->call.is_print_sequence) {
        for (int index = 0; index < call->call.arguments.count; index++) {
            emit_call(context, LIST_AT(call->call.arguments, Expression, index));
        }
        return;
    }
    if (call->call.is_free) {
        emit_int(context, LIST_AT(call->call.arguments, Expression, 0));
        emit(context, "mov rcx, rax");
        emit(context, "call rz@release");
        return;
    }
    if (record_slot == NULL && emit_single_scalar_call(context, call)) {
        return;
    }
    Function *target = call->call.target;
    Expression *callee = call->call.callee;
    if (sysv_extern_abi && callee == NULL && target != NULL && target->extern_dll != NULL) {
        emit_sysv_extern_call(context, call, record_slot);
        return;
    }
    int count = call->call.arguments.count;
    Argument *arguments = arena_alloc(sizeof *arguments * (size_t)(2 * count + 1));
    int positions = 0;
    int temps = 0;
    Operand callee_operand = {0};
    if (callee != NULL && callee->kind == EXPRESSION_NAME) {
        callee_operand = memory_operand(callee->name.symbol);
    } else if (callee != NULL) {
        emit_int(context, callee);
        callee_operand = into_temp(context, "mov", "rax", &temps);
    }
    for (int index = 0; index < count; index++) {
        const Shape *shape = target != NULL ? LIST_AT(target->parameters, Parameter, index)->shape
                                            : LIST_AT(callee->shape->parameters, Shape, index);
        Expression *argument = LIST_AT(call->call.arguments, Expression, index);
        Argument *slot = &arguments[positions++];
        slot->is_floating = is_floating(shape->kind);
        if (managed_array(shape) || (shape->kind == TYPE_ARRAY && managed_array(argument->shape))) {
            emit_array_value(context, argument);
            slot->operand = into_temp(context, "mov", "rax", &temps);
            arguments[positions++] = (Argument){into_temp(context, "mov", "rdx", &temps), false, false};
        } else if (shape->kind == TYPE_ARRAY && argument->type == TYPE_POINTER && argument->shape == NULL) {
            slot->operand = (Operand){.text = "0"};
            const Parameter *parameter = target != NULL ? LIST_AT(target->parameters, Parameter, index) : NULL;
            bool passes_length = parameter != NULL ? target->extern_dll == NULL && parameter->symbol->length_label != NULL
                                                   : shape->count < 0;
            if (passes_length) {
                arguments[positions++] = (Argument){.operand = {.text = "0"}, .is_floating = false};
            }
        } else if (is_aggregate(shape->kind) && argument->type == TYPE_POINTER) {
            slot->operand = scalar_operand(context, argument, TYPE_POINTER, &temps);
        } else if (is_aggregate(shape->kind)) {
            slot->operand = address_operand(context, argument, &temps);
            const Parameter *parameter = target != NULL ? LIST_AT(target->parameters, Parameter, index) : NULL;
            bool passes_length = parameter != NULL ? target->extern_dll == NULL && parameter->symbol->length_label != NULL
                                                   : shape->kind == TYPE_ARRAY && shape->count < 0;
            if (passes_length) {
                arguments[positions++] = (Argument){length_operand(argument), false, false};
            }
        } else {
            slot->operand = scalar_operand(context, argument, shape->kind, &temps);
        }
    }
    if (record_slot != NULL) {
        arguments[positions++] = (Argument){*record_slot, false, false};
    }
    if (positions - 4 > context->stack_argument_count) {
        context->stack_argument_count = positions - 4;
    }
    for (int position = 4; position < positions; position++) {
        store_stack_argument(context, position, &arguments[position].operand);
    }
    for (int position = 0; position < positions && position < 4; position++) {
        load_register_argument(context, position, &arguments[position]);
    }
    if (callee != NULL) {
        emit(context, "call %s", callee_operand.text);
    } else if (target->extern_dll != NULL) {
        emit(context, "call [iat@%s@%s]", target->extern_dll, target->name);
    } else {
        emit(context, "call %s%s", function_label_prefix(context->program), target->name);
    }
    for (int index = 0; index < temps; index++) {
        release_temp(context);
    }
}
