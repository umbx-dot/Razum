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
        if (stream->index > 0 && stream_current(stream)->line == stream_peek(stream, -1)->line &&
            stream_is_operator(stream, "[", 0)) {
            shape->type_args = parse_type_args(stream);
        }
        return shape;
    }
    ValueType type = parse_type(stream);
    return new_shape(type, token->line, token->column);
}

bool starts_generic_brackets(const TokenStream *stream, int offset, const char *after_op) {
    const Token *open = stream_peek(stream, offset);
    if (open->kind != TOKEN_OPERATOR || open->text[0] != '[' || open->text[1] != '\0') {
        return false;
    }
    if (stream->index + offset <= 0 || open->line != stream_peek(stream, offset - 1)->line) {
        return false;
    }
    int depth = 1;
    int close_offset = -1;
    bool has_comma = false;
    int inner_count = 0;
    for (int i = offset + 1;; i++) {
        const Token *tok = stream_peek(stream, i);
        if (tok->kind == TOKEN_END || tok->line != open->line) {
            return false;
        }
        if (stream_is_operator(stream, "[", i)) {
            depth++;
        } else if (stream_is_operator(stream, "]", i)) {
            if (--depth == 0) {
                close_offset = i;
                break;
            }
        } else if (depth == 1 && stream_is_operator(stream, ",", i)) {
            has_comma = true;
        }
        inner_count++;
    }
    if (inner_count == 0 || !stream_is_operator(stream, after_op, close_offset + 1)) {
        return false;
    }
    if (stream_peek(stream, close_offset + 1)->line != open->line) {
        return false;
    }
    if (after_op[0] == '{') {
        return true;
    }
    if (has_comma) {
        return true;
    }
    const Token *first = stream_peek(stream, offset + 1);
    if (stream_is_type(stream, offset + 1) ||
        stream_is_operator(stream, "*", offset + 1) ||
        stream_is_operator(stream, "[", offset + 1) ||
        stream_is_operator(stream, "?", offset + 1) ||
        (first->kind == TOKEN_KEYWORD && strcmp(first->text, "func") == 0)) {
        return true;
    }
    return inner_count == 1 && first->kind == TOKEN_NAME;
}

bool starts_postfix_try(const TokenStream *stream) {
    if (!stream_is_operator(stream, "?", 0)) {
        return false;
    }
    const Token *question = stream_current(stream);
    if (stream->index == 0 || question->line != stream_peek(stream, -1)->line) {
        return false;
    }
    const Token *next = stream_peek(stream, 1);
    if (next->kind == TOKEN_END || next->line > question->line) {
        return true;
    }
    if (next->kind != TOKEN_OPERATOR) {
        return false;
    }
    const char *t = next->text;
    static const char *const TRY_FOLLOW[] = {
        ";", ")", ",", "}", "]", ".", ":", "=", "==", "!=",
        "<", "<=", ">", ">=", "&&", "||", "|", "^", "<<", ">>",
        "+", "/", "%",
    };
    for (size_t i = 0; i < sizeof TRY_FOLLOW / sizeof TRY_FOLLOW[0]; i++) {
        if (strcmp(t, TRY_FOLLOW[i]) == 0) {
            return true;
        }
    }
    return false;
}

PointerList parse_type_params(TokenStream *stream) {
    PointerList params = {0};
    stream_expect_operator(stream, "[");
    do {
        const Token *param = stream_expect_name(stream, "a type parameter name");
        arena_list_push(&params, (void *)param->text);
    } while (stream_accept_operator(stream, ","));
    stream_expect_operator(stream, "]");
    return params;
}

PointerList parse_type_args(TokenStream *stream) {
    PointerList args = {0};
    stream_expect_operator(stream, "[");
    do {
        arena_list_push(&args, parse_shape(stream));
    } while (stream_accept_operator(stream, ","));
    stream_expect_operator(stream, "]");
    return args;
}
