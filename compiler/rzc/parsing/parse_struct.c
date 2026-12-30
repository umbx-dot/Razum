#include "parsing/parsing.h"

#include "common/arena.h"
#include "common/diagnostics.h"

static Shape *clone_field_shape(const Shape *source) {
    Shape *copy = arena_alloc(sizeof *copy);
    *copy = *source;
    return copy;
}

static void parse_field_group(TokenStream *stream, PointerList *fields) {
    PointerList names = {0};
    do {
        arena_list_push(&names, (void *)stream_expect_name(stream, "a field name"));
    } while (stream_accept_operator(stream, ","));
    Shape *shape = parse_shape(stream);
    if (shape->kind == TYPE_ARRAY && shape->count < 0) {
        shape->pointer_mode = POINTER_OWNED;
    }
    stream_end_statement(stream);
    for (int index = 0; index < names.count; index++) {
        const Token *name = LIST_AT(names, Token, index);
        Field *field = arena_alloc(sizeof *field);
        field->name = name->text;
        field->shape = index == 0 ? shape : clone_field_shape(shape);
        field->line = name->line;
        field->column = name->column;
        arena_list_push(fields, field);
    }
}

StructType *parse_struct(TokenStream *stream, const Token *start, const Token *name) {
    StructType *structure = arena_alloc(sizeof *structure);
    structure->name = name->text;
    structure->line = start->line;
    structure->column = start->column;
    stream_expect_operator(stream, "{");
    while (!stream_accept_operator(stream, "}")) {
        parse_field_group(stream, &structure->fields);
    }
    if (structure->fields.count == 0) {
        compile_error(start->line, start->column, "struct '%s' needs at least one field", structure->name);
    }
    stream_accept_operator(stream, ";");
    return structure;
}

static void parse_iface_param_group(TokenStream *stream, PointerList *parameters) {
    PointerList names = {0};
    do {
        arena_list_push(&names, (void *)stream_expect_name(stream, "a parameter name"));
    } while (stream_accept_operator(stream, ","));
    Shape *shape = parse_shape(stream);
    for (int index = 0; index < names.count; index++) {
        const Token *name = LIST_AT(names, Token, index);
        Parameter *param = arena_alloc(sizeof *param);
        param->name = name->text;
        param->shape = index == 0 ? shape : clone_field_shape(shape);
        param->type = param->shape->kind;
        param->line = name->line;
        param->column = name->column;
        arena_list_push(parameters, param);
    }
}

InterfaceType *parse_interface(TokenStream *stream, const Token *start, const Token *name) {
    InterfaceType *iface = arena_alloc(sizeof *iface);
    iface->name = name->text;
    iface->line = start->line;
    iface->column = start->column;
    stream_expect_operator(stream, "{");
    while (!stream_accept_operator(stream, "}")) {
        const Token *mname = stream_expect_name(stream, "a method or embedded interface name");
        if (!stream_accept_operator(stream, "(")) {
            arena_list_push(&iface->embeds, (void *)mname->text);
            stream_end_statement(stream);
            continue;
        }
        InterfaceMethod *method = arena_alloc(sizeof *method);
        method->name = mname->text;
        method->line = mname->line;
        method->column = mname->column;
        if (!stream_is_operator(stream, ")", 0)) {
            do {
                parse_iface_param_group(stream, &method->parameters);
            } while (stream_accept_operator(stream, ","));
        }
        stream_expect_operator(stream, ")");
        if (!stream_at_statement_end(stream, 0) && !stream_is_operator(stream, "}", 0)) {
            if (stream_accept_operator(stream, "(")) {
                method->return_shape = parse_shape(stream);
                while (stream_accept_operator(stream, ",")) {
                    arena_list_push(&method->extra_return_shapes, parse_shape(stream));
                }
                stream_expect_operator(stream, ")");
            } else {
                method->return_shape = parse_shape(stream);
            }
        } else {
            method->return_shape = new_shape(TYPE_VOID, mname->line, mname->column);
        }
        stream_end_statement(stream);
        arena_list_push(&iface->methods, method);
    }
    stream_accept_operator(stream, ";");
    return iface;
}
