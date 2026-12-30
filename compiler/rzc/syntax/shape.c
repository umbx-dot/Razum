#include "syntax/syntax.h"

#include <stdio.h>
#include <string.h>

#include "common/arena.h"

Shape *new_shape(ValueType kind, int line, int column) {
    Shape *shape = arena_alloc(sizeof *shape);
    shape->kind = kind;
    shape->line = line;
    shape->column = column;
    return shape;
}

bool is_aggregate(ValueType type) {
    return type == TYPE_ARRAY || type == TYPE_STRUCT;
}

#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"

int shape_size(const Shape *shape) {
    return rzc_shape_size((CheckScalarType *)type_info(TYPE_UNKNOWN), (CheckTypeShape *)shape);
}

int shape_alignment(const Shape *shape) {
    return rzc_shape_alignment((CheckScalarType *)type_info(TYPE_UNKNOWN), (CheckTypeShape *)shape);
}
#else
int shape_size(const Shape *shape) {
    switch (shape->kind) {
        case TYPE_ARRAY: return managed_array(shape) ? 16 : shape->count * shape_size(shape->element);
        case TYPE_STRUCT: return shape->structure->size;
        default: return type_info(shape->kind)->size;
    }
}

int shape_alignment(const Shape *shape) {
    switch (shape->kind) {
        case TYPE_ARRAY: return shape_alignment(shape->element);
        case TYPE_STRUCT: return shape->structure->alignment;
        default: return type_info(shape->kind)->size;
    }
}
#endif

static void describe_into(const Shape *shape, char *text, size_t size) {
    if (owned_string(shape)) {
        snprintf(text, size, "string");
        return;
    }
    if (shape->map_keys != NULL) {
        char values[112];
        describe_into(shape->element, values, sizeof values);
        snprintf(text, size, "map[string]%s", values);
        return;
    }
    if (shape->kind == TYPE_POINTER) {
        char target[224];
        describe_into(shape->element, target, sizeof target);
        snprintf(text, size, "%s*%s", shape->nullable ? "?" : "", target);
        return;
    }
    if (shape->kind == TYPE_ARRAY) {
        char element[224];
        describe_into(shape->element, element, sizeof element);
        if (shape->count < 0) {
            snprintf(text, size, "[]%s", element);
        } else {
            snprintf(text, size, "[%d]%s", shape->count, element);
        }
        return;
    }
    if (shape->kind == TYPE_FUNCTION) {
        snprintf(text, size, "func(");
        for (int index = 0; index < shape->parameters.count; index++) {
            size_t used = strlen(text);
            snprintf(text + used, size - used, "%s", index > 0 ? ", " : "");
            used = strlen(text);
            describe_into(LIST_AT(shape->parameters, Shape, index), text + used, size - used);
        }
        size_t used = strlen(text);
        snprintf(text + used, size - used, ")");
        if (shape->result != NULL && shape->result->kind != TYPE_VOID) {
            used = strlen(text);
            snprintf(text + used, size - used, " ");
            used = strlen(text);
            describe_into(shape->result, text + used, size - used);
        }
        return;
    }
    const char *name = shape->enumeration != NULL ? shape->enumeration->name : type_name(shape->kind);
    if (shape->kind == TYPE_STRUCT && shape->type_args.count > 0) {
        snprintf(text, size, "%s[", shape->struct_name);
        for (int index = 0; index < shape->type_args.count; index++) {
            size_t used = strlen(text);
            if (index > 0) {
                snprintf(text + used, size - used, ", ");
                used = strlen(text);
            }
            describe_into(LIST_AT(shape->type_args, Shape, index), text + used, size - used);
        }
        size_t used = strlen(text);
        snprintf(text + used, size - used, "]");
        return;
    }
    snprintf(text, size, "%s", shape->kind == TYPE_STRUCT ? shape->struct_name : name);
}

const char *describe_shape(const Shape *shape) {
    char text[256];
    describe_into(shape, text, sizeof text);
    return arena_copy_text(text, strlen(text));
}
