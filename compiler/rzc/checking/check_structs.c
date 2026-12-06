#include "checking/ownership.h"

#include <string.h>

#include "common/diagnostics.h"

typedef struct {
    const Program *program;
    int index;
} StructWork;

static void check_struct(void *data) {
    StructWork *work = data;
    const Program *program = work->program;
    int index = work->index;
    {
        StructType *structure = LIST_AT(program->structs, StructType, index);
        diagnostic_source_path = structure->source_path;
        for (int earlier = 0; earlier < index; earlier++) {
            StructType *other = LIST_AT(program->structs, StructType, earlier);
            if (strcmp(other->name, structure->name) == 0) {
                compile_error(structure->line, structure->column, "struct '%s' is already declared at %s:%d",
                              structure->name, other->source_path, other->line);
            }
        }
        layout_struct(program, structure);
    }
}

static void check_owned_fields(void *data) {
    const StructType *structure = data;
    diagnostic_source_path = structure->source_path;
    for (int index = 0; index < structure->fields.count; index++) {
        const Field *field = LIST_AT(structure->fields, Field, index);
        const Shape *shape = field->shape;
        if (!owned_record(shape) && !owner_plain_shape(owns_storage(shape) ? shape->element : shape)) {
            compile_error(field->line, field->column, "structs with owned fields need plain values or checked owned storage in every field");
        }
    }
}

void check_structs(const Program *program) {
    for (int index = 0; index < program->structs.count; index++) {
        StructWork work = {program, index};
        diagnostic_try(check_struct, &work);
    }
    if (diagnostic_count == 0) {
        for (int index = 0; index < program->structs.count; index++) {
            StructType *structure = LIST_AT(program->structs, StructType, index);
            if (structure->has_owned_fields) {
                diagnostic_try(check_owned_fields, structure);
            }
        }
    }
}
