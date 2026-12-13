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
    if (!internal_lower_functions(&lowered, true)) {
        free(lowered.instructions.data);
        free(lowered.data.data);
        free(lowered.writable.data);
        free(lowered.globals.items);
        return (TextBuffer){0};
    }
    if (lowered.writes) {
        if (lowered.windows) {
            internal_stdout_windows(&lowered);
        } else {
            internal_stdout(&lowered);
        }
    }
    if (lowered.decimal_label != 0) {
        internal_instruction(&lowered, ENCODER_LABEL, lowered.decimal_label, 0);
        internal_instruction(&lowered, ENCODER_ARM64_PRINT_DECIMAL, ENCODER_WRITE_LABEL, 0);
    }
#ifdef RAZUM_ARM64_ENCODER
    internal_arm64_traps(&lowered);
#endif
    TextBuffer image = internal_image(&lowered);
    free(lowered.instructions.data);
    free(lowered.data.data);
    free(lowered.writable.data);
    free(lowered.globals.items);
    if (image.data == NULL) {
        fatal_error("the internal encoder could not lay out the executable");
    }
    return image;
}
#endif
