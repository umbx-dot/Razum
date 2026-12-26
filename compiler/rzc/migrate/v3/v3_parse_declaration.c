#include "migrate/v3/v3_parse.h"

#include <string.h>

Statement *v3_parse_declaration(TokenStream *stream, bool end_statement) {
    const Token *start = stream_current(stream);
    bool readonly = start->kind == TOKEN_NAME && strcmp(start->text, "localconst") == 0;
    bool inferred = stream_peek(stream, 1)->kind == TOKEN_NAME &&
                    (readonly || (start->kind == TOKEN_NAME && strcmp(start->text, "local") == 0));
    Shape *shape = NULL;
    if (inferred) {
        stream_advance(stream);
    } else {
        shape = v3_parse_shape(stream);
    }
    const Token *name = stream_expect_name(stream, "a variable name");
    if (!inferred) {
        shape = v3_parse_array_suffix(stream, shape);
    }
    Statement *declaration = new_statement(STATEMENT_DECLARATION, start->line, start->column);
    declaration->declaration.type = inferred ? TYPE_UNKNOWN : shape->kind;
    declaration->declaration.shape = shape;
    declaration->declaration.name = name->text;
    declaration->declaration.inferred = inferred;
    declaration->declaration.is_readonly = inferred && readonly;
    if (inferred) {
        stream_expect_operator(stream, "=");
        declaration->declaration.initial = v3_parse_initializer(stream);
    } else if (stream_accept_operator(stream, "=")) {
        declaration->declaration.initial = v3_parse_initializer(stream);
    }
    if (end_statement) {
        stream_end_statement(stream);
    }
    return declaration;
}
