#include "checking/reference_lifetime.h"

static ReferenceState step_state(ReferenceCheck *check, ReferenceState header, ReferenceFlow flow,
                                 const Statement *step) {
    ReferenceState next = reference_join(flow.normal, flow.continued, header);
    return analyze_reference_statement(check, next, step).normal;
}

ReferenceFlow analyze_reference_loop(ReferenceCheck *check, ReferenceState state, const Statement *statement) {
    bool counted = statement->kind == STATEMENT_FOR;
    bool post_test = statement->kind == STATEMENT_DO;
    const Statement *body = counted ? statement->for_statement.body : statement->while_statement.body;
    const Statement *step = counted ? statement->for_statement.step : NULL;
    const Expression *condition = counted ? statement->for_statement.condition : statement->while_statement.condition;
    if (counted) {
        state = analyze_reference_statement(check, state, statement->for_statement.initial).normal;
    }
    int truth = reference_truth(condition);
    if (truth == 0 && !post_test) {
        state = reference_check_expression(check, state, condition);
        return (ReferenceFlow){.normal = state};
    }
    check->loop_depth++;
    ReferenceState header = state;
    bool report = check->report;
    check->report = false;
    if (truth != 0) {
        while (true) {
            ReferenceState entry = post_test ? header : reference_check_expression(check, header, condition);
            ReferenceFlow flow = analyze_reference_statement(check, entry, body);
            ReferenceState next = step_state(check, entry, flow, step);
            if (post_test) {
                next = reference_check_expression(check, next, condition);
            }
            ReferenceState joined = reference_join(header, next, header);
            if (joined.head == header.head && joined.released_parameters == header.released_parameters) {
                break;
            }
            header = joined;
        }
    }
    check->report = report;
    ReferenceState entry = post_test ? header : reference_check_expression(check, header, condition);
    ReferenceFlow flow = analyze_reference_statement(check, entry, body);
    ReferenceState next = step_state(check, entry, flow, step);
    if (post_test) {
        next = reference_check_expression(check, next, condition);
    }
    ReferenceState exit = truth == 1 ? (ReferenceState){0} : post_test ? next : entry;
    check->loop_depth--;
    return (ReferenceFlow){.normal = reference_join(exit, flow.broken, header)};
}
