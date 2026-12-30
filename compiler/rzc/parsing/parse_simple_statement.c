#include "parsing/parsing.h"

#include "common/diagnostics.h"

typedef struct {
    const char *text;
    Operator operator;
} AssignmentOperator;

static const AssignmentOperator ASSIGNMENTS[] = {
    {"=", OP_ASSIGN}, {"+=", OP_ADD}, {"-=", OP_SUBTRACT},
    {"*=", OP_MULTIPLY}, {"/=", OP_DIVIDE}, {"%=", OP_REMAINDER}, {"&=", OP_BIT_AND},
    {"|=", OP_BIT_OR}, {"^=", OP_BIT_XOR}, {"<<=", OP_SHIFT_LEFT}, {">>=", OP_SHIFT_RIGHT},
};

static Expression *parse_target(TokenStream *stream, const Token *name) {
    Expression *target = new_expression(EXPRESSION_NAME, name->line, name->column);
    target->name.name = name->text;
    return parse_postfix(stream, target);
}

static Statement *increment(const Token *at, Expression *target, bool is_increment) {
    Statement *statement = new_statement(STATEMENT_INCREMENT, at->line, at->column);
    statement->increment.target = target;
    statement->increment.is_increment = is_increment;
    return statement;
}

static Statement *prefix_increment(TokenStream *stream) {
    const Token *operator = stream_advance(stream);
    const Token *name = stream_expect_name(stream, "a variable name after ++ or --");
    return increment(operator, parse_target(stream, name), operator->text[0] == '+');
}

static Expression *parse_deref_target(TokenStream *stream) {
    const Token *star = stream_advance(stream);
    Expression *deref = new_expression(EXPRESSION_DEREF, star->line, star->column);
    if (stream_is_operator(stream, "*", 0)) {
        deref->unary.operand = parse_deref_target(stream);
    } else {
        const Token *name = stream_expect_name(stream, "a pointer after *");
        deref->unary.operand = parse_target(stream, name);
    }
    return deref;
}

int assignment_operator_at(const TokenStream *stream, int offset) {
    for (size_t index = 0; index < sizeof ASSIGNMENTS / sizeof ASSIGNMENTS[0]; index++) {
        if (stream_is_operator(stream, ASSIGNMENTS[index].text, offset)) {
            return ASSIGNMENTS[index].operator;
        }
    }
    return -1;
}

static Statement *finish_target(TokenStream *stream, const Token *at, Expression *target) {
    if (target->kind == EXPRESSION_CALL || target->is_try) {
        Statement *statement = new_statement(STATEMENT_CALL, at->line, at->column);
        statement->call = target;
        return statement;
    }
    if (stream_is_operator(stream, "++", 0) || stream_is_operator(stream, "--", 0)) {
        return increment(at, target, stream_advance(stream)->text[0] == '+');
    }
    int operation = assignment_operator_at(stream, 0);
    if (operation >= 0) {
        stream_advance(stream);
        Statement *statement = new_statement(STATEMENT_ASSIGNMENT, at->line, at->column);
        statement->assignment.target = target;
        statement->assignment.operator = (Operator)operation;
        statement->assignment.value = parse_expression(stream);
        return statement;
    }
    const Token *found = stream_current(stream);
    compile_error(found->line, found->column, "expected '=', '++' or '--' after the target, found %s", describe_token(found));
}

Statement *parse_simple_statement(TokenStream *stream) {
    if (stream_is_operator(stream, "++", 0) || stream_is_operator(stream, "--", 0)) {
        return prefix_increment(stream);
    }
    if (stream_is_operator(stream, "*", 0)) {
        const Token *at = stream_current(stream);
        return finish_target(stream, at, parse_deref_target(stream));
    }
    if (stream_is_operator(stream, "(", 0)) {
        const Token *at = stream_advance(stream);
        Expression *target = parse_expression(stream);
        stream_expect_operator(stream, ")");
        return finish_target(stream, at, parse_postfix(stream, target));
    }
    const Token *name = stream_expect_name(stream, "a statement");
    if (stream_is_operator(stream, ",", 0)) {
        Statement *bind = new_statement(STATEMENT_MULTI_BIND, name->line, name->column);
        bind->multi_bind.is_declare = false;
        arena_list_push(&bind->multi_bind.targets, (void *)name->text);
        while (stream_accept_operator(stream, ",")) {
            arena_list_push(&bind->multi_bind.targets, (void *)stream_expect_name(stream, "a target name")->text);
        }
        stream_expect_operator(stream, "=");
        bind->multi_bind.call = parse_expression(stream);
        return bind;
    }
    if (stream_is_operator(stream, "(", 0) || starts_generic_brackets(stream, 0, "(")) {
        Expression *call = new_expression(EXPRESSION_CALL, name->line, name->column);
        call->call.name = name->text;
        if (stream_is_operator(stream, "[", 0)) {
            call->call.type_args = parse_type_args(stream);
        }
        call->call.arguments = parse_arguments(stream);
        return finish_target(stream, name, parse_postfix(stream, call));
    }
    return finish_target(stream, name, parse_target(stream, name));
}
