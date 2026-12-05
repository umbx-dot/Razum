#include "codegen/assembly_macros.h"

#include <stdlib.h>

#include "common/arena.h"

bool resolve_assembly_alias(const AssemblyMacros *macros, AssemblyTokenSpan *name) {
    if (macros->aliases_disabled) {
        return true;
    }
    for (int step = 0; step <= macros->aliases.count; step++) {
        int index = assembly_define_index(&macros->aliases, name->text, name->length);
        if (index < 0) {
            return true;
        }
        const AssemblyDefine *entry = LIST_AT(macros->aliases, AssemblyDefine, index);
        *name = (AssemblyTokenSpan){entry->value, entry->value_length};
        if (name->length > 2 && name->text[0] == '%' && name->text[1] == '$') {
            TextBuffer localized = {0};
            bool valid = localize_assembly_context_symbols(macros, &localized, name->text, name->text + name->length, ASSEMBLY_EXPAND_USE);
            if (valid) {
                *name = (AssemblyTokenSpan){arena_copy_text(localized.data, localized.length), localized.length};
            }
            free(localized.data);
            if (!valid) {
                return false;
            }
        }
    }
    return false;
}
