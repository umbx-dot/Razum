#include "checking/checking.h"

#include <string.h>

#include "common/diagnostics.h"
#include "lexing/token.h"

static void check_keys(const PointerList *keys) {
    if (keys == NULL) {
        return;
    }
    for (int index = 0; index < keys->count; index++) {
        const Token *key = LIST_AT(*keys, Token, index);
        if (memchr(key->string_value, 0, key->string_length) != NULL) {
            compile_error(key->line, key->column, "a map key cannot contain a zero byte");
        }
        for (int earlier = 0; earlier < index; earlier++) {
            const Token *previous = LIST_AT(*keys, Token, earlier);
            if (strcmp(previous->string_value, key->string_value) == 0) {
                compile_error(key->line, key->column, "duplicate map key '%s'", key->string_value);
            }
        }
    }
}

static const Shape *element_shape(Checker *checker, Expression *value) {
    if (value->kind == EXPRESSION_LIST && !value->is_format && value->literal_keys == NULL) {
        if (value->shape != NULL && value->shape->kind == TYPE_STRUCT) {
            Shape *shape = (Shape *)value->shape;
            resolve_shape(checker->program, shape);
            check_initial_value(checker, shape, value, "collection");
            return shape;
        }
        return infer_collection_shape(checker, value);
    }
    ValueType type = check_expression(checker, value);
    if (type <= TYPE_VOID || type > TYPE_STRING) {
        compile_error(value->line, value->column, "a collection literal needs scalar values or nested list literals");
    }
    if (value->kind == EXPRESSION_INT && value->int_literal.literal_type == TYPE_UNKNOWN && !value->int_literal.too_large) {
        return new_shape(TYPE_LONG, value->line, value->column);
    }
    return value->shape != NULL ? value->shape : new_shape(type, value->line, value->column);
}

static const Shape *common_element(const Shape *before, const Shape *after, const Expression *value) {
    if (before == NULL || same_shape(before, after)) {
        return after;
    }
    if (before->enumeration == NULL && after->enumeration == NULL && !is_aggregate(before->kind) && !is_aggregate(after->kind)) {
        if (widens(after->kind, before->kind)) {
            return before;
        }
        if (widens(before->kind, after->kind)) {
            return after;
        }
        if (widens(before->kind, TYPE_LONG) && widens(after->kind, TYPE_LONG)) {
            return new_shape(TYPE_LONG, value->line, value->column);
        }
    }
    compile_error(value->line, value->column, "collection values must share one type, found %s and %s",
                  describe_shape(before), describe_shape(after));
}

Shape *infer_collection_shape(Checker *checker, Expression *literal) {
    Shape *shape = new_shape(TYPE_ARRAY, literal->line, literal->column);
    shape->count = literal->list.count;
    shape->map_keys = literal->literal_keys;
    check_keys(shape->map_keys);
    for (int index = 0; index < literal->list.count; index++) {
        Expression *value = LIST_AT(literal->list, Expression, index);
        shape->element = common_element(shape->element, element_shape(checker, value), value);
    }
    if (shape->element == NULL) {
        compile_error(literal->line, literal->column, "give an empty list an element type, as in int values[] = []");
    }
    if ((int64_t)shape_size(shape->element) * shape->count > INT32_MAX - 7) {
        compile_error(literal->line, literal->column, "collection is larger than 2 GiB");
    }
    check_initial_value(checker, shape, literal, "collection");
    return shape;
}
