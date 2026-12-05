#include "checking/reference_lifetime.h"

static ReferenceState check_arguments(ReferenceCheck *check, ReferenceState state, const PointerList *arguments) {
    for (int index = 0; index < arguments->count; index++) {
        state = reference_check_expression(check, state, LIST_AT(*arguments, Expression, index));
    }
    return state;
}

static ReferenceState next_allocation(ReferenceCheck *check, ReferenceState state, const Expression *expression) {
    if (check->loop_depth == 0 || (!state.checks_free && !check->infer_heap_effects)) {
        return state;
    }
    if (expression->kind == EXPRESSION_CALL) {
        const Function *target = expression->call.target;
        if (target == NULL || target->reference_summary == NULL || !target->reference_summary->returns_allocation) {
            return state;
        }
    }
    return reference_update_allocation(state, (ReferenceOrigin){.allocation = expression}, true);
}

ReferenceState reference_check_expression(ReferenceCheck *check, ReferenceState state, const Expression *expression) {
    if (!check->check_calls || !state.reachable || expression == NULL) {
        return state;
    }
    switch (expression->kind) {
        case EXPRESSION_CALL:
            state = reference_check_expression(check, state, expression->call.callee);
            state = check_arguments(check, state, &expression->call.arguments);
            state = reference_check_call(check, state, expression);
            return next_allocation(check, state, expression);
        case EXPRESSION_LIST:
            return check_arguments(check, state, &expression->list);
        case EXPRESSION_UNARY:
        case EXPRESSION_ADDRESS:
            return reference_check_expression(check, state, expression->unary.operand);
        case EXPRESSION_DEREF:
            state = reference_check_expression(check, state, expression->unary.operand);
            reference_check_heap_access(check, state, expression->unary.operand);
            return state;
        case EXPRESSION_CAST:
            return reference_check_expression(check, state, expression->cast.operand);
        case EXPRESSION_BINARY: {
            const Expression *left = expression->binary.left;
            state = reference_check_expression(check, state, left);
            Operator operation = expression->binary.operator;
            if (operation != OP_AND && operation != OP_OR) {
                return reference_check_expression(check, state, expression->binary.right);
            }
            int truth = reference_truth(left);
            if ((operation == OP_AND && truth == 0) || (operation == OP_OR && truth == 1)) {
                return state;
            }
            ReferenceState right = reference_check_expression(check, state, expression->binary.right);
            return truth < 0 ? reference_join(state, right, state) : right;
        }
        case EXPRESSION_INDEX:
            state = reference_check_expression(check, state, expression->index.base);
            state = reference_check_expression(check, state, expression->index.index);
            reference_check_heap_access(check, state, expression->index.base);
            return state;
        case EXPRESSION_FIELD:
            state = reference_check_expression(check, state, expression->field.base);
            reference_check_heap_access(check, state, expression->field.base);
            return state;
        case EXPRESSION_CONDITIONAL: {
            const Expression *condition = expression->conditional.condition;
            state = reference_check_expression(check, state, condition);
            int truth = reference_truth(condition);
            ReferenceState yes = truth == 0 ? (ReferenceState){0} :
                reference_check_expression(check, state, expression->conditional.when_true);
            ReferenceState no = truth == 1 ? (ReferenceState){0} :
                reference_check_expression(check, state, expression->conditional.when_false);
            return reference_join(yes, no, state);
        }
        case EXPRESSION_NEW:
            state = reference_check_expression(check, state, expression->allocation.count);
            return next_allocation(check, state, expression);
        default:
            return state;
    }
}
