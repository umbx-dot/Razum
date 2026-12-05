#include "checking/reference_lifetime.h"

static ReferenceState join_symbol(ReferenceState result, ReferenceState second, const Symbol *symbol) {
    const ReferenceBinding *incoming = reference_binding(second, symbol);
    const ReferenceFact *second_facts = incoming != NULL ? incoming->facts : NULL;
    if (second_facts == NULL && !result.checks_free) {
        return result;
    }
    const ReferenceBinding *before = reference_binding(result, symbol);
    const ReferenceFact *first_facts = before != NULL ? before->facts : NULL;
    const ReferenceFact *facts = reference_facts_union(first_facts, second_facts);
    if (result.checks_free) {
        facts = reference_facts_confirm_origins(facts, first_facts, second_facts);
        if (facts == first_facts) {
            return result;
        }
    }
    return reference_bind(result, symbol, facts);
}

ReferenceState reference_join(ReferenceState first, ReferenceState second, ReferenceState base) {
    if (!first.reachable) {
        return second;
    }
    if (!second.reachable || (first.head == second.head && first.released_parameters == second.released_parameters)) {
        return first;
    }
    ReferenceState result = first;
    if (second.released_parameters != NULL) {
        result.released_parameters = reference_parameters_union(first.released_parameters, second.released_parameters);
    }
    if (first.head == second.head) {
        return result;
    }
    for (const ReferenceBinding *at = first.head; at != NULL && at != base.head; at = at->previous) {
        if (at == reference_binding(first, at->symbol)) {
            result = join_symbol(result, second, at->symbol);
        }
    }
    for (const ReferenceBinding *at = second.head; at != NULL && at != base.head; at = at->previous) {
        if (at == reference_binding(second, at->symbol) &&
            reference_binding(first, at->symbol) == reference_binding(base, at->symbol)) {
            result = join_symbol(result, second, at->symbol);
        }
    }
    return result;
}
