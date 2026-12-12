#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <stdlib.h>

#include "checking/checking.h"
#include "common/diagnostics.h"

TextBuffer emit_internal_program(const Program *program, TargetCPU cpu) {
    if (program->is_window_program) {
        return (TextBuffer){0};
    }
    InternalProgram lowered = {.label_count = ENCODER_FUNCTION_LABEL, .optimize = program->optimize,
                               .windows = program->target == TARGET_WINDOWS, .cpu = cpu};
    int main_label = internal_function_label(&lowered, find_function(program, "main"));
    internal_console_entry(&lowered, main_label, -1, -1);
    for (int index = 0; index < lowered.functions.count; index++) {
        const InternalFunction *pending = LIST_AT(lowered.functions, InternalFunction, index);
        const Function *function = pending->function;
        bool signature = function->return_type == TYPE_INT && function->parameters.count == 0;
#ifdef RAZUM_ARM64_ENCODER
        if (cpu == TARGET_CPU_ARM64 && index != 0) {
            signature = function->return_type == TYPE_VOID || internal_arm64_scalar(function->return_type);
            for (int parameter = 0; signature && parameter < function->parameters.count; parameter++) {
                signature = internal_arm64_scalar(LIST_AT(function->parameters, Parameter, parameter)->type);
            }
        }
#endif
        if (signature && function->body != NULL && function->locals.count <= 128 &&
            (cpu != TARGET_CPU_ARM64 || (!function->has_managed_values && function->parameters.count <= ENCODER_ARM64_ARGUMENTS))) {
            lowered.function = function;
            lowered.frame = ((function->locals.count + function->parameters.count) * 4 + 15) & ~15;
            internal_instruction(&lowered, ENCODER_LABEL, pending->label, 0);
            if (cpu == TARGET_CPU_ARM64) {
                internal_instruction(&lowered, ENCODER_PUSH, ENCODER_LINK_REGISTER, 0);
            }
            if (lowered.frame != 0) {
                internal_instruction(&lowered, ENCODER_SUB_RSP, 0, (uint32_t)lowered.frame);
            }
            for (int parameter = 0; parameter < function->parameters.count; parameter++) {
                internal_instruction(&lowered, ENCODER_STORE_STACK32, ENCODER_ARM64_FIRST_ARGUMENT + parameter, (uint32_t)parameter * 4);
            }
            InternalFlow flow = internal_statement(&lowered, function->body);
            if (flow == INTERNAL_RETURNS) {
                continue;
            }
            if (flow == INTERNAL_CONTINUES && function->return_type == TYPE_VOID) {
                internal_return(&lowered, -1);
                continue;
            }
        }
        free(lowered.instructions.data);
        free(lowered.data.data);
        return (TextBuffer){0};
    }
    if (lowered.writes) {
        if (lowered.windows) {
            internal_stdout_windows(&lowered);
        } else {
            internal_stdout(&lowered);
        }
    }
    TextBuffer image = internal_image(&lowered);
    free(lowered.instructions.data);
    free(lowered.data.data);
    if (image.data == NULL) {
        fatal_error("the internal encoder could not lay out the executable");
    }
    return image;
}
#endif
