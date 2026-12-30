#include "migrate/v3/v3_parse.h"

#include "common/diagnostics.h"

Expression *v3_parse_format(const Token *token) {
    Expression *format = new_expression(EXPRESSION_LIST, token->line, token->column);
    format->is_format = true;
    for (const FormatPart *part = token->format_parts; part != NULL; part = part->next) {
        Expression *value;
        if (part->bytes == NULL) {
            TokenStream stream = {part->value, 0, false};
            value = v3_parse_expression(&stream);
            if (stream_current(&stream)->kind != TOKEN_END) {
                const Token *extra = stream_current(&stream);
                compile_error(extra->line, extra->column, "expected one expression inside the interpolation");
            }
        } else {
            value = new_expression(EXPRESSION_STRING, part->line, part->column);
            value->string.bytes = part->bytes;
            value->string.length = part->length;
        }
        arena_list_push(&format->list, value);
    }
    return format;
}
