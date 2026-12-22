#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
bool internal_linux32_signature(const Function *function) {
    if (function->return_type != TYPE_INT || function->parameters.count > 32 || function->is_library) {
        return false;
    }
    for (int index = 0; index < function->parameters.count; index++) {
        const Parameter *parameter = LIST_AT(function->parameters, Parameter, index);
        if (parameter->type != TYPE_INT || parameter->symbol == NULL || parameter->symbol->is_reference) {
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
        if (!internal_expression(program, argument)) {
            return false;
        }
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        program->spills++;
    }
    internal_call(program, internal_function_label(program, target));
    program->spills -= count;
    if (count != 0) {
        internal_instruction(program, ENCODER_ADD_RSP, 0, (uint32_t)count * 8);
    }
    return true;
}
#endif
