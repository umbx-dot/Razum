#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
int internal_riscv64_array_width(const Shape *shape) {
    if (shape == NULL || shape->kind != TYPE_ARRAY || shape->element == NULL || shape->map_keys != NULL) {
        return 0;
    }
    ValueType type = shape->element->kind;
    return internal_riscv64_wide(type) || type == TYPE_DOUBLE ? 8 : type == TYPE_INT || type == TYPE_UINT || type == TYPE_FLOAT ? 4 : 0;
}
#endif
