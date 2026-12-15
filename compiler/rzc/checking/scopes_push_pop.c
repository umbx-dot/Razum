#include "checking/checking.h"

void scopes_push(Scopes *scopes) {
    scopes->depth++;
}

static void pop_entry(Scopes *scopes) {
    ScopeEntry *entry = LIST_AT(scopes->entries, ScopeEntry, --scopes->entries.count);
    entry->name->current = entry->previous;
}

void scopes_rewind(Scopes *scopes, int entries) {
    while (scopes->entries.count > entries) {
        pop_entry(scopes);
    }
}

void scopes_pop(Scopes *scopes) {
    while (scopes->entries.count > 0 && LIST_AT(scopes->entries, ScopeEntry, scopes->entries.count - 1)->depth == scopes->depth) {
        pop_entry(scopes);
    }
    scopes->depth--;
}
