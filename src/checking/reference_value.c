#include "checking/checking.h"
#include "checking/reference_lifetime.h"

ReferenceOrigin reference_value(ReferenceCheck *check, ReferenceState state, const Expression *value) {
    if (value == NULL) {
        return (ReferenceOrigin){0};
    }
    if (value->kind == EXPRESSION_ADDRESS) {
        return reference_storage(check, state, value->unary.operand);
    }
    if (value->type == TYPE_ARRAY) {
        return reference_storage(check, state, value);
    }
    switch (value->kind) {
        case EXPRESSION_NEW:
            if (state.checks_free || check->infer_heap_effects) {
                return (ReferenceOrigin){.allocation = value, .fresh = true};
            }
            break;
        case EXPRESSION_STRING:
        case EXPRESSION_FUNCTION:
            return (ReferenceOrigin){.nonheap = state.checks_free};
        case EXPRESSION_NAME:
        case EXPRESSION_FIELD:
        case EXPRESSION_INDEX:
            if (tracks_reference(value->type)) {
                return reference_read(check, state, value);
            }
            break;
        case EXPRESSION_DEREF:
            if (tracks_reference(value->type)) {
                return reference_read_place(check, state, reference_output_place(check, state, value->unary.operand), 1);
            }
            break;
        case EXPRESSION_CAST:
            return reference_value(check, state, value->cast.operand);
        case EXPRESSION_CALL:
            return reference_call_result(check, state, value);
        case EXPRESSION_CONDITIONAL: {
            const Expression *test = try_fold_integer(value->conditional.condition);
            if (test != NULL && test->kind == EXPRESSION_INT) {
                return reference_value(check, state, test->int_literal.value != 0 ?
                    value->conditional.when_true : value->conditional.when_false);
            }
            ReferenceOrigin left = reference_value(check, state, value->conditional.when_true);
            return reference_union(left, reference_value(check, state, value->conditional.when_false));
        }
        default:
            break;
    }
    return (ReferenceOrigin){0};
}
