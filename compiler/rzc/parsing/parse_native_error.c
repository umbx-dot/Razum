#include "parsing/native_parser.h"

#ifdef RAZUM_NATIVE_FRONTEND
#include <inttypes.h>
#include <string.h>

noreturn void parse_native_error(TokenStream *stream, const ParserResult *result) {
    stream->index = result->index;
    const Token *token = (const Token *)result->token;
    int line = result->line;
    int column = result->column;
    switch (result->code) {
        case PARSE_FOUND:
            compile_error(line, column, "%s %s", result->message, describe_token(token));
        case PARSE_EXPECT_OPERATOR: {
            bool is_step = token->kind == TOKEN_OPERATOR &&
                           (strcmp(token->text, "++") == 0 || strcmp(token->text, "--") == 0);
            if (is_step) {
                compile_error(line, column, "'%s' is a statement of its own in razum, not part of an expression; write it on its own line, as in x%s;",
                              token->text, token->text);
            }
            compile_error(line, column, "expected '%s', found %s", result->message, describe_token(token));
        }
        case PARSE_EXPECT_NAME:
            compile_error(line, column, "expected %s, found %s", result->message, describe_token(token));
        case PARSE_NEGATIVE_OVERFLOW:
            compile_error(line, column, "-%" PRIu64 " does not fit in a long; the smallest long is -9223372036854775808", result->value);
        case PARSE_POINTER_PREFIX:
            compile_error(line, column, "%s requires a pointer type as in %s int *", token->text, token->text);
        case PARSE_ARRAY_SIZE:
            compile_error(line, column, "an array needs between 1 and 2147483647 elements, not %s", token->text);
        case PARSE_UNCLOSED_BLOCK:
            compile_error(line, column, "the block opened at line %d is never closed with }", (int)result->value);
        case PARSE_CONST_VALUE:
            compile_error(line, column, "const '%s' needs a value, as in const int %s = 10;", token->text, token->text);
        case PARSE_SIZED_PARAMETER:
            compile_error(line, column, "write an array parameter without its size, as in %s %s[]; its .length comes with it",
                          result->message, token->text);
        case PARSE_BORROW_PARAMETER:
            compile_error(line, column, "'%s' must name a shared borrow parameter", token->text);
        case PARSE_NO_MEMBERS:
            compile_error(line, column, "%s '%s' needs at least one %s", result->message, token->text,
                          strcmp(result->message, "struct") == 0 ? "field" : "member");
        case PARSE_EXTERN_NAME:
            compile_error(line, column, "extern declares a function, as in extern \"%s\" int %s(...);",
                          copy_dll_name(result->message, (size_t)result->value), token->text);
        default:
            compile_error(line, column, "%s", result->message);
    }
}
#endif
