#include "parsing/parsing.h"

#include "common/diagnostics.h"

Statement *parse_declaration(TokenStream *stream, bool end_statement) {
    const Token *start = stream_current(stream);
    Statement *declaration = new_statement(STATEMENT_DECLARATION, start->line, start->column);
    if (stream_accept_keyword(stream, "const")) {
        const Token *name = stream_expect_name(stream, "a constant name");
        declaration->declaration.name = name->text;
        if (stream_accept_operator(stream, "=")) {
            declaration->declaration.type = TYPE_UNKNOWN;
            declaration->declaration.inferred = true;
            declaration->declaration.is_readonly = true;
            declaration->declaration.initial = parse_initializer(stream);
        } else {
            Shape *shape = parse_shape(stream);
            declaration->declaration.shape = shape;
            declaration->declaration.type = shape->kind;
            declaration->declaration.is_const = true;
            stream_expect_operator(stream, "=");
            declaration->declaration.initial = parse_initializer(stream);
        }
    } else if (stream_accept_keyword(stream, "var")) {
        const Token *name = stream_expect_name(stream, "a variable name");
        declaration->declaration.name = name->text;
        if (stream_accept_operator(stream, "=")) {
            declaration->declaration.type = TYPE_UNKNOWN;
            declaration->declaration.inferred = true;
            declaration->declaration.initial = parse_initializer(stream);
        } else {
            Shape *shape = parse_shape(stream);
            declaration->declaration.shape = shape;
            declaration->declaration.type = shape->kind;
            if (stream_accept_operator(stream, "=")) {
                declaration->declaration.initial = parse_initializer(stream);
            }
        }
    } else {
        const Token *name = stream_expect_name(stream, "a variable name");
        if (stream_is_operator(stream, ",", 0)) {
            declaration->kind = STATEMENT_MULTI_BIND;
            declaration->multi_bind.is_declare = true;
            arena_list_push(&declaration->multi_bind.targets, (void *)name->text);
            while (stream_accept_operator(stream, ",")) {
                arena_list_push(&declaration->multi_bind.targets, (void *)stream_expect_name(stream, "a variable name")->text);
            }
            stream_expect_operator(stream, ":=");
            declaration->multi_bind.call = parse_expression(stream);
        } else {
            stream_expect_operator(stream, ":=");
            declaration->declaration.name = name->text;
            declaration->declaration.type = TYPE_UNKNOWN;
            declaration->declaration.inferred = true;
            declaration->declaration.initial = parse_initializer(stream);
        }
    }
    if (end_statement) {
        stream_end_statement(stream);
    }
    return declaration;
}
