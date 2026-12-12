#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
void internal_arm64_divide_fault(InternalProgram *program) {
    if (program->divide_fault_label != 0) {
        internal_instruction(program, ENCODER_LABEL, program->divide_fault_label, 0);
        internal_instruction(program, ENCODER_ARM64_DIVIDE_FAULT, 0, 0);
    }
}
#endif
