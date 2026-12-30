#include "parsing/parsing.h"

PointerList parse_arguments(TokenStream *stream) {
    PointerList arguments = {0};
    bool saved = stream->no_struct_lit;
    stream->no_struct_lit = false;
    stream_expect_operator(stream, "(");
    if (!stream_is_operator(stream, ")", 0)) {
        do {
            arena_list_push(&arguments, parse_expression(stream));
        } while (stream_accept_operator(stream, ","));
    }
    stream_expect_operator(stream, ")");
    stream->no_struct_lit = saved;
    return arguments;
}
