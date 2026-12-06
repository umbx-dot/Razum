#include "checking/reference_lifetime.h"

#include "common/arena.h"

const ReferenceParameter *reference_parameters_add(const ReferenceParameter *list, const ReferenceParameter *parameter) {
    for (const ReferenceParameter *at = list; at != NULL; at = at->next) {
        if (at->index == parameter->index && at->kind == parameter->kind && at->offset == parameter->offset) {
            return list;
        }
    }
    ReferenceParameter *added = arena_alloc(sizeof *added);
    *added = *parameter;
    added->next = list;
    return added;
}

const ReferenceParameter *reference_parameters_union(const ReferenceParameter *first, const ReferenceParameter *second) {
    if (first == NULL) {
        return second;
    }
    if (first != second) {
        for (const ReferenceParameter *at = second; at != NULL; at = at->next) {
            first = reference_parameters_add(first, at);
        }
    }
    return first;
}

const ReferenceParameter *reference_parameters_release(const ReferenceParameter *released, const ReferenceParameter *incoming) {
    for (const ReferenceParameter *at = incoming; at != NULL; at = at->next) {
        if (at->kind != REFERENCE_PARAMETER_CONTENTS) {
            released = reference_parameters_add(released, at);
        }
    }
    return released;
}

ReferenceOrigin reference_union(ReferenceOrigin first, ReferenceOrigin second) {
    if (second.local != NULL && (first.local == NULL || first.local->scope_depth < second.local->scope_depth)) {
        first.local = second.local;
    }
    first.parameters = reference_parameters_union(first.parameters, second.parameters);
    first.nonheap &= second.nonheap;
    if (first.target.symbol != second.target.symbol || first.target.offset != second.target.offset) {
        first.target = (ReferencePlace){0};
    }
    if (first.allocation != second.allocation || first.prior_generation != second.prior_generation) {
        first.allocation = NULL;
        first.prior_generation = false;
    }
    first.fresh &= second.fresh;
    first.released |= second.released;
    first.interior &= second.interior;
    return first;
}
