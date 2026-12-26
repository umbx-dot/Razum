#include "migrate/migrate.h"

#include <stdio.h>

static const char *v4_scalar_name(ValueType kind) {
    switch (kind) {
        case TYPE_VOID:
            return "void";
        case TYPE_BOOL:
            return "bool";
        case TYPE_CHAR:
            return "char";
        case TYPE_BYTE:
            return "byte";
        case TYPE_SBYTE:
            return "i8";
        case TYPE_SHORT:
            return "i16";
        case TYPE_USHORT:
            return "u16";
        case TYPE_INT:
            return "i32";
        case TYPE_UINT:
            return "u32";
        case TYPE_LONG:
            return "int";
        case TYPE_ULONG:
            return "u64";
        case TYPE_FLOAT:
            return "f32";
        case TYPE_DOUBLE:
            return "float";
        case TYPE_STRING:
            return "string";
        default:
            return "int";
    }
}

bool v4_shape_is_simple_cast(const Shape *shape) {
    if (shape == NULL || owned_string(shape)) {
        return true;
    }
    return shape->kind != TYPE_POINTER && shape->kind != TYPE_ARRAY && shape->kind != TYPE_FUNCTION;
}

void emit_v4_shape(TextBuffer *out, const Shape *shape) {
    if (shape == NULL) {
        return;
    }
    if (owned_string(shape)) {
        text_append(out, "string");
        return;
    }
    switch (shape->kind) {
        case TYPE_STRUCT:
            text_append(out, shape->struct_name != NULL ? shape->struct_name : "unknown");
            return;
        case TYPE_POINTER:
            text_append(out, "*");
            emit_v4_shape(out, shape->element);
            return;
        case TYPE_ARRAY:
            text_append(out, "[");
            if (shape->count_expression != NULL) {
                emit_v4_expression(out, shape->count_expression, 0);
            } else if (shape->count > 0) {
                char number[32];
                snprintf(number, sizeof number, "%d", shape->count);
                text_append(out, number);
            }
            text_append(out, "]");
            emit_v4_shape(out, shape->element);
            return;
        case TYPE_FUNCTION:
            text_append(out, "func(");
            for (int i = 0; i < shape->parameters.count; i++) {
                if (i > 0) {
                    text_append(out, ", ");
                }
                emit_v4_shape(out, LIST_AT(shape->parameters, Shape, i));
            }
            text_append(out, ")");
            if (shape->result != NULL && shape->result->kind != TYPE_VOID) {
                text_append(out, " ");
                emit_v4_shape(out, shape->result);
            }
            return;
        default:
            text_append(out, v4_scalar_name(shape->kind));
            return;
    }
}
