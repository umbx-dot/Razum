#include "checking/ownership.h"

#include "common/arena.h"
#include "common/diagnostics.h"

const OwnerLoan *owner_find_loan(const Ownership *check, const Symbol *symbol) {
    for (const OwnerLoan *loan = check->loans; loan != NULL; loan = loan->next) {
        if (loan->binding == symbol) {
            return loan;
        }
    }
    return NULL;
}

void owner_access(Ownership *check, const Symbol *root, const OwnerLoan *through, PointerMode mode, const Expression *value) {
    if (!check->report) {
        return;
    }
    for (const OwnerLoan *loan = check->loans; loan != NULL; loan = loan->next) {
        if (loan != through && loan->root == root && (mode == POINTER_EXCLUSIVE || loan->mode == POINTER_EXCLUSIVE)) {
            compile_error(value->line, value->column, "cannot access '%s' while a conflicting borrow is active", root->name);
        }
    }
}

static const Symbol *borrow_root(Ownership *check, OwnerState state, Expression *place) {
    switch (place->kind) {
        case EXPRESSION_NAME:
            return place->name.symbol;
        case EXPRESSION_INDEX:
            owner_expression(check, state, place->index.index, false);
            if (place->index.base->type != TYPE_ARRAY) {
                return NULL;
            }
            if (managed_array(place->index.base->shape)) {
                Expression *array = place->index.base;
                if (array->kind != EXPRESSION_NAME || pointer_mode(array->shape) != POINTER_OWNED) {
                    return NULL;
                }
                owner_read(check, state, array->name.symbol, place);
            }
            return borrow_root(check, state, place->index.base);
        case EXPRESSION_FIELD:
            if (place->field.base->type == TYPE_STRUCT) {
                return borrow_root(check, state, place->field.base);
            }
            if (place->field.base->kind == EXPRESSION_NAME && pointer_mode(place->field.base->shape) == POINTER_OWNED) {
                const Symbol *owner = place->field.base->name.symbol;
                owner_read(check, state, owner, place);
                return owner;
            }
            return NULL;
        case EXPRESSION_DEREF:
            if (place->unary.operand->kind == EXPRESSION_NAME && pointer_mode(place->unary.operand->shape) == POINTER_OWNED) {
                const Symbol *owner = place->unary.operand->name.symbol;
                owner_read(check, state, owner, place);
                return owner;
            }
            return NULL;
        default:
            return NULL;
    }
}

void owner_borrow(Ownership *check, OwnerState state, Expression *value, PointerMode mode, const Symbol *binding) {
    if (value == NULL) {
        return;
    }
    const OwnerLoan *source = NULL;
    const Symbol *root = NULL;
    if (value->kind == EXPRESSION_CALL && value->call.is_slice) {
        owner_expression(check, state, LIST_AT(value->call.arguments, Expression, 1), false);
        owner_expression(check, state, LIST_AT(value->call.arguments, Expression, 2), false);
        value = LIST_AT(value->call.arguments, Expression, 0);
    }
    if (value->kind == EXPRESSION_NAME && value->type == TYPE_ARRAY) {
        const Symbol *symbol = value->name.symbol;
        PointerMode array_mode = pointer_mode(value->shape);
        if (array_mode == POINTER_OWNED) {
            owner_read(check, state, symbol, value);
            root = symbol;
        } else if (array_mode == POINTER_RAW && symbol->kind == SYMBOL_LOCAL && value->shape->count >= 0) {
            root = symbol;
        } else if (array_mode != POINTER_RAW) {
            source = owner_find_loan(check, symbol);
            if (source != NULL && (source->mode == POINTER_SHARED || binding == NULL)) {
                root = source->root;
            }
        }
    } else if (value->kind == EXPRESSION_ADDRESS) {
        root = borrow_root(check, state, value->unary.operand);
    } else if (value->kind == EXPRESSION_NAME) {
        source = owner_find_loan(check, value->name.symbol);
        if (source != NULL && (source->mode == POINTER_SHARED || binding == NULL)) {
            root = source->root;
        }
    }
    if (root == NULL || root->kind == SYMBOL_GLOBAL ||
        (mode == POINTER_EXCLUSIVE && ((root->is_readonly && pointer_mode(root->shape) != POINTER_OWNED) ||
                                       (source != NULL && source->mode == POINTER_SHARED)))) {
        if (check->report) {
            compile_error(value->line, value->column, "a borrow needs a compatible local place, such as &value or &*owner");
        }
        return;
    }
    owner_access(check, root, source, mode, value);
    OwnerLoan *loan = arena_alloc(sizeof *loan);
    *loan = (OwnerLoan){.binding = binding, .root = root, .mode = mode, .next = check->loans};
    check->loans = loan;
}
