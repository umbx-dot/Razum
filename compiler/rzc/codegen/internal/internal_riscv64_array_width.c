#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
int internal_riscv64_array_width(const Shape *shape) {
    if (shape == NULL || shape->kind != TYPE_ARRAY || shape->element == NULL || shape->map_keys != NULL) {
        return 0;
    }
    ValueType type = shape->element->kind;
    if (is_integer(type) || is_floating(type) || type == TYPE_BOOL) {
        return type_info(type)->size;
    }
    int width = pointer_mode(shape->element) == POINTER_RAW && !owned_record(shape->element) ?
                internal_riscv64_storage(shape->element) : -1;
    return width > 0 ? width : 0;
}
#endif
