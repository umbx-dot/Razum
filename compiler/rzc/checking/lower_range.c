#include "checking/loop_binding.h"

#include <string.h>

#include "common/diagnostics.h"

static Expression *number(const Statement *loop, int value) {
    Expression *literal = new_expression(EXPRESSION_INT, loop->line, loop->column);
    literal->int_literal.value = value;
    return literal;
}

static int range_step(Checker *checker, Expression *argument) {
    ValueType type = check_expression(checker, argument);
    const Expression *value = is_integer(type) ? fold_constant(argument, checker->program->cpu) : NULL;
    if (value == NULL || value->kind != EXPRESSION_INT || value->int_literal.too_large ||
        value->int_literal.value < INT32_MIN || value->int_literal.value > INT32_MAX) {
        compile_error(argument->line, argument->column, "the range step must be a constant int");
    }
    if (value->int_literal.value == 0) {
        compile_error(argument->line, argument->column, "the range step cannot be zero");
    }
    return (int)value->int_literal.value;
}

static Expression *bound(Checker *checker, Statement *block, Shape *integer, bool start, Expression *value) {
    const char *name = start ? "@range_start" : "@range_stop";
    ValueType type = check_expression(checker, value);
    if (!is_integer(type) || !can_store_shape(integer, value)) {
        compile_error(value->line, value->column, "the range %s must fit in an int", start ? "start" : "stop");
    }
    if (value->kind == EXPRESSION_INT) {
        return value;
    }
    Statement *saved = loop_binding(block, name, integer, value);
    saved->declaration.type = TYPE_LONG;
    saved->declaration.symbol = scopes_declare(&checker->scopes, name, integer, SYMBOL_LOCAL, value->line, value->column, 0);
    arena_list_push(&block->block, saved);
    return loop_name(block, name);
}

static Statement *advance(const Statement *loop, const char *cursor, int stride) {
    if (stride == 1 || stride == -1) {
        Statement *step = new_statement(STATEMENT_INCREMENT, loop->line, loop->column);
        step->increment.target = loop_name(loop, cursor);
        step->increment.is_increment = stride == 1;
        return step;
    }
    Statement *step = new_statement(STATEMENT_ASSIGNMENT, loop->line, loop->column);
    step->assignment.target = loop_name(loop, cursor);
    step->assignment.operator = OP_ADD;
    step->assignment.value = number(loop, stride);
    return step;
}

void lower_range(Checker *checker, Statement *statement) {
    Expression *call = statement->for_statement.iterable;
    PointerList args = call->call.arguments;
    if (args.count < 1 || args.count > 3) {
        compile_error(call->line, call->column, "use range(stop), range(start, stop) or range(start, stop, step)");
    }
    const char *value = statement->for_statement.element_name;
    const char *index = statement->for_statement.index_name;
    if (index != NULL && strcmp(index, value) == 0) {
        compile_error(statement->line, statement->column, "the range index and value need different names");
    }
    int stride = args.count == 3 ? range_step(checker, LIST_AT(args, Expression, 2)) : 1;
    bool wide = stride != 1 && stride != -1;
    const char *cursor = wide ? "@range_cursor" : value;
    Shape *integer = new_shape(TYPE_LONG, statement->line, statement->column);
    Shape *large = wide || index != NULL ? new_shape(TYPE_LONG, statement->line, statement->column) : NULL;
    Statement *original = statement->for_statement.body;
    statement->kind = STATEMENT_BLOCK;
    statement->block = (PointerList){0};
    scopes_push(&checker->scopes);
    Expression *start = args.count == 1 ? number(statement, 0) : bound(checker, statement, integer, true, LIST_AT(args, Expression, 0));
    Expression *stop = bound(checker, statement, integer, false, LIST_AT(args, Expression, args.count == 1 ? 0 : 1));
    Statement *loop = new_statement(STATEMENT_FOR, statement->line, statement->column);
    loop->for_statement.initial = loop_binding(loop, cursor, wide ? large : integer, start);
    loop->for_statement.element_name = value;
    Expression *condition = new_expression(EXPRESSION_BINARY, loop->line, loop->column);
    condition->binary.operator = stride > 0 ? OP_LESS : OP_GREATER;
    condition->binary.left = loop_name(loop, cursor);
    condition->binary.right = stop;
    loop->for_statement.condition = condition;
    loop->for_statement.step = advance(loop, cursor, stride);
    Statement *body = wide || index != NULL ? new_statement(STATEMENT_BLOCK, loop->line, loop->column) : original;
    if (index != NULL) {
        Statement *ordinal = loop_binding(loop, "@range_index", large, number(loop, -1));
        check_statement(checker, ordinal);
        arena_list_push(&statement->block, ordinal);
        arena_list_push(&body->block, advance(loop, "@range_index", 1));
        Statement *position = loop_binding(loop, index, large, loop_name(loop, "@range_index"));
        position->declaration.is_readonly = true;
        arena_list_push(&body->block, position);
    }
    if (wide) {
        Expression *item = new_expression(EXPRESSION_CAST, loop->line, loop->column);
        item->cast.shape = integer;
        item->cast.operand = loop_name(loop, cursor);
        Statement *binding = loop_binding(loop, value, integer, item);
        binding->declaration.is_readonly = true;
        arena_list_push(&body->block, binding);
    }
    if (body != original) {
        arena_list_push(&body->block, original);
    }
    loop->for_statement.body = body;
    check_statement(checker, loop);
    arena_list_push(&statement->block, loop);
    scopes_pop(&checker->scopes);
}
