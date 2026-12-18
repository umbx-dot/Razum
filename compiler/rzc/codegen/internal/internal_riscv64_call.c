#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
bool internal_riscv64_call(InternalProgram *program, const Expression *call) {
    const Function *function = call->call.target;
    int arguments = call->call.arguments.count;
    if (function == NULL || function->body == NULL || call->call.callee != NULL || arguments != function->parameters.count ||
        (!internal_riscv64_scalar(function->return_type) && function->return_type != TYPE_VOID &&
         !(managed_array(function->return_shape) && internal_riscv64_array_width(function->return_shape) != 0))) {
        return false;
    }
    int slots = internal_riscv64_parameter_slots(function->parameters);
    if (slots < 0 || program->spills > 32 - slots) {
        return false;
    }
    int spills = program->spills;
    int stack_size = slots > ENCODER_RISCV64_ARGUMENTS ? ((slots - ENCODER_RISCV64_ARGUMENTS) * 8 + 15) & -16 : 0;
    if (stack_size != 0) {
        internal_instruction(program, ENCODER_SUB_RSP, 0, (uint32_t)stack_size);
        program->riscv64_temporary += stack_size;
    }
    for (int index = 0; index < arguments; index++) {
        const Expression *value = LIST_AT(call->call.arguments, Expression, index);
        const Parameter *parameter = LIST_AT(function->parameters, Parameter, index);
        bool array = parameter->type == TYPE_ARRAY;
        if (!(array ? internal_riscv64_array(program, value) : internal_riscv64_value(program, value, parameter->type))) {
            program->spills = spills;
            program->riscv64_temporary -= stack_size;
            return false;
        }
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        program->spills++;
        if (array && parameter->shape->count < 0) {
            internal_instruction(program, ENCODER_PUSH, ENCODER_RISCV64_LENGTH, 0);
            program->spills++;
        }
    }
    for (int index = slots - 1; index >= 0; index--) {
        if (index < ENCODER_RISCV64_ARGUMENTS) {
            internal_instruction(program, ENCODER_POP, ENCODER_RISCV64_FIRST_ARGUMENT + index, 0);
        } else {
            int offset = index * 16 + (index - ENCODER_RISCV64_ARGUMENTS) * 8;
            internal_instruction(program, ENCODER_POP, ENCODER_RCX, 0);
            internal_instruction(program, ENCODER_STORE_STACK64, ENCODER_RCX, (uint32_t)offset);
        }
    }
    program->spills = spills;
    internal_call(program, internal_function_label(program, function));
    if (stack_size != 0) {
        internal_instruction(program, ENCODER_ADD_RSP, 0, (uint32_t)stack_size);
        program->riscv64_temporary -= stack_size;
    }
    return true;
}
#endif
