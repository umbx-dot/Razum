#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
#include <string.h>

bool internal_arm64_call_into(InternalProgram *program, const Expression *value, int result, bool indirect) {
    const Function *target = value->call.target;
    if (value->call.callee != NULL || target == NULL || target->body == NULL ||
        (result >= 0 ? !owned_record(target->return_shape) :
         target->return_type != TYPE_VOID && !internal_arm64_scalar(target->return_type) && !managed_array(target->return_shape))) {
        return false;
    }
    if (result < 0 && value->call.arguments.count == 1 && strcmp(target->source_path, "<rzc>/libraries/text/length.rz") == 0) {
        if (!internal_arm64_value(program, LIST_AT(value->call.arguments, Expression, 0), TYPE_STRING)) {
            return false;
        }
        internal_instruction(program, ENCODER_ARM64_TEXT_LENGTH, 0, 0);
        internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RAX, ENCODER_RDX);
        return true;
    }
    int count = value->call.arguments.count;
    int locations[ENCODER_ARM64_ARGUMENT_SLOTS];
    int stack_size;
    int slots = internal_arm64_parameters(target, locations, &stack_size);
    if (count != target->parameters.count || slots < 0 || program->spills > 32 - slots) {
        return false;
    }
    int spills = program->spills;
    if (stack_size != 0) {
        internal_instruction(program, ENCODER_SUB_RSP, 0, (uint32_t)stack_size);
        program->arm64_temporary += stack_size;
    }
    for (int index = 0; index < count; index++) {
        const Expression *argument = LIST_AT(value->call.arguments, Expression, index);
        const Parameter *parameter = LIST_AT(target->parameters, Parameter, index);
        bool supported;
        if (parameter->type == TYPE_ARRAY) {
            supported = internal_arm64_array(program, argument);
        } else if (parameter->type == TYPE_STRUCT) {
            supported = argument->type == TYPE_POINTER ? internal_arm64_value(program, argument, TYPE_POINTER) :
                        internal_arm64_place(program, argument);
        } else {
            supported = internal_arm64_value(program, argument, parameter->type);
        }
        if (!supported) {
            program->spills = spills;
            program->arm64_temporary -= stack_size;
            return false;
        }
        int source = is_floating(parameter->type) ? ENCODER_ARM64_FLOAT0 : ENCODER_RAX;
        internal_instruction(program, ENCODER_PUSH, source, 0);
        program->spills++;
        if (parameter->symbol->length_label != NULL) {
            internal_instruction(program, ENCODER_PUSH, ENCODER_RDX, 0);
            program->spills++;
        }
    }
    for (int index = slots - 1; index >= 0; index--) {
        int location = locations[index];
        if (location >= 0) {
            internal_instruction(program, ENCODER_POP, location, 0);
        } else {
            internal_instruction(program, ENCODER_POP, ENCODER_ARM64_ADDRESS, 0);
            internal_arm64_stack(program, false, ENCODER_ARM64_ADDRESS, index * 16 - location - 1, 8, false);
        }
    }
    program->spills = spills;
    if (result >= 0) {
        result += stack_size;
        if (indirect) {
            internal_arm64_stack(program, true, ENCODER_ARM64_RESULT, result, 8, false);
        } else {
            internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_ARM64_RESULT, (uint32_t)result);
        }
    }
    if (strcmp(target->source_path, "<rzc>/libraries/text/checked/text_find_byte.rz") == 0) {
        if (program->find_byte_label == 0) {
            program->find_byte_label = internal_label(program);
        }
        internal_call(program, program->find_byte_label);
    } else if (!internal_arm64_input(program, target)) {
        internal_call(program, internal_function_label(program, target));
    }
    if (stack_size != 0) {
        internal_instruction(program, ENCODER_ADD_RSP, 0, (uint32_t)stack_size);
        program->arm64_temporary -= stack_size;
    }
    return true;
}
#endif
