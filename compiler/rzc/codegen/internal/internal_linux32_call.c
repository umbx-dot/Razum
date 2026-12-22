#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
bool internal_linux32_signature(const Function *function) {
    if ((function->return_type != TYPE_VOID && !internal_linux32_type(function->return_shape)) ||
        (function->return_type == TYPE_ARRAY && !managed_array(function->return_shape)) ||
        function->parameters.count > 32 || function->is_library) {
        return false;
    }
    for (int index = 0; index < function->parameters.count; index++) {
        const Parameter *parameter = LIST_AT(function->parameters, Parameter, index);
        if (parameter->symbol == NULL || !internal_linux32_type(parameter->symbol->shape) ||
            (parameter->symbol->is_reference && parameter->type != TYPE_ARRAY)) {
            return false;
        }
    }
    return true;
}

bool internal_linux32_call(InternalProgram *program, const Expression *value) {
    const Function *target = value->call.target;
    int count = value->call.arguments.count;
    if (target == NULL || value->call.callee != NULL || count != target->parameters.count ||
        count > 32 - program->spills || !internal_linux32_signature(target)) {
        return false;
    }
    for (int index = 0; index < count; index++) {
        const Expression *argument = LIST_AT(value->call.arguments, Expression, index);
        ValueType param_type = LIST_AT(target->parameters, Parameter, index)->type;
        bool array = param_type == TYPE_ARRAY;
        if (!(array ? internal_linux32_array(program, argument) : internal_linux32_value(program, argument, param_type))) {
            return false;
        }
        if (internal_linux32_wide(param_type)) {
            bool big = internal_linux32_big_endian(program->cpu);
            internal_instruction(program, ENCODER_PUSH, big ? ENCODER_RCX : ENCODER_RAX, 0);
            internal_instruction(program, ENCODER_STORE_STACK32, big ? ENCODER_RAX : ENCODER_RCX, 4);
            program->spills++;
        } else {
            internal_linux32_save(program, array);
        }
    }
    internal_call(program, internal_function_label(program, target));
    program->spills -= count;
    if (count != 0) {
        internal_instruction(program, ENCODER_ADD_RSP, 0, (uint32_t)count * 8);
    }
    return true;
}
#endif
