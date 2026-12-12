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
        program->frame = ((function->locals.count + function->parameters.count) * 4 + 15) & ~15;
        internal_instruction(program, ENCODER_LABEL, pending->label, 0);
        if (arm64) {
            internal_instruction(program, ENCODER_PUSH, ENCODER_LINK_REGISTER, 0);
        }
        if (program->frame != 0) {
            internal_instruction(program, ENCODER_SUB_RSP, 0, (uint32_t)program->frame);
        }
        for (int parameter = 0; parameter < function->parameters.count; parameter++) {
            internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_ARM64_FIRST_ARGUMENT + parameter, (uint32_t)parameter * 4);
        }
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
