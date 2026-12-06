#include "checking/reference_lifetime.h"

ReferenceOrigin reference_read_place(ReferenceCheck *check, ReferenceState state, ReferencePlace place, int size) {
    if (place.symbol == NULL || place.symbol->kind == SYMBOL_GLOBAL ||
        !check->infer_aliases) {
        return (ReferenceOrigin){0};
    }
    const ReferenceBinding *binding = reference_binding(state, place.symbol);
    ReferenceOrigin result = {0};
    bool found = false;
    bool exact = false;
    if (binding != NULL) {
        for (const ReferenceFact *fact = binding->facts; fact != NULL; fact = fact->next) {
            if (place.offset >= 0 && fact->offset >= (int64_t)place.offset + size) {
                break;
            }
            if (fact->offset == -1 || fact->offset >= place.offset) {
                result = found ? reference_union(result, fact->origin) : fact->origin;
                found = true;
                exact |= fact->offset == place.offset;
            }
        }
    }
    if ((check->summary != NULL || state.checks_free) && !exact && place.symbol->is_reference && size == 1) {
        ReferenceOrigin incoming = reference_parameter(place.symbol, REFERENCE_PARAMETER_CONTENTS, place.offset);
        result = found ? reference_union(result, incoming) : incoming;
    }
    return result;
}
