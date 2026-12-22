#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
int internal_linux32_alignment(const Shape *shape) {
    if (shape == NULL) {
        return 0;
    }
    if (managed_array(shape)) {
        return 4;
    }
    if (shape->kind == TYPE_ARRAY) {
        return internal_linux32_alignment(shape->element);
    }
    if (shape->kind == TYPE_STRUCT) {
        if (shape->structure == NULL) {
            return 0;
        }
        int best = 1;
        for (int index = 0; index < shape->structure->fields.count; index++) {
            const Field *field = LIST_AT(shape->structure->fields, Field, index);
            int align = internal_linux32_alignment(field->shape);
            if (align <= 0) {
                return 0;
            }
            if (align > best) {
                best = align;
            }
        }
        return best;
    }
    int width = internal_linux32_width(shape->kind);
    return width > 4 ? 4 : width;
}

int internal_linux32_array_width(const Shape *shape) {
    if (shape == NULL || shape->kind != TYPE_ARRAY || shape->element == NULL ||
        pointer_mode(shape->element) != POINTER_RAW || owned_record(shape->element)) {
        return 0;
    }
    int width = internal_linux32_storage(shape->element);
    return width > 0 ? width : 0;
}

int internal_linux32_storage(const Shape *shape) {
    if (shape == NULL) {
        return -1;
    }
    if (managed_array(shape)) {
        return internal_linux32_array_width(shape) > 0 ? 8 : -1;
    }
    if (shape->kind != TYPE_POINTER && pointer_mode(shape) != POINTER_RAW) {
        return -1;
    }
    if (shape->kind == TYPE_ARRAY) {
        int width = internal_linux32_array_width(shape);
        return width > 0 && shape->count >= 0 && shape->count <= ENCODER_LINUX32_FRAME_MAX / width ?
               width * shape->count : -1;
    }
    if (shape->kind == TYPE_STRUCT) {
        if (shape->structure == NULL) {
            return -1;
        }
        int offset = 0;
        int best = 1;
        for (int index = 0; index < shape->structure->fields.count; index++) {
            const Field *field = LIST_AT(shape->structure->fields, Field, index);
            int size = internal_linux32_storage(field->shape);
            int align = internal_linux32_alignment(field->shape);
            if (size < 0 || align <= 0) {
                return -1;
            }
            int aligned = (offset + align - 1) & ~(align - 1);
            if (size > ENCODER_LINUX32_FRAME_MAX - aligned) {
                return -1;
            }
            offset = aligned + size;
            if (align > best) {
                best = align;
            }
        }
        int total = (offset + best - 1) & ~(best - 1);
        return total <= ENCODER_LINUX32_FRAME_MAX ? total : -1;
    }
    if (internal_linux32_scalar(shape->kind)) {
        int width = internal_linux32_width(shape->kind);
        return width > 0 ? width : -1;
    }
    return -1;
}

int internal_linux32_field_offset(const StructType *structure, const Field *target) {
    if (structure == NULL || target == NULL) {
        return -1;
    }
    int offset = 0;
    for (int index = 0; index < structure->fields.count; index++) {
        const Field *field = LIST_AT(structure->fields, Field, index);
        int size = internal_linux32_storage(field->shape);
        int align = internal_linux32_alignment(field->shape);
        if (size < 0 || align <= 0) {
            return -1;
        }
        offset = (offset + align - 1) & ~(align - 1);
        if (field == target) {
            return offset;
        }
        offset += size;
    }
    return -1;
}
#endif
