#include "checking/ownership.h"

#include "common/diagnostics.h"

const Symbol *owner_record_origin(Ownership *check, OwnerState state, Expression *value, const OwnerLoan **through) {
    Expression *base = value;
    while (base->kind == EXPRESSION_FIELD || base->kind == EXPRESSION_DEREF) {
        base = base->kind == EXPRESSION_FIELD ? base->field.base : base->unary.operand;
    }
    if (base->kind == EXPRESSION_NAME) {
        const Symbol *symbol = base->name.symbol;
        if (owned_record(base->shape) && symbol->kind == SYMBOL_LOCAL) {
            owner_read(check, state, symbol, value);
            return symbol;
        }
        *through = owner_find_loan(check, symbol);
        if (*through != NULL) {
            return (*through)->root;
        }
    }
    if (check->report) {
        compile_error(value->line, value->column, "owned fields require a local owner or a checked struct borrow");
    }
    return NULL;
}

void owner_record_access(Ownership *check, OwnerState state, Expression *value, bool write) {
    const OwnerLoan *through = NULL;
    const Symbol *root = owner_record_origin(check, state, value, &through);
    if (check->report && write && through != NULL && through->mode == POINTER_SHARED) {
        compile_error(value->line, value->column, "cannot write through shared borrow '%s'", through->binding->name);
    }
    if (root != NULL) {
        owner_access(check, root, through, write ? POINTER_EXCLUSIVE : POINTER_SHARED, value);
    }
}
