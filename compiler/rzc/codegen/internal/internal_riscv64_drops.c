#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
bool internal_riscv64_drops(InternalProgram *program, const OwnerDrop *drop) {
    for (; drop != NULL; drop = drop->next) {
        const Shape *shape = drop->symbol->shape;
        int offset = internal_local(program, drop->symbol);
        if (offset < 0) {
            return false;
        }
        if (owned_record(shape)) {
            internal_riscv64_record_owners(program, shape->structure, offset, false);
        } else if ((managed_array(shape) || shape->kind == TYPE_POINTER) && pointer_mode(shape) == POINTER_OWNED) {
            internal_riscv64_release(program, offset);
        } else {
            return false;
        }
    }
    return true;
}
#endif
