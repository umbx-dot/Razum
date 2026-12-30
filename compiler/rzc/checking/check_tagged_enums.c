#include "checking/checking.h"
#include "checking/declaration_names.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"
#include "common/text_buffer.h"

EnumType *find_tagged_enum(const Program *program, const char *name) {
    for (int i = 0; i < program->tagged_enums.count; i++) {
        EnumType *en = LIST_AT(program->tagged_enums, EnumType, i);
        if (strcmp(en->name, name) == 0) {
            return en;
        }
    }
    return NULL;
}

static StructType *build_tagged_record(Program *program, EnumType *en) {
    StructType *rec = arena_alloc(sizeof *rec);
    rec->name = en->name;
    rec->line = en->line;
    rec->column = en->column;
    rec->source_path = en->source_path;
    rec->tagged_enum = en;
    rec->generic_base = en->generic_base;
    rec->generic_args = en->generic_args;

    Field *ftag = arena_alloc(sizeof *ftag);
    ftag->name = "@tag";
    ftag->shape = new_shape(TYPE_INT, en->line, en->column);
    ftag->line = en->line;
    ftag->column = en->column;
    arena_list_push(&rec->fields, ftag);

    for (int v = 0; v < en->members.count; v++) {
        const EnumMember *m = LIST_AT(en->members, EnumMember, v);
        for (int j = 0; j < m->payload_shapes.count; j++) {
            char buf[32];
            snprintf(buf, sizeof buf, "_v%d_%d", v, j);
            Field *pf = arena_alloc(sizeof *pf);
            pf->name = arena_copy_text(buf, strlen(buf));
            pf->shape = clone_shape(LIST_AT(m->payload_shapes, Shape, j));
            pf->line = m->line;
            pf->column = m->column;
            arena_list_push(&rec->fields, pf);
        }
    }
    en->record = rec;
    arena_list_push(&program->structs, rec);
#ifdef RAZUM_NATIVE_FRONTEND
    if (program->declaration_names != NULL) {
        DeclarationNames *names = (DeclarationNames *)program->declaration_names;
        index_appended_declaration(&names->structs, &program->structs, offsetof(StructType, name));
    }
#endif
    return rec;
}

void check_tagged_enums(Program *program) {
    for (int i = 0; i < program->tagged_enums.count; i++) {
        EnumType *en = LIST_AT(program->tagged_enums, EnumType, i);
        diagnostic_source_path = en->source_path;
        if (find_tagged_enum(program, en->name) != en) {
            compile_error(en->line, en->column, "enum '%s' is declared twice", en->name);
        }
        if (find_struct(program, en->name) != NULL || find_enum(program, en->name) != NULL) {
            compile_error(en->line, en->column, "'%s' is already declared as another type", en->name);
        }
        for (int a = 0; a < en->members.count; a++) {
            const EnumMember *ma = LIST_AT(en->members, EnumMember, a);
            for (int b = a + 1; b < en->members.count; b++) {
                const EnumMember *mb = LIST_AT(en->members, EnumMember, b);
                if (strcmp(ma->name, mb->name) == 0) {
                    compile_error(mb->line, mb->column, "enum '%s' has two variants named '%s'", en->name, mb->name);
                }
            }
        }
        if (!en->is_generic) {
            build_tagged_record(program, en);
        }
    }
}

bool instantiate_generic_enum(const Program *program, Shape *shape) {
    Program *mut = (Program *)program;
    EnumType *tmpl = find_tagged_enum(program, shape->struct_name);
    if (tmpl == NULL || !tmpl->is_generic) {
        return false;
    }
    if (shape->type_args.count != tmpl->type_params.count) {
        compile_error(shape->line, shape->column, "enum '%s' expects %d type argument(s), not %d",
                      tmpl->name, tmpl->type_params.count, shape->type_args.count);
    }
    int count = shape->type_args.count;
    const char **names = arena_alloc((size_t)count * sizeof *names);
    Shape **args = arena_alloc((size_t)count * sizeof *args);
    for (int i = 0; i < count; i++) {
        names[i] = LIST_AT(tmpl->type_params, const char, i);
        args[i] = LIST_AT(shape->type_args, Shape, i);
        resolve_shape(program, args[i]);
    }
    TypeSubst subst = {names, args, count};
    TextBuffer mbuf = {0};
    text_append(&mbuf, tmpl->name);
    text_append(&mbuf, "__G");
    for (int i = 0; i < count; i++) {
        text_append(&mbuf, "_");
        append_shape_tag(&mbuf, args[i]);
    }
    const char *mangled = arena_copy_text(mbuf.data, mbuf.length);
    free(mbuf.data);

    StructType *rec = find_struct(program, mangled);
    if (rec == NULL) {
        EnumType *inst = arena_alloc(sizeof *inst);
        inst->name = mangled;
        inst->line = tmpl->line;
        inst->column = tmpl->column;
        inst->source_path = tmpl->source_path;
        inst->is_tagged = true;
        inst->generic_base = tmpl->name;
        for (int i = 0; i < count; i++) {
            arena_list_push(&inst->generic_args, clone_shape(args[i]));
        }
        for (int v = 0; v < tmpl->members.count; v++) {
            const EnumMember *sm = LIST_AT(tmpl->members, EnumMember, v);
            EnumMember *dm = arena_alloc(sizeof *dm);
            dm->name = sm->name;
            dm->value = sm->value;
            dm->line = sm->line;
            dm->column = sm->column;
            for (int j = 0; j < sm->payload_shapes.count; j++) {
                arena_list_push(&dm->payload_shapes, substitute_shape(&subst, LIST_AT(sm->payload_shapes, Shape, j)));
            }
            arena_list_push(&inst->members, dm);
        }
        arena_list_push(&mut->tagged_enums, inst);
        rec = build_tagged_record(mut, inst);
        layout_struct(program, rec);
    }
    shape->struct_name = rec->name;
    shape->structure = rec;
    shape->type_args = (PointerList){0};
    return true;
}
