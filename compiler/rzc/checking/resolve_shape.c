#include "checking/checking.h"

#include "common/diagnostics.h"
#include "common/suggest.h"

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
        case UNKNOWN_NAME: {
            const char *hint = v3_syntax_hint(shape->struct_name);
            if (hint != NULL) {
                compile_error(shape->line, shape->column, "unknown type '%s'; %s", shape->struct_name, hint);
            }
            Suggestion suggest;
            suggest_init(&suggest, shape->struct_name);
            static const char *const SCALARS[] = {
                "int", "float", "string", "bool", "byte", "char", "error",
                "i8", "i16", "i32", "i64", "u8", "u16", "u32", "u64", "f32", "f64", "void",
            };
            for (size_t i = 0; i < sizeof SCALARS / sizeof SCALARS[0]; i++) {
                suggest_consider(&suggest, shape->struct_name, SCALARS[i]);
            }
            for (int i = 0; i < program->structs.count; i++) {
                suggest_consider(&suggest, shape->struct_name, LIST_AT(program->structs, StructType, i)->name);
            }
            for (int i = 0; i < program->enums.count; i++) {
                suggest_consider(&suggest, shape->struct_name, LIST_AT(program->enums, EnumType, i)->name);
            }
            if (suggest.best != NULL) {
                compile_error(shape->line, shape->column, "unknown type '%s'; did you mean '%s'?",
                              shape->struct_name, suggest.best);
            }
            compile_error(shape->line, shape->column, "unknown type '%s'; declare it with type %s struct { ... } or enum %s { ... }",
                          shape->struct_name, shape->struct_name, shape->struct_name);
        }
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

static void instantiate_type_args_in(const Program *program, Shape *shape) {
    if (shape == NULL) {
        return;
    }
    if (shape->element != NULL) {
        instantiate_type_args_in(program, (Shape *)shape->element);
    }
    for (int i = 0; i < shape->parameters.count; i++) {
        instantiate_type_args_in(program, LIST_AT(shape->parameters, Shape, i));
    }
    if (shape->result != NULL) {
        instantiate_type_args_in(program, (Shape *)shape->result);
    }
    if (shape->kind == TYPE_STRUCT && shape->type_args.count > 0) {
        instantiate_generic_struct(program, shape);
    }
}

void resolve_shape(const Program *program, Shape *shape) {
    if (shape->kind < TYPE_POINTER) {
        return;
    }
    instantiate_type_args_in(program, shape);
    CheckResolution state = resolution(program);
    int status;
    while ((status = rzc_resolve_shape(&state, (CheckTypeShape *)shape, false)) != RESOLVED) {
        resolve_pending(program, &state, status);
    }
}

void layout_struct(const Program *program, StructType *structure) {
    if (structure->layout == LAYOUT_DONE || structure->is_generic) {
        return;
    }
    const char *previous_path = diagnostic_source_path;
    diagnostic_source_path = structure->source_path;
    if (structure->layout == LAYOUT_RUNNING) {
        compile_error(structure->line, structure->column, "struct '%s' contains itself, so it would never end", structure->name);
    }
    structure->layout = LAYOUT_RUNNING;
    for (int i = 0; i < structure->fields.count; i++) {
        instantiate_type_args_in(program, LIST_AT(structure->fields, Field, i)->shape);
    }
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
