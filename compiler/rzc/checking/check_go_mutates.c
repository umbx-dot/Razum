#include "checking/lower_go_internal.h"

#include <string.h>

#include "common/diagnostics.h"

static bool is_atomic_fn(const Expression *call) {
    const char *n = call->call.name != NULL ? call->call.name : (call->call.target != NULL ? call->call.target->name : NULL);
    return n != NULL && (strncmp(n, "atomic_", 7) == 0 || strncmp(n, "futex_", 6) == 0);
}

static bool expr_targets_param(const Expression *target, const Symbol *param) {
    while (target != NULL) {
        if (target->kind == EXPRESSION_NAME) {
            return target->name.symbol == param;
        }
        if (target->kind == EXPRESSION_DEREF || target->kind == EXPRESSION_CAST) {
            target = target->kind == EXPRESSION_DEREF ? target->unary.operand : target->cast.operand;
        } else if (target->kind == EXPRESSION_FIELD) {
            target = target->field.base;
        } else if (target->kind == EXPRESSION_INDEX) {
            target = target->index.base;
        } else {
            return false;
        }
    }
    return false;
}

static bool expr_mutates_param(const Expression *expr, const Symbol *param, int depth) {
    if (expr == NULL) {
        return false;
    }
    if (expr->kind == EXPRESSION_CALL) {
        if (!is_atomic_fn(expr)) {
            const Function *callee = expr->call.target;
            for (int i = 0; i < expr->call.arguments.count; i++) {
                const Expression *arg = LIST_AT(expr->call.arguments, Expression, i);
                if (expr_mutates_param(arg, param, depth)) {
                    return true;
                }
                if (arg->type != TYPE_POINTER && !is_aggregate(arg->type)) {
                    continue;
                }
                const Expression *inner = arg->kind == EXPRESSION_ADDRESS ? arg->unary.operand : arg;
                if (!expr_targets_param(inner, param)) {
                    continue;
                }
                if (callee == NULL || callee->body == NULL || depth >= 8) {
                    return true;
                }
                if (i < callee->parameters.count) {
                    const Symbol *next = LIST_AT(callee->parameters, Parameter, i)->symbol;
                    if (next != NULL && go_stmt_mutates_param(callee->body, next, depth + 1)) {
                        return true;
                    }
                }
            }
        }
        return expr_mutates_param(expr->call.callee, param, depth);
    }
    if (expr->kind == EXPRESSION_BINARY) {
        return expr_mutates_param(expr->binary.left, param, depth) ||
               expr_mutates_param(expr->binary.right, param, depth);
    }
    if (expr->kind == EXPRESSION_UNARY || expr->kind == EXPRESSION_ADDRESS || expr->kind == EXPRESSION_DEREF) {
        return expr_mutates_param(expr->unary.operand, param, depth);
    }
    if (expr->kind == EXPRESSION_CAST) {
        return expr_mutates_param(expr->cast.operand, param, depth);
    }
    if (expr->kind == EXPRESSION_CONDITIONAL) {
        return expr_mutates_param(expr->conditional.condition, param, depth) ||
               expr_mutates_param(expr->conditional.when_true, param, depth) ||
               expr_mutates_param(expr->conditional.when_false, param, depth);
    }
    return false;
}

bool go_stmt_mutates_param(const Statement *stmt, const Symbol *param, int depth) {
    if (stmt == NULL) {
        return false;
    }
    switch (stmt->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < stmt->block.count; i++) {
                if (go_stmt_mutates_param(LIST_AT(stmt->block, Statement, i), param, depth)) {
                    return true;
                }
            }
            return false;
        case STATEMENT_DECLARATION:
            return expr_mutates_param(stmt->declaration.initial, param, depth);
        case STATEMENT_ASSIGNMENT:
            return (stmt->assignment.target != NULL && stmt->assignment.target->kind != EXPRESSION_NAME &&
                    expr_targets_param(stmt->assignment.target, param)) ||
                   expr_mutates_param(stmt->assignment.value, param, depth);
        case STATEMENT_INCREMENT:
            return stmt->increment.target != NULL && stmt->increment.target->kind != EXPRESSION_NAME &&
                   expr_targets_param(stmt->increment.target, param);
        case STATEMENT_CALL:
            return expr_mutates_param(stmt->call, param, depth);
        case STATEMENT_RETURN:
            return expr_mutates_param(stmt->return_value, param, depth);
        case STATEMENT_IF:
            return expr_mutates_param(stmt->if_statement.condition, param, depth) ||
                   go_stmt_mutates_param(stmt->if_statement.then_branch, param, depth) ||
                   go_stmt_mutates_param(stmt->if_statement.else_branch, param, depth);
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            return expr_mutates_param(stmt->while_statement.condition, param, depth) ||
                   go_stmt_mutates_param(stmt->while_statement.body, param, depth);
        case STATEMENT_FOR:
            return go_stmt_mutates_param(stmt->for_statement.body, param, depth);
        case STATEMENT_SWITCH:
            for (int i = 0; i < stmt->switch_statement.cases.count; i++) {
                if (go_stmt_mutates_param(LIST_AT(stmt->switch_statement.cases, SwitchCase, i)->body, param, depth)) {
                    return true;
                }
            }
            return false;
        default:
            return false;
    }
}

void check_go_scope_parent_access(Checker *checker, const Symbol *symbol, bool is_write, int line, int col) {
    if (checker->go_scope_borrows == NULL || symbol == NULL) {
        return;
    }
    for (int i = 0; i < checker->go_scope_borrows->count; i++) {
        const GoScopeBorrow *b = LIST_AT(*checker->go_scope_borrows, GoScopeBorrow, i);
        if (b->symbol != symbol) {
            continue;
        }
        if (is_write) {
            compile_error(line, col,
                          "data race: local '%s' is modified in parent while borrowed by a running 'go' task in 'go scope'; move the write after the 'go scope' block",
                          symbol->name);
        }
        if (b->is_mut) {
            compile_error(line, col,
                          "data race: local '%s' is read in parent while mutably borrowed by a running 'go' task in 'go scope'; move the read after the 'go scope' block",
                          symbol->name);
        }
    }
}
