#include "migrate/v3/v3_parse.h"

#include "common/diagnostics.h"

ValueType v3_parse_type(TokenStream *stream) {
    const Token *token = stream_current(stream);
    if (!v3_stream_is_type(stream, 0)) {
        compile_error(token->line, token->column, "expected a type such as int, double, bool, char or string, found %s", describe_token(token));
    }
    stream_advance(stream);
    return v3_type_from_name(token->text);
}
