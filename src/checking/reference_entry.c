#include "checking/reference_lifetime.h"

ReferenceState reference_entry(const Function *function, bool checks_free) {
    ReferenceState state = {.reachable = true, .checks_free = checks_free};
    for (int index = 0; index < function->parameters.count; index++) {
        const Symbol *symbol = LIST_AT(function->parameters, Parameter, index)->symbol;
        if (tracks_reference(symbol->type) && !symbol->reference_exposed) {
            const ReferenceFact *fact = reference_facts_put(NULL, 0, reference_parameter(symbol, REFERENCE_PARAMETER_VALUE, 0));
            state = reference_bind(state, symbol, fact);
        }
    }
    return state;
}
