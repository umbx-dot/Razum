#include "checking/infer_ownership_internal.h"

#include <string.h>

bool infer_ownership_is_owned_struct_shape(const Program *program, const Shape *shape) {
    if (shape == NULL || shape->kind != TYPE_STRUCT) {
        return false;
    }
    const StructType *structure = shape->structure != NULL ? shape->structure : find_struct(program, shape->struct_name);
    return structure != NULL && structure->has_owned_fields;
}

bool infer_ownership_is_unsized_slice(const Shape *shape) {
    return shape != NULL && shape->kind == TYPE_ARRAY && shape->count < 0 && !owned_string(shape);
}

int infer_ownership_parameter_index_of(const Function *function, const char *name) {
    for (int i = 0; i < function->parameters.count; i++) {
        if (strcmp(LIST_AT(function->parameters, Parameter, i)->name, name) == 0) {
            return i;
        }
    }
    return -1;
}

const char *infer_ownership_root_name_of(const Expression *expression) {
    while (expression != NULL) {
        if (expression->kind == EXPRESSION_NAME) {
            return expression->name.name;
        }
        if (expression->kind == EXPRESSION_FIELD) {
            expression = expression->field.base;
        } else if (expression->kind == EXPRESSION_INDEX) {
            expression = expression->index.base;
        } else if (expression->kind == EXPRESSION_DEREF || expression->kind == EXPRESSION_ADDRESS) {
            expression = expression->unary.operand;
        } else {
            return NULL;
        }
    }
    return NULL;
}

static bool expression_mutates_param(const Program *program, const Expression *expr, const char *name) {
    if (expr == NULL) {
        return false;
    }
    switch (expr->kind) {
        case EXPRESSION_CALL: {
            const Function *callee = expr->call.name != NULL ? find_function(program, expr->call.name) : NULL;
            for (int i = 0; i < expr->call.arguments.count; i++) {
                const Expression *arg = LIST_AT(expr->call.arguments, Expression, i);
                if (callee != NULL && i < callee->parameters.count) {
                    const Parameter *param = LIST_AT(callee->parameters, Parameter, i);
                    if (pointer_mode(param->shape) == POINTER_EXCLUSIVE) {
                        const char *root = infer_ownership_root_name_of(arg);
                        if (root != NULL && strcmp(root, name) == 0) {
                            return true;
                        }
                    }
                }
                if (expression_mutates_param(program, arg, name)) {
                    return true;
                }
            }
            return expression_mutates_param(program, expr->call.callee, name);
        }
        case EXPRESSION_ADDRESS: {
            const char *root = infer_ownership_root_name_of(expr->unary.operand);
            return root != NULL && strcmp(root, name) == 0;
        }
        case EXPRESSION_UNARY:
        case EXPRESSION_DEREF:
            return expression_mutates_param(program, expr->unary.operand, name);
        case EXPRESSION_CAST:
            return expression_mutates_param(program, expr->cast.operand, name);
        case EXPRESSION_BINARY:
            return expression_mutates_param(program, expr->binary.left, name) ||
                   expression_mutates_param(program, expr->binary.right, name);
        case EXPRESSION_INDEX:
            return expression_mutates_param(program, expr->index.base, name) ||
                   expression_mutates_param(program, expr->index.index, name);
        case EXPRESSION_FIELD:
            return expression_mutates_param(program, expr->field.base, name);
        case EXPRESSION_CONDITIONAL:
            return expression_mutates_param(program, expr->conditional.condition, name) ||
                   expression_mutates_param(program, expr->conditional.when_true, name) ||
                   expression_mutates_param(program, expr->conditional.when_false, name);
        case EXPRESSION_LIST:
            for (int i = 0; i < expr->list.count; i++) {
                if (expression_mutates_param(program, LIST_AT(expr->list, Expression, i), name)) {
                    return true;
                }
            }
            return false;
        default:
            return false;
    }
}

bool infer_ownership_statement_mutates_param(const Program *program, const Statement *stmt, const char *name) {
    if (stmt == NULL) {
        return false;
    }
    switch (stmt->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < stmt->block.count; i++) {
                if (infer_ownership_statement_mutates_param(program, LIST_AT(stmt->block, Statement, i), name)) {
                    return true;
                }
            }
            return false;
        case STATEMENT_DECLARATION:
            return expression_mutates_param(program, stmt->declaration.initial, name);
        case STATEMENT_ASSIGNMENT: {
            const char *root = infer_ownership_root_name_of(stmt->assignment.target);
            if (root != NULL && strcmp(root, name) == 0) {
                return true;
            }
            return expression_mutates_param(program, stmt->assignment.target, name) ||
                   expression_mutates_param(program, stmt->assignment.value, name);
        }
        case STATEMENT_INCREMENT: {
            const char *root = infer_ownership_root_name_of(stmt->increment.target);
            return root != NULL && strcmp(root, name) == 0;
        }
        case STATEMENT_IF:
            return expression_mutates_param(program, stmt->if_statement.condition, name) ||
                   infer_ownership_statement_mutates_param(program, stmt->if_statement.then_branch, name) ||
                   infer_ownership_statement_mutates_param(program, stmt->if_statement.else_branch, name);
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            return expression_mutates_param(program, stmt->while_statement.condition, name) ||
                   infer_ownership_statement_mutates_param(program, stmt->while_statement.body, name);
        case STATEMENT_FOR:
            return infer_ownership_statement_mutates_param(program, stmt->for_statement.initial, name) ||
                   expression_mutates_param(program, stmt->for_statement.condition, name) ||
                   infer_ownership_statement_mutates_param(program, stmt->for_statement.step, name) ||
                   expression_mutates_param(program, stmt->for_statement.iterable, name) ||
                   infer_ownership_statement_mutates_param(program, stmt->for_statement.body, name);
        case STATEMENT_SWITCH:
            if (expression_mutates_param(program, stmt->switch_statement.value, name)) {
                return true;
            }
            for (int i = 0; i < stmt->switch_statement.cases.count; i++) {
                if (infer_ownership_statement_mutates_param(program, LIST_AT(stmt->switch_statement.cases, SwitchCase, i)->body, name)) {
                    return true;
                }
            }
            return false;
        case STATEMENT_RETURN:
            return expression_mutates_param(program, stmt->return_value, name);
        case STATEMENT_CALL:
            return expression_mutates_param(program, stmt->call, name);
        default:
            return false;
    }
}
