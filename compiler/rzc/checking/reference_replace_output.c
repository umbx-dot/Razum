#include "checking/reference_lifetime.h"

ReferenceState reference_replace_output(ReferenceCheck *check, ReferenceState state, ReferencePlace place) {
    if (place.symbol == NULL || place.offset < 0 || !check->infer_aliases) {
        return state;
    }
    if (check->infer_heap_effects && place.symbol->is_reference) {
        ReferenceParameter replacement = {
            .index = place.symbol->parameter_number,
            .kind = REFERENCE_PARAMETER_CONTENTS,
            .offset = place.offset,
        };
        check->summary->replaces = reference_parameters_add(check->summary->replaces, &replacement);
    }
    const ReferenceBinding *binding = reference_binding(state, place.symbol);
    for (const ReferenceFact *fact = binding != NULL ? binding->facts : NULL;
         fact != NULL && fact->offset <= place.offset; fact = fact->next) {
        if (fact->offset == place.offset && (fact->origin.allocation != NULL || fact->origin.released)) {
            ReferenceOrigin origin = fact->origin;
            origin.allocation = NULL;
            origin.fresh = false;
            origin.prior_generation = false;
            origin.released = false;
            return reference_bind(state, place.symbol, reference_facts_put(binding->facts, place.offset, origin));
        }
    }
    return state;
}
