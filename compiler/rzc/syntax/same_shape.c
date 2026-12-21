#include "syntax/syntax.h"

#include "lexing/token.h"

#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"

#define CHECK_FIELD(native, field, legacy, member) \
    _Static_assert(offsetof(native, field) == offsetof(legacy, member) && \
                   sizeof(((native *)0)->field) == sizeof(((legacy *)0)->member), "checker view of " #legacy "." #member)

_Static_assert(TYPE_POINTER == 15 && TYPE_FUNCTION == 16 && TYPE_ARRAY == 17 && TYPE_STRUCT == 18, "checker shape tags");
CHECK_FIELD(CheckTypeShape, kind, Shape, kind);
CHECK_FIELD(CheckTypeShape, mode, Shape, pointer_mode);
CHECK_FIELD(CheckTypeShape, element, Shape, element);
CHECK_FIELD(CheckTypeShape, count, Shape, count);
CHECK_FIELD(CheckTypeShape, name, Shape, struct_name);
CHECK_FIELD(CheckTypeShape, count_expression, Shape, count_expression);
CHECK_FIELD(CheckTypeShape, line, Shape, line);
CHECK_FIELD(CheckTypeShape, column, Shape, column);
CHECK_FIELD(CheckRecord, fields, StructType, fields);
CHECK_FIELD(CheckRecord, field_names, StructType, field_names);
CHECK_FIELD(CheckNameIndex, items, DeclarationIndex, items);
CHECK_FIELD(CheckNameIndex, capacity, DeclarationIndex, capacity);
CHECK_FIELD(CheckRecord, size, StructType, size);
CHECK_FIELD(CheckRecord, alignment, StructType, alignment);
CHECK_FIELD(CheckRecord, layout, StructType, layout);
CHECK_FIELD(CheckRecord, has_owned_fields, StructType, has_owned_fields);
CHECK_FIELD(CheckRecord, plain, StructType, plain);
CHECK_FIELD(CheckFields, items, PointerList, items);
CHECK_FIELD(CheckFields, count, PointerList, count);
CHECK_FIELD(CheckField, name, Field, name);
CHECK_FIELD(CheckField, shape, Field, shape);
CHECK_FIELD(CheckField, offset, Field, offset);
CHECK_FIELD(CheckTypeShape, record, Shape, structure);
CHECK_FIELD(CheckTypeShape, parameters, Shape, parameters);
CHECK_FIELD(CheckTypeShape, result, Shape, result);
CHECK_FIELD(CheckTypeShape, enumeration, Shape, enumeration);
CHECK_FIELD(CheckTypeShape, keys, Shape, map_keys);
CHECK_FIELD(CheckTypeParameters, items, PointerList, items);
CHECK_FIELD(CheckTypeParameters, count, PointerList, count);
CHECK_FIELD(CheckTypeKeys, items, PointerList, items);
CHECK_FIELD(CheckTypeKeys, count, PointerList, count);
CHECK_FIELD(CheckTypeKey, value, Token, string_value);
CHECK_FIELD(CheckTypeKey, length, Token, string_length);

bool same_shape(const Shape *left, const Shape *right) {
    return rzc_same_shape((CheckTypeShape *)left, (CheckTypeShape *)right);
}
#else
#include <string.h>

static bool same_signature(const Shape *left, const Shape *right) {
    if (left->parameters.count != right->parameters.count || !same_shape(left->result, right->result)) {
        return false;
    }
    for (int index = 0; index < left->parameters.count; index++) {
        if (!same_shape(LIST_AT(left->parameters, Shape, index), LIST_AT(right->parameters, Shape, index))) {
            return false;
        }
    }
    return true;
}

static bool same_keys(const PointerList *left, const PointerList *right) {
    if (left == right) {
        return true;
    }
    if (left == NULL || right == NULL || left->count != right->count) {
        return false;
    }
    for (int index = 0; index < left->count; index++) {
        const Token *key = LIST_AT(*left, Token, index);
        const Token *other = LIST_AT(*right, Token, index);
        if (key->string_length != other->string_length || memcmp(key->string_value, other->string_value, key->string_length) != 0) {
            return false;
        }
    }
    return true;
}

bool same_shape(const Shape *left, const Shape *right) {
    if (left == NULL || right == NULL || left->kind != right->kind) {
        return false;
    }
    switch (left->kind) {
        case TYPE_ARRAY: return left->pointer_mode == right->pointer_mode && left->count == right->count &&
                                same_keys(left->map_keys, right->map_keys) &&
                                same_shape(left->element, right->element);
        case TYPE_STRUCT: return left->structure == right->structure;
        case TYPE_POINTER: return left->pointer_mode == right->pointer_mode && same_shape(left->element, right->element);
        case TYPE_FUNCTION: return same_signature(left, right);
        default: return left->enumeration == right->enumeration;
    }
}
#endif
