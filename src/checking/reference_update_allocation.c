#include "checking/reference_lifetime.h"

ReferenceState reference_update_allocation(ReferenceState state, ReferenceOrigin generation, bool advance) {
    if (generation.allocation == NULL) {
        return state;
    }
    ReferenceState result = state;
    for (const ReferenceBinding *binding = state.head; binding != NULL; binding = binding->previous) {
        if (binding != reference_binding(state, binding->symbol)) {
            continue;
        }
        const ReferenceFact *facts = reference_facts_update_allocation(binding->facts, generation, advance);
        if (facts != binding->facts) {
            result = reference_bind(result, binding->symbol, facts);
        }
    }
    return result;
}
