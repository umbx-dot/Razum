#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
bool internal_arm64_call(InternalProgram *program, const Expression *value) {
    const Function *target = value->call.target;
    if (value->call.callee != NULL || target == NULL || target->body == NULL || target->managed_signature ||
        (target->return_type != TYPE_VOID && !internal_arm64_scalar(target->return_type))) {
        return false;
    }
    int count = value->call.arguments.count;
    if (count != target->parameters.count || count > ENCODER_ARM64_ARGUMENTS || program->spills > 32 - count) {
        return false;
    }
    int spills = program->spills;
    for (int index = 0; index < count; index++) {
        const Expression *argument = LIST_AT(value->call.arguments, Expression, index);
        const Parameter *parameter = LIST_AT(target->parameters, Parameter, index);
        if (!internal_arm64_scalar(parameter->type) || !internal_expression(program, argument)) {
            program->spills = spills;
            return false;
        }
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        program->spills++;
    }
    for (int index = count - 1; index >= 0; index--) {
        internal_instruction(program, ENCODER_POP, ENCODER_ARM64_FIRST_ARGUMENT + index, 0);
    }
    program->spills = spills;
    internal_call(program, internal_function_label(program, target));
    return true;
}
#endif
