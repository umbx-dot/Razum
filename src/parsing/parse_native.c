#include "parsing/parsing.h"

#ifdef RAZUM_NATIVE_FRONTEND
#include <assert.h>
#include <limits.h>
#include <stdlib.h>

#include "parsing/native_parser.h"

#define CHECK_FIELD(razum_type, razum_field, c_type, c_field) \
    static_assert(offsetof(razum_type, razum_field) == offsetof(c_type, c_field), "frontend parser input layout")

static_assert(sizeof(ParserToken) == sizeof(Token), "frontend token size");
static_assert(sizeof(ParserPart) == sizeof(FormatPart), "frontend format part size");
CHECK_FIELD(ParserToken, kind, Token, kind);
CHECK_FIELD(ParserToken, text, Token, text);
CHECK_FIELD(ParserToken, line, Token, line);
CHECK_FIELD(ParserToken, column, Token, column);
CHECK_FIELD(ParserToken, integer, Token, int_value);
CHECK_FIELD(ParserToken, real, Token, double_value);
CHECK_FIELD(ParserToken, data, Token, string_value);
CHECK_FIELD(ParserToken, length, Token, string_length);
CHECK_FIELD(ParserPart, bytes, FormatPart, bytes);
CHECK_FIELD(ParserPart, length, FormatPart, length);
CHECK_FIELD(ParserPart, line, FormatPart, line);
CHECK_FIELD(ParserPart, column, FormatPart, column);
CHECK_FIELD(ParserPart, items, FormatPart, value.items);
CHECK_FIELD(ParserPart, count, FormatPart, value.count);
CHECK_FIELD(ParserPart, next, FormatPart, next);

#undef CHECK_FIELD

void parse_native_item(void *data) {
    ItemContext *context = data;
    TokenStream *stream = context->stream;
    ParserResult result = {0};
    int status;
    while ((status = rzc_parse_item((ParserToken *)stream->tokens.items, stream->tokens.count, stream->index,
                                    context->checked_by_default, context->nodes, context->capacity, &result)) == PARSE_GROW) {
        if (context->capacity > INT_MAX / 2) {
            fatal_error("item has too many syntax nodes");
        }
        context->capacity *= 2;
        if (context->nodes != context->initial_nodes) {
            free(context->nodes);
        }
        context->nodes = malloc((size_t)context->capacity * sizeof *context->nodes);
        if (context->nodes == NULL) {
            fatal_error("out of memory");
        }
        result = (ParserResult){0};
    }
    if (status != 0) {
        if (status == PARSE_SIZED_PARAMETER) {
            result.message = describe_shape(materialize_shape(context->nodes, (int)result.value));
        }
        parse_native_error(stream, &result);
    }
    stream->index = result.index;
    materialize_item(context, result.root);
}
#endif
