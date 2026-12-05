#include "checking/reference_lifetime.h"

void reference_watch_summary(ReferenceSummary *caller, ReferenceSummary *target) {
    if (caller == NULL) {
        return;
    }
    for (int index = 0; index < target->callers.count; index++) {
        if (target->callers.items[index] == caller) {
            return;
        }
    }
    list_push(&target->callers, caller);
}
