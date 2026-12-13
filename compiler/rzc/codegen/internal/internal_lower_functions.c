#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
bool internal_lower_functions(InternalProgram *program, bool console) {
    bool arm64 = program->cpu == TARGET_CPU_ARM64;
    for (int index = 0; index < program->functions.count; index++) {
        const InternalFunction *pending = LIST_AT(program->functions, InternalFunction, index);
        const Function *function = pending->function;
        bool signature = function->return_type == TYPE_INT && (function->parameters.count == 0 || (arm64 && program->arguments));
#ifdef RAZUM_ARM64_ENCODER
        if (arm64 && (!console || index != 0)) {
            signature = function->return_type == TYPE_VOID || internal_arm64_scalar(function->return_type) ||
                        managed_array(function->return_shape) || (owned_record(function->return_shape) &&
                        internal_arm64_storage(function->return_shape, false) >= 0);
            signature = signature && function->body != NULL && internal_arm64_parameters(function) >= 0;
        } else if (arm64) {
            signature = signature && internal_arm64_parameters(function) >= 0;
        }
        if (arm64 && signature && function->has_managed_values) {
            signature = internal_arm64_managed(function);
        }
#else
        (void)console;
#endif
        if (!signature || function->body == NULL || function->locals.count > 128) {
            return false;
        }
        program->function = function;
        program->frame = (function->locals.count * 4 + 15) & ~15;
#ifdef RAZUM_ARM64_ENCODER
        if (arm64) {
            program->frame = internal_arm64_slot(function, NULL);
            if (program->frame < 0) {
                return false;
            }
            if (owned_record(function->return_shape)) {
                program->frame += 16;
            }
        }
#endif
        internal_instruction(program, ENCODER_LABEL, pending->label, 0);
        if (arm64) {
            internal_instruction(program, ENCODER_PUSH, ENCODER_LINK_REGISTER, 0);
        }
        if (program->frame != 0) {
            internal_instruction(program, ENCODER_SUB_RSP, 0, (uint32_t)program->frame);
        }
#ifdef RAZUM_ARM64_ENCODER
        if (arm64) {
            if (owned_record(function->return_shape)) {
                internal_arm64_stack(program, false, ENCODER_ARM64_RESULT, program->frame - 8, 8, false);
            }
            int reg = ENCODER_ARM64_FIRST_ARGUMENT;
            for (int index = 0; index < function->parameters.count; index++) {
                const Parameter *parameter = LIST_AT(function->parameters, Parameter, index);
                int offset = internal_arm64_slot(function, parameter->symbol);
                unsigned size = parameter->symbol->is_reference ? 8U : (unsigned)type_info(parameter->type)->size;
                internal_arm64_stack(program, false, reg++, offset, size, false);
                if (parameter->symbol->length_label != NULL) {
                    internal_arm64_immediate(program, ENCODER_ARM64_SCRATCH, INT32_MAX);
                    internal_arm64_bounds(program, reg, ENCODER_ARM64_SCRATCH, ENCODER_ABOVE);
                    internal_arm64_stack(program, false, reg++, offset + 8, 8, false);
                }
            }
        }
#endif
        InternalFlow flow = internal_statement(program, function->body);
        if (flow == INTERNAL_RETURNS) {
            continue;
        }
        if (flow == INTERNAL_CONTINUES && function->return_type == TYPE_VOID) {
            internal_return(program, -1);
            continue;
        }
        return false;
    }
    return true;
}
#endif
