#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
void internal_riscv64_record_owners(InternalProgram *program, const StructType *structure, int offset, bool clear) {
    for (int index = structure->fields.count - 1; index >= 0; index--) {
        const Field *field = LIST_AT(structure->fields, Field, index);
        int at = offset + field->offset;
        if (owned_record(field->shape)) {
            internal_riscv64_record_owners(program, field->shape->structure, at, clear);
        } else if (pointer_mode(field->shape) == POINTER_OWNED) {
            if (clear) {
                internal_instruction(program, ENCODER_STORE_STACK64, ENCODER_RISCV64_ZERO, (uint32_t)at);
                if (managed_array(field->shape)) {
                    internal_instruction(program, ENCODER_STORE_STACK64, ENCODER_RISCV64_ZERO, (uint32_t)at + 8);
                }
            } else {
                internal_riscv64_release(program, at);
            }
        }
    }
}
#endif
