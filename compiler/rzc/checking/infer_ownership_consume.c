#include "checking/infer_ownership_internal.h"

#include <string.h>

static bool expression_consumes_slice(const Program *program, const Expression *expr, const char *name) {
    if (expr == NULL) {
        return false;
    }
    switch (expr->kind) {
        case EXPRESSION_CALL: {
            if (expr->call.name != NULL &&
                (strcmp(expr->call.name, "shrink_string") == 0 || strcmp(expr->call.name, "shrink_array") == 0) &&
                expr->call.arguments.count >= 1) {
                const Expression *first = LIST_AT(expr->call.arguments, Expression, 0);
                if (first->kind == EXPRESSION_NAME && strcmp(first->name.name, name) == 0) {
                    return true;
                }
            }
            const Function *callee = expr->call.name != NULL ? find_function(program, expr->call.name) : NULL;
            for (int i = 0; i < expr->call.arguments.count; i++) {
                const Expression *arg = LIST_AT(expr->call.arguments, Expression, i);
                if (callee != NULL && i < callee->parameters.count &&
                    pointer_mode(LIST_AT(callee->parameters, Parameter, i)->shape) == POINTER_OWNED &&
                    arg->kind == EXPRESSION_NAME && strcmp(arg->name.name, name) == 0) {
                    return true;
                }
                if (expression_consumes_slice(program, arg, name)) {
                    return true;
                }
            }
            return expression_consumes_slice(program, expr->call.callee, name);
        }
        case EXPRESSION_UNARY:
        case EXPRESSION_DEREF:
        case EXPRESSION_ADDRESS:
            return expression_consumes_slice(program, expr->unary.operand, name);
        case EXPRESSION_CAST:
            return expression_consumes_slice(program, expr->cast.operand, name);
        case EXPRESSION_BINARY:
            return expression_consumes_slice(program, expr->binary.left, name) ||
                   expression_consumes_slice(program, expr->binary.right, name);
        case EXPRESSION_INDEX:
            return expression_consumes_slice(program, expr->index.base, name) ||
                   expression_consumes_slice(program, expr->index.index, name);
        case EXPRESSION_FIELD:
            return expression_consumes_slice(program, expr->field.base, name);
        case EXPRESSION_CONDITIONAL:
            return expression_consumes_slice(program, expr->conditional.condition, name) ||
                   expression_consumes_slice(program, expr->conditional.when_true, name) ||
                   expression_consumes_slice(program, expr->conditional.when_false, name);
        case EXPRESSION_LIST:
            for (int i = 0; i < expr->list.count; i++) {
                if (expression_consumes_slice(program, LIST_AT(expr->list, Expression, i), name)) {
                    return true;
                }
            }
            return false;
        default:
            return false;
    }
}

bool infer_ownership_statement_consumes_slice(const Program *program, const Statement *stmt, const char *name) {
    if (stmt == NULL) {
        return false;
    }
    switch (stmt->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < stmt->block.count; i++) {
                if (infer_ownership_statement_consumes_slice(program, LIST_AT(stmt->block, Statement, i), name)) {
                    return true;
                }
            }
            return false;
        case STATEMENT_DECLARATION:
            return expression_consumes_slice(program, stmt->declaration.initial, name);
        case STATEMENT_ASSIGNMENT:
            if (stmt->assignment.target->kind == EXPRESSION_NAME &&
                strcmp(stmt->assignment.target->name.name, name) == 0) {
                return true;
            }
            return expression_consumes_slice(program, stmt->assignment.value, name);
        case STATEMENT_IF:
            return expression_consumes_slice(program, stmt->if_statement.condition, name) ||
                   infer_ownership_statement_consumes_slice(program, stmt->if_statement.then_branch, name) ||
                   infer_ownership_statement_consumes_slice(program, stmt->if_statement.else_branch, name);
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            return expression_consumes_slice(program, stmt->while_statement.condition, name) ||
                   infer_ownership_statement_consumes_slice(program, stmt->while_statement.body, name);
        case STATEMENT_FOR:
            return infer_ownership_statement_consumes_slice(program, stmt->for_statement.initial, name) ||
                   expression_consumes_slice(program, stmt->for_statement.condition, name) ||
                   infer_ownership_statement_consumes_slice(program, stmt->for_statement.step, name) ||
                   expression_consumes_slice(program, stmt->for_statement.iterable, name) ||
                   infer_ownership_statement_consumes_slice(program, stmt->for_statement.body, name);
        case STATEMENT_SWITCH:
            for (int i = 0; i < stmt->switch_statement.cases.count; i++) {
                if (infer_ownership_statement_consumes_slice(program, LIST_AT(stmt->switch_statement.cases, SwitchCase, i)->body, name)) {
                    return true;
                }
            }
            return false;
        case STATEMENT_RETURN:
            return expression_consumes_slice(program, stmt->return_value, name);
        case STATEMENT_CALL:
            return expression_consumes_slice(program, stmt->call, name);
        default:
            return false;
    }
}
