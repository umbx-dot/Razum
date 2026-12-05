#include "checking/ownership.h"
#include "checking/reference_lifetime.h"

#include "common/diagnostics.h"

static void owner_call(Ownership *check, OwnerState state, Expression *call) {
    if (call->call.is_slice) {
        if (check->report) {
            compile_error(call->line, call->column, "bind a slice to a borrow or pass it to a checked array parameter");
        }
        return;
    }
    const Function *target = call->call.target;
    bool builtin = call->call.is_print;
    if (check->report && !check->unsafe_region && !builtin &&
        (target == NULL || target->extern_dll != NULL || (!target->checked_memory && !target->has_managed_values))) {
        compile_error(call->line, call->column, "calling a function without a checked interface requires an unsafe block");
    }
    const OwnerLoan *base = check->loans;
    owner_expression(check, state, call->call.callee, false);
    for (int index = 0; index < call->call.arguments.count; index++) {
        Expression *argument = LIST_AT(call->call.arguments, Expression, index);
        if (builtin && check->report && !check->unsafe_region && is_aggregate(argument->type)) {
            compile_error(argument->line, argument->column, "printing an array as NUL-terminated text requires an unsafe block");
        }
        PointerMode mode = target == NULL ? POINTER_RAW :
                           pointer_mode(LIST_AT(target->parameters, Parameter, index)->shape);
        if (mode == POINTER_OWNED) {
            owner_transfer(check, state, argument);
        } else if (mode != POINTER_RAW) {
            owner_borrow(check, state, argument, mode, NULL);
        } else {
            owner_expression(check, state, argument, false);
        }
    }
    check->loans = base;
}

static void choice(Ownership *check, OwnerState state, Expression *value, bool transfer) {
    Expression *condition = value->conditional.condition;
    owner_expression(check, state, condition, false);
    int truth = reference_truth(condition);
    OwnerState yes = truth == 0 ? (OwnerState){0} : owner_copy(check, state);
    OwnerState no = truth == 1 ? (OwnerState){0} : owner_copy(check, state);
    if (transfer) {
        owner_transfer(check, yes, value->conditional.when_true);
        owner_transfer(check, no, value->conditional.when_false);
    } else {
        owner_expression(check, yes, value->conditional.when_true, false);
        owner_expression(check, no, value->conditional.when_false, false);
    }
    OwnerState merged = owner_merge(check, yes, no);
    for (int index = 0; index < check->count; index++) {
        state.values[index] = merged.values[index];
    }
}

void owner_transfer(Ownership *check, OwnerState state, Expression *value) {
    if (!state.reachable || value == NULL) {
        return;
    }
    if (value->kind == EXPRESSION_NEW) {
        owner_expression(check, state, value->allocation.count, false);
        value->allocation.checked = true;
    } else if (value->kind == EXPRESSION_CALL && pointer_mode(value->shape) == POINTER_OWNED) {
        owner_call(check, state, value);
    } else if (value->kind == EXPRESSION_NAME && pointer_mode(value->shape) == POINTER_OWNED) {
        const Symbol *symbol = value->name.symbol;
        owner_read(check, state, symbol, value);
        owner_access(check, symbol, NULL, POINTER_EXCLUSIVE, value);
        state.values[symbol->owner_index] = OWNER_MOVED;
        value->name.moves_owner = true;
    } else if (value->kind == EXPRESSION_CONDITIONAL && pointer_mode(value->shape) == POINTER_OWNED) {
        choice(check, state, value, true);
    } else if (check->report) {
        compile_error(value->line, value->column, "ownership can only come from new, another owner or an owned function result");
    }
}

static void check_binary(Ownership *check, OwnerState state, Expression *value) {
    Expression *left = value->binary.left;
    owner_expression(check, state, left, false);
    Operator operation = value->binary.operator;
    if (operation != OP_AND && operation != OP_OR) {
        owner_expression(check, state, value->binary.right, false);
        return;
    }
    int truth = reference_truth(left);
    if ((operation == OP_AND && truth == 0) || (operation == OP_OR && truth == 1)) {
        return;
    }
    OwnerState right = truth < 0 ? owner_copy(check, state) : state;
    owner_expression(check, right, value->binary.right, false);
    if (truth < 0) {
        for (int index = 0; index < check->count; index++) {
            state.values[index] |= right.values[index];
        }
    }
}

static void check_name(Ownership *check, Expression *value, bool write) {
    const Symbol *symbol = value->name.symbol;
    if (check->report && pointer_mode(value->shape) != POINTER_RAW) {
        compile_error(value->line, value->column, "use '%s' by dereferencing, borrowing or transferring it", symbol->name);
    }
    if (check->report && !check->unsafe_region &&
        (symbol->kind == SYMBOL_GLOBAL || value->type == TYPE_POINTER || value->type == TYPE_FUNCTION)) {
        compile_error(value->line, value->column, "raw pointer or global access requires an unsafe block");
    }
    owner_access(check, symbol, NULL, write ? POINTER_EXCLUSIVE : POINTER_SHARED, value);
}

void owner_expression(Ownership *check, OwnerState state, Expression *value, bool write) {
    if (value == NULL || !state.reachable) {
        return;
    }
    switch (value->kind) {
        case EXPRESSION_NAME:
            check_name(check, value, write);
            return;
        case EXPRESSION_CALL:
            owner_call(check, state, value);
            if (check->report && pointer_mode(value->shape) == POINTER_OWNED) {
                compile_error(value->line, value->column, "bind or transfer the owned function result");
            }
            return;
        case EXPRESSION_DEREF:
            owner_pointer_access(check, state, value->unary.operand, write);
            return;
        case EXPRESSION_FIELD:
            if (value->field.base->type == TYPE_POINTER || managed_array(value->field.base->shape)) {
                owner_pointer_access(check, state, value->field.base, write);
            } else {
                owner_expression(check, state, value->field.base, write);
            }
            return;
        case EXPRESSION_INDEX:
            if (check->report && !check->unsafe_region && value->index.base->type == TYPE_STRING) {
                compile_error(value->line, value->column, "unchecked string indexing requires an unsafe block");
            }
            owner_expression(check, state, value->index.index, false);
            if (value->index.base->type == TYPE_POINTER || managed_array(value->index.base->shape)) {
                owner_pointer_access(check, state, value->index.base, write);
            } else {
                owner_expression(check, state, value->index.base, write);
            }
            return;
        case EXPRESSION_LIST:
            for (int index = 0; index < value->list.count; index++) {
                owner_expression(check, state, LIST_AT(value->list, Expression, index), false);
            }
            return;
        case EXPRESSION_BINARY:
            check_binary(check, state, value);
            return;
        case EXPRESSION_CONDITIONAL:
            choice(check, state, value, false);
            return;
        default:
            owner_raw_expression(check, state, value);
            return;
    }
}
