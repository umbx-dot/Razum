#include "migrate/v3/v3_parse.h"

#include <string.h>

#include "common/diagnostics.h"

Statement *v3_parse_for_each(TokenStream *stream, const Token *start) {
    Statement *loop = new_statement(STATEMENT_FOR, start->line, start->column);
    const Token *first = stream_expect_name(stream, "a loop variable");
    loop->for_statement.element_name = first->text;
    if (stream_accept_operator(stream, ",")) {
        loop->for_statement.index_name = first->text;
        loop->for_statement.element_name = stream_expect_name(stream, "a value name after the index name")->text;
    }
    const Token *in = stream_current(stream);
    if (in->kind != TOKEN_NAME || strcmp(in->text, "in") != 0) {
        compile_error(in->line, in->column, "write 'in' after the loop variable");
    }
    stream_advance(stream);
    loop->for_statement.iterable = v3_parse_expression(stream);
    loop->for_statement.body = v3_parse_block(stream);
    return loop;
}
