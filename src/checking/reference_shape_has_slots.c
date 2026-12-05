#include "checking/reference_lifetime.h"

bool reference_shape_has_slots(const Shape *shape) {
    if (shape->kind == TYPE_ARRAY) {
        return reference_shape_has_slots(shape->element);
    }
    if (shape->kind == TYPE_STRUCT) {
        for (int index = 0; index < shape->structure->fields.count; index++) {
            const Field *field = LIST_AT(shape->structure->fields, Field, index);
            if (reference_shape_has_slots(field->shape)) {
                return true;
            }
        }
        return false;
    }
    return tracks_reference(shape->kind);
}
