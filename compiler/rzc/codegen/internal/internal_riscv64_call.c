#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
bool internal_riscv64_call_into(InternalProgram *program, const Expression *call, int result, bool indirect) {
    const Function *function = call->call.target;
    int arguments = call->call.arguments.count;
    if (function == NULL || function->body == NULL || call->call.callee != NULL || arguments != function->parameters.count ||
        (result >= 0 ? !owned_record(function->return_shape) :
         (!internal_riscv64_scalar(function->return_type) && !is_floating(function->return_type) && function->return_type != TYPE_VOID &&
          !(managed_array(function->return_shape) && internal_riscv64_array_width(function->return_shape) != 0)))) {
        return false;
    }
    int locations[ENCODER_RISCV64_ARGUMENT_SLOTS];
    int stack_size;
    int slots = internal_riscv64_parameter_slots(function->parameters, locations, &stack_size);
    if (slots < 0 || program->spills > 32 - slots) {
        return false;
    }
    int spills = program->spills;
    if (stack_size != 0) {
        internal_instruction(program, ENCODER_SUB_RSP, 0, (uint32_t)stack_size);
        program->riscv64_temporary += stack_size;
    }
    for (int index = 0; index < arguments; index++) {
        const Expression *value = LIST_AT(call->call.arguments, Expression, index);
        const Parameter *parameter = LIST_AT(function->parameters, Parameter, index);
        bool array = parameter->type == TYPE_ARRAY;
        bool supported;
        if (array) {
            supported = internal_riscv64_array(program, value);
        } else if (parameter->type == TYPE_STRUCT && value->type != TYPE_POINTER) {
            supported = internal_riscv64_place(program, value);
        } else {
            supported = internal_riscv64_value(program, value, parameter->type == TYPE_STRUCT ? TYPE_POINTER : parameter->type);
        }
        if (!supported) {
            program->spills = spills;
            program->riscv64_temporary -= stack_size;
            return false;
        }
        internal_instruction(program, ENCODER_PUSH, is_floating(parameter->type) ? ENCODER_RISCV64_FLOAT0 : ENCODER_RAX, 0);
        program->spills++;
        if (array && parameter->shape->count < 0) {
            internal_instruction(program, ENCODER_PUSH, ENCODER_RISCV64_LENGTH, 0);
            program->spills++;
        }
    }
    for (int index = slots - 1; index >= 0; index--) {
        if (locations[index] >= 0) {
            internal_instruction(program, ENCODER_POP, locations[index], 0);
        } else {
            int offset = index * 16 - locations[index] - 1;
            internal_instruction(program, ENCODER_POP, ENCODER_RCX, 0);
            internal_instruction(program, ENCODER_STORE_STACK64, ENCODER_RCX, (uint32_t)offset);
        }
    }
    program->spills = spills;
    if (result >= 0) {
        result += stack_size;
        if (indirect) {
            internal_instruction(program, ENCODER_RISCV64_LOAD_STACK64, ENCODER_RISCV64_RESULT, (uint32_t)result);
        } else {
            internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RISCV64_RESULT, (uint32_t)result);
        }
    }
    internal_call(program, internal_function_label(program, function));
    if (stack_size != 0) {
        internal_instruction(program, ENCODER_ADD_RSP, 0, (uint32_t)stack_size);
        program->riscv64_temporary -= stack_size;
    }
    return true;
}
#endif
