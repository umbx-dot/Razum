#pragma once

#include <stddef.h>
#include <stdint.h>

#include "syntax/syntax.h"

typedef struct {
    struct CheckNameSlot *items;
    int64_t capacity;
} DeclarationIndex;

typedef struct DeclarationNames {
    DeclarationIndex functions;
    DeclarationIndex structs;
    DeclarationIndex enums;
    DeclarationIndex globals;
} DeclarationNames;

void index_declaration_names(Program *program);
void index_appended_declaration(DeclarationIndex *index, const PointerList *list, size_t offset);
void *find_declaration(const DeclarationIndex *index, const PointerList *list, size_t offset, const char *name);

static inline const char *declaration_name(const void *declaration, size_t offset) {
    return *(const char *const *)((const unsigned char *)declaration + offset);
}
