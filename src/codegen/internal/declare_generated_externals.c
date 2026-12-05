#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <string.h>

#include "common/arena.h"

bool declare_generated_externals(GeneratedAssembly *assembly, char *arguments) {
    for (char *name = generated_trim(arguments);;) {
        char *comma = strchr(name, ',');
        if (comma != NULL) {
            *comma = '\0';
            name = generated_trim(name);
        }
        if (*name == '$') {
            name++;
        }
        size_t length = strspn(name, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_0123456789.$@~");
        if (length == 0 || name[length] != '\0' || (name[0] >= '0' && name[0] <= '9') || name[0] == '.') {
            return false;
        }
        int index = 0;
        while (index < assembly->declared_externals.count &&
               strcmp(LIST_AT(assembly->declared_externals, GeneratedExternal, index)->name, name) != 0) {
            index++;
        }
        if (index == assembly->declared_externals.count) {
            GeneratedExternal *symbol = arena_alloc(sizeof *symbol);
            *symbol = (GeneratedExternal){arena_copy_text(name, length), length, -1};
            list_push(&assembly->declared_externals, symbol);
        }
        if (comma == NULL) {
            return true;
        }
        name = generated_trim(comma + 1);
    }
}
#endif
