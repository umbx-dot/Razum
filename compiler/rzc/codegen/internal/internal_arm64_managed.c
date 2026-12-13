#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
bool internal_arm64_managed(const Function *function) {
    for (int index = 0; index < function->declared.count; index++) {
        const Shape *shape = LIST_AT(function->declared, Symbol, index)->shape;
        if ((pointer_mode(shape) != POINTER_RAW && !managed_array(shape) &&
             (shape->kind != TYPE_POINTER || internal_arm64_storage(shape->element, false) < 0)) ||
            owned_record(shape)) {
            return false;
        }
    }
    return true;
}
#endif
