#include "checking/checking.h"

#include <stdio.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"

static const char *local_label(const char *name, int use) {
    size_t size = strlen(name) + 24;
    char *label = arena_alloc(size);
    if (use == 0) {
        snprintf(label, size, ".%s", name);
    } else {
        snprintf(label, size, ".%s@%d", name, use);
    }
    return label;
}

Symbol *scopes_declare(Scopes *scopes, const char *name, const Shape *shape, SymbolKind kind, int line, int column, int index) {
    ScopeName *binding = scopes_name(scopes, name);
    if (binding == NULL) {
        binding = arena_alloc(sizeof *binding);
        binding->name = name;
        arena_list_push(&scopes->names, binding);
#ifdef RAZUM_NATIVE_FRONTEND
        index_appended_declaration(&scopes->name_index, &scopes->names, offsetof(ScopeName, name));
#endif
    } else if (binding->current != NULL && binding->current->depth == scopes->depth) {
        compile_error(line, column, "'%s' is already declared in this block", name);
    }
    Symbol *symbol = arena_alloc(sizeof *symbol);
    symbol->name = name;
    symbol->line = line;
    symbol->column = column;
    if (scopes->function != NULL) {
        arena_list_push(&scopes->function->declared, symbol);
        scopes->function->has_managed_values |= pointer_mode(shape) != POINTER_RAW || owned_record(shape);
    }
    symbol->kind = kind;
    symbol->scope_depth = scopes->depth;
    symbol->type = shape->kind;
    symbol->shape = shape;
    symbol->label = local_label(name, binding->uses++);
    symbol->index = index;
    bool storage_pair = managed_array(shape);
    symbol->is_reference = storage_pair || (kind == SYMBOL_PARAMETER && is_aggregate(shape->kind));
    symbol->size = storage_pair ? 16 : is_aggregate(shape->kind) && !symbol->is_reference ? (shape_size(shape) + 7) / 8 * 8 : 8;
    if (symbol->is_reference && shape->kind == TYPE_ARRAY && shape->count < 0) {
        size_t size = strlen(symbol->label) + 8;
        char *length_label = arena_alloc(size);
        snprintf(length_label, size, "%s@length", symbol->label);
        symbol->length_label = length_label;
    }
    ScopeEntry *entry = arena_alloc(sizeof *entry);
    *entry = (ScopeEntry){symbol, binding, binding->current, scopes->depth};
    binding->current = entry;
    arena_list_push(&scopes->entries, entry);
    if (kind == SYMBOL_LOCAL) {
        arena_list_push(&scopes->function->locals, symbol);
    }
    return symbol;
}
