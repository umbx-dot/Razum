#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
void internal_riscv64_release(InternalProgram *program, int offset) {
    if (program->release_array_label == 0) {
        program->release_array_label = internal_label(program);
    }
    if (offset >= 0) {
        internal_instruction(program, ENCODER_RISCV64_LOAD_STACK64, ENCODER_RAX, (uint32_t)offset);
    }
    internal_call(program, program->release_array_label);
}
#endif
