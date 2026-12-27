#include "checking/inferred_local.h"

#include <string.h>

typedef struct {
    const Statement *declaration;
    LocalRange range;
} LocalScan;

static bool scan_statement(LocalScan *scan, const Statement *statement, bool visible, LocalLoopRange *loop);

static void scan_expression(LocalScan *scan, const Expression *value, bool visible) {
    if (visible && !scan->range.unknown && inferred_local_address(value, scan->declaration->declaration.name)) {
        scan->range.unknown = true;
    }
}

static void accept_step(LocalRange *range, LocalLoopRange *loop, int64_t delta) {
    if (loop != NULL) {
        if (loop->steps < 2) {
            loop->steps++;
        }
        loop->delta = delta;
    } else if (range->has_integer && !range->unknown) {
        int64_t bound;
        int64_t edge = delta >= 0 ? range->maximum : range->minimum;
        range->unknown = !inferred_local_add(edge, delta, &bound);
        if (!range->unknown) {
            inferred_local_include(range, bound);
        }
    }
}

static void scan_assignment(LocalScan *scan, const Statement *statement, LocalLoopRange *loop) {
    Operator operation = statement->assignment.operator;
    const Expression *value = statement->assignment.value;
    if (operation == OP_ASSIGN && inferred_local_adjustment(value, scan->declaration->declaration.name)) {
        operation = value->binary.operator;
        value = value->binary.right;
    }
    int64_t step;
    if (operation == OP_ASSIGN) {
        inferred_local_value(&scan->range, value);
        if (loop != NULL) {
            loop->other_write = true;
        }
    } else if ((operation == OP_ADD || operation == OP_SUBTRACT) && inferred_local_integer(value, &step) &&
               (operation != OP_SUBTRACT || step != INT64_MIN)) {
        accept_step(&scan->range, loop, operation == OP_SUBTRACT ? -step : step);
    } else {
        scan->range.unknown = true;
    }
}

static void scan_loop(LocalScan *scan, const Statement *statement, bool visible, LocalLoopRange *outer) {
    bool counted = statement->kind == STATEMENT_FOR;
    bool shadowed = false;
    if (counted && statement->for_statement.iterable != NULL) {
        scan_expression(scan, statement->for_statement.iterable, visible);
        const char *name = scan->declaration->declaration.name;
        const char *index = statement->for_statement.index_name;
        shadowed = strcmp(statement->for_statement.element_name, name) == 0 ||
                   (index != NULL && strcmp(index, name) == 0);
    }
    if (counted) {
        visible = scan_statement(scan, statement->for_statement.initial, visible, outer);
    }
    LocalLoopRange loop = {
        .condition = counted ? statement->for_statement.condition : statement->while_statement.condition,
        .do_first = statement->kind == STATEMENT_DO,
    };
    scan_expression(scan, loop.condition, visible);
    scan_statement(scan, counted ? statement->for_statement.body : statement->while_statement.body, !shadowed && visible, &loop);
    if (counted) {
        scan_statement(scan, statement->for_statement.step, visible, &loop);
    }
    inferred_local_loop_range(&scan->range, &loop, scan->declaration->declaration.name);
    if (outer != NULL && (loop.steps != 0 || loop.other_write)) {
        outer->other_write = true;
    }
}

static bool scan_statement(LocalScan *scan, const Statement *statement, bool visible, LocalLoopRange *loop) {
    if (statement == NULL) {
        return visible;
    }
    const char *name = scan->declaration->declaration.name;
    switch (statement->kind) {
        case STATEMENT_BLOCK: {
            bool within = visible;
            for (int index = 0; index < statement->block.count; index++) {
                const Statement *child = LIST_AT(statement->block, Statement, index);
                within = scan_statement(scan, child, within, loop);
                if (child == scan->declaration) {
                    loop = NULL;
                }
            }
            break;
        }
        case STATEMENT_DECLARATION:
            scan_expression(scan, statement->declaration.initial, visible);
            if (strcmp(statement->declaration.name, name) == 0) {
                return statement == scan->declaration;
            }
            break;
        case STATEMENT_ASSIGNMENT:
            scan_expression(scan, statement->assignment.target, visible);
            scan_expression(scan, statement->assignment.value, visible);
            if (visible && inferred_local_is_name(statement->assignment.target, name)) {
                scan_assignment(scan, statement, loop);
            }
            break;
        case STATEMENT_INCREMENT:
            scan_expression(scan, statement->increment.target, visible);
            if (visible && inferred_local_is_name(statement->increment.target, name)) {
                accept_step(&scan->range, loop, statement->increment.is_increment ? 1 : -1);
            }
            break;
        case STATEMENT_IF:
            scan_expression(scan, statement->if_statement.condition, visible);
            scan_statement(scan, statement->if_statement.then_branch, visible, loop);
            scan_statement(scan, statement->if_statement.else_branch, visible, loop);
            break;
        case STATEMENT_FOR:
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            scan_loop(scan, statement, visible, loop);
            break;
        case STATEMENT_SWITCH:
            scan_expression(scan, statement->switch_statement.value, visible);
            for (int index = 0; index < statement->switch_statement.cases.count; index++) {
                scan_statement(scan, LIST_AT(statement->switch_statement.cases, SwitchCase, index)->body, visible, loop);
            }
            break;
        case STATEMENT_CALL:
            scan_expression(scan, statement->call, visible);
            break;
        case STATEMENT_DEFER:
            scan_statement(scan, statement->defer_body, visible, loop);
            break;
        case STATEMENT_GO:
            scan_expression(scan, statement->go_statement.call, visible);
            for (int index = 0; index < statement->go_statement.arguments.count; index++) {
                scan_expression(scan, LIST_AT(statement->go_statement.arguments, Expression, index), visible);
            }
            scan_statement(scan, statement->go_statement.body, visible, loop);
            break;
        case STATEMENT_RETURN:
            scan_expression(scan, statement->return_value, visible);
            break;
        case STATEMENT_ASM:
            scan->range.unknown |= visible;
            break;
        case STATEMENT_MULTI_BIND:
            scan_expression(scan, statement->multi_bind.call, visible);
            if (visible) {
                for (int i = 0; i < statement->multi_bind.targets.count; i++) {
                    if (strcmp(LIST_AT(statement->multi_bind.targets, char, i), name) == 0) {
                        if (statement->multi_bind.is_declare) {
                            return false;
                        }
                        scan->range.unknown = true;
                    }
                }
            }
            break;
        default:
            break;
    }
    return visible;
}

LocalRange inferred_local_range(const Function *function, const Statement *declaration, LocalRange initial) {
    LocalScan scan = {.declaration = declaration, .range = initial};
    scan_statement(&scan, function->body, false, NULL);
    return scan.range;
}
