#include "checking/lower_go_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"

static void ensure_helper_fn(Program *program, const char *name) {
    if (find_function(program, name) != NULL) {
        enqueue_library_check(program, find_function(program, name));
        return;
    }
    Function *fn = go_helper_function(program, name);
    lower_go_register_function(program, fn);
}

void lower_go_ensure_wait_group(Program *program) {
    (void)go_helper_function(program, "__rz_coro_spawn");
    if (find_struct(program, "WaitGroup") == NULL && program->go_helpers != NULL) {
        StructType *wg = find_struct(program->go_helpers, "WaitGroup");
        if (wg != NULL) {
            lower_go_register_struct(program, wg);
        }
    }
    ensure_helper_fn(program, "wait_group_add");
    ensure_helper_fn(program, "wait_group_done");
    ensure_helper_fn(program, "wait_group_wait");
}

Statement *lower_go_make_wg_call(const char *fn_name, const char *wg_name, bool has_delta, int line, int col) {
    Expression *call = new_expression(EXPRESSION_CALL, line, col);
    call->call.name = fn_name;
    arena_list_push(&call->call.arguments, lower_go_make_name_expr(wg_name, line, col));
    if (has_delta) {
        Expression *one = new_expression(EXPRESSION_INT, line, col);
        one->int_literal.value = 1;
        one->int_literal.literal_type = TYPE_LONG;
        arena_list_push(&call->call.arguments, one);
    }
    Statement *stmt = new_statement(STATEMENT_CALL, line, col);
    stmt->call = call;
    return stmt;
}

static Statement *wrap_with_wait(Statement *exit_stmt, const char *wg_name) {
    Statement *block = new_statement(STATEMENT_BLOCK, exit_stmt->line, exit_stmt->column);
    arena_list_push(&block->block, lower_go_make_wg_call("wait_group_wait", wg_name, false, exit_stmt->line, exit_stmt->column));
    arena_list_push(&block->block, exit_stmt);
    return block;
}

static Statement *inject_wait_on_exits(Statement *stmt, const char *wg_name, int loop_depth, int switch_depth) {
    if (stmt == NULL) {
        return NULL;
    }
    switch (stmt->kind) {
        case STATEMENT_RETURN:
            return wrap_with_wait(stmt, wg_name);
        case STATEMENT_BREAK:
            return (loop_depth == 0 && switch_depth == 0) ? wrap_with_wait(stmt, wg_name) : stmt;
        case STATEMENT_CONTINUE:
            return loop_depth == 0 ? wrap_with_wait(stmt, wg_name) : stmt;
        case STATEMENT_BLOCK:
            for (int i = 0; i < stmt->block.count; i++) {
                stmt->block.items[i] = inject_wait_on_exits(LIST_AT(stmt->block, Statement, i), wg_name, loop_depth, switch_depth);
            }
            return stmt;
        case STATEMENT_IF:
            stmt->if_statement.then_branch = inject_wait_on_exits(stmt->if_statement.then_branch, wg_name, loop_depth, switch_depth);
            stmt->if_statement.else_branch = inject_wait_on_exits(stmt->if_statement.else_branch, wg_name, loop_depth, switch_depth);
            return stmt;
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            stmt->while_statement.body = inject_wait_on_exits(stmt->while_statement.body, wg_name, loop_depth + 1, switch_depth);
            return stmt;
        case STATEMENT_FOR:
            stmt->for_statement.body = inject_wait_on_exits(stmt->for_statement.body, wg_name, loop_depth + 1, switch_depth);
            return stmt;
        case STATEMENT_SWITCH:
            for (int i = 0; i < stmt->switch_statement.cases.count; i++) {
                SwitchCase *sc = LIST_AT(stmt->switch_statement.cases, SwitchCase, i);
                sc->body = inject_wait_on_exits(sc->body, wg_name, loop_depth, switch_depth + 1);
            }
            return stmt;
        case STATEMENT_GO:
            if (stmt->go_statement.is_scope) {
                stmt->go_statement.body = inject_wait_on_exits(stmt->go_statement.body, wg_name, loop_depth, switch_depth);
            }
            return stmt;
        default:
            return stmt;
    }
}

void lower_go_scope(Checker *checker, Statement *statement) {
    Program *program = checker->program;
    int line = statement->line;
    int col = statement->column;
    lower_go_ensure_wait_group(program);
    int id = ++program->go_counter;
    char wg_buf[40];
    snprintf(wg_buf, sizeof wg_buf, "@go_scope_wg_%d", id);
    const char *wg_name = arena_copy_text(wg_buf, strlen(wg_buf));

    Statement *inner = statement->go_statement.body;
    statement->kind = STATEMENT_BLOCK;
    statement->block = (PointerList){0};

    Shape *wg_shape = new_shape(TYPE_STRUCT, line, col);
    wg_shape->struct_name = "WaitGroup";
    wg_shape->structure = find_struct(program, "WaitGroup");
    Statement *decl_wg = new_statement(STATEMENT_DECLARATION, line, col);
    decl_wg->declaration.name = wg_name;
    decl_wg->declaration.shape = wg_shape;
    decl_wg->declaration.type = TYPE_STRUCT;

    scopes_push(&checker->scopes);
    check_statement(checker, decl_wg);
    arena_list_push(&statement->block, decl_wg);

    int saved_depth = checker->go_scope_depth;
    int saved_loop_depth = checker->go_scope_loop_depth;
    const char *saved_wg = checker->go_scope_wg;
    PointerList *saved_borrows = checker->go_scope_borrows;
    PointerList borrows = {0};

    checker->go_scope_depth = checker->scopes.depth;
    checker->go_scope_loop_depth = checker->loop_depth;
    checker->go_scope_wg = wg_name;
    checker->go_scope_borrows = &borrows;

    if (inner != NULL && inner->kind == STATEMENT_BLOCK) {
        inner = inject_wait_on_exits(inner, wg_name, 0, 0);
        int start = statement->block.count;
        for (int i = 0; i < inner->block.count; i++) {
            arena_list_push(&statement->block, inner->block.items[i]);
        }
        for (int i = start; i < statement->block.count; i++) {
            check_statement_safely(checker, LIST_AT(statement->block, Statement, i));
        }
    }

    checker->go_scope_depth = saved_depth;
    checker->go_scope_loop_depth = saved_loop_depth;
    checker->go_scope_wg = saved_wg;
    checker->go_scope_borrows = saved_borrows;
    free(borrows.items);

    Statement *wait_stmt = lower_go_make_wg_call("wait_group_wait", wg_name, false, line, col);
    check_statement(checker, wait_stmt);
    arena_list_push(&statement->block, wait_stmt);
    scopes_pop(&checker->scopes);
}
