#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
void internal_arm64_release(InternalProgram *program, int offset) {
    if (program->release_array_label == 0) {
        program->release_array_label = internal_label(program);
    }
    if (offset >= 0) {
        internal_arm64_stack(program, true, ENCODER_RAX, offset, 8, false);
    }
    internal_call(program, program->release_array_label);
}
#endif
