#include "checking/loop_binding.h"

#include <string.h>

#include "common/diagnostics.h"

void lower_for_each(Checker *checker, Statement *statement) {
    Expression *iterable = statement->for_statement.iterable;
    if (iterable->kind == EXPRESSION_CALL && iterable->call.callee == NULL && strcmp(iterable->call.name, "range") == 0 &&
        scopes_find(&checker->scopes, "range") == NULL && find_function(checker->program, "range") == NULL) {
        lower_range(checker, statement);
        return;
    }
    if (iterable->kind == EXPRESSION_FIELD && iterable->field.base != NULL &&
        iterable->field.base->kind == EXPRESSION_NAME &&
        strcmp(iterable->field.base->name.name, "os") == 0 &&
        strcmp(iterable->field.name, "Args") == 0 &&
        scopes_find(&checker->scopes, "os") == NULL &&
        find_global(checker->program, "__os_args_len") != NULL) {
        checker->program->uses_os_args = true;
        Statement *loop = new_statement(STATEMENT_FOR, statement->line, statement->column);
        Statement *body = new_statement(STATEMENT_BLOCK, statement->line, statement->column);
        Shape *integer = new_shape(TYPE_LONG, statement->line, statement->column);
        Shape *text_shape = new_shape(TYPE_STRING, statement->line, statement->column);
        const char *counter = "@foreach_index";
        loop->for_statement.initial = loop_binding(statement, counter, integer,
            new_expression(EXPRESSION_INT, statement->line, statement->column));
        Expression *condition = new_expression(EXPRESSION_BINARY, statement->line, statement->column);
        condition->binary.operator = OP_LESS;
        condition->binary.left = loop_name(statement, counter);
        condition->binary.right = loop_name(statement, "__os_args_len");
        loop->for_statement.condition = condition;
        Statement *step = new_statement(STATEMENT_INCREMENT, statement->line, statement->column);
        step->increment.target = loop_name(statement, counter);
        step->increment.is_increment = true;
        loop->for_statement.step = step;
        loop->for_statement.body = body;
        if (statement->for_statement.index_name != NULL) {
            arena_list_push(&body->block, loop_binding(statement, statement->for_statement.index_name, integer, loop_name(statement, counter)));
        }
        Expression *element = new_expression(EXPRESSION_INDEX, statement->line, statement->column);
        element->index.base = loop_name(statement, "__os_args_data");
        element->index.index = loop_name(statement, counter);
        arena_list_push(&body->block, loop_binding(statement, statement->for_statement.element_name, text_shape, element));
        arena_list_push(&body->block, statement->for_statement.body);
        *statement = *loop;
        check_statement(checker, statement);
        return;
    }
    ValueType iterable_type = check_expression(checker, iterable);
    if (iterable_type == TYPE_STRING) {
        Statement *loop = new_statement(STATEMENT_FOR, statement->line, statement->column);
        Statement *body = new_statement(STATEMENT_BLOCK, statement->line, statement->column);
        Shape *integer = new_shape(TYPE_INT, statement->line, statement->column);
        Shape *text_shape = new_shape(TYPE_STRING, statement->line, statement->column);
        Shape *char_shape = new_shape(TYPE_CHAR, statement->line, statement->column);
        const char *text_name = "@foreach_text";
        const char *len_name = "@foreach_len";
        const char *counter = "@foreach_index";
        loop->for_statement.initial = loop_binding(statement, counter, integer,
            new_expression(EXPRESSION_INT, statement->line, statement->column));
        Expression *condition = new_expression(EXPRESSION_BINARY, statement->line, statement->column);
        condition->binary.operator = OP_LESS;
        condition->binary.left = loop_name(statement, counter);
        condition->binary.right = loop_name(statement, len_name);
        loop->for_statement.condition = condition;
        Statement *step = new_statement(STATEMENT_INCREMENT, statement->line, statement->column);
        step->increment.target = loop_name(statement, counter);
        step->increment.is_increment = true;
        loop->for_statement.step = step;
        loop->for_statement.body = body;
        if (statement->for_statement.index_name != NULL) {
            arena_list_push(&body->block, loop_binding(statement, statement->for_statement.index_name, integer, loop_name(statement, counter)));
        }
        Expression *element = new_expression(EXPRESSION_INDEX, statement->line, statement->column);
        element->index.base = loop_name(statement, text_name);
        element->index.index = loop_name(statement, counter);
        arena_list_push(&body->block, loop_binding(statement, statement->for_statement.element_name, char_shape, element));
        arena_list_push(&body->block, statement->for_statement.body);

        statement->kind = STATEMENT_BLOCK;
        statement->block = (PointerList){0};
        scopes_push(&checker->scopes);
        Statement *text_bind = loop_binding(statement, text_name, text_shape, iterable);
        check_statement(checker, text_bind);
        arena_list_push(&statement->block, text_bind);
        Expression *len_expr = new_expression(EXPRESSION_FIELD, statement->line, statement->column);
        len_expr->field.name = "length";
        len_expr->field.base = loop_name(statement, text_name);
        Statement *len_bind = loop_binding(statement, len_name, integer, len_expr);
        check_statement(checker, len_bind);
        arena_list_push(&statement->block, len_bind);
        check_statement(checker, loop);
        arena_list_push(&statement->block, loop);
        scopes_pop(&checker->scopes);
        return;
    }
    if (is_integer(iterable_type)) {
        Expression *call = new_expression(EXPRESSION_CALL, iterable->line, iterable->column);
        call->call.name = "range";
        arena_list_push(&call->call.arguments, iterable);
        statement->for_statement.iterable = call;
        lower_range(checker, statement);
        return;
    }
    if (iterable_type != TYPE_ARRAY) {
        compile_error(iterable->line, iterable->column, "for ... range needs an integer, string, array, or slice");
    }

    Statement *loop = new_statement(STATEMENT_FOR, statement->line, statement->column);
    Statement *body = new_statement(STATEMENT_BLOCK, statement->line, statement->column);
    Shape *integer = new_shape(TYPE_LONG, statement->line, statement->column);
    Shape *view = new_shape(TYPE_ARRAY, statement->line, statement->column);
    view->count = -1;
    view->element = iterable->shape->element;
    view->pointer_mode = managed_array(iterable->shape) ? POINTER_SHARED : POINTER_RAW;
    const char *view_name = "@foreach_view";
    const char *counter = "@foreach_index";
    loop->for_statement.initial = loop_binding(statement, counter, integer,
        new_expression(EXPRESSION_INT, statement->line, statement->column));
    Expression *length = new_expression(EXPRESSION_FIELD, statement->line, statement->column);
    length->field.name = "length";
    length->field.base = loop_name(statement, view_name);
    Expression *condition = new_expression(EXPRESSION_BINARY, statement->line, statement->column);
    condition->binary.operator = OP_LESS;
    condition->binary.left = loop_name(statement, counter);
    condition->binary.right = length;
    loop->for_statement.condition = condition;
    Statement *step = new_statement(STATEMENT_INCREMENT, statement->line, statement->column);
    step->increment.target = loop_name(statement, counter);
    step->increment.is_increment = true;
    loop->for_statement.step = step;
    loop->for_statement.body = body;

    if (statement->for_statement.index_name != NULL) {
        arena_list_push(&body->block, loop_binding(statement, statement->for_statement.index_name, integer, loop_name(statement, counter)));
    }
    Expression *element = new_expression(EXPRESSION_INDEX, statement->line, statement->column);
    element->index.base = loop_name(statement, view_name);
    element->index.index = loop_name(statement, counter);
    arena_list_push(&body->block, loop_binding(statement, statement->for_statement.element_name, (Shape *)view->element, element));
    arena_list_push(&body->block, statement->for_statement.body);

    statement->kind = STATEMENT_BLOCK;
    statement->block = (PointerList){0};
    scopes_push(&checker->scopes);
    if (pointer_mode(iterable->shape) == POINTER_OWNED && iterable->kind != EXPRESSION_NAME && iterable->kind != EXPRESSION_FIELD) {
        Statement *owner = loop_binding(statement, "@foreach_owner", (Shape *)iterable->shape, iterable);
        check_statement(checker, owner);
        arena_list_push(&statement->block, owner);
        iterable = loop_name(statement, "@foreach_owner");
        check_expression(checker, iterable);
    }
    Statement *source = loop_binding(statement, view_name, view, iterable);
    source->declaration.array_view = true;
    check_statement(checker, source);
    arena_list_push(&statement->block, source);
    check_statement(checker, loop);
    arena_list_push(&statement->block, loop);
    scopes_pop(&checker->scopes);
}
