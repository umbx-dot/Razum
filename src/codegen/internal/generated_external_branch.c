#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <string.h>

bool generated_external_branch(GeneratedAssembly *assembly, const char *arguments, int opcode) {
    bool escaped = *arguments == '$';
    const char *name = arguments + escaped;
    size_t length = strcspn(name, " \t");
    const char *modifier = name + length;
    bool plt = *modifier != '\0';
    if (plt) {
        if (assembly->program.windows) {
            return false;
        }
        modifier += strspn(modifier, " \t");
        if (!assembly_word_matches(modifier, "wrt", 3) || (modifier[3] != ' ' && modifier[3] != '\t')) {
            return false;
        }
        modifier += 3;
        if (strcmp(modifier + strspn(modifier, " \t"), "..plt") != 0) {
            return false;
        }
    }
    for (int index = 0; index < assembly->declared_externals.count; index++) {
        GeneratedExternal *symbol = LIST_AT(assembly->declared_externals, GeneratedExternal, index);
        if (length != symbol->length || memcmp(name, symbol->name, length) != 0) {
            continue;
        }
        GeneratedOperand reg;
        if (!escaped && generated_register(symbol->name, &reg)) {
            return false;
        }
        if (symbol->referenced_index == -1) {
            symbol->referenced_index = assembly->referenced_externals.count;
            list_push(&assembly->referenced_externals, symbol);
        }
        internal_instruction_extra(&assembly->program, ENCODER_EXTERNAL_BRANCH, symbol->referenced_index, (uint32_t)opcode, plt);
        return true;
    }
    return false;
}
#endif
