#include "checking/ownership.h"
#include "checking/reference_lifetime.h"

#include "common/diagnostics.h"

static OwnerFlow join_flow(const Ownership *check, OwnerFlow first, OwnerFlow second) {
    return (OwnerFlow){
        .normal = owner_merge(check, first.normal, second.normal),
        .broken = owner_merge(check, first.broken, second.broken),
        .continued = owner_merge(check, first.continued, second.continued),
    };
}

static OwnerFlow block_flow(Ownership *check, OwnerState state, Statement *statement) {
    const OwnerDrop *base = check->locals;
    const OwnerLoan *loans = check->loans;
    bool unsafe_region = check->unsafe_region;
    check->unsafe_region |= statement->is_unsafe;
    OwnerFlow flow = {.normal = state};
    for (int index = 0; index < statement->block.count && flow.normal.reachable; index++) {
        if (statement == check->function->body) {
            check->top_level_statement = index + 1;
        }
        OwnerFlow next = owner_statement(check, flow.normal, LIST_AT(statement->block, Statement, index));
        flow.normal = next.normal;
        flow.broken = owner_merge(check, flow.broken, next.broken);
        flow.continued = owner_merge(check, flow.continued, next.continued);
    }
    if (check->report) {
        statement->owner_drops = owner_drops(check, flow.normal, statement == check->function->body ? NULL : base);
    }
    check->unsafe_region = unsafe_region;
    check->loans = loans;
    check->locals = base;
    return flow;
}

OwnerFlow owner_scoped_statement(Ownership *check, OwnerState state, Statement *statement) {
    const OwnerDrop *base = check->locals;
    const OwnerLoan *loans = check->loans;
    OwnerFlow flow = owner_statement(check, state, statement);
    if (check->report && check->locals != base) {
        statement->owner_drops = owner_drops(check, flow.normal, base);
    }
    check->locals = base;
    check->loans = loans;
    return flow;
}

static OwnerFlow switch_flow(Ownership *check, OwnerState state, Statement *statement) {
    owner_expression(check, state, statement->switch_statement.value, false);
    const OwnerDrop *break_base = check->break_base;
    check->break_base = check->locals;
    bool has_default = false;
    OwnerFlow flow = {0};
    PointerList cases = statement->switch_statement.cases;
    for (int index = 0; index < cases.count; index++) {
        SwitchCase *branch = LIST_AT(cases, SwitchCase, index);
        has_default |= branch->is_default;
        OwnerFlow next = owner_scoped_statement(check, owner_copy(check, state), branch->body);
        next.normal = owner_merge(check, next.normal, next.broken);
        next.broken = (OwnerState){0};
        flow = join_flow(check, flow, next);
    }
    check->break_base = break_base;
    if (!has_default) {
        flow.normal = owner_merge(check, flow.normal, state);
    }
    return flow;
}

static void declaration(Ownership *check, OwnerState state, Statement *statement) {
    const Symbol *symbol = statement->declaration.symbol;
    Expression *value = statement->declaration.initial;
    PointerMode mode = pointer_mode(symbol->shape);
    if (statement->declaration.array_view && mode == POINTER_RAW) {
        owner_expression(check, state, value, false);
        return;
    }
    if (mode != POINTER_RAW && check->report && !owner_borrowable_shape(symbol->shape)) {
        compile_error(statement->line, statement->column, "managed storage needs a plain value type without reference fields");
    }
    if (owns_storage(symbol->shape)) {
        owner_transfer(check, state, value);
        state.values[symbol->owner_index] = OWNER_LIVE;
        owner_scope(check, symbol);
    } else if (mode != POINTER_RAW) {
        owner_borrow(check, state, value, mode, symbol);
    } else {
        const Shape *shape = symbol->shape;
        while (shape->kind == TYPE_ARRAY && shape->count >= 0) {
            shape = shape->element;
        }
        if (check->report && !check->unsafe_region && shape->kind != TYPE_STRING && !owner_plain_shape(symbol->shape)) {
            compile_error(statement->line, statement->column, "declaring raw storage requires an unsafe block");
        }
        if (symbol->type == TYPE_STRING && value != NULL && owned_string(value->shape)) {
            owner_borrow(check, state, value, POINTER_SHARED, symbol);
            return;
        }
        if (check->report && !check->unsafe_region && symbol->type == TYPE_STRING &&
            value != NULL && value->type == TYPE_ARRAY) {
            compile_error(value->line, value->column, "converting an array to NUL-terminated text requires an unsafe block");
        }
        owner_expression(check, state, value, false);
    }
}

OwnerFlow owner_statement(Ownership *check, OwnerState state, Statement *statement) {
    if (statement == NULL || !state.reachable) {
        return (OwnerFlow){.normal = state};
    }
    switch (statement->kind) {
        case STATEMENT_BLOCK:
            return block_flow(check, state, statement);
        case STATEMENT_DECLARATION:
            declaration(check, state, statement);
            break;
        case STATEMENT_ASSIGNMENT:
            owner_assignment(check, state, statement);
            break;
        case STATEMENT_INCREMENT:
            owner_expression(check, state, statement->increment.target, true);
            break;
        case STATEMENT_IF: {
            Expression *condition = statement->if_statement.condition;
            owner_expression(check, state, condition, false);
            int truth = reference_truth(condition);
            OwnerFlow yes = truth == 0 ? (OwnerFlow){0} :
                owner_scoped_statement(check, owner_copy(check, state), statement->if_statement.then_branch);
            OwnerFlow no = truth == 1 ? (OwnerFlow){0} :
                owner_scoped_statement(check, state, statement->if_statement.else_branch);
            return join_flow(check, yes, no);
        }
        case STATEMENT_FOR:
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            return owner_loop(check, state, statement);
        case STATEMENT_SWITCH:
            return switch_flow(check, state, statement);
        case STATEMENT_RETURN:
            if (owns_storage(check->function->return_shape)) {
                owner_transfer(check, state, statement->return_value);
            } else if (check->function->borrow_source != 0) {
                const Parameter *source = LIST_AT(check->function->parameters, Parameter, check->function->borrow_source - 1);
                const OwnerLoan *loan = owner_borrow(check, state, statement->return_value, POINTER_SHARED, source->symbol);
                if (check->report && (loan == NULL || loan->root != source->symbol)) {
                    compile_error(statement->line, statement->column, "returned slice must borrow from parameter '%s'", source->name);
                }
            } else {
                owner_expression(check, state, statement->return_value, false);
            }
            if (check->report) {
                statement->owner_drops = owner_drops(check, state, NULL);
            }
            return (OwnerFlow){0};
        case STATEMENT_BREAK:
            if (check->report) {
                statement->owner_drops = owner_drops(check, state, check->break_base);
            }
            return (OwnerFlow){.broken = state};
        case STATEMENT_CONTINUE:
            if (check->report) {
                statement->owner_drops = owner_drops(check, state, check->continue_base);
            }
            return (OwnerFlow){.continued = state};
        case STATEMENT_CALL:
            if (owns_storage(statement->call->shape)) {
                owner_transfer(check, state, statement->call);
            } else {
                owner_expression(check, state, statement->call, false);
            }
            break;
        case STATEMENT_ASM:
            if (check->report && !check->unsafe_region) {
                compile_error(statement->line, statement->column, "inline assembly requires an unsafe block");
            }
            break;
        case STATEMENT_DEFER:
        case STATEMENT_MULTI_BIND:
        case STATEMENT_GO:
            break;
    }
    return (OwnerFlow){.normal = state};
}
