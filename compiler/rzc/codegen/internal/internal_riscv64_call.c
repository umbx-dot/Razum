#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
bool internal_riscv64_call(InternalProgram *program, const Expression *call) {
    const Function *function = call->call.target;
    int arguments = call->call.arguments.count;
    if (function == NULL || call->call.callee != NULL || arguments > ENCODER_RISCV64_ARGUMENTS ||
        program->spills > 32 - arguments ||
        (!internal_riscv64_scalar(function->return_type) && function->return_type != TYPE_VOID)) {
        return false;
    }
    int spills = program->spills;
    for (int index = 0; index < arguments; index++) {
        const Expression *value = LIST_AT(call->call.arguments, Expression, index);
        const Parameter *parameter = LIST_AT(function->parameters, Parameter, index);
        if (!internal_riscv64_value(program, value, parameter->type)) {
            program->spills = spills;
            return false;
        }
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        program->spills++;
    }
    for (int index = arguments - 1; index >= 0; index--) {
        internal_instruction(program, ENCODER_POP, ENCODER_RISCV64_FIRST_ARGUMENT + index, 0);
    }
    program->spills = spills;
    internal_call(program, internal_function_label(program, function));
    return true;
}
#endif
