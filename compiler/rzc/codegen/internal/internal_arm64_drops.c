#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
bool internal_arm64_drops(InternalProgram *program, const OwnerDrop *drop) {
    for (; drop != NULL; drop = drop->next) {
        int offset = internal_local(program, drop->symbol);
        const Shape *shape = drop->symbol->shape;
        if (offset < 0 || (shape->kind != TYPE_POINTER && !managed_array(shape)) || pointer_mode(shape) != POINTER_OWNED) {
            return false;
        }
        internal_arm64_release(program, offset);
    }
    return true;
}
#endif
