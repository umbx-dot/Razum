#include "checking/checking.h"

#include <stdio.h>
#include <string.h>

#include "common/arena.h"

bool hoist_owned_temporary(Checker *checker, Expression *value) {
    if (checker->hoist_target == NULL || checker->function == NULL || value == NULL ||
        pointer_mode(value->shape) != POINTER_OWNED ||
        value->kind == EXPRESSION_NAME || value->kind == EXPRESSION_FIELD) {
        return false;
    }
    char buffer[32];
    int length = snprintf(buffer, sizeof buffer, "@tmp%d", checker->temp_counter++);
    const char *name = arena_copy_text(buffer, (size_t)length);
    Expression *initial = new_expression(value->kind, value->line, value->column);
    *initial = *value;
    Shape *shape = (Shape *)value->shape;
    Symbol *symbol = scopes_declare(&checker->scopes, name, shape, SYMBOL_LOCAL, value->line, value->column, 0);
    Statement *declaration = new_statement(STATEMENT_DECLARATION, value->line, value->column);
    declaration->declaration.name = name;
    declaration->declaration.shape = shape;
    declaration->declaration.type = value->type;
    declaration->declaration.initial = initial;
    declaration->declaration.symbol = symbol;
    arena_list_push(checker->hoist_target, declaration);
    checker->function->has_managed_values = true;
    int line = value->line;
    int column = value->column;
    ValueType type = value->type;
    *value = (Expression){
        .kind = EXPRESSION_NAME,
        .line = line,
        .column = column,
        .type = type,
        .shape = shape,
        .name = {.name = name, .symbol = symbol},
    };
    return true;
}
