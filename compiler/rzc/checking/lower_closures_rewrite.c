#include "checking/lower_closures_internal.h"

#include <string.h>

static bool name_in(const PointerList *list, const char *name) {
    for (int i = 0; i < list->count; i++) {
        if (strcmp(LIST_AT(*list, const char, i), name) == 0) {
            return true;
        }
    }
    return false;
}

static Expression *rewrite_expr(Expression *expr, const PointerList *mutated, PointerList *shadowed) {
    if (expr == NULL) {
        return NULL;
    }
    switch (expr->kind) {
        case EXPRESSION_NAME:
            if (name_in(mutated, expr->name.name) && !name_in(shadowed, expr->name.name)) {
                Expression *deref = new_expression(EXPRESSION_DEREF, expr->line, expr->column);
                deref->unary.operand = expr;
                return deref;
            }
            return expr;
        case EXPRESSION_CALL:
            expr->call.callee = rewrite_expr(expr->call.callee, mutated, shadowed);
            for (int i = 0; i < expr->call.arguments.count; i++) {
                expr->call.arguments.items[i] = rewrite_expr(LIST_AT(expr->call.arguments, Expression, i), mutated, shadowed);
            }
            return expr;
        case EXPRESSION_ADDRESS:
            if (expr->unary.operand != NULL && expr->unary.operand->kind == EXPRESSION_NAME &&
                name_in(mutated, expr->unary.operand->name.name) && !name_in(shadowed, expr->unary.operand->name.name)) {
                return expr->unary.operand;
            }
            expr->unary.operand = rewrite_expr(expr->unary.operand, mutated, shadowed);
            return expr;
        case EXPRESSION_UNARY:
        case EXPRESSION_DEREF:
            expr->unary.operand = rewrite_expr(expr->unary.operand, mutated, shadowed);
            return expr;
        case EXPRESSION_BINARY:
            expr->binary.left = rewrite_expr(expr->binary.left, mutated, shadowed);
            expr->binary.right = rewrite_expr(expr->binary.right, mutated, shadowed);
            return expr;
        case EXPRESSION_CAST:
            expr->cast.operand = rewrite_expr(expr->cast.operand, mutated, shadowed);
            return expr;
        case EXPRESSION_INDEX:
            expr->index.base = rewrite_expr(expr->index.base, mutated, shadowed);
            expr->index.index = rewrite_expr(expr->index.index, mutated, shadowed);
            return expr;
        case EXPRESSION_FIELD:
            expr->field.base = rewrite_expr(expr->field.base, mutated, shadowed);
            return expr;
        case EXPRESSION_CONDITIONAL:
            expr->conditional.condition = rewrite_expr(expr->conditional.condition, mutated, shadowed);
            expr->conditional.when_true = rewrite_expr(expr->conditional.when_true, mutated, shadowed);
            expr->conditional.when_false = rewrite_expr(expr->conditional.when_false, mutated, shadowed);
            return expr;
        case EXPRESSION_NEW:
            expr->allocation.count = rewrite_expr(expr->allocation.count, mutated, shadowed);
            return expr;
        case EXPRESSION_LIST:
            for (int i = 0; i < expr->list.count; i++) {
                expr->list.items[i] = rewrite_expr(LIST_AT(expr->list, Expression, i), mutated, shadowed);
            }
            return expr;
        case EXPRESSION_FUNCTION: {
            if (!expr->is_func_literal || expr->function_value == NULL) {
                return expr;
            }
            Function *lit = expr->function_value;
            int saved = shadowed->count;
            for (int i = 0; i < lit->parameters.count; i++) {
                arena_list_push(shadowed, (void *)LIST_AT(lit->parameters, Parameter, i)->name);
            }
            closure_rewrite_mutated_stmt(lit->body, mutated, shadowed);
            shadowed->count = saved;
            return expr;
        }
        default:
            return expr;
    }
}

void closure_rewrite_mutated_stmt(Statement *stmt, const PointerList *mutated, PointerList *shadowed) {
    if (stmt == NULL || mutated->count == 0) {
        return;
    }
    switch (stmt->kind) {
        case STATEMENT_BLOCK: {
            int saved = shadowed->count;
            for (int i = 0; i < stmt->block.count; i++) {
                closure_rewrite_mutated_stmt(LIST_AT(stmt->block, Statement, i), mutated, shadowed);
            }
            shadowed->count = saved;
            break;
        }
        case STATEMENT_DECLARATION:
            stmt->declaration.initial = rewrite_expr(stmt->declaration.initial, mutated, shadowed);
            arena_list_push(shadowed, (void *)stmt->declaration.name);
            break;
        case STATEMENT_MULTI_BIND:
            stmt->multi_bind.call = rewrite_expr(stmt->multi_bind.call, mutated, shadowed);
            if (stmt->multi_bind.is_declare) {
                for (int i = 0; i < stmt->multi_bind.targets.count; i++) {
                    arena_list_push(shadowed, stmt->multi_bind.targets.items[i]);
                }
            }
            break;
        case STATEMENT_ASSIGNMENT:
            stmt->assignment.target = rewrite_expr(stmt->assignment.target, mutated, shadowed);
            stmt->assignment.value = rewrite_expr(stmt->assignment.value, mutated, shadowed);
            break;
        case STATEMENT_INCREMENT:
            stmt->increment.target = rewrite_expr(stmt->increment.target, mutated, shadowed);
            break;
        case STATEMENT_IF:
            stmt->if_statement.condition = rewrite_expr(stmt->if_statement.condition, mutated, shadowed);
            closure_rewrite_mutated_stmt(stmt->if_statement.then_branch, mutated, shadowed);
            closure_rewrite_mutated_stmt(stmt->if_statement.else_branch, mutated, shadowed);
            break;
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            stmt->while_statement.condition = rewrite_expr(stmt->while_statement.condition, mutated, shadowed);
            closure_rewrite_mutated_stmt(stmt->while_statement.body, mutated, shadowed);
            break;
        case STATEMENT_FOR: {
            int saved = shadowed->count;
            if (stmt->for_statement.iterable != NULL) {
                stmt->for_statement.iterable = rewrite_expr(stmt->for_statement.iterable, mutated, shadowed);
                if (stmt->for_statement.index_name != NULL) {
                    arena_list_push(shadowed, (void *)stmt->for_statement.index_name);
                }
                if (stmt->for_statement.element_name != NULL) {
                    arena_list_push(shadowed, (void *)stmt->for_statement.element_name);
                }
            } else {
                closure_rewrite_mutated_stmt(stmt->for_statement.initial, mutated, shadowed);
                stmt->for_statement.condition = rewrite_expr(stmt->for_statement.condition, mutated, shadowed);
                closure_rewrite_mutated_stmt(stmt->for_statement.step, mutated, shadowed);
            }
            closure_rewrite_mutated_stmt(stmt->for_statement.body, mutated, shadowed);
            shadowed->count = saved;
            break;
        }
        case STATEMENT_SWITCH:
            stmt->switch_statement.value = rewrite_expr(stmt->switch_statement.value, mutated, shadowed);
            for (int i = 0; i < stmt->switch_statement.cases.count; i++) {
                SwitchCase *c = LIST_AT(stmt->switch_statement.cases, SwitchCase, i);
                for (int v = 0; v < c->values.count; v++) {
                    c->values.items[v] = rewrite_expr(LIST_AT(c->values, Expression, v), mutated, shadowed);
                }
                closure_rewrite_mutated_stmt(c->body, mutated, shadowed);
            }
            break;
        case STATEMENT_RETURN:
            stmt->return_value = rewrite_expr(stmt->return_value, mutated, shadowed);
            for (int i = 0; i < stmt->extra_return_values.count; i++) {
                stmt->extra_return_values.items[i] = rewrite_expr(LIST_AT(stmt->extra_return_values, Expression, i), mutated, shadowed);
            }
            break;
        case STATEMENT_CALL:
            stmt->call = rewrite_expr(stmt->call, mutated, shadowed);
            break;
        case STATEMENT_DEFER:
            closure_rewrite_mutated_stmt(stmt->defer_body, mutated, shadowed);
            break;
        case STATEMENT_GO:
            stmt->go_statement.call = rewrite_expr(stmt->go_statement.call, mutated, shadowed);
            for (int i = 0; i < stmt->go_statement.arguments.count; i++) {
                stmt->go_statement.arguments.items[i] = rewrite_expr(LIST_AT(stmt->go_statement.arguments, Expression, i), mutated, shadowed);
            }
            break;
        default:
            break;
    }
}
