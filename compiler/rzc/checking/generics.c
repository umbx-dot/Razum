#include "checking/checking.h"
#include "checking/declaration_names.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"
#include "common/text_buffer.h"

static void check_method_body(void *data) {
    Checker *checker = data;
    check_function(checker, checker->function);
}

static bool has_type_param(const StructType *tmpl, const char *name) {
    for (int i = 0; i < tmpl->type_params.count; i++) {
        if (strcmp(LIST_AT(tmpl->type_params, const char, i), name) == 0) {
            return true;
        }
    }
    return false;
}

static void instantiate_struct_methods(Program *program, const StructType *tmpl, const StructType *inst,
                                       const TypeSubst *subst) {
    size_t prefix_len = strlen(tmpl->name) + 2;
    char *prefix = arena_alloc(prefix_len + 1);
    snprintf(prefix, prefix_len + 1, "%s__", tmpl->name);
    int initial_count = program->functions.count;
    for (int i = 0; i < initial_count; i++) {
        Function *method = LIST_AT(program->functions, Function, i);
        if (!method->is_generic || method->parameters.count == 0 ||
            strncmp(method->name, prefix, prefix_len) != 0 ||
            method->type_params.count != tmpl->type_params.count) {
            continue;
        }
        const Parameter *recv = LIST_AT(method->parameters, Parameter, 0);
        const Shape *base = recv->shape->kind == TYPE_POINTER ? recv->shape->element : recv->shape;
        if (base == NULL || base->kind != TYPE_STRUCT || base->struct_name == NULL ||
            strcmp(base->struct_name, tmpl->name) != 0) {
            continue;
        }
        bool all_match = true;
        for (int tp = 0; tp < method->type_params.count; tp++) {
            if (!has_type_param(tmpl, LIST_AT(method->type_params, const char, tp))) {
                all_match = false;
                break;
            }
        }
        if (!all_match) {
            continue;
        }
        const char *suffix = method->name + prefix_len;
        size_t mlen = strlen(inst->name) + strlen(suffix) + 3;
        char *mangled = arena_alloc(mlen);
        snprintf(mangled, mlen, "%s__%s", inst->name, suffix);
        if (find_function(program, mangled) != NULL) {
            continue;
        }
        Function *copy = clone_function_subst(method, mangled, subst, NULL);
        const char *prev_path = diagnostic_source_path;
        diagnostic_source_path = copy->source_path;
        resolve_shape(program, copy->return_shape);
        copy->return_type = copy->return_shape->kind;
        copy->has_managed_values = pointer_mode(copy->return_shape) != POINTER_RAW || owned_record(copy->return_shape);
        prepare_struct_return(copy);
        for (int p = 0; p < copy->parameters.count; p++) {
            Parameter *param = LIST_AT(copy->parameters, Parameter, p);
            resolve_shape(program, param->shape);
            param->type = param->shape->kind;
            copy->has_managed_values |= pointer_mode(param->shape) != POINTER_RAW;
        }
        copy->managed_signature = copy->has_managed_values;
        arena_list_push(&program->functions, copy);
#ifdef RAZUM_NATIVE_FRONTEND
        if (program->declaration_names != NULL) {
            DeclarationNames *names = (DeclarationNames *)program->declaration_names;
            index_appended_declaration(&names->functions, &program->functions, offsetof(Function, name));
        }
#endif
        if (program->signatures_ready) {
            Checker sub = {.program = program, .function = copy};
            diagnostic_try(check_method_body, &sub);
            copy->result = RESULT_RESOLVED;
        }
        diagnostic_source_path = prev_path;
    }
}

void instantiate_generic_struct(const Program *program, Shape *shape) {
    Program *mut = (Program *)program;
    StructType *tmpl = find_struct(program, shape->struct_name);
    if (tmpl == NULL) {
        if (instantiate_generic_enum(program, shape)) {
            return;
        }
    }
    if (tmpl == NULL || !tmpl->is_generic) {
        compile_error(shape->line, shape->column, "'%s' is not a generic struct", shape->struct_name);
    }
    if (shape->type_args.count != tmpl->type_params.count) {
        compile_error(shape->line, shape->column, "struct '%s' expects %d type argument(s), not %d",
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
    TextBuffer mangled_buf = {0};
    text_append(&mangled_buf, tmpl->name);
    text_append(&mangled_buf, "__G");
    for (int i = 0; i < count; i++) {
        text_append(&mangled_buf, "_");
        append_shape_tag(&mangled_buf, args[i]);
    }
    const char *mangled = arena_copy_text(mangled_buf.data, mangled_buf.length);
    free(mangled_buf.data);

    StructType *inst = find_struct(program, mangled);
    if (inst == NULL) {
        inst = arena_alloc(sizeof *inst);
        inst->name = mangled;
        inst->line = tmpl->line;
        inst->column = tmpl->column;
        inst->source_path = tmpl->source_path;
        inst->is_library = tmpl->is_library;
        inst->generic_base = tmpl->name;
        for (int i = 0; i < count; i++) {
            arena_list_push(&inst->generic_args, clone_shape(args[i]));
        }
        for (int i = 0; i < tmpl->fields.count; i++) {
            const Field *src = LIST_AT(tmpl->fields, Field, i);
            Field *field = arena_alloc(sizeof *field);
            field->name = src->name;
            field->line = src->line;
            field->column = src->column;
            field->shape = substitute_shape(&subst, src->shape);
            arena_list_push(&inst->fields, field);
        }
        arena_list_push(&mut->structs, inst);
#ifdef RAZUM_NATIVE_FRONTEND
        if (program->declaration_names != NULL) {
            DeclarationNames *dnames = (DeclarationNames *)program->declaration_names;
            index_appended_declaration(&dnames->structs, &mut->structs, offsetof(StructType, name));
        }
#endif
        layout_struct(program, inst);
        instantiate_struct_methods(mut, tmpl, inst, &subst);
    }
    shape->struct_name = inst->name;
    shape->structure = inst;
    shape->type_args = (PointerList){0};
}

void unify_type_params(const TypeSubst *subst, const Shape *pattern, const Shape *actual, const Expression *arg) {
    if (pattern == NULL) {
        return;
    }
    if (pattern->kind == TYPE_STRUCT && pattern->type_args.count == 0 && pattern->struct_name != NULL) {
        for (int i = 0; i < subst->count; i++) {
            if (strcmp(subst->names[i], pattern->struct_name) == 0) {
                if (subst->shapes[i] == NULL && arg != NULL) {
                    subst->shapes[i] = inferred_parameter_shape(arg);
                } else if (subst->shapes[i] == NULL && actual != NULL) {
                    subst->shapes[i] = clone_shape(actual);
                }
                return;
            }
        }
    }
    if (actual == NULL) {
        return;
    }
    if ((pattern->kind == TYPE_POINTER && actual->kind == TYPE_POINTER) ||
        (pattern->kind == TYPE_ARRAY && actual->kind == TYPE_ARRAY)) {
        unify_type_params(subst, pattern->element, actual->element, NULL);
    } else if (pattern->kind == TYPE_STRUCT && pattern->type_args.count > 0 &&
               actual->kind == TYPE_STRUCT && actual->structure != NULL &&
               actual->structure->generic_base != NULL &&
               strcmp(pattern->struct_name, actual->structure->generic_base) == 0 &&
               pattern->type_args.count == actual->structure->generic_args.count) {
        for (int i = 0; i < pattern->type_args.count; i++) {
            unify_type_params(subst, LIST_AT(pattern->type_args, Shape, i),
                              LIST_AT(actual->structure->generic_args, Shape, i), NULL);
        }
    } else if (pattern->kind == TYPE_FUNCTION && actual->kind == TYPE_FUNCTION &&
               pattern->parameters.count == actual->parameters.count) {
        for (int i = 0; i < pattern->parameters.count; i++) {
            unify_type_params(subst, LIST_AT(pattern->parameters, Shape, i),
                              LIST_AT(actual->parameters, Shape, i), NULL);
        }
        unify_type_params(subst, pattern->result, actual->result, NULL);
    }
}
