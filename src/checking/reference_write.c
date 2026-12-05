#include "checking/reference_lifetime.h"

#include "common/arena.h"

static void record_write(ReferenceSummary *summary, int parameter, int offset, ReferenceOrigin source) {
    if (summary == NULL || source.parameters == NULL) {
        return;
    }
    for (const ReferenceParameter *origin = source.parameters; origin != NULL; origin = origin->next) {
        const ReferenceWrite *write = summary->writes;
        while (write != NULL && (write->parameter != parameter || write->offset != offset || write->interior != source.interior ||
               write->source->index != origin->index || write->source->kind != origin->kind ||
               write->source->offset != origin->offset)) {
            write = write->next;
        }
        if (write == NULL) {
            ReferenceWrite *added = arena_alloc(sizeof *added);
            *added = (ReferenceWrite){.parameter = parameter, .offset = offset, .interior = source.interior,
                                     .source = origin, .next = summary->writes};
            summary->writes = added;
        }
    }
}

ReferenceState reference_write(ReferenceCheck *check, ReferenceState state, ReferencePlace place,
                               const ReferenceParameter *parameters, int offset, ReferenceOrigin source,
                               const Expression *value, bool may_write) {
    for (const ReferenceParameter *target = parameters; target != NULL; target = target->next) {
        if (target->kind == REFERENCE_PARAMETER_VALUE || target->kind == REFERENCE_PARAMETER_STORAGE) {
            const Symbol *symbol = LIST_AT(check->function->parameters, Parameter, target->index)->symbol;
            if (check->report) {
                check_reference_output_escape(symbol, value, source.local);
            }
            record_write(check->summary, target->index, offset, source);
        }
    }
    if (place.symbol == NULL) {
        return state;
    }
    if (check->report && !check_reference_escape(place.symbol, value, source.local)) {
        return state;
    }
    place = reference_place_offset(place, offset);
    if (place.symbol->kind == SYMBOL_GLOBAL) {
        if (check->summary != NULL) {
            ReferenceOrigin retained = {.parameters = check->summary->retains};
            check->summary->retains = reference_union(retained, (ReferenceOrigin){.parameters = source.parameters}).parameters;
        }
        return state;
    }
    if (place.symbol->is_reference) {
        record_write(check->summary, place.symbol->parameter_number, place.offset, source);
        if (check->infer_heap_effects && source.allocation != NULL && source.parameters == NULL) {
            state = reference_replace_output(check, state, place);
        }
    }
    if (!check->infer_aliases) {
        return state;
    }
    const ReferenceBinding *binding = reference_binding(state, place.symbol);
    const ReferenceFact *facts = binding == NULL ? NULL : binding->facts;
    if (may_write || place.offset < 0) {
        for (const ReferenceFact *previous = facts; previous != NULL && previous->offset <= place.offset; previous = previous->next) {
            if (previous->offset == place.offset) {
                source = reference_union(previous->origin, source);
                break;
            }
        }
    }
    return reference_bind(state, place.symbol, reference_facts_put(facts, place.offset, source));
}
