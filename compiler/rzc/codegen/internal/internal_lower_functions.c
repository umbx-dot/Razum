#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
bool internal_lower_functions(InternalProgram *program, bool console) {
    bool arm64 = program->cpu == TARGET_CPU_ARM64;
    for (int index = 0; index < program->functions.count; index++) {
        const InternalFunction *pending = LIST_AT(program->functions, InternalFunction, index);
        const Function *function = pending->function;
        bool signature = function->return_type == TYPE_INT && function->parameters.count == 0;
#ifdef RAZUM_ARM64_ENCODER
        if (arm64 && (!console || index != 0)) {
            signature = function->return_type == TYPE_VOID || internal_arm64_scalar(function->return_type);
            for (int parameter = 0; signature && parameter < function->parameters.count; parameter++) {
                signature = internal_arm64_scalar(LIST_AT(function->parameters, Parameter, parameter)->type);
            }
        }
#else
        (void)console;
#endif
        if (!signature || function->body == NULL || function->locals.count > 128 ||
            (arm64 && (function->has_managed_values || function->parameters.count > ENCODER_ARM64_ARGUMENTS))) {
            return false;
        }
        program->function = function;
        program->frame = (function->locals.count * 4 + 15) & ~15;
#ifdef RAZUM_ARM64_ENCODER
        if (arm64) {
            program->frame = internal_arm64_slot(function, NULL);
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
            for (int index = 0; index < function->parameters.count; index++) {
                const Parameter *parameter = LIST_AT(function->parameters, Parameter, index);
                int offset = internal_arm64_slot(function, parameter->symbol);
                internal_instruction_extra(program, ENCODER_ARM64_STORE_STACK, ENCODER_ARM64_FIRST_ARGUMENT + index,
                                           (uint32_t)offset, (uint32_t)type_info(parameter->type)->size);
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
