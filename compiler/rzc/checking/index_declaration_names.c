#include "checking/declaration_names.h"

#ifdef RAZUM_NATIVE_FRONTEND
#include "common/arena.h"
#include "native_frontend.h"

static void insert_declaration(DeclarationIndex index, void *declaration, size_t offset) {
    rzc_declaration_name(index.items, index.capacity, declaration_name(declaration, offset), declaration);
}

static DeclarationIndex index_declarations(const PointerList *list, size_t offset) {
    if (list->count == 0) {
        return (DeclarationIndex){0};
    }
    size_t capacity = 1;
    while (capacity < 2 * (size_t)list->count) {
        capacity *= 2;
    }
    DeclarationIndex index = {arena_alloc(capacity * sizeof(CheckNameSlot)), (int64_t)capacity};
    for (int position = 0; position < list->count; position++) {
        insert_declaration(index, list->items[position], offset);
    }
    return index;
}

void index_declaration_names(Program *program) {
    DeclarationNames *names = arena_alloc(sizeof *names);
    names->functions = index_declarations(&program->functions, offsetof(Function, name));
    names->structs = index_declarations(&program->structs, offsetof(StructType, name));
    names->enums = index_declarations(&program->enums, offsetof(EnumType, name));
    names->globals = index_declarations(&program->globals, offsetof(GlobalVariable, name));
    for (int i = 0; i < program->structs.count; i++) {
        StructType *record = LIST_AT(program->structs, StructType, i);
        if (record->fields.count >= 16) {
            record->field_names = index_declarations(&record->fields, offsetof(Field, name));
        }
    }
    for (int i = 0; i < program->enums.count; i++) {
        EnumType *type = LIST_AT(program->enums, EnumType, i);
        if (type->members.count >= 16) {
            type->member_names = index_declarations(&type->members, offsetof(EnumMember, name));
        }
    }
    program->declaration_names = names;
}

void index_appended_declaration(DeclarationIndex *index, const PointerList *list, size_t offset) {
    if (index->capacity < 2 * (int64_t)list->count) {
        *index = index_declarations(list, offset);
    } else {
        insert_declaration(*index, list->items[list->count - 1], offset);
    }
}
#endif
