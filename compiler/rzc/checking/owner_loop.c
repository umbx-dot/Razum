#include "checking/ownership.h"
#include "checking/reference_lifetime.h"

typedef struct {
    Statement *body;
    Statement *step;
    Expression *condition;
    int truth;
    bool post_test;
} OwnerLoop;

typedef struct {
    OwnerState back;
    OwnerState exit;
} OwnerIteration;

static OwnerIteration iteration(Ownership *check, const OwnerLoop *loop, OwnerState header) {
    OwnerState tested = owner_copy(check, header);
    if (!loop->post_test) {
        owner_expression(check, tested, loop->condition, false);
        if (loop->truth == 0) {
            return (OwnerIteration){.exit = tested};
        }
    }
    OwnerFlow body = owner_scoped_statement(check, owner_copy(check, tested), loop->body);
    OwnerState next = owner_merge(check, body.normal, body.continued);
    next = owner_statement(check, next, loop->step).normal;
    if (loop->post_test) {
        owner_expression(check, next, loop->condition, false);
        tested = next;
    }
    OwnerState exit = loop->truth == 1 ? body.broken : owner_merge(check, tested, body.broken);
    return (OwnerIteration){.back = loop->truth == 0 ? (OwnerState){0} : next, .exit = exit};
}

OwnerFlow owner_loop(Ownership *check, OwnerState state, Statement *statement) {
    bool counted = statement->kind == STATEMENT_FOR;
    OwnerLoop loop = {
        .body = counted ? statement->for_statement.body : statement->while_statement.body,
        .step = counted ? statement->for_statement.step : NULL,
        .condition = counted ? statement->for_statement.condition : statement->while_statement.condition,
        .post_test = statement->kind == STATEMENT_DO,
    };
    loop.truth = reference_truth(loop.condition);
    const OwnerDrop *base = check->locals;
    const OwnerDrop *old_break = check->break_base;
    const OwnerDrop *old_continue = check->continue_base;
    const OwnerLoan *loans = check->loans;
    if (counted) {
        state = owner_statement(check, state, statement->for_statement.initial).normal;
    }
    check->break_base = check->locals;
    check->continue_base = check->locals;
    OwnerState header = state;
    bool report = check->report;
    if (check->count != 0) {
        check->report = false;
        for (;;) {
            OwnerState joined = owner_merge(check, header, iteration(check, &loop, header).back);
            if (owner_same(check, header, joined)) {
                break;
            }
            header = joined;
        }
    }
    check->report = report;
    OwnerState exit = iteration(check, &loop, header).exit;
    if (check->report) {
        statement->owner_drops = owner_drops(check, exit, base);
    }
    check->locals = base;
    check->loans = loans;
    check->break_base = old_break;
    check->continue_base = old_continue;
    return (OwnerFlow){.normal = exit};
}
