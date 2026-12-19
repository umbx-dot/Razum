#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
int internal_riscv64_storage(const Shape *shape) {
    if (shape == NULL) {
        return -1;
    }
    if (managed_array(shape)) {
        return internal_riscv64_array_width(shape) != 0 ? 16 : -1;
    }
    if (shape->kind != TYPE_POINTER && pointer_mode(shape) != POINTER_RAW) {
        return -1;
    }
    if (shape->kind == TYPE_ARRAY) {
        int width = internal_riscv64_storage(shape->element);
        return width > 0 && shape->map_keys == NULL && pointer_mode(shape->element) == POINTER_RAW &&
               !owned_record(shape->element) && shape->count >= 0 && shape->count <= ENCODER_RISCV64_FRAME_MAX / width ?
               width * shape->count : -1;
    }
    if (shape->kind == TYPE_STRUCT) {
        if (shape->structure == NULL) {
            return -1;
        }
        for (int index = 0; index < shape->structure->fields.count; index++) {
            const Field *field = LIST_AT(shape->structure->fields, Field, index);
            if (internal_riscv64_storage(field->shape) < 0) {
                return -1;
            }
        }
        int size = shape->structure->size;
        return size >= 0 && size <= ENCODER_RISCV64_FRAME_MAX ? size : -1;
    }
    return internal_riscv64_scalar(shape->kind) || is_floating(shape->kind) ? type_info(shape->kind)->size : -1;
}
#endif
