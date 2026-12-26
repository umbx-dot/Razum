#include "migrate/v3/v3_parse.h"

PointerList v3_parse_arguments(TokenStream *stream) {
    PointerList arguments = {0};
    stream_expect_operator(stream, "(");
    if (!stream_is_operator(stream, ")", 0)) {
        do {
            arena_list_push(&arguments, v3_parse_expression(stream));
        } while (stream_accept_operator(stream, ","));
    }
    stream_expect_operator(stream, ")");
    return arguments;
}
