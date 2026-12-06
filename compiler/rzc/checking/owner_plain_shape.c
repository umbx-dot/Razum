#include "checking/ownership.h"

bool owner_plain_shape(const Shape *shape) {
    if (shape->kind == TYPE_ARRAY) {
        return shape->count >= 0 && owner_plain_shape(shape->element);
    }
    if (shape->kind == TYPE_STRUCT) {
        for (int index = 0; index < shape->structure->fields.count; index++) {
            if (!owner_plain_shape(LIST_AT(shape->structure->fields, Field, index)->shape)) {
                return false;
            }
        }
        return true;
    }
    return shape->kind == TYPE_BOOL || is_numeric(shape->kind);
}
