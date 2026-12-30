#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
#include <string.h>

bool internal_arm64_call_into(InternalProgram *program, const Expression *value, int result, bool indirect) {
    const Function *target = value->call.target;
    const Expression *callee = value->call.callee;
    if (callee == NULL ? target == NULL || (target->body == NULL && (!(program->windows || program->darwin) || target->extern_dll == NULL)) : callee->shape == NULL) {
        return false;
    }
    const Shape *returned = callee == NULL ? target->return_shape : callee->shape->result;
    if (result >= 0 ? !owned_record(returned) :
        returned->kind != TYPE_VOID && !internal_arm64_scalar(returned->kind) && !managed_array(returned)) {
        return false;
    }
    if (callee == NULL && target->extern_dll == NULL && returned->kind == TYPE_DOUBLE && value->call.arguments.count == 1) {
        Arm64FloatUnary operation = internal_arm64_math_unary(target);
        if (operation != ARM64_FLOAT_UNRECOGNIZED) {
            if (!internal_arm64_double(program, LIST_AT(value->call.arguments, Expression, 0))) {
                return false;
            }
            internal_arm64_float_unary(program, operation, ENCODER_ARM64_FLOAT0, ENCODER_ARM64_FLOAT0);
            return true;
        }
    }
    if (callee == NULL && result < 0 && value->call.arguments.count == 1 &&
        strcmp(target->source_path, "<rzc>/libraries/text/length.rz") == 0) {
        if (!internal_arm64_value(program, LIST_AT(value->call.arguments, Expression, 0), TYPE_STRING)) {
            return false;
        }
        internal_instruction(program, ENCODER_ARM64_TEXT_LENGTH, 0, 0);
        internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RAX, ENCODER_RDX);
        return true;
    }
    PointerList parameters = callee == NULL ? target->parameters : callee->shape->parameters;
    bool saved_callee = callee != NULL && callee->kind != EXPRESSION_NAME;
    int count = value->call.arguments.count;
    int locations[ENCODER_ARM64_ARGUMENT_SLOTS];
    int stack_size;
    int slots = internal_arm64_parameters(parameters, callee != NULL, locations, &stack_size);
    if (count != parameters.count || slots < 0 || program->spills > 32 - slots - saved_callee) {
        return false;
    }
    int spills = program->spills;
    if (stack_size != 0) {
        internal_instruction(program, ENCODER_SUB_RSP, 0, (uint32_t)stack_size);
        program->arm64_temporary += stack_size;
    }
    if (saved_callee) {
        if (!internal_arm64_expression(program, callee)) {
            goto unsupported;
        }
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        program->spills++;
    }
    for (int index = 0; index < count; index++) {
        const Expression *argument = LIST_AT(value->call.arguments, Expression, index);
        const Shape *parameter = callee == NULL ? LIST_AT(parameters, Parameter, index)->shape : LIST_AT(parameters, Shape, index);
        bool supported;
        if (parameter->kind == TYPE_ARRAY) {
            supported = internal_arm64_array(program, argument);
        } else if (parameter->kind == TYPE_STRUCT) {
            supported = argument->type == TYPE_POINTER ? internal_arm64_value(program, argument, TYPE_POINTER) :
                        internal_arm64_place(program, argument);
        } else {
            supported = internal_arm64_value(program, argument, parameter->kind);
        }
        if (!supported) {
            goto unsupported;
        }
        int source = is_floating(parameter->kind) ? ENCODER_ARM64_FLOAT0 : ENCODER_RAX;
        internal_instruction(program, ENCODER_PUSH, source, 0);
        program->spills++;
        if (parameter->kind == TYPE_ARRAY && parameter->count < 0) {
            internal_instruction(program, ENCODER_PUSH, ENCODER_RDX, 0);
            program->spills++;
        }
    }
    if (callee != NULL && !saved_callee) {
        if (!internal_arm64_expression(program, callee)) {
            goto unsupported;
        }
        internal_instruction(program, ENCODER_MOV_REG64, ENCODER_ARM64_CALLEE, ENCODER_RAX);
    }
    for (int index = slots - 1; index >= 0; index--) {
        int location = locations[index];
        if (location >= 0) {
            internal_instruction(program, ENCODER_POP, location, 0);
        } else {
            internal_instruction(program, ENCODER_POP, ENCODER_ARM64_ADDRESS, 0);
            internal_arm64_stack(program, false, ENCODER_ARM64_ADDRESS, (index + saved_callee) * 16 - location - 1, 8, false);
        }
    }
    if (saved_callee) {
        internal_instruction(program, ENCODER_POP, ENCODER_ARM64_CALLEE, 0);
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
    if (callee != NULL) {
        internal_instruction(program, ENCODER_CALL_REG, ENCODER_ARM64_CALLEE, 0);
        if (returned->kind == TYPE_BOOL) {
            internal_instruction_extra(program, ENCODER_ARM64_EXTEND, ENCODER_RAX, 1, 0);
        } else if (is_integer(returned->kind)) {
            internal_arm64_narrow(program, returned->kind);
        }
    } else if (strcmp(target->source_path, "<rzc>/libraries/text/checked/text_find_byte.rz") == 0) {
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

unsupported:
    program->spills = spills;
    program->arm64_temporary -= stack_size;
    return false;
}
#endif
