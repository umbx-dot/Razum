#include "checking/ownership.h"

#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"

#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"

bool owner_borrowable_shape(const Shape *shape) {
    return rzc_borrowable_shape((CheckScalarType *)type_info(TYPE_UNKNOWN), (CheckTypeShape *)shape);
}
#else
bool owner_borrowable_shape(const Shape *shape) {
    PointerMode mode = pointer_mode(shape);
    return owner_plain_shape(shape->element) ||
           (shape->kind == TYPE_POINTER && mode != POINTER_OWNED && owned_record(shape->element));
}
#endif

static void check_interface_shape(const Shape *shape, bool result) {
#ifdef RAZUM_NATIVE_FRONTEND
    bool valid = rzc_interface_shape((CheckScalarType *)type_info(TYPE_UNKNOWN), (CheckTypeShape *)shape, result);
#else
    PointerMode mode = pointer_mode(shape);
    bool valid = mode != POINTER_RAW ? owner_borrowable_shape(shape) :
                 (owner_plain_shape(shape) && !is_aggregate(shape->kind)) ||
                 (result ? shape->kind == TYPE_VOID || owned_record(shape) : shape->kind == TYPE_STRING);
#endif
    if (!valid) {
        compile_error(shape->line, shape->column, "checked function interfaces require plain scalars or managed pointers");
    }
}

static void check_managed_function(void *data) {
    Function *function = data;
    diagnostic_source_path = function->source_path;
    Ownership check = {.function = function, .report = true, .unsafe_region = !function->checked_memory};
    record_last_loan_uses(function);
    if (function->checked_memory || pointer_mode(function->return_shape) != POINTER_RAW) {
        check_interface_shape(function->return_shape, true);
    }
    for (int index = 0; index < function->declared.count; index++) {
        Symbol *symbol = LIST_AT(function->declared, Symbol, index);
        if (owns_storage(symbol->shape)) {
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
        PointerMode mode = pointer_mode(parameter->shape);
        bool entry_arguments = !function->is_library && strcmp(function->name, "main") == 0 &&
                               function->parameters.count == 1 && parameter->type == TYPE_ARRAY &&
                               mode == POINTER_RAW && parameter->shape->count < 0 &&
                               parameter->shape->element->kind == TYPE_STRING;
        if (!entry_arguments && (function->checked_memory || mode != POINTER_RAW)) {
            check_interface_shape(parameter->shape, false);
        }
        if (mode == POINTER_OWNED) {
#ifdef RAZUM_NATIVE_FRONTEND
            NativeSafetyOwnStepRequest oreq = {.state = 0, .action = 6};
            rzc_safety_own_step(&oreq);
            state.values[symbol->owner_index] = oreq.out_state;
#else
            state.values[symbol->owner_index] = OWNER_LIVE;
#endif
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
        if (function->body != NULL && function->body_checked && (function->checked_memory || function->has_managed_values)) {
            diagnostic_try(check_managed_function, function);
        }
    }
}
