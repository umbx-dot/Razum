#include "checking/ownership.h"

#include "common/diagnostics.h"

void owner_read(Ownership *check, OwnerState state, const Symbol *symbol, const Expression *value) {
    if (check->report && state.values[symbol->owner_index] != OWNER_LIVE) {
        compile_error(value->line, value->column, "owned value '%s' was moved on a reachable path", symbol->name);
    }
}

void owner_pointer_access(Ownership *check, OwnerState state, Expression *value, bool write) {
    PointerMode mode = pointer_mode(value->shape);
    if (mode == POINTER_RAW) {
        if (check->report && !check->unsafe_region) {
            compile_error(value->line, value->column, "access through a raw pointer requires an unsafe block");
        }
        owner_expression(check, state, value, false);
        return;
    }
    if (value->kind == EXPRESSION_FIELD && mode == POINTER_OWNED) {
        owner_record_access(check, state, value, write);
        return;
    }
    if (value->kind != EXPRESSION_NAME) {
        if (check->report) {
            compile_error(value->line, value->column, "bind a managed pointer before accessing its value");
        }
        return;
    }
    const Symbol *symbol = value->name.symbol;
    if (mode == POINTER_OWNED) {
        owner_read(check, state, symbol, value);
        owner_access(check, symbol, NULL, write ? POINTER_EXCLUSIVE : POINTER_SHARED, value);
        return;
    }
    const OwnerLoan *loan = owner_find_loan(check, symbol);
    if (check->report && write && mode == POINTER_SHARED) {
        compile_error(value->line, value->column, "cannot write through shared borrow '%s'", symbol->name);
    }
    if (loan != NULL) {
        owner_access(check, loan->root, loan, write ? POINTER_EXCLUSIVE : POINTER_SHARED, value);
    }
}
