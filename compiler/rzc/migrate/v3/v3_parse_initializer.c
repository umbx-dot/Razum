#include "migrate/v3/v3_parse.h"

#include "common/arena.h"
#include "common/diagnostics.h"

Expression *v3_parse_collection_literal(TokenStream *stream, const char *closing, bool mapping) {
    const Token *open = stream_advance(stream);
    Expression *list = new_expression(EXPRESSION_LIST, open->line, open->column);
    PointerList *keys = mapping ? arena_alloc(sizeof *keys) : NULL;
    while (!stream_is_operator(stream, closing, 0)) {
        if (mapping) {
            const Token *key = stream_current(stream);
            if (key->kind != TOKEN_STRING) {
                compile_error(key->line, key->column, "a map key needs quoted text");
            }
            arena_list_push(keys, (void *)key);
            stream_advance(stream);
            stream_expect_operator(stream, ":");
        }
        arena_list_push(&list->list, v3_parse_initializer(stream));
        if (!stream_accept_operator(stream, ",")) {
            break;
        }
    }
    stream_expect_operator(stream, closing);
    list->literal_keys = keys;
    return list;
}

Expression *v3_parse_initializer(TokenStream *stream) {
    if (!stream_is_operator(stream, "{", 0)) {
        return v3_parse_expression(stream);
    }
    bool mapping = stream_peek(stream, 1)->kind == TOKEN_STRING && stream_is_operator(stream, ":", 2);
    return v3_parse_collection_literal(stream, "}", mapping);
}
