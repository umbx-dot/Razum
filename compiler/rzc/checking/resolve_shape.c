#include "checking/checking.h"

#include "common/diagnostics.h"

void resolve_count_here(const Program *program, Shape *shape) {
    if (shape->count_expression == NULL) {
        return;
    }
    Checker checker = {0};
    checker.program = (Program *)program;
    checker.scopes.program = program;
    resolve_count(&checker, shape);
}

#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"

_Static_assert(TYPE_VOID == 1 && LAYOUT_DONE == 2, "checker layout tags");

enum {
    RESOLVED, NEEDS_COUNT, NEEDS_LAYOUT, UNKNOWN_NAME, SIZED_PARAMETER, OWNED_ELEMENT,
    ARRAY_OVERFLOW, FIELD_DUPLICATE, FIELD_VOID, FIELD_UNSIZED, RECORD_OVERFLOW
};

static CheckResolution resolution(const Program *program) {
    const DeclarationNames *names = program->declaration_names;
    return (CheckResolution){
        .types = (CheckScalarType *)type_info(TYPE_UNKNOWN),
        .records = names->structs.items,
        .record_capacity = names->structs.capacity,
        .enums = names->enums.items,
        .enum_capacity = names->enums.capacity,
        .alignment = 1,
    };
}

static void resolve_pending(const Program *program, CheckResolution *state, int status) {
    Shape *shape = (Shape *)state->pending;
    switch (status) {
        case NEEDS_COUNT:
            resolve_count_here(program, shape);
            return;
        case NEEDS_LAYOUT:
            layout_struct(program, shape->structure);
            return;
        case UNKNOWN_NAME:
            compile_error(shape->line, shape->column, "unknown type '%s'; declare it with struct %s { ... } or enum %s { ... }",
                          shape->struct_name, shape->struct_name, shape->struct_name);
        case SIZED_PARAMETER:
            compile_error(shape->line, shape->column, "an array parameter in a function type has no size; write %s[]",
                          describe_shape(shape->element));
        case OWNED_ELEMENT:
            compile_error(shape->line, shape->column, "an array cannot contain structs with owned fields");
        case ARRAY_OVERFLOW:
            compile_error(shape->line, shape->column, "%s is larger than 2 GiB", describe_shape(shape));
        default:
            fatal_error("unknown type resolution result %d", status);
    }
}

void resolve_shape(const Program *program, Shape *shape) {
    if (shape->kind < TYPE_POINTER) {
        return;
    }
    CheckResolution state = resolution(program);
    int status;
    while ((status = rzc_resolve_shape(&state, (CheckTypeShape *)shape, false)) != RESOLVED) {
        resolve_pending(program, &state, status);
    }
}

void layout_struct(const Program *program, StructType *structure) {
    if (structure->layout == LAYOUT_DONE) {
        return;
    }
    const char *previous_path = diagnostic_source_path;
    diagnostic_source_path = structure->source_path;
    if (structure->layout == LAYOUT_RUNNING) {
        compile_error(structure->line, structure->column, "struct '%s' contains itself, so it would never end", structure->name);
    }
    structure->layout = LAYOUT_RUNNING;
    CheckResolution state = resolution(program);
    int status;
    while ((status = rzc_layout_record(&state, (CheckRecord *)structure)) != RESOLVED) {
        if (status < FIELD_DUPLICATE) {
            resolve_pending(program, &state, status);
            continue;
        }
        if (state.field_index == structure->fields.count) {
            compile_error(structure->line, structure->column, "struct '%s' is larger than 2 GiB", structure->name);
        }
        const Field *field = LIST_AT(structure->fields, Field, state.field_index);
        switch (status) {
            case FIELD_DUPLICATE:
                compile_error(field->line, field->column, "struct '%s' has two fields named '%s'", structure->name, field->name);
            case FIELD_VOID:
                compile_error(field->line, field->column, "a field cannot be void");
            case FIELD_UNSIZED:
                compile_error(field->line, field->column, "an array field needs a size, as in char name[32];");
            case RECORD_OVERFLOW:
                compile_error(field->line, field->column, "struct '%s' is larger than 2 GiB", structure->name);
            default:
                fatal_error("unknown record layout result %d", status);
        }
    }
    diagnostic_source_path = previous_path;
}
#endif
