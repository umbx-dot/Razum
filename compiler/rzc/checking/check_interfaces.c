#include "checking/checking.h"
#include "checking/declaration_names.h"

#include <stdio.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"

InterfaceType *find_interface(const Program *program, const char *name) {
    for (int i = 0; i < program->interfaces.count; i++) {
        InterfaceType *iface = LIST_AT(program->interfaces, InterfaceType, i);
        if (strcmp(iface->name, name) == 0) {
            return iface;
        }
    }
    return NULL;
}

static bool has_interface_method(const InterfaceType *iface, const char *name) {
    for (int i = 0; i < iface->methods.count; i++) {
        if (strcmp(LIST_AT(iface->methods, InterfaceMethod, i)->name, name) == 0) {
            return true;
        }
    }
    return false;
}

static void expand_interface_embeds(const Program *program, InterfaceType *iface, int depth) {
    if (iface->checked) {
        return;
    }
    if (depth > 32) {
        compile_error(iface->line, iface->column, "interface '%s' has a cyclic embedding", iface->name);
    }
    iface->checked = true;
    for (int i = 0; i < iface->embeds.count; i++) {
        const char *ename = LIST_AT(iface->embeds, const char, i);
        InterfaceType *emb = find_interface(program, ename);
        if (emb == NULL) {
            compile_error(iface->line, iface->column, "interface '%s' embeds unknown interface '%s'", iface->name, ename);
        }
        expand_interface_embeds(program, emb, depth + 1);
        for (int j = 0; j < emb->methods.count; j++) {
            InterfaceMethod *m = LIST_AT(emb->methods, InterfaceMethod, j);
            if (!has_interface_method(iface, m->name)) {
                arena_list_push(&iface->methods, m);
            }
        }
    }
}

static Function *make_dispatch_stub(const InterfaceType *iface, const InterfaceMethod *m) {
    Function *fn = arena_alloc(sizeof *fn);
    size_t mlen = strlen(iface->name) + strlen(m->name) + 3;
    char *mangled = arena_alloc(mlen);
    snprintf(mangled, mlen, "%s__%s", iface->name, m->name);
    fn->name = mangled;
    fn->line = m->line;
    fn->column = m->column;
    fn->source_path = iface->source_path;
    fn->is_library = iface->is_library;
    fn->result = RESULT_EXPLICIT;
    fn->return_shape = clone_shape(m->return_shape);
    fn->return_type = fn->return_shape->kind;

    Parameter *self = arena_alloc(sizeof *self);
    self->name = "self";
    self->shape = new_shape(TYPE_STRUCT, m->line, m->column);
    self->shape->struct_name = iface->name;
    self->type = TYPE_STRUCT;
    self->line = m->line;
    self->column = m->column;
    arena_list_push(&fn->parameters, self);

    for (int i = 0; i < m->parameters.count; i++) {
        const Parameter *src = LIST_AT(m->parameters, Parameter, i);
        Parameter *p = arena_alloc(sizeof *p);
        p->name = src->name;
        p->shape = clone_shape(src->shape);
        p->type = p->shape->kind;
        p->line = src->line;
        p->column = src->column;
        arena_list_push(&fn->parameters, p);
    }
    for (int i = 0; i < m->extra_return_shapes.count; i++) {
        const Shape *extra = LIST_AT(m->extra_return_shapes, Shape, i);
        Shape *ptr = new_shape(TYPE_POINTER, extra->line, extra->column);
        ptr->element = clone_shape(extra);
        char buf[32];
        snprintf(buf, sizeof buf, "@ret_%d", i + 1);
        Parameter *outp = arena_alloc(sizeof *outp);
        outp->name = arena_copy_text(buf, strlen(buf));
        outp->shape = ptr;
        outp->type = TYPE_POINTER;
        outp->line = extra->line;
        outp->column = extra->column;
        arena_list_push(&fn->parameters, outp);
        fn->extra_returns++;
    }
    fn->body = NULL;
    fn->body_checked = true;
    return fn;
}

void check_interfaces(Program *program) {
    for (int i = 0; i < program->interfaces.count; i++) {
        InterfaceType *iface = LIST_AT(program->interfaces, InterfaceType, i);
        diagnostic_source_path = iface->source_path;
        if (find_interface(program, iface->name) != iface) {
            compile_error(iface->line, iface->column, "interface '%s' is declared twice", iface->name);
        }
        if (find_struct(program, iface->name) != NULL || find_enum(program, iface->name) != NULL) {
            compile_error(iface->line, iface->column, "'%s' is already declared as another type", iface->name);
        }
        expand_interface_embeds(program, iface, 0);
        for (int a = 0; a < iface->methods.count; a++) {
            const InterfaceMethod *ma = LIST_AT(iface->methods, InterfaceMethod, a);
            for (int b = a + 1; b < iface->methods.count; b++) {
                const InterfaceMethod *mb = LIST_AT(iface->methods, InterfaceMethod, b);
                if (strcmp(ma->name, mb->name) == 0) {
                    compile_error(mb->line, mb->column, "interface '%s' declares method '%s' twice", iface->name, mb->name);
                }
            }
        }
        StructType *rec = arena_alloc(sizeof *rec);
        rec->name = iface->name;
        rec->line = iface->line;
        rec->column = iface->column;
        rec->source_path = iface->source_path;
        rec->is_library = iface->is_library;
        rec->interface_type = iface;

        Field *fdata = arena_alloc(sizeof *fdata);
        fdata->name = "data";
        fdata->shape = new_shape(TYPE_POINTER, iface->line, iface->column);
        fdata->shape->element = new_shape(TYPE_BYTE, iface->line, iface->column);
        fdata->line = iface->line;
        fdata->column = iface->column;
        arena_list_push(&rec->fields, fdata);

        Field *ftid = arena_alloc(sizeof *ftid);
        ftid->name = "type_id";
        ftid->shape = new_shape(TYPE_LONG, iface->line, iface->column);
        ftid->line = iface->line;
        ftid->column = iface->column;
        arena_list_push(&rec->fields, ftid);

        iface->record = rec;
        arena_list_push(&program->structs, rec);
#ifdef RAZUM_NATIVE_FRONTEND
        if (program->declaration_names != NULL) {
            DeclarationNames *names = (DeclarationNames *)program->declaration_names;
            index_appended_declaration(&names->structs, &program->structs, offsetof(StructType, name));
        }
#endif
        for (int m = 0; m < iface->methods.count; m++) {
            Function *stub = make_dispatch_stub(iface, LIST_AT(iface->methods, InterfaceMethod, m));
            arena_list_push(&program->functions, stub);
#ifdef RAZUM_NATIVE_FRONTEND
            if (program->declaration_names != NULL) {
                DeclarationNames *names = (DeclarationNames *)program->declaration_names;
                index_appended_declaration(&names->functions, &program->functions, offsetof(Function, name));
            }
#endif
        }
    }
}
