#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
bool internal_riscv64_drops(InternalProgram *program, const OwnerDrop *drop) {
    for (; drop != NULL; drop = drop->next) {
        const Shape *shape = drop->symbol->shape;
        int offset = internal_local(program, drop->symbol);
        if (offset < 0 || (!managed_array(shape) && shape->kind != TYPE_POINTER) || pointer_mode(shape) != POINTER_OWNED) {
            return false;
        }
        internal_riscv64_release(program, offset);
    }
    return true;
}
#endif
