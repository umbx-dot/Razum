#include "codegen/assembly_macros.h"

#include <stdlib.h>
#include <string.h>

#include "common/arena.h"

const char *capture_assembly_replacement(const AssemblyMacros *macros, const AssemblyDefine *definition, size_t *length) {
    TextBuffer expanded = {0};
    const char *value = NULL;
    if (expand_assembly_capture(&expanded, macros, definition)) {
        const char *start = expanded.data + strspn(expanded.data, " \t\r");
        const char *limit = expanded.data + expanded.length;
        while (limit > start && strchr(" \t\r", limit[-1]) != NULL) {
            limit--;
        }
        *length = (size_t)(limit - start);
        value = arena_copy_text(start, *length);
    }
    free(expanded.data);
    return value;
}
