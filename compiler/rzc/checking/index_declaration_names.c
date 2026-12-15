#include "checking/declaration_names.h"

#ifdef RAZUM_NATIVE_FRONTEND
#include "common/arena.h"
#include "native_frontend.h"

static DeclarationIndex index_declarations(const PointerList *list, size_t offset) {
    if (list->count == 0) {
        return (DeclarationIndex){0};
    }
    size_t capacity = 1;
    while (capacity < 2 * (size_t)list->count) {
        capacity *= 2;
    }
    CheckNameSlot *items = arena_alloc(capacity * sizeof *items);
    for (int index = 0; index < list->count; index++) {
        void *item = list->items[index];
        rzc_declaration_name(items, (int64_t)capacity, declaration_name(item, offset), item);
    }
    return (DeclarationIndex){items, (int64_t)capacity};
}

void index_declaration_names(Program *program) {
    DeclarationNames *names = arena_alloc(sizeof *names);
    names->functions = index_declarations(&program->functions, offsetof(Function, name));
    names->structs = index_declarations(&program->structs, offsetof(StructType, name));
    names->enums = index_declarations(&program->enums, offsetof(EnumType, name));
    names->globals = index_declarations(&program->globals, offsetof(GlobalVariable, name));
    program->declaration_names = names;
}
#endif
