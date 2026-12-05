#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "codegen/assembly_macros.h"
#include "common/arena.h"
#include "common/diagnostics.h"
#include "common/input_hash.h"

static GeneratedSymbol **label_slot(GeneratedAssembly *assembly, const char *name, int scope, uint64_t hash) {
    size_t mask = assembly->label_capacity - 1;
    size_t slot = (size_t)hash & mask;
    while (assembly->label_slots[slot] != NULL) {
        const GeneratedSymbol *symbol = assembly->label_slots[slot];
        if (symbol->hash == hash && symbol->scope == scope && strcmp(symbol->name, name) == 0) {
            break;
        }
        slot = (slot + 1) & mask;
    }
    return &assembly->label_slots[slot];
}

static void grow_labels(GeneratedAssembly *assembly) {
    size_t capacity = assembly->label_capacity == 0 ? 32 : assembly->label_capacity * 2;
    GeneratedSymbol **slots = calloc(capacity, sizeof *slots);
    if (slots == NULL) {
        fatal_error("out of memory");
    }
    free(assembly->label_slots);
    assembly->label_slots = slots;
    assembly->label_capacity = capacity;
    for (int index = 0; index < assembly->labels.count; index++) {
        GeneratedSymbol *symbol = LIST_AT(assembly->labels, GeneratedSymbol, index);
        *label_slot(assembly, symbol->name, symbol->scope, symbol->hash) = symbol;
    }
}

GeneratedSymbol *generated_label(GeneratedAssembly *assembly, const char *name) {
    bool macro_local = strncmp(name, ASSEMBLY_MACRO_LOCAL_PREFIX, sizeof ASSEMBLY_MACRO_LOCAL_PREFIX - 1) == 0;
    int scope = name[0] == '.' && !macro_local ? assembly->scope : 0;
    if ((name[0] != '$' && name[0] != '.' && strncmp(name, "rz@", 3) != 0 && strncmp(name, "str@", 4) != 0 &&
         strncmp(name, "num@", 4) != 0 && strncmp(name, "rzfn@", 5) != 0 &&
         strncmp(name, "pe@reloc@", 9) != 0) || name[1] == '\0') {
        return NULL;
    }
    size_t length = macro_local ? sizeof ASSEMBLY_MACRO_LOCAL_PREFIX - 1 : 1;
    for (; name[length] != '\0'; length++) {
        unsigned char character = (unsigned char)name[length];
        if (!isalnum(character) && character != '_' && character != '@' && character != '$') {
            return NULL;
        }
    }
    uint64_t hash = input_hash(INPUT_HASH_SEED ^ (uint64_t)(unsigned)scope, name, length);
    if ((size_t)assembly->labels.count >= assembly->label_capacity / 2) {
        grow_labels(assembly);
    }
    GeneratedSymbol **slot = label_slot(assembly, name, scope, hash);
    if (*slot != NULL) {
        return *slot;
    }
    GeneratedSymbol *symbol = arena_alloc(sizeof *symbol);
    symbol->name = arena_copy_text(name, length);
    symbol->scope = scope;
    symbol->value = internal_label(&assembly->program);
    symbol->hash = hash;
    list_push(&assembly->labels, symbol);
    *slot = symbol;
    return symbol;
}
#endif
