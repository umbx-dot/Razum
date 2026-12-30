#include "parsing/parsing.h"

#include <string.h>

#include "common/diagnostics.h"

Statement *parse_for_each(TokenStream *stream, const Token *start) {
    Statement *loop = new_statement(STATEMENT_FOR, start->line, start->column);
    const Token *first = stream_current(stream);
    const Token *range_token = NULL;
    if (first->kind == TOKEN_NAME && strcmp(first->text, "range") == 0) {
        range_token = stream_advance(stream);
        loop->for_statement.element_name = "_";
    } else {
        first = stream_expect_name(stream, "a loop variable");
        if (stream_accept_operator(stream, ",")) {
            const Token *second = stream_expect_name(stream, "a value name after ','");
            if (strcmp(first->text, "_") != 0) {
                loop->for_statement.index_name = first->text;
            }
            loop->for_statement.element_name = second->text;
        } else {
            loop->for_statement.element_name = first->text;
        }
        stream_expect_operator(stream, ":=");
        const Token *marker = stream_current(stream);
        if (marker->kind != TOKEN_NAME || strcmp(marker->text, "range") != 0) {
            compile_error(marker->line, marker->column, "expected 'range' after ':='");
        }
        range_token = stream_advance(stream);
    }
    if (stream_is_operator(stream, "(", 0)) {
        Expression *call = new_expression(EXPRESSION_CALL, range_token->line, range_token->column);
        call->call.name = range_token->text;
        call->call.arguments = parse_arguments(stream);
        loop->for_statement.iterable = call;
    } else {
        bool saved = stream->no_struct_lit;
        stream->no_struct_lit = true;
        loop->for_statement.iterable = parse_expression(stream);
        stream->no_struct_lit = saved;
    }
    loop->for_statement.body = parse_block(stream);
    return loop;
}
