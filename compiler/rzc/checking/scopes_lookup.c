#include "checking/checking.h"

#include "common/diagnostics.h"

Symbol *scopes_find(const Scopes *scopes, const char *name) {
    const ScopeName *local = scopes_name(scopes, name);
    if (local != NULL && local->current != NULL) {
        return local->current->symbol;
    }
    GlobalVariable *variable = find_global(scopes->program, name);
    return variable == NULL ? NULL : variable->symbol;
}

Symbol *scopes_lookup(const Scopes *scopes, const char *name, int line, int column) {
    Symbol *symbol = scopes_find(scopes, name);
    if (symbol == NULL) {
        compile_error(line, column, "'%s' is not declared", name);
    }
    return symbol;
}
