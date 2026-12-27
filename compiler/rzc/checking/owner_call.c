#include "checking/ownership.h"

#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"

const OwnerLoan *owner_call(Ownership *check, OwnerState state, Expression *call, bool keep_borrow, const Symbol *binding) {
    if (call->call.shrinks_array) {
        owner_expression(check, state, LIST_AT(call->call.arguments, Expression, 1), false);
        owner_transfer(check, state, LIST_AT(call->call.arguments, Expression, 0));
        return NULL;
    }
    if (call->call.map_keys != NULL) {
        Expression *key = LIST_AT(call->call.arguments, Expression, 0);
        if (managed_array(key->shape)) {
            const OwnerLoan *base = check->loans;
            owner_borrow(check, state, key, POINTER_SHARED, NULL);
            check->loans = base;
        } else {
            owner_expression(check, state, key, false);
        }
        return NULL;
    }
    if (call->call.is_print_sequence) {
        for (int index = 0; index < call->call.arguments.count; index++) {
            owner_expression(check, state, LIST_AT(call->call.arguments, Expression, index), false);
        }
        return NULL;
    }
    if (call->call.is_append) {
        const OwnerLoan *base = check->loans;
        Expression *src = LIST_AT(call->call.arguments, Expression, 0);
        if (managed_array(src->shape)) {
            owner_borrow(check, state, src, POINTER_SHARED, NULL);
        } else {
            owner_expression(check, state, src, false);
        }
        for (int index = 1; index < call->call.arguments.count; index++) {
            owner_expression(check, state, LIST_AT(call->call.arguments, Expression, index), false);
        }
        check->loans = base;
        return NULL;
    }
    if (call->call.is_slice) {
        if (check->report) {
            compile_error(call->line, call->column, "bind a slice to a borrow or pass it to a checked array parameter");
        }
        return NULL;
    }
    const Function *target = call->call.target;
    bool builtin = call->call.is_print ||
                   (target != NULL && (strcmp(target->name, "__rz_panic") == 0 || strcmp(target->name, "__rz_go_spawn") == 0));
    if (check->report && !check->unsafe_region && !builtin &&
        (target == NULL || target->extern_dll != NULL || (!target->checked_memory && !target->has_managed_values))) {
        compile_error(call->line, call->column, "calling a function without a checked interface requires an unsafe block");
    }
    const OwnerLoan *base = check->loans;
    const OwnerLoan *result = NULL;
    owner_expression(check, state, call->call.callee, false);
    for (int index = 0; index < call->call.arguments.count; index++) {
        Expression *argument = LIST_AT(call->call.arguments, Expression, index);
        if (builtin && check->report && !check->unsafe_region && is_aggregate(argument->type) &&
            !managed_array(LIST_AT(target->parameters, Parameter, index)->shape)) {
            compile_error(argument->line, argument->column, "printing an array as NUL-terminated text requires an unsafe block");
        }
        const Shape *parameter = target != NULL ? LIST_AT(target->parameters, Parameter, index)->shape :
                                 call->call.callee != NULL && call->call.callee->shape != NULL ?
                                 LIST_AT(call->call.callee->shape->parameters, Shape, index) : NULL;
        PointerMode mode = pointer_mode(parameter);
        if (keep_borrow && target != NULL && index + 1 == target->borrow_source) {
            result = owner_borrow(check, state, argument, mode, binding);
        } else if (mode == POINTER_OWNED) {
            owner_transfer(check, state, argument);
        } else if (mode != POINTER_RAW) {
            owner_borrow(check, state, argument, mode, NULL);
        } else if (parameter != NULL && parameter->kind == TYPE_STRING &&
                   (owned_string(argument->shape) || (managed_array(argument->shape) && argument->shape->element->kind == TYPE_CHAR))) {
            owner_borrow(check, state, argument, POINTER_SHARED, NULL);
        } else if (parameter != NULL && parameter->kind == TYPE_ARRAY && parameter->count < 0 &&
                   (managed_array(argument->shape) || (argument->kind == EXPRESSION_CALL && argument->call.is_slice))) {
            owner_borrow(check, state, argument, POINTER_SHARED, NULL);
        } else {
            owner_expression(check, state, argument, false);
        }
    }
    check->loans = base;
    if (result == NULL) {
        return NULL;
    }
    OwnerLoan *saved = arena_alloc(sizeof *saved);
    *saved = *result;
    saved->next = base;
    check->loans = saved;
    return saved;
}
