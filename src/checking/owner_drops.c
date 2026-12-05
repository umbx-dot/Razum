#include "checking/ownership.h"

#include "common/arena.h"

const OwnerDrop *owner_scope(Ownership *check, const Symbol *symbol) {
    OwnerDrop *local = arena_alloc(sizeof *local);
    *local = (OwnerDrop){.symbol = symbol, .next = check->locals};
    check->locals = local;
    return local;
}

const OwnerDrop *owner_drops(Ownership *check, OwnerState state, const OwnerDrop *base) {
    if (!check->report || !state.reachable) {
        return NULL;
    }
    const OwnerDrop *result = NULL;
    const OwnerDrop **tail = &result;
    for (const OwnerDrop *local = check->locals; local != base && local != NULL; local = local->next) {
        if ((state.values[local->symbol->owner_index] & OWNER_LIVE) != 0) {
            OwnerDrop *drop = arena_alloc(sizeof *drop);
            *drop = (OwnerDrop){.symbol = local->symbol};
            *tail = drop;
            tail = &drop->next;
        }
    }
    return result;
}
