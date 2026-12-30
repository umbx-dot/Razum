#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
bool internal_linux32_signature(const Function *function) {
    bool valid_return = function->return_type == TYPE_VOID ||
                        internal_linux32_scalar(function->return_type) ||
                        (managed_array(function->return_shape) && internal_linux32_array_width(function->return_shape) > 0) ||
                        (owned_record(function->return_shape) && internal_linux32_storage(function->return_shape) >= 0);
    if (!valid_return || function->parameters.count > 32) {
        return false;
    }
    for (int index = 0; index < function->parameters.count; index++) {
        const Parameter *parameter = LIST_AT(function->parameters, Parameter, index);
        const Shape *shape = parameter->symbol != NULL ? parameter->symbol->shape : parameter->shape;
        if ((parameter->symbol == NULL && function->extern_dll == NULL) || !internal_linux32_type(shape) ||
            (parameter->symbol != NULL && parameter->symbol->is_reference && parameter->type != TYPE_ARRAY && parameter->type != TYPE_STRUCT)) {
            return false;
        }
    }
    return true;
}

bool internal_linux32_call_into(InternalProgram *program, const Expression *value, int result, bool indirect) {
    const Function *target = value->call.target;
    const Expression *callee = value->call.callee;
    if (callee == NULL ? (target == NULL || (target->body == NULL && (!program->windows || target->extern_dll == NULL)) || !internal_linux32_signature(target)) :
        (callee->shape == NULL || callee->shape->result == NULL)) {
        return false;
    }
    const Shape *returned = callee == NULL ? target->return_shape : callee->shape->result;
    if (result >= 0 ? !owned_record(returned) :
        (!internal_linux32_scalar(returned->kind) && returned->kind != TYPE_VOID &&
         !(managed_array(returned) && internal_linux32_array_width(returned) > 0))) {
        return false;
    }
    PointerList parameters = callee == NULL ? target->parameters : callee->shape->parameters;
    bool saved_callee = callee != NULL && callee->kind != EXPRESSION_NAME;
    int count = value->call.arguments.count;
    int extra = (saved_callee ? 1 : 0) + (result >= 0 ? 1 : 0);
    if (count != parameters.count || count + extra > 32 - program->spills) {
        return false;
    }
    int spills = program->spills;
    if (saved_callee) {
        if (!internal_linux32_expression(program, callee)) {
            program->spills = spills;
            return false;
        }
        internal_linux32_save(program, false);
    }
    if (result >= 0) {
        int at = result + (saved_callee ? 8 : 0);
        internal_instruction(program, indirect ? ENCODER_LOAD_STACK32 : ENCODER_ADDRESS_STACK, ENCODER_RAX, (uint32_t)at);
        internal_linux32_save(program, false);
    }
    for (int index = 0; index < count; index++) {
        const Expression *argument = LIST_AT(value->call.arguments, Expression, index);
        const Shape *param = callee == NULL ? LIST_AT(parameters, Parameter, index)->shape : LIST_AT(parameters, Shape, index);
        bool array = param->kind == TYPE_ARRAY;
        bool ok;
        if (array) {
            ok = internal_linux32_array(program, argument);
        } else if (param->kind == TYPE_STRUCT && argument->type != TYPE_POINTER) {
            ok = internal_linux32_place(program, argument);
        } else {
            ok = internal_linux32_value(program, argument, param->kind == TYPE_STRUCT ? TYPE_POINTER : param->kind);
        }
        if (!ok) {
            program->spills = spills;
            return false;
        }
        if (internal_linux32_wide(param->kind)) {
            bool big = internal_linux32_big_endian(program->cpu);
            internal_instruction(program, ENCODER_PUSH, big ? ENCODER_RCX : ENCODER_RAX, 0);
            internal_instruction(program, ENCODER_STORE_STACK32, big ? ENCODER_RAX : ENCODER_RCX, 4);
            program->spills++;
        } else {
            internal_linux32_save(program, array);
        }
    }
    if (callee != NULL) {
        if (saved_callee) {
            internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, (uint32_t)(count + (result >= 0 ? 1 : 0)) * 8);
        } else if (!internal_linux32_expression(program, callee)) {
            program->spills = spills;
            return false;
        }
        internal_instruction(program, ENCODER_CALL_REG, ENCODER_RAX, 0);
        if (returned->kind == TYPE_BOOL || is_integer(returned->kind)) {
            internal_linux32_narrow(program, returned->kind);
        }
    } else {
        internal_call(program, internal_function_label(program, target));
    }
    program->spills = spills;
    if (count + extra != 0) {
        internal_instruction(program, ENCODER_ADD_RSP, 0, (uint32_t)(count + extra) * 8);
    }
    return true;
}

bool internal_linux32_call(InternalProgram *program, const Expression *value) {
    return internal_linux32_call_into(program, value, -1, false);
}
#endif
