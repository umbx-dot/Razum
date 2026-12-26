#include "checking/checking.h"

#include "common/diagnostics.h"
#include "common/suggest.h"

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
        const char *hint = v3_syntax_hint(name);
        if (hint != NULL) {
            compile_error(line, column, "'%s' is not declared; %s", name, hint);
        }
        const char *pkg = missing_import_hint(name);
        if (pkg != NULL) {
            compile_error(line, column, "'%s' is not declared; did you forget 'import %s'?", name, pkg);
        }
        Suggestion suggest;
        suggest_init(&suggest, name);
        for (int i = 0; i < scopes->names.count; i++) {
            const ScopeName *entry = LIST_AT(scopes->names, ScopeName, i);
            if (entry->current != NULL) {
                suggest_consider(&suggest, name, entry->name);
            }
        }
        if (scopes->program != NULL) {
            for (int i = 0; i < scopes->program->globals.count; i++) {
                suggest_consider(&suggest, name, LIST_AT(scopes->program->globals, GlobalVariable, i)->name);
            }
            for (int i = 0; i < scopes->program->constants.count; i++) {
                suggest_consider(&suggest, name, LIST_AT(scopes->program->constants, GlobalVariable, i)->name);
            }
        }
        if (suggest.best != NULL) {
            compile_error(line, column, "'%s' is not declared; did you mean '%s'?", name, suggest.best);
        }
        compile_error(line, column, "'%s' is not declared", name);
    }
    return symbol;
}
