#include "checking/reference_lifetime.h"

ReferenceState reference_store(ReferenceCheck *check, ReferenceState state, ReferencePlace place,
                               const Shape *shape, const Expression *value) {
    if (place.symbol == NULL || (!tracks_reference(shape->kind) && !is_aggregate(shape->kind))) {
        return state;
    }
    const ReferenceFact *contents = reference_contents(check, state, shape, value);
    if (place.symbol->is_reference || place.symbol->kind == SYMBOL_GLOBAL) {
        if (check->infer_heap_effects && place.symbol->is_reference && tracks_reference(shape->kind) &&
            value != NULL && value->kind == EXPRESSION_INT && value->type == TYPE_POINTER && value->shape == NULL) {
            state = reference_replace_output(check, state, place);
        }
        for (const ReferenceFact *fact = contents; fact != NULL; fact = fact->next) {
            state = reference_write(check, state, place, NULL, fact->offset, fact->origin, value, false);
        }
        return state;
    }
    if (check->report && value != NULL) {
        const Symbol *root = NULL;
        for (const ReferenceFact *fact = contents; fact != NULL; fact = fact->next) {
            if (fact->origin.local != NULL && (root == NULL || fact->origin.local->scope_depth > root->scope_depth)) {
                root = fact->origin.local;
            }
        }
        if (!check_reference_escape(place.symbol, value, root)) {
            contents = NULL;
        }
    }
    if (!check->infer_aliases || (place.symbol->reference_exposed && reference_binding(state, place.symbol) == NULL)) {
        return state;
    }
    int size = shape_size(shape);
    if (place.offset < 0 || (int64_t)place.offset + size > INT32_MAX) {
        return reference_bind(state, place.symbol, NULL);
    }
    const ReferenceBinding *previous = reference_binding(state, place.symbol);
    if (place.offset == 0 && shape == place.symbol->shape) {
        return reference_bind(state, place.symbol, contents);
    }
    const ReferenceFact *combined = reference_facts_replace(previous != NULL ? previous->facts : NULL,
                                                           place.offset, size, contents);
    return reference_bind(state, place.symbol, combined);
}
