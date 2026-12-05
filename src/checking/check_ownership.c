#include "checking/ownership.h"

#include "common/arena.h"
#include "common/diagnostics.h"

static void check_interface_shape(const Shape *shape, bool result) {
    PointerMode mode = pointer_mode(shape);
    bool valid = mode != POINTER_RAW ? owner_plain_shape(shape->element) :
                 (owner_plain_shape(shape) && !is_aggregate(shape->kind)) || (result && shape->kind == TYPE_VOID);
    if (!valid) {
        compile_error(shape->line, shape->column, "checked function interfaces require plain scalars or managed pointers");
    }
}

static void check_managed_function(void *data) {
    Function *function = data;
    diagnostic_source_path = function->source_path;
    Ownership check = {.function = function, .report = true};
    check_interface_shape(function->return_shape, true);
    for (int index = 0; index < function->declared.count; index++) {
        Symbol *symbol = LIST_AT(function->declared, Symbol, index);
        if (pointer_mode(symbol->shape) == POINTER_OWNED) {
            symbol->owner_index = check.count++;
        }
    }
    OwnerState state = {.reachable = true};
    if (check.count > 0) {
        state.values = arena_alloc((size_t)check.count);
    }
    for (int index = 0; index < function->parameters.count; index++) {
        Parameter *parameter = LIST_AT(function->parameters, Parameter, index);
        const Symbol *symbol = parameter->symbol;
        check_interface_shape(parameter->shape, false);
        PointerMode mode = pointer_mode(parameter->shape);
        if (mode == POINTER_OWNED) {
            state.values[symbol->owner_index] = OWNER_LIVE;
            owner_scope(&check, symbol);
        } else if (mode != POINTER_RAW) {
            OwnerLoan *loan = arena_alloc(sizeof *loan);
            *loan = (OwnerLoan){.binding = symbol, .root = symbol, .mode = mode, .next = check.loans};
            check.loans = loan;
        }
    }
    owner_statement(&check, state, function->body);
}

void check_ownership(Program *program) {
    for (int index = 0; index < program->functions.count; index++) {
        Function *function = LIST_AT(program->functions, Function, index);
        if (function->body != NULL && (function->checked_memory || function->has_managed_values)) {
            diagnostic_try(check_managed_function, function);
        }
    }
}
