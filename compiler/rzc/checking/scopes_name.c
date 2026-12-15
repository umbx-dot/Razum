#include "checking/checking.h"

ScopeName *scopes_name(const Scopes *scopes, const char *name) {
    const DeclarationIndex *index = scopes->name_index.items == NULL ? NULL : &scopes->name_index;
    return find_declaration(index, &scopes->names, offsetof(ScopeName, name), name);
}
