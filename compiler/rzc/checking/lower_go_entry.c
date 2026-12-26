#include "checking/lower_go_internal.h"

#include "common/arena.h"
#include "common/diagnostics.h"

static void spawn_zero_arg(Program *program, Statement *statement, Function *thunk,
                           Function *spawn_fn, Function *target, int line, int col) {
    Statement *thunk_body = new_statement(STATEMENT_BLOCK, line, col);
    Expression *invoke = new_expression(EXPRESSION_CALL, line, col);
    invoke->call.name = target->name;
    Statement *call_stmt = new_statement(STATEMENT_CALL, line, col);
    call_stmt->call = invoke;
    arena_list_push(&thunk_body->block, call_stmt);
    thunk->body = thunk_body;
    lower_go_register_function(program, thunk);
    Checker sub = {.program = program, .function = thunk};
    diagnostic_try(lower_go_check_synthesized_body, &sub);
    thunk->result = RESULT_RESOLVED;

    Expression *spawn_call = new_expression(EXPRESSION_CALL, line, col);
    spawn_call->call.name = spawn_fn->name;
    spawn_call->call.target = spawn_fn;
    Expression *fn_ref = new_expression(EXPRESSION_FUNCTION, line, col);
    fn_ref->function_value = thunk;
    fn_ref->type = TYPE_FUNCTION;
    fn_ref->shape = function_shape(thunk, line, col);
    Expression *zero_arg = new_expression(EXPRESSION_INT, line, col);
    zero_arg->int_literal.value = 0;
    zero_arg->type = TYPE_LONG;
    arena_list_push(&spawn_call->call.arguments, fn_ref);
    arena_list_push(&spawn_call->call.arguments, zero_arg);
    spawn_call->type = TYPE_VOID;
    spawn_call->shape = spawn_fn->return_shape;
    statement->kind = STATEMENT_CALL;
    statement->call = spawn_call;
}

void lower_go(Checker *checker, Statement *statement) {
    Program *program = checker->program;
    int line = statement->line;
    int col = statement->column;

    if (statement->go_statement.body != NULL) {
        lower_go_inline_body(checker, statement);
    }

    Expression *call = statement->go_statement.call;
    check_any_expression(checker, call);
    if (call->kind != EXPRESSION_CALL) {
        compile_error(line, col, "'go' requires a function call");
    }
    if (call->call.is_print_sequence || call->call.is_print || call->call.is_free || call->call.map_keys != NULL) {
        compile_error(line, col, "'go' cannot directly launch a built-in; wrap it in go func() { ... }()");
    }
    Function *target = call->call.target;
    Expression *callee = call->call.callee;
    int arg_count = call->call.arguments.count;

    int id = ++program->go_counter;
    Function *thunk = lower_go_create_thunk(checker, id, line, col);
    Function *spawn_fn = go_helper_function(program, "__rz_go_spawn");

    if (callee == NULL && arg_count == 0) {
        spawn_zero_arg(program, statement, thunk, spawn_fn, target, line, col);
        return;
    }

    size_t slots = (size_t)(arg_count > 0 ? arg_count : 1);
    bool *is_nil_slice = arena_alloc(slots * sizeof *is_nil_slice);
    const char **field_names = arena_alloc(slots * sizeof *field_names);
    StructType *args_struct = lower_go_build_args_struct(program, thunk, call, target, callee, arg_count,
                                                         id, line, col, is_nil_slice, field_names);
    lower_go_populate_thunk(program, thunk, args_struct, call, target, callee, arg_count,
                            line, col, is_nil_slice, field_names);
    lower_go_emit_pack_and_spawn(checker, statement, thunk, spawn_fn, args_struct, call, target, callee,
                                 arg_count, id, line, col, is_nil_slice, field_names);
}
