#include "checking/checking.h"

#include "common/diagnostics.h"

static Expression *name(const Statement *loop, const char *text) {
    Expression *value = new_expression(EXPRESSION_NAME, loop->line, loop->column);
    value->name.name = text;
    return value;
}

static Statement *binding(const Statement *loop, const char *text, Shape *shape, Expression *value) {
    Statement *statement = new_statement(STATEMENT_DECLARATION, loop->line, loop->column);
    statement->declaration.name = text;
    statement->declaration.shape = shape;
    statement->declaration.initial = value;
    return statement;
}

void lower_for_each(Checker *checker, Statement *statement) {
    Expression *iterable = statement->for_statement.iterable;
    if (check_expression(checker, iterable) != TYPE_ARRAY) {
        compile_error(iterable->line, iterable->column, "for ... in needs an array or slice");
    }

    Statement *loop = new_statement(STATEMENT_FOR, statement->line, statement->column);
    Statement *body = new_statement(STATEMENT_BLOCK, statement->line, statement->column);
    Shape *integer = new_shape(TYPE_INT, statement->line, statement->column);
    Shape *view = new_shape(TYPE_ARRAY, statement->line, statement->column);
    view->count = -1;
    view->element = iterable->shape->element;
    view->pointer_mode = managed_array(iterable->shape) ? POINTER_SHARED : POINTER_RAW;
    const char *view_name = "@foreach_view";
    const char *counter = "@foreach_index";
    loop->for_statement.initial = binding(statement, counter, integer,
        new_expression(EXPRESSION_INT, statement->line, statement->column));
    Expression *length = new_expression(EXPRESSION_FIELD, statement->line, statement->column);
    length->field.name = "length";
    length->field.base = name(statement, view_name);
    Expression *condition = new_expression(EXPRESSION_BINARY, statement->line, statement->column);
    condition->binary.operator = OP_LESS;
    condition->binary.left = name(statement, counter);
    condition->binary.right = length;
    loop->for_statement.condition = condition;
    Statement *step = new_statement(STATEMENT_INCREMENT, statement->line, statement->column);
    step->increment.target = name(statement, counter);
    step->increment.is_increment = true;
    loop->for_statement.step = step;
    loop->for_statement.body = body;

    if (statement->for_statement.index_name != NULL) {
        arena_list_push(&body->block, binding(statement, statement->for_statement.index_name, integer, name(statement, counter)));
    }
    Expression *element = new_expression(EXPRESSION_INDEX, statement->line, statement->column);
    element->index.base = name(statement, view_name);
    element->index.index = name(statement, counter);
    arena_list_push(&body->block, binding(statement, statement->for_statement.element_name, (Shape *)view->element, element));
    arena_list_push(&body->block, statement->for_statement.body);

    statement->kind = STATEMENT_BLOCK;
    statement->block = (PointerList){0};
    scopes_push(&checker->scopes);
    if (pointer_mode(iterable->shape) == POINTER_OWNED && iterable->kind != EXPRESSION_NAME && iterable->kind != EXPRESSION_FIELD) {
        Statement *owner = binding(statement, "@foreach_owner", (Shape *)iterable->shape, iterable);
        check_statement(checker, owner);
        arena_list_push(&statement->block, owner);
        iterable = name(statement, "@foreach_owner");
        check_expression(checker, iterable);
    }
    Statement *source = binding(statement, view_name, view, iterable);
    source->declaration.array_view = true;
    check_statement(checker, source);
    arena_list_push(&statement->block, source);
    check_statement(checker, loop);
    arena_list_push(&statement->block, loop);
    scopes_pop(&checker->scopes);
}
