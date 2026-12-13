#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
bool internal_arm64_drops(InternalProgram *program, const OwnerDrop *drop) {
    for (; drop != NULL; drop = drop->next) {
        int offset = internal_local(program, drop->symbol);
        const Shape *shape = drop->symbol->shape;
        if (offset < 0) {
            return false;
        }
        if (owned_record(shape)) {
            internal_arm64_record_owners(program, shape->structure, offset, false);
        } else if (pointer_mode(shape) == POINTER_OWNED) {
            internal_arm64_release(program, offset);
        } else {
            return false;
        }
    }
    return true;
}
#endif
