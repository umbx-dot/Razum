#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
void internal_arm64_runtime(InternalProgram *program) {
    if (program->divide_fault_label != 0) {
        internal_instruction(program, ENCODER_LABEL, program->divide_fault_label, 0);
        internal_instruction(program, ENCODER_ARM64_DIVIDE_FAULT, 0, 0);
    }
    if (program->bounds_fault_label != 0) {
        internal_instruction(program, ENCODER_LABEL, program->bounds_fault_label, 0);
        internal_instruction(program, ENCODER_ARM64_BOUNDS_FAULT, 0, 0);
    }
    if (program->allocate_array_label != 0) {
        internal_instruction(program, ENCODER_LABEL, program->allocate_array_label, 0);
        internal_instruction(program, ENCODER_ARM64_ALLOCATE_ARRAY, 0, 0);
    }
    if (program->release_array_label != 0) {
        internal_instruction(program, ENCODER_LABEL, program->release_array_label, 0);
        internal_instruction(program, ENCODER_ARM64_RELEASE_ARRAY, 0, 0);
    }
    if (program->find_byte_label != 0) {
        internal_instruction(program, ENCODER_LABEL, program->find_byte_label, 0);
        internal_instruction(program, ENCODER_ARM64_FIND_BYTE, 0, 0);
    }
}
#endif
