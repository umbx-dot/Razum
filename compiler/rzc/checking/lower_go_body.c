#include "checking/lower_go_internal.h"

#include <stdio.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"

void lower_go_inline_body(Checker *checker, Statement *statement) {
    Program *program = checker->program;
    int line = statement->line;
    int col = statement->column;
    int id = ++program->go_counter;
    CaptureScan scan = {.checker = checker};
    for (int i = 0; i < statement->go_statement.parameters.count; i++) {
        arena_list_push(&scan.locals, (void *)LIST_AT(statement->go_statement.parameters, Parameter, i)->name);
    }
    lower_go_scan_stmt(&scan, statement->go_statement.body);

    char name_buf[48];
    snprintf(name_buf, sizeof name_buf, "__rz_go_body_%d", id);
    Function *body_fn = arena_alloc(sizeof *body_fn);
    body_fn->name = arena_copy_text(name_buf, strlen(name_buf));
    body_fn->return_shape = new_shape(TYPE_VOID, line, col);
    body_fn->return_type = TYPE_VOID;
    body_fn->result = RESULT_EXPLICIT;
    body_fn->is_go_entry = true;
    body_fn->line = line;
    body_fn->column = col;
    body_fn->source_path = checker->function != NULL ? checker->function->source_path : program->main_path;
    body_fn->source_text = checker->function != NULL ? checker->function->source_text : NULL;
    body_fn->body = statement->go_statement.body;

    Expression *call = new_expression(EXPRESSION_CALL, line, col);
    call->call.name = body_fn->name;
    for (int i = 0; i < statement->go_statement.parameters.count; i++) {
        Parameter *param = LIST_AT(statement->go_statement.parameters, Parameter, i);
        resolve_shape(program, param->shape);
        param->type = param->shape->kind;
        arena_list_push(&body_fn->parameters, param);
    }
    for (int i = 0; i < statement->go_statement.arguments.count; i++) {
        arena_list_push(&call->call.arguments, statement->go_statement.arguments.items[i]);
    }
    for (int i = 0; i < scan.captures.count; i++) {
        Symbol *sym = LIST_AT(scan.captures, Symbol, i);
        bool in_scope = checker->go_scope_wg != NULL && sym->scope_depth <= checker->go_scope_depth;
        if (managed_array(sym->shape) && sym->shape->element != NULL && sym->shape->element->kind == TYPE_CHAR) {
            if (!in_scope) {
                compile_error(line, col,
                              "cannot capture owned string '%s' in detached 'go func' (may be freed before coroutine finishes); wrap in 'go scope { ... }' or send over StringChannel",
                              sym->name);
            }
            Parameter *param = arena_alloc(sizeof *param);
            param->name = sym->name;
            param->shape = new_shape(TYPE_STRING, line, col);
            param->type = TYPE_STRING;
            param->line = line;
            param->column = col;
            arena_list_push(&body_fn->parameters, param);
            arena_list_push(&call->call.arguments, lower_go_make_name_expr(sym->name, line, col));
            continue;
        }
        if (owns_storage(sym->shape)) {
            compile_error(line, col,
                          "cannot capture owned value '%s' in 'go func'; wrap in 'go scope { ... }' or pass via Channel",
                          sym->name);
        }
        Parameter *param = arena_alloc(sizeof *param);
        param->name = sym->name;
        param->shape = clone_shape(sym->shape);
        param->shape->pointer_mode = POINTER_RAW;
        param->type = param->shape->kind;
        param->line = line;
        param->column = col;
        arena_list_push(&body_fn->parameters, param);
        arena_list_push(&call->call.arguments, lower_go_make_name_expr(sym->name, line, col));
    }
    lower_multi_return(body_fn);
    lower_defer(body_fn);
    lower_go_register_function(program, body_fn);
    Checker sub = {.program = program, .function = body_fn};
    diagnostic_try(lower_go_check_synthesized_body, &sub);
    body_fn->result = RESULT_RESOLVED;
    statement->go_statement.call = call;
    statement->go_statement.body = NULL;
}
