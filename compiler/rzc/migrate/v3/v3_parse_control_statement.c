#include "migrate/v3/v3_parse.h"

#include "common/arena.h"
#include "common/diagnostics.h"

static bool wrapped_condition(const TokenStream *stream) {
    if (!stream_is_operator(stream, "(", 0) || v3_stream_is_type(stream, 1)) {
        return false;
    }
    int depth = 1;
    for (int index = stream->index + 1; index < stream->tokens.count; index++) {
        const Token *token = &stream->tokens.items[index];
        if (token->kind != TOKEN_OPERATOR) {
            continue;
        }
        if (token->text[0] == '(') {
            depth++;
        }
        if (token->text[0] != ')' || --depth != 0) {
            continue;
        }
        int next = index + 1 - stream->index;
        const Token *after = stream_peek(stream, next);
        if (after->kind != TOKEN_OPERATOR || after->text[0] == '{') {
            return true;
        }
        if (stream_is_operator(stream, "*", next)) {
            for (int j = index + 2; j < stream->tokens.count; j++) {
                const Token *part = &stream->tokens.items[j];
                if (part->kind != TOKEN_OPERATOR) {
                    continue;
                }
                if (part->text[0] == '{') {
                    return false;
                }
                int offset = j - stream->index;
                if (part->text[0] == ';' || part->text[0] == '}' || v3_assignment_operator_at(stream, offset) >= 0 ||
                    stream_is_operator(stream, "++", offset) || stream_is_operator(stream, "--", offset)) {
                    return true;
                }
            }
        }
        return !v3_starts_binary_operator(stream, next) && !stream_is_operator(stream, "?", next) &&
               !stream_is_operator(stream, ".", next) && !stream_is_operator(stream, "->", next) &&
               !stream_is_operator(stream, "[", next);
    }
    return true;
}

static Expression *parse_condition(TokenStream *stream, bool body) {
    if (wrapped_condition(stream)) {
        stream_advance(stream);
        Expression *condition = v3_parse_expression(stream);
        stream_expect_operator(stream, ")");
        return condition;
    }
    Expression *condition = v3_parse_expression(stream);
    if (body && !stream_is_operator(stream, "{", 0)) {
        stream_expect_operator(stream, "{");
    }
    return condition;
}

static Statement *parse_if(TokenStream *stream, const Token *start) {
    Statement *statement = new_statement(STATEMENT_IF, start->line, start->column);
    statement->if_statement.condition = parse_condition(stream, true);
    statement->if_statement.then_branch = v3_parse_statement(stream);
    if (stream_accept_keyword(stream, "else")) {
        statement->if_statement.else_branch = v3_parse_statement(stream);
    }
    return statement;
}

static Statement *parse_while(TokenStream *stream, const Token *start) {
    Statement *statement = new_statement(STATEMENT_WHILE, start->line, start->column);
    statement->while_statement.condition = parse_condition(stream, true);
    statement->while_statement.body = v3_parse_statement(stream);
    return statement;
}

static Statement *parse_for(TokenStream *stream, const Token *start) {
    if (stream_current(stream)->kind == TOKEN_NAME) {
        return v3_parse_for_each(stream, start);
    }
    Statement *statement = new_statement(STATEMENT_FOR, start->line, start->column);
    stream_expect_operator(stream, "(");
    if (!stream_is_operator(stream, ";", 0)) {
        statement->for_statement.initial = v3_starts_declaration(stream)
            ? v3_parse_declaration(stream, false)
            : v3_parse_simple_statement(stream);
    }
    stream_expect_operator(stream, ";");
    if (!stream_is_operator(stream, ";", 0)) {
        statement->for_statement.condition = v3_parse_expression(stream);
    }
    stream_expect_operator(stream, ";");
    if (!stream_is_operator(stream, ")", 0)) {
        statement->for_statement.step = v3_parse_simple_statement(stream);
    }
    stream_expect_operator(stream, ")");
    statement->for_statement.body = v3_parse_statement(stream);
    return statement;
}

static Statement *parse_do(TokenStream *stream, const Token *start) {
    Statement *statement = new_statement(STATEMENT_DO, start->line, start->column);
    statement->while_statement.body = v3_parse_statement(stream);
    const Token *found = stream_current(stream);
    if (!stream_accept_keyword(stream, "while")) {
        compile_error(found->line, found->column, "a do loop ends with while (condition);, found %s", describe_token(found));
    }
    statement->while_statement.condition = parse_condition(stream, false);
    stream_end_statement(stream);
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
            arena_list_push(&switch_case->values, v3_parse_expression(stream));
        } while (stream_accept_operator(stream, ","));
    } else {
        compile_error(start->line, start->column, "expected 'case' or 'default' in a switch, found %s", describe_token(start));
    }
    stream_expect_operator(stream, ":");
    Statement *body = new_statement(STATEMENT_BLOCK, start->line, start->column);
    while (!stream_is_keyword(stream, "case") && !stream_is_keyword(stream, "default") && !stream_is_operator(stream, "}", 0) &&
           stream_current(stream)->kind != TOKEN_END) {
        arena_list_push(&body->block, v3_parse_statement(stream));
    }
    switch_case->body = body;
    return switch_case;
}

static Statement *parse_switch(TokenStream *stream, const Token *start) {
    Statement *statement = new_statement(STATEMENT_SWITCH, start->line, start->column);
    statement->switch_statement.value = parse_condition(stream, true);
    stream_expect_operator(stream, "{");
    while (!stream_accept_operator(stream, "}")) {
        arena_list_push(&statement->switch_statement.cases, parse_case(stream));
    }
    return statement;
}

static Statement *parse_return(TokenStream *stream, const Token *start) {
    Statement *statement = new_statement(STATEMENT_RETURN, start->line, start->column);
    if (!stream_is_operator(stream, ";", 0) && !stream_is_operator(stream, "}", 0) &&
        stream_current(stream)->kind != TOKEN_END) {
        statement->return_value = v3_parse_expression(stream);
    }
    stream_end_statement(stream);
    return statement;
}

static Statement *parse_jump(TokenStream *stream, const Token *start, StatementKind kind) {
    stream_end_statement(stream);
    return new_statement(kind, start->line, start->column);
}

Statement *v3_parse_control_statement(TokenStream *stream) {
    const Token *start = stream_current(stream);
    if (stream_accept_keyword(stream, "if")) {
        return parse_if(stream, start);
    }
    if (stream_accept_keyword(stream, "while")) {
        return parse_while(stream, start);
    }
    if (stream_accept_keyword(stream, "for")) {
        return parse_for(stream, start);
    }
    if (stream_accept_keyword(stream, "do")) {
        return parse_do(stream, start);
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
    return NULL;
}
