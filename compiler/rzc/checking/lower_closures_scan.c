#include "checking/lower_closures_internal.h"

#include <string.h>

#include "common/arena.h"

static bool has_name(const PointerList *list, const char *name) {
    for (int i = 0; i < list->count; i++) {
        if (strcmp(LIST_AT(*list, const char, i), name) == 0) {
            return true;
        }
    }
    return false;
}

static void record_cap(ClosureScan *scan, const char *name, bool mutated) {
    if (has_name(&scan->locals, name)) {
        return;
    }
    Symbol *sym = scopes_find(&scan->checker->scopes, name);
    if (sym == NULL || sym->kind == SYMBOL_GLOBAL || sym->is_const) {
        return;
    }
    for (int i = 0; i < scan->captures.count; i++) {
        ClosureCapture *info = LIST_AT(scan->captures, ClosureCapture, i);
        if (info->symbol == sym) {
            info->mutated |= mutated;
            return;
        }
    }
    ClosureCapture *info = arena_alloc(sizeof *info);
    info->name = name;
    info->symbol = sym;
    info->mutated = mutated;
    arena_list_push(&scan->captures, info);
}

static void scan_expr(ClosureScan *scan, const Expression *expr, bool is_write) {
    if (expr == NULL) {
        return;
    }
    switch (expr->kind) {
        case EXPRESSION_NAME: record_cap(scan, expr->name.name, is_write); break;
        case EXPRESSION_CALL:
            scan_expr(scan, expr->call.callee, false);
            for (int i = 0; i < expr->call.arguments.count; i++) {
                scan_expr(scan, LIST_AT(expr->call.arguments, Expression, i), false);
            }
            break;
        case EXPRESSION_UNARY:
        case EXPRESSION_DEREF: scan_expr(scan, expr->unary.operand, false); break;
        case EXPRESSION_ADDRESS: scan_expr(scan, expr->unary.operand, true); break;
        case EXPRESSION_BINARY:
            scan_expr(scan, expr->binary.left, false);
            scan_expr(scan, expr->binary.right, false);
            break;
        case EXPRESSION_CAST: scan_expr(scan, expr->cast.operand, false); break;
        case EXPRESSION_INDEX:
            scan_expr(scan, expr->index.base, is_write);
            scan_expr(scan, expr->index.index, false);
            break;
        case EXPRESSION_FIELD: scan_expr(scan, expr->field.base, is_write); break;
        case EXPRESSION_CONDITIONAL:
            scan_expr(scan, expr->conditional.condition, false);
            scan_expr(scan, expr->conditional.when_true, false);
            scan_expr(scan, expr->conditional.when_false, false);
            break;
        case EXPRESSION_NEW: scan_expr(scan, expr->allocation.count, false); break;
        case EXPRESSION_LIST:
            for (int i = 0; i < expr->list.count; i++) {
                scan_expr(scan, LIST_AT(expr->list, Expression, i), false);
            }
            break;
        case EXPRESSION_FUNCTION: {
            if (!expr->is_func_literal || expr->function_value == NULL) {
                break;
            }
            const Function *lit = expr->function_value;
            int saved = scan->locals.count;
            for (int i = 0; i < lit->parameters.count; i++) {
                arena_list_push(&scan->locals, (void *)LIST_AT(lit->parameters, Parameter, i)->name);
            }
            closure_scan_stmt(scan, lit->body);
            scan->locals.count = saved;
            break;
        }
        default: break;
    }
}

void closure_scan_stmt(ClosureScan *scan, const Statement *stmt) {
    if (stmt == NULL) {
        return;
    }
    switch (stmt->kind) {
        case STATEMENT_BLOCK: {
            int saved = scan->locals.count;
            for (int i = 0; i < stmt->block.count; i++) {
                closure_scan_stmt(scan, LIST_AT(stmt->block, Statement, i));
            }
            scan->locals.count = saved;
            break;
        }
        case STATEMENT_DECLARATION:
            scan_expr(scan, stmt->declaration.initial, false);
            arena_list_push(&scan->locals, (void *)stmt->declaration.name);
            break;
        case STATEMENT_MULTI_BIND:
            scan_expr(scan, stmt->multi_bind.call, false);
            if (stmt->multi_bind.is_declare) {
                for (int i = 0; i < stmt->multi_bind.targets.count; i++) {
                    arena_list_push(&scan->locals, stmt->multi_bind.targets.items[i]);
                }
            }
            break;
        case STATEMENT_ASSIGNMENT:
            scan_expr(scan, stmt->assignment.target, true);
            scan_expr(scan, stmt->assignment.value, false);
            break;
        case STATEMENT_INCREMENT: scan_expr(scan, stmt->increment.target, true); break;
        case STATEMENT_IF:
            scan_expr(scan, stmt->if_statement.condition, false);
            closure_scan_stmt(scan, stmt->if_statement.then_branch);
            closure_scan_stmt(scan, stmt->if_statement.else_branch);
            break;
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            scan_expr(scan, stmt->while_statement.condition, false);
            closure_scan_stmt(scan, stmt->while_statement.body);
            break;
        case STATEMENT_FOR: {
            int saved = scan->locals.count;
            if (stmt->for_statement.iterable != NULL) {
                scan_expr(scan, stmt->for_statement.iterable, false);
                if (stmt->for_statement.index_name != NULL) {
                    arena_list_push(&scan->locals, (void *)stmt->for_statement.index_name);
                }
                if (stmt->for_statement.element_name != NULL) {
                    arena_list_push(&scan->locals, (void *)stmt->for_statement.element_name);
                }
            } else {
                closure_scan_stmt(scan, stmt->for_statement.initial);
                scan_expr(scan, stmt->for_statement.condition, false);
                closure_scan_stmt(scan, stmt->for_statement.step);
            }
            closure_scan_stmt(scan, stmt->for_statement.body);
            scan->locals.count = saved;
            break;
        }
        case STATEMENT_SWITCH:
            scan_expr(scan, stmt->switch_statement.value, false);
            for (int i = 0; i < stmt->switch_statement.cases.count; i++) {
                const SwitchCase *c = LIST_AT(stmt->switch_statement.cases, SwitchCase, i);
                for (int v = 0; v < c->values.count; v++) scan_expr(scan, LIST_AT(c->values, Expression, v), false);
                closure_scan_stmt(scan, c->body);
            }
            break;
        case STATEMENT_RETURN:
            scan_expr(scan, stmt->return_value, false);
            for (int i = 0; i < stmt->extra_return_values.count; i++) scan_expr(scan, LIST_AT(stmt->extra_return_values, Expression, i), false);
            break;
        case STATEMENT_CALL: scan_expr(scan, stmt->call, false); break;
        case STATEMENT_DEFER: closure_scan_stmt(scan, stmt->defer_body); break;
        case STATEMENT_GO:
            scan_expr(scan, stmt->go_statement.call, false);
            for (int i = 0; i < stmt->go_statement.arguments.count; i++) scan_expr(scan, LIST_AT(stmt->go_statement.arguments, Expression, i), false);
            if (stmt->go_statement.body != NULL) {
                int saved = scan->locals.count;
                for (int i = 0; i < stmt->go_statement.parameters.count; i++) arena_list_push(&scan->locals, (void *)LIST_AT(stmt->go_statement.parameters, Parameter, i)->name);
                closure_scan_stmt(scan, stmt->go_statement.body);
                scan->locals.count = saved;
            }
            break;
        default: break;
    }
}

ClosureScan closure_scan(Checker *checker, Expression *literal) {
    ClosureScan scan = {.checker = checker};
    const Function *lit = literal->function_value;
    for (int i = 0; i < lit->parameters.count; i++) {
        arena_list_push(&scan.locals, (void *)LIST_AT(lit->parameters, Parameter, i)->name);
    }
    closure_scan_stmt(&scan, lit->body);
    return scan;
}

Expression *closure_clone_cap_arg(const Expression *src, int line, int col) {
    Expression *arg = new_expression(src->kind, line, col);
    *arg = *src;
    arg->line = line; arg->column = col;
    if (src->kind == EXPRESSION_ADDRESS) {
        Expression *inner = new_expression(EXPRESSION_NAME, line, col);
        inner->name.name = src->unary.operand->name.name;
        arg->unary.operand = inner;
    }
    return arg;
}
