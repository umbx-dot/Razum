#include "checking/reference_lifetime.h"

static const ReferenceFact *formal_contents(ReferenceCheck *check, ReferenceState state, ReferencePlace place,
                                             const Shape *shape, const ReferenceFact *facts, int offset) {
    if (!reference_shape_has_slots(shape)) {
        return facts;
    }
    if (tracks_reference(shape->kind)) {
        return reference_facts_put(facts, offset, reference_read_place(check, state, place, 1));
    }
    if (shape->kind == TYPE_STRUCT) {
        for (int index = 0; index < shape->structure->fields.count; index++) {
            const Field *field = LIST_AT(shape->structure->fields, Field, index);
            facts = formal_contents(check, state, reference_place_offset(place, field->offset),
                                    field->shape, facts, offset + field->offset);
        }
    } else if (shape->kind == TYPE_ARRAY && shape->count > 0) {
        int width = shape_size(shape->element);
        if (shape_size(shape) > 512 || place.offset < 0) {
            ReferenceOrigin origin = reference_parameter(place.symbol, REFERENCE_PARAMETER_CONTENTS, -1);
            if (facts != NULL && facts->offset < 0) {
                origin = reference_union(facts->origin, origin);
            }
            return reference_facts_put(facts, -1, origin);
        }
        for (int index = 0; index < shape->count; index++) {
            int position = index * width;
            facts = formal_contents(check, state, reference_place_offset(place, position),
                                    shape->element, facts, offset + position);
        }
    }
    return facts;
}

static const ReferenceFact *read_contents(ReferenceCheck *check, ReferenceState state, const Shape *shape,
                                          const Expression *value, const ReferenceFact *facts, int offset) {
    if (tracks_reference(shape->kind)) {
        return reference_facts_put(facts, offset, reference_value(check, state, value));
    }
    const Shape *element_shape = shape;
    while (element_shape->kind == TYPE_ARRAY) {
        element_shape = element_shape->element;
    }
    if (element_shape->kind != TYPE_STRUCT && !tracks_reference(element_shape->kind)) {
        return facts;
    }
    if (value->kind == EXPRESSION_LIST) {
        for (int index = value->list.count; index-- > 0;) {
            const Field *field = shape->kind == TYPE_STRUCT ? LIST_AT(shape->structure->fields, Field, index) : NULL;
            const Shape *element = field != NULL ? field->shape : shape->element;
            int position = field != NULL ? field->offset : index * shape_size(element);
            facts = read_contents(check, state, element, LIST_AT(value->list, Expression, index), facts, offset + position);
        }
    } else {
        ReferencePlace place = reference_place(value);
        if (place.symbol != NULL && place.offset >= 0) {
            if (check->summary != NULL && place.symbol->is_reference) {
                return formal_contents(check, state, place, shape, facts, offset);
            }
            const ReferenceBinding *binding = reference_binding(state, place.symbol);
            if (binding != NULL) {
                const ReferenceFact *copied = reference_facts_range(binding->facts, place.offset, shape_size(shape));
                if (binding->facts != NULL && binding->facts->offset < 0) {
                    copied = reference_facts_put(copied, -1, binding->facts->origin);
                }
                if (facts == NULL && offset == 0) {
                    return copied;
                }
                facts = reference_facts_replace(facts, offset, shape_size(shape), copied);
            }
        }
    }
    return facts;
}

const ReferenceFact *reference_contents(ReferenceCheck *check, ReferenceState state, const Shape *shape, const Expression *value) {
    return value == NULL ? NULL : read_contents(check, state, shape, value, NULL, 0);
}
