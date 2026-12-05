#include "checking/reference_lifetime.h"

ReferenceOrigin reference_read(ReferenceCheck *check, ReferenceState state, const Expression *expression) {
    ReferencePlace place = reference_place(expression);
    int size = 1;
    if (place.offset < 0 && expression->kind == EXPRESSION_INDEX) {
        const Expression *array = expression->index.base;
        if (array->type == TYPE_ARRAY && array->shape->count > 0) {
            place = reference_place(array);
            size = shape_size(array->shape);
        }
    }
    return reference_read_place(check, state, place, size);
}
