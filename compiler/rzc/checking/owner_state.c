#include "checking/ownership.h"

#include <string.h>

#include "common/arena.h"

OwnerState owner_copy(const Ownership *check, OwnerState state) {
    if (!state.reachable || check->count == 0) {
        return state;
    }
    unsigned char *values = arena_alloc((size_t)check->count);
    memcpy(values, state.values, (size_t)check->count);
    return (OwnerState){.values = values, .reachable = true};
}

bool owner_same(const Ownership *check, OwnerState first, OwnerState second) {
    return first.reachable == second.reachable &&
           (!first.reachable || first.values == second.values || check->count == 0 ||
            memcmp(first.values, second.values, (size_t)check->count) == 0);
}

OwnerState owner_merge(const Ownership *check, OwnerState first, OwnerState second) {
    if (!first.reachable) {
        return second;
    }
    if (!second.reachable || owner_same(check, first, second)) {
        return first;
    }
    OwnerState joined = owner_copy(check, first);
    for (int index = 0; index < check->count; index++) {
        joined.values[index] |= second.values[index];
    }
    return joined;
}
