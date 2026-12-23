#include "checking/ownership.h"

#include "common/diagnostics.h"

static const Symbol *aggregate_root(const Ownership *check, const Expression *value) {
    while (value->kind == EXPRESSION_FIELD || value->kind == EXPRESSION_INDEX || value->kind == EXPRESSION_DEREF) {
        if (value->kind == EXPRESSION_FIELD) {
            value = value->field.base;
        } else if (value->kind == EXPRESSION_INDEX) {
            value = value->index.base;
        } else {
            value = value->unary.operand;
        }
    }
    if (value->kind != EXPRESSION_NAME) {
        return NULL;
    }
    const Symbol *symbol = value->name.symbol;
    if (owns_storage(symbol->shape)) {
        return symbol;
    }
    const OwnerLoan *loan = owner_find_loan(check, symbol);
    return loan == NULL ? NULL : loan->root;
}

void owner_assignment(Ownership *check, OwnerState state, Statement *statement) {
    Expression *target = statement->assignment.target;
    Expression *value = statement->assignment.value;
    PointerMode mode = pointer_mode(target->shape);
    if ((mode == POINTER_RAW && !owned_record(target->shape)) || target->kind != EXPRESSION_NAME) {
        if (target->type == TYPE_STRING && owned_string(value->shape)) {
            const OwnerLoan *base = check->loans;
            owner_borrow(check, state, value, POINTER_SHARED, NULL);
            check->loans = base;
            owner_expression(check, state, target, true);
            return;
        }
        if (check->report && !check->unsafe_region && target->type == TYPE_STRING && value->type == TYPE_ARRAY) {
            compile_error(value->line, value->column, "converting an array to NUL-terminated text requires an unsafe block");
        }
        owner_expression(check, state, value, false);
        const OwnerLoan *base = check->loans;
        const Symbol *root = is_aggregate(value->type) ? aggregate_root(check, value) : NULL;
        OwnerLoan copy = {.root = root, .mode = POINTER_SHARED, .next = base};
        if (root != NULL) {
            check->loans = &copy;
        }
        owner_expression(check, state, target, true);
        check->loans = base;
        return;
    }
    const Symbol *symbol = target->name.symbol;
    if (!owns_storage(target->shape)) {
        if (check->report) {
            compile_error(target->line, target->column, "borrow '%s' cannot be reassigned", symbol->name);
        }
        return;
    }
    owner_access(check, symbol, NULL, POINTER_EXCLUSIVE, target);
    owner_transfer(check, state, value);
    if (check->report) {
        statement->replaces_owner = (state.values[symbol->owner_index] & OWNER_LIVE) != 0;
    }
    state.values[symbol->owner_index] = OWNER_LIVE;
}
