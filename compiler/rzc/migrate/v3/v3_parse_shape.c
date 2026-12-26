#include "migrate/v3/v3_parse.h"

#include <string.h>

#include "common/diagnostics.h"

enum { MAX_DIMENSIONS = 8 };

static PointerMode managed_prefix(const TokenStream *stream) {
    const Token *token = stream_peek(stream, 0);
    if (token->kind != TOKEN_NAME || (!v3_stream_is_type(stream, 1) && stream_peek(stream, 1)->kind != TOKEN_NAME)) {
        return POINTER_RAW;
    }
    if (strcmp(token->text, "owned") == 0) {
        return POINTER_OWNED;
    }
    if (strcmp(token->text, "borrow") == 0) {
        return POINTER_SHARED;
    }
    return strcmp(token->text, "borrow_mut") == 0 ? POINTER_EXCLUSIVE : POINTER_RAW;
}

bool v3_starts_declaration(const TokenStream *stream) {
    if (v3_stream_is_type(stream, 0) || stream_is_keyword(stream, "fn") || managed_prefix(stream) != POINTER_RAW) {
        return true;
    }
    if (stream_peek(stream, 0)->kind != TOKEN_NAME) {
        return false;
    }
    int offset = 1;
    while (stream_is_operator(stream, "*", offset)) {
        offset++;
    }
    return stream_peek(stream, offset)->kind == TOKEN_NAME;
}

static Shape *parse_stars(TokenStream *stream, Shape *shape) {
    while (stream_is_operator(stream, "*", 0)) {
        const Token *star = stream_advance(stream);
        Shape *pointer = new_shape(TYPE_POINTER, star->line, star->column);
        pointer->element = shape;
        shape = pointer;
    }
    return shape;
}

static Shape *parse_function_shape(TokenStream *stream, const Token *start) {
    Shape *shape = new_shape(TYPE_FUNCTION, start->line, start->column);
    stream_expect_operator(stream, "(");
    if (!stream_is_operator(stream, ")", 0)) {
        do {
            Shape *parameter = v3_parse_shape(stream);
            if (pointer_mode(parameter) != POINTER_RAW) {
                compile_error(parameter->line, parameter->column, "function values cannot take managed pointers");
            }
            if (stream_current(stream)->kind == TOKEN_NAME) {
                stream_advance(stream);
            }
            arena_list_push(&shape->parameters, v3_parse_array_suffix(stream, parameter));
        } while (stream_accept_operator(stream, ","));
    }
    stream_expect_operator(stream, ")");
    shape->result = stream_accept_operator(stream, "->") ? v3_parse_shape(stream) : new_shape(TYPE_VOID, start->line, start->column);
    if (pointer_mode(shape->result) != POINTER_RAW) {
        compile_error(start->line, start->column, "function values cannot return managed pointers");
    }
    return shape;
}

Shape *v3_parse_shape(TokenStream *stream) {
    const Token *token = stream_current(stream);
    PointerMode mode = managed_prefix(stream);
    if (mode != POINTER_RAW) {
        stream_advance(stream);
        Shape *shape = v3_parse_shape(stream);
        if (mode == POINTER_OWNED && shape->pointer_mode == POINTER_RAW && shape->kind == TYPE_STRING &&
            !stream_is_operator(stream, "[", 0)) {
            Shape *array = new_shape(TYPE_ARRAY, token->line, token->column);
            array->element = new_shape(TYPE_CHAR, shape->line, shape->column);
            array->count = OWNED_STRING_COUNT;
            array->pointer_mode = POINTER_OWNED;
            return array;
        }
        if (shape->pointer_mode != POINTER_RAW ||
            (shape->kind != TYPE_POINTER && !stream_is_operator(stream, "[", 0))) {
            compile_error(token->line, token->column, "%s requires a pointer type as in %s int *", token->text, token->text);
        }
        if (stream_accept_operator(stream, "[")) {
            stream_expect_operator(stream, "]");
            Shape *array = new_shape(TYPE_ARRAY, token->line, token->column);
            array->element = shape;
            array->count = -1;
            shape = array;
        }
        shape->pointer_mode = mode;
        return shape;
    }
    if (stream_accept_keyword(stream, "fn")) {
        return parse_function_shape(stream, token);
    }
    if (token->kind == TOKEN_NAME) {
        stream_advance(stream);
        Shape *shape = new_shape(TYPE_STRUCT, token->line, token->column);
        shape->struct_name = token->text;
        return parse_stars(stream, shape);
    }
    ValueType type = v3_parse_type(stream);
    return parse_stars(stream, new_shape(type, token->line, token->column));
}

Shape *v3_parse_array_suffix(TokenStream *stream, Shape *element) {
    if (pointer_mode(element) != POINTER_RAW && stream_is_operator(stream, "[", 0)) {
        compile_error(element->line, element->column, "managed pointers cannot be stored in arrays");
    }
    int counts[MAX_DIMENSIONS];
    Expression *expressions[MAX_DIMENSIONS];
    int dimensions = 0;
    while (stream_is_operator(stream, "[", 0)) {
        const Token *open = stream_advance(stream);
        if (dimensions == MAX_DIMENSIONS) {
            compile_error(open->line, open->column, "an array has at most %d dimensions", MAX_DIMENSIONS);
        }
        counts[dimensions] = -1;
        expressions[dimensions] = NULL;
        const Token *size = stream_current(stream);
        if (size->kind == TOKEN_INT && stream_is_operator(stream, "]", 1)) {
            if (size->int_value == 0 || size->int_value > 0x7FFFFFFF) {
                compile_error(size->line, size->column, "an array needs between 1 and 2147483647 elements, not %s", size->text);
            }
            counts[dimensions] = (int)size->int_value;
            stream_advance(stream);
        } else if (!stream_is_operator(stream, "]", 0)) {
            expressions[dimensions] = v3_parse_expression(stream);
            counts[dimensions] = 0;
        }
        stream_expect_operator(stream, "]");
        dimensions++;
    }
    Shape *shape = element;
    for (int index = dimensions - 1; index >= 0; index--) {
        Shape *array = new_shape(TYPE_ARRAY, element->line, element->column);
        array->element = shape;
        array->count = counts[index];
        array->count_expression = expressions[index];
        if (index > 0 && counts[index] < 0) {
            compile_error(element->line, element->column, "only the first size of an array may be left out, as in int grid[][4]");
        }
        shape = array;
    }
    return shape;
}
