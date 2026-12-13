#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
#include <string.h>

bool internal_arm64_global_value(char *data, const Shape *shape, const Expression *value) {
    if (value == NULL) {
        return true;
    }
    if (internal_arm64_scalar(shape->kind) && value->kind == EXPRESSION_INT) {
        uint64_t bits = (uint64_t)value->int_literal.value;
        for (int index = 0; index < type_info(shape->kind)->size; index++) {
            data[index] = (char)(bits >> (index * 8));
        }
        return true;
    }
    if (shape->kind == TYPE_ARRAY && shape->element->kind == TYPE_CHAR && value->kind == EXPRESSION_STRING) {
        memcpy(data, value->string.bytes, value->string.length);
        return true;
    }
    if (value->kind != EXPRESSION_LIST || !is_aggregate(shape->kind)) {
        return false;
    }
    for (int index = 0; index < value->list.count; index++) {
        const Shape *member;
        int offset;
        if (shape->kind == TYPE_ARRAY) {
            member = shape->element;
            offset = index * shape_size(member);
        } else {
            const Field *field = LIST_AT(shape->structure->fields, Field, index);
            member = field->shape;
            offset = field->offset;
        }
        if (!internal_arm64_global_value(data + offset, member, LIST_AT(value->list, Expression, index))) {
            return false;
        }
    }
    return true;
}
#endif
