#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
int internal_arm64_storage(const Shape *shape, bool reference) {
    if (internal_arm64_scalar(shape->kind)) {
        return type_info(shape->kind)->size;
    }
    if (shape->kind == TYPE_ARRAY) {
        int element = internal_arm64_storage(shape->element, false);
        if (element < 0 || pointer_mode(shape->element) != POINTER_RAW || owned_record(shape->element)) {
            return -1;
        }
        if (managed_array(shape)) {
            return 16;
        }
        if (reference) {
            return shape->count < 0 ? 16 : 8;
        }
        if (shape->count < 0 || (int64_t)shape->count * element > ENCODER_ARM64_FRAME_MAX) {
            return -1;
        }
        return shape->count * element;
    }
    if (shape->kind == TYPE_STRUCT && !owned_record(shape)) {
        for (int field = 0; field < shape->structure->fields.count; field++) {
            if (internal_arm64_storage(LIST_AT(shape->structure->fields, Field, field)->shape, false) < 0) {
                return -1;
            }
        }
        return reference ? 8 : shape_size(shape);
    }
    return -1;
}
#endif
