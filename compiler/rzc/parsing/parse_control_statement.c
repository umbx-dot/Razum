#include "parsing/parsing.h"

#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"

static bool starts_three_clause_for(const TokenStream *stream);

static Expression *parse_header_expr(TokenStream *stream) {
    bool saved = stream->no_struct_lit;
    stream->no_struct_lit = true;
    Expression *expr = parse_expression(stream);
    stream->no_struct_lit = saved;
    return expr;
}

static Statement *parse_if(TokenStream *stream, const Token *start) {
    if (starts_three_clause_for(stream)) {
        Statement *wrapper = new_statement(STATEMENT_BLOCK, start->line, start->column);
        Statement *init = starts_declaration(stream)
            ? parse_declaration(stream, false)
            : parse_simple_statement(stream);
        arena_list_push(&wrapper->block, init);
        stream_expect_operator(stream, ";");
        Statement *statement = new_statement(STATEMENT_IF, start->line, start->column);
        statement->if_statement.condition = parse_header_expr(stream);
        statement->if_statement.then_branch = parse_block(stream);
        if (stream_accept_keyword(stream, "else")) {
            if (stream_is_keyword(stream, "if")) {
                statement->if_statement.else_branch = parse_control_statement(stream);
            } else {
                statement->if_statement.else_branch = parse_block(stream);
            }
        }
        arena_list_push(&wrapper->block, statement);
        return wrapper;
    }
    Statement *statement = new_statement(STATEMENT_IF, start->line, start->column);
    statement->if_statement.condition = parse_header_expr(stream);
    statement->if_statement.then_branch = parse_block(stream);
    if (stream_accept_keyword(stream, "else")) {
        if (stream_is_keyword(stream, "if")) {
            statement->if_statement.else_branch = parse_control_statement(stream);
        } else {
            statement->if_statement.else_branch = parse_block(stream);
        }
    }
    return statement;
}

static bool starts_for_range(const TokenStream *stream) {
    const Token *first = stream_peek(stream, 0);
    if (first->kind != TOKEN_NAME) {
        return false;
    }
    if (strcmp(first->text, "range") == 0) {
        const Token *after = stream_peek(stream, 1);
        return after->kind != TOKEN_OPERATOR ||
               (strcmp(after->text, "=") != 0 && strcmp(after->text, ":=") != 0 &&
                strcmp(after->text, "++") != 0 && strcmp(after->text, "--") != 0 &&
                !starts_binary_operator(stream, 1));
    }
    if (stream_is_operator(stream, ":=", 1) && stream_peek(stream, 2)->kind == TOKEN_NAME &&
        strcmp(stream_peek(stream, 2)->text, "range") == 0) {
        return true;
    }
    return stream_is_operator(stream, ",", 1) && stream_peek(stream, 2)->kind == TOKEN_NAME &&
           stream_is_operator(stream, ":=", 3) && stream_peek(stream, 4)->kind == TOKEN_NAME &&
           strcmp(stream_peek(stream, 4)->text, "range") == 0;
}

static bool starts_three_clause_for(const TokenStream *stream) {
    if (stream_is_operator(stream, ";", 0) || starts_declaration(stream)) {
        return true;
    }
    int depth = 0;
    for (int offset = 0;; offset++) {
        const Token *token = stream_peek(stream, offset);
        if (token->kind == TOKEN_END) {
            return false;
        }
        if (token->kind != TOKEN_OPERATOR) {
            continue;
        }
        if (token->text[0] == '(' || token->text[0] == '[') {
            depth++;
        } else if (token->text[0] == ')' || token->text[0] == ']') {
            if (depth > 0) {
                depth--;
            }
        } else if (depth == 0) {
            if (token->text[0] == ';') {
                return true;
            }
            if (token->text[0] == '{') {
                return false;
            }
        }
    }
}

static Statement *parse_for(TokenStream *stream, const Token *start) {
    if (stream_is_operator(stream, "{", 0)) {
        Statement *loop = new_statement(STATEMENT_FOR, start->line, start->column);
        loop->for_statement.body = parse_block(stream);
        return loop;
    }
    if (starts_for_range(stream)) {
        return parse_for_each(stream, start);
    }
    if (starts_three_clause_for(stream)) {
        Statement *statement = new_statement(STATEMENT_FOR, start->line, start->column);
        if (!stream_is_operator(stream, ";", 0)) {
            statement->for_statement.initial = starts_declaration(stream)
                ? parse_declaration(stream, false)
                : parse_simple_statement(stream);
        }
        stream_expect_operator(stream, ";");
        if (!stream_is_operator(stream, ";", 0)) {
            statement->for_statement.condition = parse_expression(stream);
        }
        stream_expect_operator(stream, ";");
        if (!stream_is_operator(stream, "{", 0)) {
            bool saved = stream->no_struct_lit;
            stream->no_struct_lit = true;
            statement->for_statement.step = parse_simple_statement(stream);
            stream->no_struct_lit = saved;
        }
        statement->for_statement.body = parse_block(stream);
        return statement;
    }
    Statement *statement = new_statement(STATEMENT_WHILE, start->line, start->column);
    statement->while_statement.condition = parse_header_expr(stream);
    statement->while_statement.body = parse_block(stream);
    return statement;
}

static SwitchCase *parse_case(TokenStream *stream) {
    const Token *start = stream_current(stream);
    SwitchCase *switch_case = arena_alloc(sizeof *switch_case);
    switch_case->line = start->line;
    switch_case->column = start->column;
    if (stream_accept_keyword(stream, "default")) {
        switch_case->is_default = true;
    } else if (stream_accept_keyword(stream, "case")) {
        do {
            arena_list_push(&switch_case->values, parse_expression(stream));
        } while (stream_accept_operator(stream, ","));
    } else {
        compile_error(start->line, start->column, "expected 'case' or 'default' in a switch, found %s", describe_token(start));
    }
    stream_expect_operator(stream, ":");
    Statement *body = new_statement(STATEMENT_BLOCK, start->line, start->column);
    while (!stream_is_keyword(stream, "case") && !stream_is_keyword(stream, "default") && !stream_is_operator(stream, "}", 0) &&
           stream_current(stream)->kind != TOKEN_END) {
        arena_list_push(&body->block, parse_statement(stream));
    }
    switch_case->body = body;
    return switch_case;
}

static bool tokens_adjacent(const Token *left, const Token *right) {
    return left->line == right->line && left->column + 1 == right->column;
}

static bool starts_chan_arrow(const TokenStream *stream) {
    return stream_is_operator(stream, "<", 0) && stream_is_operator(stream, "-", 1) &&
           tokens_adjacent(stream_peek(stream, 0), stream_peek(stream, 1));
}

static SwitchCase *parse_select_case(TokenStream *stream) {
    const Token *start = stream_current(stream);
    SwitchCase *switch_case = arena_alloc(sizeof *switch_case);
    switch_case->line = start->line;
    switch_case->column = start->column;
    if (stream_accept_keyword(stream, "default")) {
        switch_case->is_default = true;
    } else if (stream_accept_keyword(stream, "case")) {
        if (starts_chan_arrow(stream)) {
            stream_advance(stream);
            stream_advance(stream);
            switch_case->is_select_recv = true;
            arena_list_push(&switch_case->values, parse_expression(stream));
        } else if (stream_current(stream)->kind == TOKEN_NAME && stream_is_operator(stream, ",", 1) &&
                   stream_peek(stream, 2)->kind == TOKEN_NAME && stream_is_operator(stream, ":=", 3)) {
            switch_case->select_var = stream_advance(stream)->text;
            stream_advance(stream);
            switch_case->select_ok = stream_advance(stream)->text;
            stream_advance(stream);
            if (starts_chan_arrow(stream)) {
                stream_advance(stream);
                stream_advance(stream);
                switch_case->is_select_recv = true;
            }
            arena_list_push(&switch_case->values, parse_expression(stream));
        } else if (stream_current(stream)->kind == TOKEN_NAME && stream_is_operator(stream, ":=", 1)) {
            switch_case->select_var = stream_advance(stream)->text;
            stream_advance(stream);
            if (starts_chan_arrow(stream)) {
                stream_advance(stream);
                stream_advance(stream);
                switch_case->is_select_recv = true;
            }
            arena_list_push(&switch_case->values, parse_expression(stream));
        } else {
            int saved = stream->index;
            Expression *lhs = parse_unary(stream);
            if (starts_chan_arrow(stream)) {
                stream_advance(stream);
                stream_advance(stream);
                switch_case->is_select_send = true;
                arena_list_push(&switch_case->values, lhs);
                arena_list_push(&switch_case->values, parse_expression(stream));
            } else {
                stream->index = saved;
                arena_list_push(&switch_case->values, parse_expression(stream));
            }
        }
    } else {
        compile_error(start->line, start->column, "expected 'case' or 'default' in a select, found %s", describe_token(start));
    }
    stream_expect_operator(stream, ":");
    Statement *body = new_statement(STATEMENT_BLOCK, start->line, start->column);
    while (!stream_is_keyword(stream, "case") && !stream_is_keyword(stream, "default") && !stream_is_operator(stream, "}", 0) &&
           stream_current(stream)->kind != TOKEN_END) {
        arena_list_push(&body->block, parse_statement(stream));
    }
    switch_case->body = body;
    return switch_case;
}

static Statement *parse_select(TokenStream *stream, const Token *start) {
    Statement *statement = new_statement(STATEMENT_SWITCH, start->line, start->column);
    statement->switch_statement.is_select = true;
    stream_expect_operator(stream, "{");
    while (!stream_accept_operator(stream, "}")) {
        arena_list_push(&statement->switch_statement.cases, parse_select_case(stream));
    }
    return statement;
}

static SwitchCase *parse_match_case(TokenStream *stream) {
    const Token *start = stream_current(stream);
    SwitchCase *mc = arena_alloc(sizeof *mc);
    mc->line = start->line;
    mc->column = start->column;
    if (stream_accept_keyword(stream, "default")) {
        mc->is_default = true;
    } else if (stream_accept_keyword(stream, "case")) {
        const Token *first = stream_expect_name(stream, "a variant name or '_'");
        if (strcmp(first->text, "_") == 0 && stream_is_operator(stream, ":", 0)) {
            mc->is_default = true;
        } else {
            if (stream_accept_operator(stream, ".")) {
                mc->match_enum_name = first->text;
                mc->match_variant = stream_expect_name(stream, "a variant name after '.'")->text;
            } else {
                mc->match_variant = first->text;
            }
            if (stream_accept_operator(stream, "(")) {
                if (!stream_is_operator(stream, ")", 0)) {
                    do {
                        arena_list_push(&mc->match_bindings, (void *)stream_expect_name(stream, "a binding name or '_'")->text);
                    } while (stream_accept_operator(stream, ","));
                }
                stream_expect_operator(stream, ")");
            }
        }
    } else {
        compile_error(start->line, start->column, "expected 'case' or 'default' in match, found %s", describe_token(start));
    }
    stream_expect_operator(stream, ":");
    Statement *body = new_statement(STATEMENT_BLOCK, start->line, start->column);
    while (!stream_is_keyword(stream, "case") && !stream_is_keyword(stream, "default") && !stream_is_operator(stream, "}", 0) &&
           stream_current(stream)->kind != TOKEN_END) {
        arena_list_push(&body->block, parse_statement(stream));
    }
    mc->body = body;
    return mc;
}

static Statement *parse_match(TokenStream *stream, const Token *start) {
    Statement *statement = new_statement(STATEMENT_SWITCH, start->line, start->column);
    statement->switch_statement.is_match = true;
    statement->switch_statement.value = parse_header_expr(stream);
    stream_expect_operator(stream, "{");
    while (!stream_accept_operator(stream, "}")) {
        arena_list_push(&statement->switch_statement.cases, parse_match_case(stream));
    }
    return statement;
}

static Statement *parse_switch(TokenStream *stream, const Token *start) {
    Statement *statement = new_statement(STATEMENT_SWITCH, start->line, start->column);
    statement->switch_statement.value = parse_header_expr(stream);
    stream_expect_operator(stream, "{");
    while (!stream_accept_operator(stream, "}")) {
        arena_list_push(&statement->switch_statement.cases, parse_case(stream));
    }
    return statement;
}

static Statement *parse_return(TokenStream *stream, const Token *start) {
    Statement *statement = new_statement(STATEMENT_RETURN, start->line, start->column);
    if (!stream_at_statement_end(stream, 0)) {
        statement->return_value = parse_expression(stream);
        while (stream_accept_operator(stream, ",")) {
            arena_list_push(&statement->extra_return_values, parse_expression(stream));
        }
    }
    stream_end_statement(stream);
    return statement;
}

static Statement *parse_jump(TokenStream *stream, const Token *start, StatementKind kind) {
    stream_end_statement(stream);
    return new_statement(kind, start->line, start->column);
}

static void parse_go_parameter_group(TokenStream *stream, PointerList *parameters) {
    PointerList names = {0};
    do {
        arena_list_push(&names, (void *)stream_expect_name(stream, "a parameter name"));
    } while (stream_accept_operator(stream, ","));
    Shape *shape = parse_shape(stream);
    for (int index = 0; index < names.count; index++) {
        const Token *name = LIST_AT(names, Token, index);
        Parameter *parameter = arena_alloc(sizeof *parameter);
        parameter->name = name->text;
        if (index == 0) {
            parameter->shape = shape;
        } else {
            Shape *copy = arena_alloc(sizeof *copy);
            *copy = *shape;
            parameter->shape = copy;
        }
        parameter->type = parameter->shape->kind;
        parameter->line = name->line;
        parameter->column = name->column;
        arena_list_push(parameters, parameter);
    }
}

Statement *parse_control_statement(TokenStream *stream) {
    const Token *start = stream_current(stream);
    if (start->kind == TOKEN_NAME && strcmp(start->text, "select") == 0 && stream_is_operator(stream, "{", 1)) {
        stream_advance(stream);
        return parse_select(stream, start);
    }
    if (start->kind == TOKEN_NAME && strcmp(start->text, "match") == 0 &&
        !stream_is_operator(stream, "(", 1) && !stream_is_operator(stream, "=", 1) &&
        !stream_is_operator(stream, ":=", 1) && !stream_is_operator(stream, ".", 1) &&
        !stream_is_operator(stream, "[", 1) && !stream_at_statement_end(stream, 1)) {
        stream_advance(stream);
        return parse_match(stream, start);
    }
    if (stream_accept_keyword(stream, "if")) {
        return parse_if(stream, start);
    }
    if (stream_accept_keyword(stream, "for")) {
        return parse_for(stream, start);
    }
    if (stream_accept_keyword(stream, "switch")) {
        return parse_switch(stream, start);
    }
    if (stream_accept_keyword(stream, "return")) {
        return parse_return(stream, start);
    }
    if (stream_accept_keyword(stream, "break")) {
        return parse_jump(stream, start, STATEMENT_BREAK);
    }
    if (stream_accept_keyword(stream, "continue")) {
        return parse_jump(stream, start, STATEMENT_CONTINUE);
    }
    if (stream_accept_keyword(stream, "defer")) {
        Statement *statement = new_statement(STATEMENT_DEFER, start->line, start->column);
        if (stream_is_operator(stream, "{", 0)) {
            statement->defer_body = parse_block(stream);
        } else {
            statement->defer_body = parse_simple_statement(stream);
            stream_end_statement(stream);
        }
        return statement;
    }
    if (stream_accept_keyword(stream, "go")) {
        Statement *statement = new_statement(STATEMENT_GO, start->line, start->column);
        if (stream_current(stream)->kind == TOKEN_NAME && strcmp(stream_current(stream)->text, "scope") == 0 &&
            stream_is_operator(stream, "{", 1)) {
            stream_advance(stream);
            statement->go_statement.is_scope = true;
            statement->go_statement.body = parse_block(stream);
            return statement;
        }
        if (stream_current(stream)->kind == TOKEN_NAME && strcmp(stream_current(stream)->text, "thread") == 0 &&
            !stream_is_operator(stream, "(", 1)) {
            stream_advance(stream);
            statement->go_statement.os_thread = true;
        }
        if (stream_accept_keyword(stream, "func")) {
            stream_expect_operator(stream, "(");
            if (!stream_is_operator(stream, ")", 0)) {
                do {
                    parse_go_parameter_group(stream, &statement->go_statement.parameters);
                } while (stream_accept_operator(stream, ","));
            }
            stream_expect_operator(stream, ")");
            statement->go_statement.body = parse_block(stream);
            stream_expect_operator(stream, "(");
            if (!stream_is_operator(stream, ")", 0)) {
                do {
                    arena_list_push(&statement->go_statement.arguments, parse_expression(stream));
                } while (stream_accept_operator(stream, ","));
            }
            stream_expect_operator(stream, ")");
            stream_end_statement(stream);
            return statement;
        }
        Expression *call = parse_expression(stream);
        if (call->kind != EXPRESSION_CALL) {
            compile_error(call->line, call->column, "'go' must be followed by a function call, as in go worker(x)");
        }
        statement->go_statement.call = call;
        stream_end_statement(stream);
        return statement;
    }
    return NULL;
}
