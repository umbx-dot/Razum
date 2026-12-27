#include "checking/lower_go_internal.h"

#include "common/arena.h"
#include "common/diagnostics.h"

static bool is_one_word_go_arg(const Shape *param_shape, const Expression *arg) {
    if (param_shape == NULL || arg == NULL || owns_storage(param_shape)) {
        return false;
    }
    if (param_shape->count != 0 || owns_storage(arg->shape)) {
        return false;
    }
    switch (param_shape->kind) {
        case TYPE_POINTER:
            return pointer_mode(param_shape) == POINTER_RAW;
        case TYPE_STRING:
        case TYPE_LONG:
        case TYPE_ULONG:
        case TYPE_INT:
        case TYPE_UINT:
        case TYPE_SHORT:
        case TYPE_USHORT:
        case TYPE_BYTE:
        case TYPE_SBYTE:
        case TYPE_CHAR:
        case TYPE_BOOL:
            return true;
        default:
            return false;
    }
}

static void emit_direct_spawn(Statement *statement, Function *thunk, Function *spawn_fn,
                              Expression *arg_value, int line, int col) {
    Expression *spawn_call = new_expression(EXPRESSION_CALL, line, col);
    spawn_call->call.name = spawn_fn->name;
    spawn_call->call.target = spawn_fn;
    Expression *fn_ref = new_expression(EXPRESSION_FUNCTION, line, col);
    fn_ref->function_value = thunk;
    fn_ref->type = TYPE_FUNCTION;
    fn_ref->shape = function_shape(thunk, line, col);
    arena_list_push(&spawn_call->call.arguments, fn_ref);
    arena_list_push(&spawn_call->call.arguments, arg_value);
    spawn_call->type = TYPE_VOID;
    spawn_call->shape = spawn_fn->return_shape;
    statement->kind = STATEMENT_CALL;
    statement->call = spawn_call;
}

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

    Expression *zero_arg = new_expression(EXPRESSION_INT, line, col);
    zero_arg->int_literal.value = 0;
    zero_arg->type = TYPE_LONG;
    emit_direct_spawn(statement, thunk, spawn_fn, zero_arg, line, col);
}

static void spawn_one_word_arg(Checker *checker, Statement *statement, Function *thunk,
                               Function *spawn_fn, Function *target, Expression *arg,
                               int line, int col) {
    Program *program = checker->program;
    const Parameter *param = LIST_AT(target->parameters, Parameter, 0);
    Statement *thunk_body = new_statement(STATEMENT_BLOCK, line, col);
    Expression *raw_ref = lower_go_make_name_expr("@raw", line, col);
    Expression *cast_in = new_expression(EXPRESSION_CAST, line, col);
    cast_in->cast.shape = param->shape;
    cast_in->cast.operand = raw_ref;
    Expression *invoke = new_expression(EXPRESSION_CALL, line, col);
    invoke->call.name = target->name;
    arena_list_push(&invoke->call.arguments, cast_in);
    Statement *call_stmt = new_statement(STATEMENT_CALL, line, col);
    call_stmt->call = invoke;
    arena_list_push(&thunk_body->block, call_stmt);
    thunk->body = thunk_body;
    lower_go_register_function(program, thunk);
    Checker sub = {.program = program, .function = thunk};
    diagnostic_try(lower_go_check_synthesized_body, &sub);
    thunk->result = RESULT_RESOLVED;

    Expression *cast_out = new_expression(EXPRESSION_CAST, line, col);
    cast_out->cast.shape = new_shape(TYPE_LONG, line, col);
    cast_out->cast.operand = arg;
    cast_out->type = TYPE_LONG;
    cast_out->shape = cast_out->cast.shape;
    emit_direct_spawn(statement, thunk, spawn_fn, cast_out, line, col);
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
    Function *spawn_fn = go_helper_function(program, statement->go_statement.os_thread ? "__rz_go_spawn" : "__rz_coro_spawn");

    if (callee == NULL && arg_count == 0) {
        spawn_zero_arg(program, statement, thunk, spawn_fn, target, line, col);
        return;
    }
    if (callee == NULL && arg_count == 1 && target != NULL && target->parameters.count == 1) {
        const Parameter *param = LIST_AT(target->parameters, Parameter, 0);
        Expression *arg0 = LIST_AT(call->call.arguments, Expression, 0);
        if (is_one_word_go_arg(param->shape, arg0)) {
            spawn_one_word_arg(checker, statement, thunk, spawn_fn, target, arg0, line, col);
            return;
        }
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
