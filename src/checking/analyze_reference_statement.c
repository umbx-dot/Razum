#include "checking/reference_lifetime.h"

static ReferenceFlow branch_union(ReferenceFlow first, ReferenceFlow second, ReferenceState base) {
    return (ReferenceFlow){
        .normal = reference_join(first.normal, second.normal, base),
        .broken = reference_join(first.broken, second.broken, base),
        .continued = reference_join(first.continued, second.continued, base)
    };
}

static ReferenceFlow analyze_block(ReferenceCheck *check, ReferenceState state, const PointerList *block) {
    ReferenceFlow result = {.normal = state};
    for (int index = 0; index < block->count && result.normal.reachable; index++) {
        ReferenceFlow next = analyze_reference_statement(check, result.normal, LIST_AT(*block, Statement, index));
        result.normal = next.normal;
        result.broken = reference_join(result.broken, next.broken, state);
        result.continued = reference_join(result.continued, next.continued, state);
    }
    return result;
}

static ReferenceFlow analyze_switch(ReferenceCheck *check, ReferenceState state, const PointerList *cases) {
    bool has_default = false;
    ReferenceFlow result = {0};
    for (int index = 0; index < cases->count; index++) {
        const SwitchCase *branch = LIST_AT(*cases, SwitchCase, index);
        has_default |= branch->is_default;
        ReferenceFlow next = analyze_reference_statement(check, state, branch->body);
        next.normal = reference_join(next.normal, next.broken, state);
        next.broken = (ReferenceState){0};
        result = branch_union(result, next, state);
    }
    if (!has_default) {
        result.normal = reference_join(result.normal, state, state);
    }
    return result;
}

ReferenceFlow analyze_reference_statement(ReferenceCheck *check, ReferenceState state, const Statement *statement) {
    if (statement == NULL || !state.reachable) {
        return (ReferenceFlow){.normal = state};
    }
    switch (statement->kind) {
        case STATEMENT_BLOCK:
            return analyze_block(check, state, &statement->block);
        case STATEMENT_DECLARATION: {
            const Symbol *symbol = statement->declaration.symbol;
            state = reference_check_expression(check, state, statement->declaration.initial);
            state = reference_store(check, state, (ReferencePlace){.symbol = symbol}, symbol->shape, statement->declaration.initial);
            break;
        }
        case STATEMENT_ASSIGNMENT: {
            const Expression *target = statement->assignment.target;
            state = reference_check_expression(check, state, target);
            state = reference_check_expression(check, state, statement->assignment.value);
            if (tracks_reference(target->type) || is_aggregate(target->type)) {
                ReferencePlace place = reference_place(target);
                state = place.symbol != NULL ?
                    reference_store(check, state, place, target->shape, statement->assignment.value) :
                    reference_store_indirect(check, state, target, statement->assignment.value);
            }
            break;
        }
        case STATEMENT_INCREMENT:
            state = reference_check_expression(check, state, statement->increment.target);
            break;
        case STATEMENT_CALL:
            state = reference_check_expression(check, state, statement->call);
            break;
        case STATEMENT_IF: {
            state = reference_check_expression(check, state, statement->if_statement.condition);
            int truth = reference_truth(statement->if_statement.condition);
            ReferenceFlow first = truth == 0 ? (ReferenceFlow){0} :
                analyze_reference_statement(check, state, statement->if_statement.then_branch);
            ReferenceFlow second = truth == 1 ? (ReferenceFlow){0} :
                analyze_reference_statement(check, state, statement->if_statement.else_branch);
            return branch_union(first, second, state);
        }
        case STATEMENT_WHILE:
        case STATEMENT_DO:
        case STATEMENT_FOR:
            return analyze_reference_loop(check, state, statement);
        case STATEMENT_SWITCH:
            state = reference_check_expression(check, state, statement->switch_statement.value);
            return analyze_switch(check, state, &statement->switch_statement.cases);
        case STATEMENT_RETURN:
            state = reference_check_expression(check, state, statement->return_value);
            if (check->reference_result) {
                const Expression *value = statement->return_value;
                ReferenceOrigin origin = reference_value(check, state, value);
                if (check->inspect_factory) {
                    bool allocation = origin.fresh && !origin.released && !origin.interior;
                    bool null_literal = value->kind == EXPRESSION_INT && value->type == TYPE_POINTER && value->shape == NULL;
                    check->saw_allocation_return |= allocation;
                    check->other_return |= !allocation && !null_literal;
                }
                if (check->report) {
                    check_reference_escape(NULL, value, origin.local);
                    reference_check_released_access(check, state, origin, value);
                }
                if (check->summary != NULL) {
                    const ReferenceParameter **returns = origin.interior ? &check->summary->interior_returns : &check->summary->returns;
                    *returns = reference_parameters_union(*returns, origin.parameters);
                }
            }
            return (ReferenceFlow){0};
        case STATEMENT_BREAK:
            return (ReferenceFlow){.broken = state};
        case STATEMENT_CONTINUE:
            return (ReferenceFlow){.continued = state};
        default:
            break;
    }
    return (ReferenceFlow){.normal = state};
}
