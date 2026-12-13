#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
void internal_arm64_record_owners(InternalProgram *program, const StructType *structure, int offset, bool clear) {
    for (int index = structure->fields.count - 1; index >= 0; index--) {
        const Field *field = LIST_AT(structure->fields, Field, index);
        int at = offset + field->offset;
        if (owned_record(field->shape)) {
            internal_arm64_record_owners(program, field->shape->structure, at, clear);
        } else if (pointer_mode(field->shape) == POINTER_OWNED) {
            if (clear) {
                internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
                internal_arm64_stack(program, false, ENCODER_RAX, at, 8, false);
            } else {
                internal_arm64_release(program, at);
            }
        }
    }
}
#endif
