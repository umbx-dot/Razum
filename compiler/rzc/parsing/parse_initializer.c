#include "parsing/parsing.h"

#include "common/arena.h"
#include "common/diagnostics.h"

Expression *parse_collection_literal(TokenStream *stream, const char *closing, bool mapping) {
    const Token *open = stream_advance(stream);
    bool saved_no_lit = stream->no_struct_lit;
    stream->no_struct_lit = false;
    Expression *list = new_expression(EXPRESSION_LIST, open->line, open->column);
    PointerList *keys = mapping ? arena_alloc(sizeof *keys) : NULL;
    bool named = !mapping && closing[0] == '}' &&
                 stream_current(stream)->kind == TOKEN_NAME && stream_is_operator(stream, ":", 1);
    PointerList *fields = named ? arena_alloc(sizeof *fields) : NULL;
    while (!stream_is_operator(stream, closing, 0)) {
        if (mapping) {
            const Token *key = stream_current(stream);
            if (key->kind != TOKEN_STRING) {
                compile_error(key->line, key->column, "a map key needs quoted text");
            }
            arena_list_push(keys, (void *)key);
            stream_advance(stream);
            stream_expect_operator(stream, ":");
        } else if (named) {
            const Token *fname = stream_expect_name(stream, "a field name");
            arena_list_push(fields, (void *)fname->text);
            stream_expect_operator(stream, ":");
        }
        arena_list_push(&list->list, parse_initializer(stream));
        if (!stream_accept_operator(stream, ",")) {
            break;
        }
    }
    stream_expect_operator(stream, closing);
    stream->no_struct_lit = saved_no_lit;
    list->literal_keys = keys;
    list->named_fields = fields;
    return list;
}

Expression *parse_initializer(TokenStream *stream) {
    const Token *first = stream_current(stream);
    if (first->kind == TOKEN_NAME && starts_generic_brackets(stream, 1, "{")) {
        Shape *shape = parse_shape(stream);
        Expression *list = parse_collection_literal(stream, "}", false);
        list->shape = shape;
        return list;
    }
    if (first->kind == TOKEN_NAME && stream_is_operator(stream, "{", 1) &&
        stream_peek(stream, 1)->line == first->line) {
        stream_advance(stream);
        Expression *list = parse_collection_literal(stream, "}", false);
        Shape *shape = new_shape(TYPE_STRUCT, first->line, first->column);
        shape->struct_name = first->text;
        list->shape = shape;
        return list;
    }
    if (!stream_is_operator(stream, "{", 0)) {
        return parse_expression(stream);
    }
    bool mapping = stream_peek(stream, 1)->kind == TOKEN_STRING && stream_is_operator(stream, ":", 2);
    return parse_collection_literal(stream, "}", mapping);
}
