#include "checking/infer_ownership_internal.h"

#include <string.h>

bool infer_ownership_expr_produces_owned_string(const Program *program, const Expression *expr) {
    if (expr == NULL) {
        return false;
    }
    if (expr->kind == EXPRESSION_LIST && expr->is_format) {
        return true;
    }
    if (expr->kind == EXPRESSION_CALL && expr->call.name != NULL) {
        if (strcmp(expr->call.name, "shrink_string") == 0 || strcmp(expr->call.name, "clone") == 0) {
            return true;
        }
        const Function *callee = find_function(program, expr->call.name);
        return callee != NULL && owned_string(callee->return_shape);
    }
    if (expr->kind == EXPRESSION_CONDITIONAL) {
        return infer_ownership_expr_produces_owned_string(program, expr->conditional.when_true) ||
               infer_ownership_expr_produces_owned_string(program, expr->conditional.when_false);
    }
    return false;
}

static bool expression_produces_owned_slice(const Program *program, const Expression *expr) {
    if (expr == NULL) {
        return false;
    }
    if (expr->kind == EXPRESSION_NEW && expr->allocation.count != NULL && expr->allocation.checked) {
        return true;
    }
    if (expr->kind == EXPRESSION_LIST && expr->shape != NULL && expr->shape->kind == TYPE_ARRAY && expr->shape->count < 0) {
        return true;
    }
    if (expr->kind == EXPRESSION_CAST && expr->cast.shape != NULL && expr->cast.shape->kind == TYPE_ARRAY && expr->cast.shape->count < 0) {
        return true;
    }
    if (expr->kind == EXPRESSION_CALL && expr->call.name != NULL) {
        if (strcmp(expr->call.name, "shrink_array") == 0 || strcmp(expr->call.name, "clone") == 0 ||
            strcmp(expr->call.name, "append") == 0) {
            return true;
        }
        const Function *callee = find_function(program, expr->call.name);
        return callee != NULL && infer_ownership_is_unsized_slice(callee->return_shape) &&
               pointer_mode(callee->return_shape) == POINTER_OWNED;
    }
    if (expr->kind == EXPRESSION_CONDITIONAL) {
        return expression_produces_owned_slice(program, expr->conditional.when_true) ||
               expression_produces_owned_slice(program, expr->conditional.when_false);
    }
    return false;
}

static bool local_initialized_owned(const Program *program, const Statement *stmt, const char *name, bool for_string) {
    if (stmt == NULL) {
        return false;
    }
    if (stmt->kind == STATEMENT_BLOCK) {
        for (int i = 0; i < stmt->block.count; i++) {
            if (local_initialized_owned(program, LIST_AT(stmt->block, Statement, i), name, for_string)) {
                return true;
            }
        }
        return false;
    }
    if (stmt->kind == STATEMENT_DECLARATION && strcmp(stmt->declaration.name, name) == 0) {
        if (!for_string && stmt->declaration.shape != NULL && stmt->declaration.shape->kind != TYPE_ARRAY) {
            return false;
        }
        return for_string ? infer_ownership_expr_produces_owned_string(program, stmt->declaration.initial)
                          : expression_produces_owned_slice(program, stmt->declaration.initial);
    }
    if (stmt->kind == STATEMENT_IF) {
        return local_initialized_owned(program, stmt->if_statement.then_branch, name, for_string) ||
               local_initialized_owned(program, stmt->if_statement.else_branch, name, for_string);
    }
    return false;
}

static bool expr_is_slice_or_array(const ReturnScan *scan, const Expression *expr) {
    if (expr == NULL) {
        return false;
    }
    if (expression_produces_owned_slice(scan->program, expr)) {
        return true;
    }
    if (expr->kind == EXPRESSION_NAME) {
        int idx = infer_ownership_parameter_index_of(scan->function, expr->name.name);
        if (idx >= 0) {
            const Parameter *p = LIST_AT(scan->function->parameters, Parameter, idx);
            return p->shape != NULL && p->shape->kind == TYPE_ARRAY;
        }
        return local_initialized_owned(scan->program, scan->function->body, expr->name.name, false);
    }
    return false;
}

void infer_ownership_scan_returns(ReturnScan *scan, const Statement *stmt) {
    if (stmt == NULL) {
        return;
    }
    switch (stmt->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < stmt->block.count; i++) {
                infer_ownership_scan_returns(scan, LIST_AT(stmt->block, Statement, i));
            }
            return;
        case STATEMENT_IF:
            infer_ownership_scan_returns(scan, stmt->if_statement.then_branch);
            infer_ownership_scan_returns(scan, stmt->if_statement.else_branch);
            return;
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            infer_ownership_scan_returns(scan, stmt->while_statement.body);
            return;
        case STATEMENT_FOR:
            infer_ownership_scan_returns(scan, stmt->for_statement.body);
            return;
        case STATEMENT_SWITCH:
            for (int i = 0; i < stmt->switch_statement.cases.count; i++) {
                infer_ownership_scan_returns(scan, LIST_AT(stmt->switch_statement.cases, SwitchCase, i)->body);
            }
            return;
        case STATEMENT_RETURN: {
            const Expression *value = stmt->return_value;
            if (value == NULL) {
                return;
            }
            if (infer_ownership_expr_produces_owned_string(scan->program, value)) {
                scan->returns_owned_string = true;
            } else if (value->kind == EXPRESSION_CAST && value->cast.shape != NULL && value->cast.shape->kind == TYPE_STRING &&
                       (expr_is_slice_or_array(scan, value->cast.operand) ||
                        infer_ownership_expr_produces_owned_string(scan->program, value->cast.operand))) {
                scan->returns_owned_string = true;
            } else if (value->kind == EXPRESSION_NAME &&
                       local_initialized_owned(scan->program, scan->function->body, value->name.name, true)) {
                scan->returns_owned_string = true;
            }
            if (expression_produces_owned_slice(scan->program, value)) {
                scan->returns_owned_slice = true;
            } else if (value->kind == EXPRESSION_NAME) {
                if (local_initialized_owned(scan->program, scan->function->body, value->name.name, false)) {
                    scan->returns_owned_slice = true;
                } else {
                    int idx = infer_ownership_parameter_index_of(scan->function, value->name.name);
                    if (idx >= 0) {
                        scan->returned_param = idx + 1;
                    }
                }
            } else if (value->kind == EXPRESSION_FIELD) {
                const char *root = infer_ownership_root_name_of(value);
                if (root != NULL) {
                    int idx = infer_ownership_parameter_index_of(scan->function, root);
                    if (idx >= 0) {
                        scan->borrow_source = idx + 1;
                    }
                }
            }
            if (value->kind == EXPRESSION_CALL && value->call.name != NULL) {
                if (strcmp(value->call.name, "slice") == 0 && value->call.arguments.count >= 1) {
                    const char *root = infer_ownership_root_name_of(LIST_AT(value->call.arguments, Expression, 0));
                    if (root != NULL) {
                        int idx = infer_ownership_parameter_index_of(scan->function, root);
                        if (idx >= 0) {
                            scan->borrow_source = idx + 1;
                        }
                    }
                } else {
                    const Function *callee = find_function(scan->program, value->call.name);
                    if (callee != NULL && callee->borrow_source > 0 &&
                        callee->borrow_source - 1 < value->call.arguments.count) {
                        const char *root = infer_ownership_root_name_of(LIST_AT(value->call.arguments, Expression, callee->borrow_source - 1));
                        if (root != NULL) {
                            int idx = infer_ownership_parameter_index_of(scan->function, root);
                            if (idx >= 0) {
                                scan->borrow_source = idx + 1;
                            }
                        }
                    }
                }
            }
            return;
        }
        default:
            return;
    }
}
