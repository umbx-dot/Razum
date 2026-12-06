#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <stdlib.h>

#include "checking/checking.h"
#include "common/diagnostics.h"

TextBuffer emit_internal_program(const Program *program) {
    if (program->is_window_program) {
        return (TextBuffer){0};
    }
    InternalProgram lowered = {.label_count = ENCODER_FUNCTION_LABEL, .optimize = program->optimize, .windows = program->target == TARGET_WINDOWS};
    int main_label = internal_function_label(&lowered, find_function(program, "main"));
    internal_console_entry(&lowered, main_label, -1, -1);
    for (int index = 0; index < lowered.functions.count; index++) {
        const InternalFunction *pending = LIST_AT(lowered.functions, InternalFunction, index);
        const Function *function = pending->function;
        if (function->return_type == TYPE_INT && function->parameters.count == 0 &&
            function->body != NULL && function->locals.count <= 128) {
            lowered.function = function;
            lowered.frame = (function->locals.count * 4 + 15) & ~15;
            internal_instruction(&lowered, ENCODER_LABEL, pending->label, 0);
            if (lowered.frame != 0) {
                internal_instruction(&lowered, ENCODER_SUB_RSP, 0, (uint32_t)lowered.frame);
            }
            if (internal_statement(&lowered, function->body) == INTERNAL_RETURNS) {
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
