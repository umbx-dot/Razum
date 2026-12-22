#pragma once

#include "checking/checking.h"

static inline Expression *loop_name(const Statement *loop, const char *text) {
    Expression *value = new_expression(EXPRESSION_NAME, loop->line, loop->column);
    value->name.name = text;
    return value;
}

static inline Statement *loop_binding(const Statement *loop, const char *text, Shape *shape, Expression *value) {
    Statement *statement = new_statement(STATEMENT_DECLARATION, loop->line, loop->column);
    statement->declaration.name = text;
    statement->declaration.shape = shape;
    statement->declaration.initial = value;
    return statement;
}
