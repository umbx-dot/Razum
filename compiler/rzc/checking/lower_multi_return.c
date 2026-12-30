#include "checking/checking.h"

#include <stdio.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"

static void rewrite_returns_in_block(Function *function, Statement *block, int *counter);

static void rewrite_return_statement(Function *function, Statement *statement, PointerList *out, int *counter) {
    bool has_sret = function->sret_shape != NULL;
    if (statement->extra_return_values.count != function->extra_returns) {
        compile_error(statement->line, statement->column, "'%s' returns %d values, not %d",
                      function->name, function->extra_returns + 1,
                      statement->return_value == NULL ? 0 : statement->extra_return_values.count + 1);
    }
    if (function->extra_returns == 0 && !has_sret) {
        arena_list_push(out, statement);
        return;
    }
    if (statement->return_value == NULL) {
        compile_error(statement->line, statement->column, "'%s' must return %s",
                      function->name, has_sret ? describe_shape(function->sret_shape) : type_with_article(function->return_type));
    }
    int base_param = visible_parameter_count(function);
    const Shape *first_ret_shape = has_sret ? function->sret_shape : function->return_shape;
    char first_name[32];
    snprintf(first_name, sizeof first_name, "@mret_%d_0", *counter);
    const char *first_copy = arena_copy_text(first_name, strlen(first_name));
    Statement *first_decl = new_statement(STATEMENT_DECLARATION, statement->line, statement->column);
    first_decl->declaration.name = first_copy;
    Shape *first_shape = arena_alloc(sizeof *first_shape);
    *first_shape = *first_ret_shape;
    first_decl->declaration.shape = first_shape;
    first_decl->declaration.type = first_shape->kind;
    first_decl->declaration.initial = statement->return_value;
    arena_list_push(out, first_decl);
    const char **temp_names = function->extra_returns > 0
        ? arena_alloc((size_t)function->extra_returns * sizeof *temp_names)
        : NULL;
    for (int i = 0; i < function->extra_returns; i++) {
        const Parameter *param = LIST_AT(function->parameters, Parameter, base_param + i);
        char name_buf[32];
        snprintf(name_buf, sizeof name_buf, "@mret_%d_%d", *counter, i + 1);
        temp_names[i] = arena_copy_text(name_buf, strlen(name_buf));
        Statement *decl = new_statement(STATEMENT_DECLARATION, statement->line, statement->column);
        decl->declaration.name = temp_names[i];
        Shape *elem = arena_alloc(sizeof *elem);
        *elem = *param->shape->element;
        decl->declaration.shape = elem;
        decl->declaration.type = elem->kind;
        decl->declaration.initial = LIST_AT(statement->extra_return_values, Expression, i);
        arena_list_push(out, decl);
    }
    for (int i = 0; i < function->extra_returns; i++) {
        const Parameter *param = LIST_AT(function->parameters, Parameter, base_param + i);
        Expression *param_ref = new_expression(EXPRESSION_NAME, statement->line, statement->column);
        param_ref->name.name = param->name;
        Expression *deref = new_expression(EXPRESSION_DEREF, statement->line, statement->column);
        deref->unary.operand = param_ref;
        Expression *val_ref = new_expression(EXPRESSION_NAME, statement->line, statement->column);
        val_ref->name.name = temp_names[i];
        Statement *store = new_statement(STATEMENT_ASSIGNMENT, statement->line, statement->column);
        store->assignment.target = deref;
        store->assignment.operator = OP_ASSIGN;
        store->assignment.value = val_ref;
        arena_list_push(out, store);
    }
    if (has_sret) {
        const Parameter *sret_param = LIST_AT(function->parameters, Parameter, function->parameters.count - 1);
        Expression *param_ref = new_expression(EXPRESSION_NAME, statement->line, statement->column);
        param_ref->name.name = sret_param->name;
        Expression *deref = new_expression(EXPRESSION_DEREF, statement->line, statement->column);
        deref->unary.operand = param_ref;
        Expression *val_ref = new_expression(EXPRESSION_NAME, statement->line, statement->column);
        val_ref->name.name = first_copy;
        Statement *store = new_statement(STATEMENT_ASSIGNMENT, statement->line, statement->column);
        store->assignment.target = deref;
        store->assignment.operator = OP_ASSIGN;
        store->assignment.value = val_ref;
        arena_list_push(out, store);
        statement->return_value = NULL;
    } else {
        Expression *ret_ref = new_expression(EXPRESSION_NAME, statement->line, statement->column);
        ret_ref->name.name = first_copy;
        statement->return_value = ret_ref;
    }
    statement->extra_return_values = (PointerList){0};
    arena_list_push(out, statement);
    (*counter)++;
}

static void rewrite_returns_in_stmt(Function *function, Statement *statement, PointerList *out, int *counter) {
    if (statement == NULL) {
        return;
    }
    switch (statement->kind) {
        case STATEMENT_RETURN:
            rewrite_return_statement(function, statement, out, counter);
            return;
        case STATEMENT_BLOCK:
            rewrite_returns_in_block(function, statement, counter);
            arena_list_push(out, statement);
            return;
        case STATEMENT_IF:
            rewrite_returns_in_block(function, statement->if_statement.then_branch, counter);
            if (statement->if_statement.else_branch != NULL) {
                if (statement->if_statement.else_branch->kind == STATEMENT_BLOCK) {
                    rewrite_returns_in_block(function, statement->if_statement.else_branch, counter);
                } else {
                    PointerList single = {0};
                    rewrite_returns_in_stmt(function, statement->if_statement.else_branch, &single, counter);
                    if (single.count == 1) {
                        statement->if_statement.else_branch = LIST_AT(single, Statement, 0);
                    }
                }
            }
            arena_list_push(out, statement);
            return;
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            rewrite_returns_in_block(function, statement->while_statement.body, counter);
            arena_list_push(out, statement);
            return;
        case STATEMENT_FOR:
            rewrite_returns_in_block(function, statement->for_statement.body, counter);
            arena_list_push(out, statement);
            return;
        case STATEMENT_SWITCH:
            for (int i = 0; i < statement->switch_statement.cases.count; i++) {
                rewrite_returns_in_block(function, LIST_AT(statement->switch_statement.cases, SwitchCase, i)->body, counter);
            }
            arena_list_push(out, statement);
            return;
        default:
            arena_list_push(out, statement);
            return;
    }
}

static void rewrite_returns_in_block(Function *function, Statement *block, int *counter) {
    if (block == NULL || block->kind != STATEMENT_BLOCK) {
        return;
    }
    PointerList updated = {0};
    for (int i = 0; i < block->block.count; i++) {
        rewrite_returns_in_stmt(function, LIST_AT(block->block, Statement, i), &updated, counter);
    }
    block->block = updated;
}

void lower_multi_return(Function *function) {
    if (function->body == NULL) {
        return;
    }
    int counter = 0;
    rewrite_returns_in_block(function, function->body, &counter);
}
