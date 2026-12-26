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
