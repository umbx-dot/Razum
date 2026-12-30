#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
bool internal_riscv64_call_into(InternalProgram *program, const Expression *call, int result, bool indirect) {
    const Function *function = call->call.target;
    const Expression *callee = call->call.callee;
    if (callee == NULL ? function == NULL || (function->body == NULL && (!program->darwin || function->extern_dll == NULL)) : callee->shape == NULL || callee->shape->result == NULL) {
        return false;
    }
    const Shape *returned = callee == NULL ? function->return_shape : callee->shape->result;
    if (result >= 0 ? !owned_record(returned) :
        (!internal_riscv64_scalar(returned->kind) && !is_floating(returned->kind) && returned->kind != TYPE_VOID &&
         !(managed_array(returned) && internal_riscv64_array_width(returned) != 0))) {
        return false;
    }
    PointerList parameters = callee == NULL ? function->parameters : callee->shape->parameters;
    bool saved_callee = callee != NULL && callee->kind != EXPRESSION_NAME;
    int arguments = call->call.arguments.count;
    int locations[ENCODER_RISCV64_ARGUMENT_SLOTS];
    int stack_size;
    int slots = internal_riscv64_parameter_slots(parameters, callee != NULL, locations, &stack_size);
    if (arguments != parameters.count || slots < 0 || program->spills > 32 - slots - saved_callee) {
        return false;
    }
    int spills = program->spills;
    if (stack_size != 0) {
        internal_instruction(program, ENCODER_SUB_RSP, 0, (uint32_t)stack_size);
        program->riscv64_temporary += stack_size;
    }
    if (saved_callee) {
        if (!internal_riscv64_expression(program, callee)) {
            program->spills = spills;
            program->riscv64_temporary -= stack_size;
            return false;
        }
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        program->spills++;
    }
    for (int index = 0; index < arguments; index++) {
        const Expression *value = LIST_AT(call->call.arguments, Expression, index);
        const Shape *parameter = callee == NULL ? LIST_AT(parameters, Parameter, index)->shape : LIST_AT(parameters, Shape, index);
        bool array = parameter->kind == TYPE_ARRAY;
        bool supported;
        if (array) {
            supported = internal_riscv64_array(program, value);
        } else if (parameter->kind == TYPE_STRUCT && value->type != TYPE_POINTER) {
            supported = internal_riscv64_place(program, value);
        } else {
            supported = internal_riscv64_value(program, value, parameter->kind == TYPE_STRUCT ? TYPE_POINTER : parameter->kind);
        }
        if (!supported) {
            program->spills = spills;
            program->riscv64_temporary -= stack_size;
            return false;
        }
        internal_instruction(program, ENCODER_PUSH, is_floating(parameter->kind) ? ENCODER_RISCV64_FLOAT0 : ENCODER_RAX, 0);
        program->spills++;
        if (array && parameter->count < 0) {
            internal_instruction(program, ENCODER_PUSH, ENCODER_RISCV64_LENGTH, 0);
            program->spills++;
        }
    }
    if (callee != NULL && !saved_callee) {
        if (!internal_riscv64_expression(program, callee)) {
            program->spills = spills;
            program->riscv64_temporary -= stack_size;
            return false;
        }
        internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RISCV64_CALLEE, ENCODER_RAX);
    }
    for (int index = slots - 1; index >= 0; index--) {
        if (locations[index] >= 0) {
            internal_instruction(program, ENCODER_POP, locations[index], 0);
        } else {
            int offset = (index + saved_callee) * 16 - locations[index] - 1;
            internal_instruction(program, ENCODER_POP, ENCODER_RCX, 0);
            internal_instruction(program, ENCODER_STORE_STACK64, ENCODER_RCX, (uint32_t)offset);
        }
    }
    if (saved_callee) {
        internal_instruction(program, ENCODER_POP, ENCODER_RISCV64_CALLEE, 0);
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
    if (callee != NULL) {
        internal_instruction(program, ENCODER_CALL_REG, ENCODER_RISCV64_CALLEE, 0);
        if (returned->kind == TYPE_BOOL || is_integer(returned->kind)) {
            internal_riscv64_narrow(program, returned->kind);
        }
    } else {
        internal_call(program, internal_function_label(program, function));
    }
    if (stack_size != 0) {
        internal_instruction(program, ENCODER_ADD_RSP, 0, (uint32_t)stack_size);
        program->riscv64_temporary -= stack_size;
    }
    return true;
}
#endif
