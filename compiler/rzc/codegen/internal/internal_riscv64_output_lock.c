#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
#include "checking/checking.h"
#include "common/diagnostics.h"

void internal_riscv64_output_lock(InternalProgram *program, bool acquire, bool preserve) {
    if (!program->arm64_sync_output) {
        return;
    }
    int *label = &program->arm64_output_labels[acquire];
    if (*label == 0) {
        const Function *function = find_function(program->runtime_libraries, acquire ? "arm64_lock_output" : "arm64_unlock_output");
        if (function == NULL) {
            fatal_error("cannot load the RISC-V output mutex");
        }
        *label = internal_function_label(program, function);
    }
    if (preserve) {
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_PUSH, ENCODER_RSI, 0);
        internal_instruction(program, ENCODER_PUSH, ENCODER_RDX, 0);
    }
    internal_call(program, *label);
    if (preserve) {
        internal_instruction(program, ENCODER_POP, ENCODER_RDX, 0);
        internal_instruction(program, ENCODER_POP, ENCODER_RSI, 0);
        internal_instruction(program, ENCODER_POP, ENCODER_RAX, 0);
    }
}
#endif
