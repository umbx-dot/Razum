#include "parsing/parsing.h"

#include <string.h>

#include "common/diagnostics.h"

bool starts_type_shape(const TokenStream *stream, int offset) {
    const Token *token = stream_peek(stream, offset);
    return stream_is_type(stream, offset) ||
           stream_is_operator(stream, "*", offset) ||
           stream_is_operator(stream, "?", offset) ||
           stream_is_operator(stream, "[", offset) ||
           (token->kind == TOKEN_KEYWORD && strcmp(token->text, "func") == 0) ||
           token->kind == TOKEN_NAME;
}

bool starts_declaration(const TokenStream *stream) {
    if (stream_is_keyword(stream, "var") || stream_is_keyword(stream, "const")) {
        return true;
    }
    if (stream_peek(stream, 0)->kind != TOKEN_NAME) {
        return false;
    }
    if (stream_is_operator(stream, ":=", 1)) {
        return true;
    }
    int offset = 1;
    while (stream_is_operator(stream, ",", offset) && stream_peek(stream, offset + 1)->kind == TOKEN_NAME) {
        offset += 2;
    }
    return offset > 1 && stream_is_operator(stream, ":=", offset);
}

static Shape *parse_function_shape(TokenStream *stream, const Token *start) {
    Shape *shape = new_shape(TYPE_FUNCTION, start->line, start->column);
    stream_expect_operator(stream, "(");
    if (!stream_is_operator(stream, ")", 0)) {
        do {
            if (stream_peek(stream, 0)->kind == TOKEN_NAME &&
                !stream_is_operator(stream, ",", 1) && !stream_is_operator(stream, ")", 1) &&
                starts_type_shape(stream, 1)) {
                stream_advance(stream);
            }
            arena_list_push(&shape->parameters, parse_shape(stream));
        } while (stream_accept_operator(stream, ","));
    }
    stream_expect_operator(stream, ")");
    bool has_result = !stream_at_statement_end(stream, 0) &&
                      !stream_is_operator(stream, ",", 0) &&
                      !stream_is_operator(stream, ")", 0) &&
                      !stream_is_operator(stream, "{", 0) &&
                      !stream_is_operator(stream, "=", 0) &&
                      starts_type_shape(stream, 0);
    shape->result = has_result ? parse_shape(stream) : new_shape(TYPE_VOID, start->line, start->column);
    return shape;
}

Shape *parse_shape(TokenStream *stream) {
    const Token *token = stream_current(stream);
    if (stream_accept_operator(stream, "?")) {
        Shape *inner = parse_shape(stream);
        if (inner->kind != TYPE_POINTER) {
            compile_error(token->line, token->column, "nullable '?' currently applies to pointer types, as in ?*int");
        }
        inner->nullable = true;
        return inner;
    }
    if (stream_accept_operator(stream, "*")) {
        Shape *pointer = new_shape(TYPE_POINTER, token->line, token->column);
        pointer->element = parse_shape(stream);
        return pointer;
    }
    if (stream_accept_operator(stream, "[")) {
        Shape *array = new_shape(TYPE_ARRAY, token->line, token->column);
        array->count = -1;
        const Token *size = stream_current(stream);
        if (size->kind == TOKEN_INT && stream_is_operator(stream, "]", 1)) {
            if (size->int_value == 0 || size->int_value > 0x7FFFFFFF) {
                compile_error(size->line, size->column, "an array needs between 1 and 2147483647 elements, not %s", size->text);
            }
            array->count = (int)size->int_value;
            stream_advance(stream);
        } else if (!stream_is_operator(stream, "]", 0)) {
            array->count_expression = parse_expression(stream);
            array->count = 0;
        }
        stream_expect_operator(stream, "]");
        array->element = parse_shape(stream);
        return array;
    }
    if (stream_accept_keyword(stream, "func")) {
        return parse_function_shape(stream, token);
    }
    if (token->kind == TOKEN_NAME) {
        stream_advance(stream);
        Shape *shape = new_shape(TYPE_STRUCT, token->line, token->column);
        shape->struct_name = token->text;
        return shape;
    }
    ValueType type = parse_type(stream);
    return new_shape(type, token->line, token->column);
}
