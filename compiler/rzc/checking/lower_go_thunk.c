#include "checking/lower_go_internal.h"

#include <stdio.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"

static Shape *make_wg_ptr_shape(Program *program, int line, int col) {
    Shape *wg_shape = new_shape(TYPE_STRUCT, line, col);
    wg_shape->struct_name = "WaitGroup";
    wg_shape->structure = find_struct(program, "WaitGroup");
    Shape *ptr = new_shape(TYPE_POINTER, line, col);
    ptr->element = wg_shape;
    return ptr;
}

Function *lower_go_create_thunk(Checker *checker, int id, int line, int col) {
    Program *program = checker->program;
    char thunk_name_buf[48];
    snprintf(thunk_name_buf, sizeof thunk_name_buf, "__rz_go_thunk_%d", id);
    Function *thunk = arena_alloc(sizeof *thunk);
    thunk->name = arena_copy_text(thunk_name_buf, strlen(thunk_name_buf));
    thunk->return_shape = new_shape(TYPE_VOID, line, col);
    thunk->return_type = TYPE_VOID;
    thunk->result = RESULT_EXPLICIT;
    thunk->address_taken = true;
    thunk->line = line;
    thunk->column = col;
    thunk->source_path = checker->function != NULL ? checker->function->source_path : program->main_path;
    thunk->source_text = checker->function != NULL ? checker->function->source_text : NULL;

    Parameter *raw_param = arena_alloc(sizeof *raw_param);
    raw_param->name = "@raw";
    raw_param->shape = new_shape(TYPE_LONG, line, col);
    raw_param->type = TYPE_LONG;
    raw_param->line = line;
    raw_param->column = col;
    arena_list_push(&thunk->parameters, raw_param);
    return thunk;
}

StructType *lower_go_build_args_struct(Program *program, Function *thunk, Expression *call,
                                       Function *target, Expression *callee, int arg_count,
                                       int id, int line, int col, const char *scope_wg,
                                       bool *is_nil_slice, const char **field_names) {
    char struct_name_buf[48];
    snprintf(struct_name_buf, sizeof struct_name_buf, "__rz_go_args_%d", id);
    StructType *args_struct = arena_alloc(sizeof *args_struct);
    args_struct->name = arena_copy_text(struct_name_buf, strlen(struct_name_buf));
    args_struct->line = line;
    args_struct->column = col;
    args_struct->source_path = thunk->source_path;

    if (scope_wg != NULL) {
        Field *wg_field = arena_alloc(sizeof *wg_field);
        wg_field->name = "@scope_wg";
        wg_field->shape = make_wg_ptr_shape(program, line, col);
        wg_field->line = line;
        wg_field->column = col;
        arena_list_push(&args_struct->fields, wg_field);
    }

    if (callee != NULL) {
        Field *fn_field = arena_alloc(sizeof *fn_field);
        fn_field->name = "fn";
        fn_field->shape = clone_shape(callee->shape);
        fn_field->line = line;
        fn_field->column = col;
        arena_list_push(&args_struct->fields, fn_field);
    }

    for (int i = 0; i < arg_count; i++) {
        const Shape *param_shape = target != NULL ? LIST_AT(target->parameters, Parameter, i)->shape
                                                  : LIST_AT(callee->shape->parameters, Shape, i);
        Expression *arg = LIST_AT(call->call.arguments, Expression, i);
        Shape *fshape = lower_go_packed_field_shape(param_shape, arg, line, col);
        if (fshape == NULL) {
            is_nil_slice[i] = true;
            field_names[i] = NULL;
            continue;
        }
        is_nil_slice[i] = false;
        char fname[24];
        snprintf(fname, sizeof fname, "a%d", i);
        field_names[i] = arena_copy_text(fname, strlen(fname));
        Field *field = arena_alloc(sizeof *field);
        field->name = field_names[i];
        field->shape = fshape;
        field->line = line;
        field->column = col;
        arena_list_push(&args_struct->fields, field);
    }
    lower_go_register_struct(program, args_struct);
    layout_struct(program, args_struct);
    return args_struct;
}

void lower_go_populate_thunk(Program *program, Function *thunk, StructType *args_struct,
                             Expression *call, Function *target, Expression *callee,
                             int arg_count, int line, int col, const char *scope_wg,
                             const bool *is_nil_slice, const char **field_names) {
    Shape *struct_shape = new_shape(TYPE_STRUCT, line, col);
    struct_shape->struct_name = args_struct->name;
    struct_shape->structure = args_struct;
    Shape *ptr_shape = new_shape(TYPE_POINTER, line, col);
    ptr_shape->element = struct_shape;

    Statement *thunk_body = new_statement(STATEMENT_BLOCK, line, col);
    Expression *cast_args = new_expression(EXPRESSION_CAST, line, col);
    cast_args->cast.shape = clone_shape(ptr_shape);
    cast_args->cast.target = TYPE_POINTER;
    cast_args->cast.operand = lower_go_make_name_expr("@raw", line, col);
    Statement *decl_args = new_statement(STATEMENT_DECLARATION, line, col);
    decl_args->declaration.name = "@args";
    decl_args->declaration.shape = clone_shape(ptr_shape);
    decl_args->declaration.type = TYPE_POINTER;
    decl_args->declaration.initial = cast_args;
    arena_list_push(&thunk_body->block, decl_args);

    if (scope_wg != NULL) {
        Statement *decl_wg = new_statement(STATEMENT_DECLARATION, line, col);
        decl_wg->declaration.name = "@wg";
        decl_wg->declaration.shape = make_wg_ptr_shape(program, line, col);
        decl_wg->declaration.type = TYPE_POINTER;
        decl_wg->declaration.initial = lower_go_make_field_expr(lower_go_make_name_expr("@args", line, col), "@scope_wg", line, col);
        arena_list_push(&thunk_body->block, decl_wg);
    }

    if (callee != NULL) {
        Statement *decl_fn = new_statement(STATEMENT_DECLARATION, line, col);
        decl_fn->declaration.name = "@fn";
        decl_fn->declaration.shape = clone_shape(callee->shape);
        decl_fn->declaration.type = TYPE_FUNCTION;
        decl_fn->declaration.initial = lower_go_make_field_expr(lower_go_make_name_expr("@args", line, col), "fn", line, col);
        arena_list_push(&thunk_body->block, decl_fn);
    }

    const char **local_names = arena_alloc((size_t)(arg_count > 0 ? arg_count : 1) * sizeof *local_names);
    for (int i = 0; i < arg_count; i++) {
        if (is_nil_slice[i]) {
            local_names[i] = NULL;
            continue;
        }
        char lname[24];
        snprintf(lname, sizeof lname, "@v%d", i);
        local_names[i] = arena_copy_text(lname, strlen(lname));
        const Shape *param_shape = target != NULL ? LIST_AT(target->parameters, Parameter, i)->shape
                                                  : LIST_AT(callee->shape->parameters, Shape, i);
        Shape *fshape = lower_go_packed_field_shape(param_shape, LIST_AT(call->call.arguments, Expression, i), line, col);
        Statement *decl_v = new_statement(STATEMENT_DECLARATION, line, col);
        decl_v->declaration.name = local_names[i];
        decl_v->declaration.shape = clone_shape(fshape);
        decl_v->declaration.type = fshape->kind;
        decl_v->declaration.initial = lower_go_make_field_expr(lower_go_make_name_expr("@args", line, col), field_names[i], line, col);
        arena_list_push(&thunk_body->block, decl_v);
    }

    Expression *free_call = new_expression(EXPRESSION_CALL, line, col);
    free_call->call.name = "free";
    arena_list_push(&free_call->call.arguments, lower_go_make_name_expr("@args", line, col));
    Statement *free_stmt = new_statement(STATEMENT_CALL, line, col);
    free_stmt->call = free_call;
    arena_list_push(&thunk_body->block, free_stmt);

    Expression *invoke = new_expression(EXPRESSION_CALL, line, col);
    if (callee != NULL) {
        invoke->call.callee = lower_go_make_name_expr("@fn", line, col);
    } else {
        invoke->call.name = target->name;
    }
    for (int i = 0; i < arg_count; i++) {
        if (is_nil_slice[i]) {
            Expression *nil_expr = new_expression(EXPRESSION_INT, line, col);
            nil_expr->int_literal.value = 0;
            nil_expr->int_literal.literal_type = TYPE_POINTER;
            arena_list_push(&invoke->call.arguments, nil_expr);
        } else {
            arena_list_push(&invoke->call.arguments, lower_go_make_name_expr(local_names[i], line, col));
        }
    }
    Statement *invoke_stmt = new_statement(STATEMENT_CALL, line, col);
    invoke_stmt->call = invoke;
    arena_list_push(&thunk_body->block, invoke_stmt);

    if (scope_wg != NULL) {
        arena_list_push(&thunk_body->block, lower_go_make_wg_call("wait_group_done", "@wg", false, line, col));
    }

    thunk->body = thunk_body;
    lower_go_register_function(program, thunk);
    Checker sub = {.program = program, .function = thunk};
    diagnostic_try(lower_go_check_synthesized_body, &sub);
    thunk->result = RESULT_RESOLVED;
}
