#include "checking/reference_lifetime.h"

#include "common/arena.h"

static const ReferenceFact *fact(int offset, ReferenceOrigin origin, const ReferenceFact *next) {
    ReferenceFact *created = arena_alloc(sizeof *created);
    *created = (ReferenceFact){.offset = offset, .origin = origin, .next = next};
    return created;
}

static const ReferenceFact **append(const ReferenceFact **tail, int offset, ReferenceOrigin origin) {
    ReferenceFact *created = arena_alloc(sizeof *created);
    *created = (ReferenceFact){.offset = offset, .origin = origin};
    *tail = created;
    return &created->next;
}

static bool same_origin(ReferenceOrigin first, ReferenceOrigin second) {
    return first.local == second.local && first.parameters == second.parameters && first.nonheap == second.nonheap &&
           first.target.symbol == second.target.symbol && first.target.offset == second.target.offset &&
           first.allocation == second.allocation && first.fresh == second.fresh && first.prior_generation == second.prior_generation &&
           first.released == second.released && first.interior == second.interior;
}

static bool empty_origin(ReferenceOrigin origin) {
    return origin.local == NULL && origin.parameters == NULL && !origin.nonheap && origin.target.symbol == NULL &&
           origin.allocation == NULL && !origin.fresh && !origin.released && !origin.interior;
}

const ReferenceFact *reference_facts_put(const ReferenceFact *facts, int offset, ReferenceOrigin origin) {
    bool empty = empty_origin(origin);
    if (facts == NULL || facts->offset > offset) {
        return empty ? facts : fact(offset, origin, facts);
    }
    if (facts->offset == offset) {
        if (empty) {
            return facts->next;
        }
        return same_origin(origin, facts->origin) ? facts : fact(offset, origin, facts->next);
    }
    const ReferenceFact *tail = reference_facts_put(facts->next, offset, origin);
    return tail == facts->next ? facts : fact(facts->offset, facts->origin, tail);
}

const ReferenceFact *reference_facts_replace(const ReferenceFact *facts, int start, int size, const ReferenceFact *contents) {
    if (contents != NULL && contents->offset < 0) {
        ReferenceOrigin wildcard = contents->origin;
        if (facts != NULL && facts->offset < 0) {
            wildcard = reference_union(facts->origin, wildcard);
        }
        facts = reference_facts_put(facts, -1, wildcard);
        contents = contents->next;
    }
    const ReferenceFact *suffix = facts;
    while (suffix != NULL && suffix->offset < start) {
        suffix = suffix->next;
    }
    const ReferenceFact *removed = suffix;
    while (suffix != NULL && suffix->offset < (int64_t)start + size) {
        suffix = suffix->next;
    }
    if (contents == NULL && removed == suffix) {
        return facts;
    }
    if (facts == removed && start == 0 && suffix == NULL) {
        return contents;
    }
    const ReferenceFact *result = NULL;
    const ReferenceFact **tail = &result;
    for (const ReferenceFact *at = facts; at != removed; at = at->next) {
        tail = append(tail, at->offset, at->origin);
    }
    for (const ReferenceFact *at = contents; at != NULL; at = at->next) {
        tail = append(tail, start + at->offset, at->origin);
    }
    *tail = suffix;
    return result;
}

const ReferenceFact *reference_facts_range(const ReferenceFact *facts, int start, int size) {
    while (facts != NULL && facts->offset < start) {
        facts = facts->next;
    }
    if (start == 0) {
        const ReferenceFact *end = facts;
        while (end != NULL && end->offset < size) {
            end = end->next;
        }
        if (end == NULL) {
            return facts;
        }
    }
    const ReferenceFact *result = NULL;
    const ReferenceFact **tail = &result;
    for (const ReferenceFact *at = facts; at != NULL && at->offset < (int64_t)start + size; at = at->next) {
        tail = append(tail, at->offset - start, at->origin);
    }
    return result;
}

const ReferenceFact *reference_facts_union(const ReferenceFact *first, const ReferenceFact *second) {
    if (first == NULL || first == second) {
        return second;
    }
    const ReferenceFact *result = NULL;
    const ReferenceFact **tail = &result;
    const ReferenceFact *left = first;
    bool changed = false;
    for (const ReferenceFact *right = second; right != NULL; right = right->next) {
        while (left != NULL && left->offset < right->offset) {
            if (changed) {
                tail = append(tail, left->offset, left->origin);
            }
            left = left->next;
        }
        bool same_offset = left != NULL && left->offset == right->offset;
        ReferenceOrigin origin = same_offset ? reference_union(left->origin, right->origin) : right->origin;
        if (!changed && (!same_offset || !same_origin(left->origin, origin))) {
            for (const ReferenceFact *at = first; at != left; at = at->next) {
                tail = append(tail, at->offset, at->origin);
            }
            changed = true;
        }
        if (changed) {
            tail = append(tail, right->offset, origin);
        }
        if (same_offset) {
            left = left->next;
        }
    }
    *tail = left;
    return changed ? result : first;
}

const ReferenceFact *reference_facts_confirm_origins(const ReferenceFact *merged, const ReferenceFact *first,
                                                     const ReferenceFact *second) {
    if (merged == NULL || first == second) {
        return merged;
    }
    const ReferenceFact *original = first;
    const ReferenceFact *result = NULL;
    const ReferenceFact **tail = &result;
    bool changed = false;
    for (const ReferenceFact *at = merged; at != NULL; at = at->next) {
        ReferenceOrigin origin = at->origin;
        if (origin.nonheap || origin.fresh || origin.allocation != NULL) {
            while (first != NULL && first->offset < at->offset) {
                first = first->next;
            }
            while (second != NULL && second->offset < at->offset) {
                second = second->next;
            }
            bool present = first != NULL && first->offset == at->offset && second != NULL && second->offset == at->offset;
            origin.nonheap = present && origin.nonheap;
            origin.fresh = present && origin.fresh;
            if (!present) {
                origin.allocation = NULL;
                origin.prior_generation = false;
            }
        }
        if (!changed && !same_origin(origin, at->origin)) {
            for (const ReferenceFact *prefix = merged; prefix != at; prefix = prefix->next) {
                tail = append(tail, prefix->offset, prefix->origin);
            }
            changed = true;
        }
        if (changed && !empty_origin(origin)) {
            tail = append(tail, at->offset, origin);
        }
    }
    if (!changed) {
        return merged;
    }
    const ReferenceFact *left = original;
    const ReferenceFact *right = result;
    while (left != NULL && right != NULL && left->offset == right->offset && same_origin(left->origin, right->origin)) {
        left = left->next;
        right = right->next;
    }
    return left == right ? original : result;
}

static ReferenceOrigin update_generation(ReferenceOrigin origin, ReferenceOrigin generation, bool advance) {
    if (origin.allocation == generation.allocation) {
        if (advance) {
            if (origin.prior_generation) {
                origin.allocation = NULL;
                origin.fresh = false;
                origin.prior_generation = false;
            } else {
                origin.prior_generation = true;
            }
        } else if (origin.prior_generation == generation.prior_generation) {
            origin.released = true;
        }
    }
    return origin;
}

const ReferenceFact *reference_facts_update_allocation(const ReferenceFact *facts, ReferenceOrigin generation, bool advance) {
    const ReferenceFact *result = NULL;
    const ReferenceFact **tail = &result;
    for (const ReferenceFact *at = facts; at != NULL; at = at->next) {
        ReferenceOrigin origin = update_generation(at->origin, generation, advance);
        if (result == NULL && !same_origin(origin, at->origin)) {
            for (const ReferenceFact *prefix = facts; prefix != at; prefix = prefix->next) {
                tail = append(tail, prefix->offset, prefix->origin);
            }
            tail = append(tail, at->offset, origin);
        } else if (result != NULL) {
            tail = append(tail, at->offset, origin);
        }
    }
    return result == NULL ? facts : result;
}
