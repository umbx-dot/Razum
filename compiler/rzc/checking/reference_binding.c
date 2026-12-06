#include "checking/reference_lifetime.h"

#include "common/arena.h"

const ReferenceBinding *reference_binding(ReferenceState state, const Symbol *symbol) {
    for (const ReferenceBinding *at = state.head; at != NULL; at = at->previous) {
        if (at->symbol == symbol) {
            return at;
        }
    }
    return NULL;
}

ReferenceState reference_bind(ReferenceState state, const Symbol *symbol, const ReferenceFact *facts) {
    const ReferenceBinding *previous = reference_binding(state, symbol);
    if (previous != NULL && previous->facts == facts) {
        return state;
    }
    if (previous == NULL && facts == NULL && symbol->kind != SYMBOL_PARAMETER) {
        return state;
    }
    ReferenceBinding *binding = arena_alloc(sizeof *binding);
    *binding = (ReferenceBinding){.symbol = symbol, .facts = facts, .previous = state.head};
    state.head = binding;
    return state;
}
