#include "checking/checking.h"
#include "checking/declaration_names.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"
#include "common/text_buffer.h"

void append_shape_tag(void *buf, const Shape *shape) {
    TextBuffer *out = buf;
    if (shape == NULL) {
        text_append(out, "unk");
        return;
    }
    if (shape->nullable) {
        text_append(out, "opt_");
    }
    if (shape->enumeration != NULL) {
        text_append(out, "enum_");
        text_append(out, shape->enumeration->name);
        return;
    }
    switch (shape->kind) {
        case TYPE_POINTER:
            text_append(out, "ptr_");
            append_shape_tag(out, shape->element);
            break;
        case TYPE_ARRAY:
            text_append(out, "slice_");
            append_shape_tag(out, shape->element);
            break;
        case TYPE_STRUCT:
            text_append(out, "st_");
            text_append(out, shape->structure != NULL ? shape->structure->name : shape->struct_name);
            break;
        case TYPE_FUNCTION:
            text_append(out, "fn");
            break;
        default:
            text_append(out, type_name(shape->kind));
            break;
    }
}

Shape *inferred_parameter_shape(const Expression *arg) {
    if (arg->type == TYPE_VOID) {
        compile_error(arg->line, arg->column, "cannot pass void as an argument");
    }
    if (arg->type == TYPE_CHAR || arg->type == TYPE_BOOL || arg->type == TYPE_FLOAT ||
        arg->type == TYPE_DOUBLE || arg->type == TYPE_ULONG) {
        return new_shape(arg->type, arg->line, arg->column);
    }
    if (arg->type == TYPE_STRING || owned_string(arg->shape)) {
        return new_shape(TYPE_STRING, arg->line, arg->column);
    }
    if (is_integer(arg->type)) {
        if (arg->shape != NULL && arg->shape->enumeration != NULL) {
            return clone_shape(arg->shape);
        }
        if (arg->kind != EXPRESSION_INT) {
            return new_shape(arg->type, arg->line, arg->column);
        }
        return new_shape(TYPE_LONG, arg->line, arg->column);
    }
    if (arg->type == TYPE_ARRAY && arg->shape != NULL && arg->shape->element != NULL) {
        if (managed_array(arg->shape) && arg->shape->element->kind == TYPE_CHAR) {
            return new_shape(TYPE_STRING, arg->line, arg->column);
        }
        Shape *slice = new_shape(TYPE_ARRAY, arg->line, arg->column);
        slice->count = -1;
        slice->element = clone_shape(arg->shape->element);
        slice->pointer_mode = POINTER_RAW;
        return slice;
    }
    if (arg->type == TYPE_POINTER && arg->shape != NULL) {
        Shape *pointer = clone_shape(arg->shape);
        pointer->pointer_mode = POINTER_RAW;
        return pointer;
    }
    if (arg->shape != NULL) {
        return clone_shape(arg->shape);
    }
    return new_shape(arg->type, arg->line, arg->column);
}

static void check_specialized_body(void *data) {
    Checker *checker = data;
    check_function(checker, checker->function);
}

static Function *specialize_typed_generic(Checker *checker, Function *tmpl, Expression *call) {
    int visible_params = tmpl->parameters.count - tmpl->extra_returns;
    if (call->call.arguments.count != visible_params) {
        compile_error(call->line, call->column, "'%s' takes %d argument(s), not %d",
                      tmpl->name, visible_params, call->call.arguments.count);
    }
    int tp_count = tmpl->type_params.count;
    const char **tp_names = arena_alloc((size_t)tp_count * sizeof *tp_names);
    Shape **tp_shapes = arena_alloc((size_t)tp_count * sizeof *tp_shapes);
    for (int i = 0; i < tp_count; i++) {
        tp_names[i] = LIST_AT(tmpl->type_params, const char, i);
        tp_shapes[i] = NULL;
    }
    TypeSubst subst = {tp_names, tp_shapes, tp_count};
    if (call->call.type_args.count > 0) {
        if (call->call.type_args.count != tp_count) {
            compile_error(call->line, call->column, "'%s' expects %d type argument(s), not %d",
                          tmpl->name, tp_count, call->call.type_args.count);
        }
        for (int i = 0; i < tp_count; i++) {
            Shape *arg = LIST_AT(call->call.type_args, Shape, i);
            resolve_shape(checker->program, arg);
            tp_shapes[i] = clone_shape(arg);
        }
    } else {
        for (int i = 0; i < visible_params; i++) {
            Parameter *param = LIST_AT(tmpl->parameters, Parameter, i);
            Expression *arg = LIST_AT(call->call.arguments, Expression, i);
            check_expression(checker, arg);
            unify_type_params(&subst, param->shape, arg->shape, arg);
        }
        for (int i = 0; i < tp_count; i++) {
            if (tp_shapes[i] == NULL) {
                compile_error(call->line, call->column,
                              "cannot infer type parameter '%s' for '%s'; specify it as %s[...]",
                              tp_names[i], tmpl->name, tmpl->name);
            }
        }
    }
    call->call.type_args = (PointerList){0};
    TextBuffer mangled_buf = {0};
    text_append(&mangled_buf, tmpl->name);
    text_append(&mangled_buf, "__G");
    for (int i = 0; i < tp_count; i++) {
        text_append(&mangled_buf, "_");
        append_shape_tag(&mangled_buf, tp_shapes[i]);
    }
    const char *mangled = arena_copy_text(mangled_buf.data, mangled_buf.length);
    free(mangled_buf.data);

    Function *existing = find_function(checker->program, mangled);
    if (existing != NULL) {
        return existing;
    }
    Function *specialized = clone_function_subst(tmpl, mangled, &subst, NULL);
    specialized->is_referenced = true;
    const char *previous_path = diagnostic_source_path;
    diagnostic_source_path = specialized->source_path;
    resolve_shape(checker->program, specialized->return_shape);
    specialized->return_type = specialized->return_shape->kind;
    specialized->has_managed_values = pointer_mode(specialized->return_shape) != POINTER_RAW || owned_record(specialized->return_shape);
    prepare_struct_return(specialized);
    for (int i = 0; i < specialized->parameters.count; i++) {
        Parameter *param = LIST_AT(specialized->parameters, Parameter, i);
        resolve_shape(checker->program, param->shape);
        param->type = param->shape->kind;
        specialized->has_managed_values |= pointer_mode(param->shape) != POINTER_RAW;
    }
    specialized->managed_signature = specialized->has_managed_values;
    arena_list_push(&checker->program->functions, specialized);
#ifdef RAZUM_NATIVE_FRONTEND
    if (checker->program->declaration_names != NULL) {
        DeclarationNames *names = (DeclarationNames *)checker->program->declaration_names;
        index_appended_declaration(&names->functions, &checker->program->functions, offsetof(Function, name));
    }
#endif
    if (specialized->result == RESULT_PENDING) {
        infer_function_result(checker->program, specialized, call->line, call->column);
    } else if (specialized->result != RESULT_RESOLVED) {
        Checker sub = {.program = checker->program, .function = specialized};
        diagnostic_try(check_specialized_body, &sub);
        specialized->result = RESULT_RESOLVED;
    }
    diagnostic_source_path = previous_path;
    return specialized;
}

Function *specialize_generic_function(Checker *checker, Function *tmpl, Expression *call) {
    if (tmpl->type_params.count > 0) {
        return specialize_typed_generic(checker, tmpl, call);
    }
    int visible_params = tmpl->parameters.count - tmpl->extra_returns;
    if (call->call.arguments.count != visible_params) {
        compile_error(call->line, call->column, "'%s' takes %d argument(s), not %d",
                      tmpl->name, visible_params, call->call.arguments.count);
    }
    Shape **param_shapes = arena_alloc((size_t)(tmpl->parameters.count > 0 ? tmpl->parameters.count : 1) * sizeof *param_shapes);
    for (int i = 0; i < visible_params; i++) {
        Parameter *param = LIST_AT(tmpl->parameters, Parameter, i);
        Expression *arg = LIST_AT(call->call.arguments, Expression, i);
        check_expression(checker, arg);
        if (param->shape->kind == TYPE_UNKNOWN) {
            param_shapes[i] = inferred_parameter_shape(arg);
        } else {
            param_shapes[i] = clone_shape(param->shape);
        }
    }
    for (int i = visible_params; i < tmpl->parameters.count; i++) {
        param_shapes[i] = clone_shape(LIST_AT(tmpl->parameters, Parameter, i)->shape);
    }

    TextBuffer mangled_buf = {0};
    text_append(&mangled_buf, tmpl->name);
    text_append(&mangled_buf, "__S");
    for (int i = 0; i < visible_params; i++) {
        text_append(&mangled_buf, "_");
        append_shape_tag(&mangled_buf, param_shapes[i]);
    }
    const char *mangled = arena_copy_text(mangled_buf.data, mangled_buf.length);
    free(mangled_buf.data);

    Function *existing = find_function(checker->program, mangled);
    if (existing != NULL) {
        return existing;
    }

    Function *specialized = clone_function_ast(tmpl, mangled, param_shapes);
    specialized->is_referenced = true;
    const char *previous_path = diagnostic_source_path;
    diagnostic_source_path = specialized->source_path;
    resolve_shape(checker->program, specialized->return_shape);
    specialized->return_type = specialized->return_shape->kind;
    specialized->has_managed_values = pointer_mode(specialized->return_shape) != POINTER_RAW || owned_record(specialized->return_shape);
    prepare_struct_return(specialized);
    for (int i = 0; i < specialized->parameters.count; i++) {
        Parameter *param = LIST_AT(specialized->parameters, Parameter, i);
        resolve_shape(checker->program, param->shape);
        param->type = param->shape->kind;
        specialized->has_managed_values |= pointer_mode(param->shape) != POINTER_RAW;
    }
    specialized->managed_signature = specialized->has_managed_values;

    arena_list_push(&checker->program->functions, specialized);
#ifdef RAZUM_NATIVE_FRONTEND
    if (checker->program->declaration_names != NULL) {
        DeclarationNames *names = (DeclarationNames *)checker->program->declaration_names;
        index_appended_declaration(&names->functions, &checker->program->functions, offsetof(Function, name));
    }
#endif

    if (specialized->result == RESULT_PENDING) {
        infer_function_result(checker->program, specialized, call->line, call->column);
    } else if (specialized->result != RESULT_RESOLVED) {
        Checker sub = {.program = checker->program, .function = specialized};
        diagnostic_try(check_specialized_body, &sub);
        specialized->result = RESULT_RESOLVED;
    }
    diagnostic_source_path = previous_path;
    return specialized;
}
