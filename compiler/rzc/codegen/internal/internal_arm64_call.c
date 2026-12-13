#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
bool internal_arm64_call_into(InternalProgram *program, const Expression *value, int result, bool indirect) {
    const Function *target = value->call.target;
    if (value->call.callee != NULL || target == NULL || target->body == NULL ||
        (result >= 0 ? !owned_record(target->return_shape) :
         target->return_type != TYPE_VOID && !internal_arm64_scalar(target->return_type) && !managed_array(target->return_shape))) {
        return false;
    }
    int count = value->call.arguments.count;
    int slots = internal_arm64_parameters(target);
    if (count != target->parameters.count || slots < 0 || program->spills > 32 - slots) {
        return false;
    }
    int spills = program->spills;
    for (int index = 0; index < count; index++) {
        const Expression *argument = LIST_AT(value->call.arguments, Expression, index);
        const Parameter *parameter = LIST_AT(target->parameters, Parameter, index);
        bool supported;
        if (parameter->type == TYPE_ARRAY) {
            supported = internal_arm64_array(program, argument);
        } else if (parameter->type == TYPE_STRUCT) {
            supported = internal_arm64_place(program, argument);
        } else {
            supported = internal_arm64_value(program, argument, parameter->type);
        }
        if (!supported) {
            program->spills = spills;
            return false;
        }
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        program->spills++;
        if (parameter->symbol->length_label != NULL) {
            internal_instruction(program, ENCODER_PUSH, ENCODER_RDX, 0);
            program->spills++;
        }
    }
    for (int index = slots - 1; index >= 0; index--) {
        internal_instruction(program, ENCODER_POP, ENCODER_ARM64_FIRST_ARGUMENT + index, 0);
    }
    program->spills = spills;
    if (result >= 0) {
        if (indirect) {
            internal_arm64_stack(program, true, ENCODER_ARM64_RESULT, result, 8, false);
        } else {
            internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_ARM64_RESULT, (uint32_t)result);
        }
    }
    internal_call(program, internal_function_label(program, target));
    return true;
}
#endif
