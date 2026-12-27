#include "checking/lower_go_internal.h"

#include <stdio.h>
#include <string.h>

#include "common/arena.h"

void lower_go_emit_pack_and_spawn(Checker *checker, Statement *statement, Function *thunk,
                                  Function *spawn_fn, StructType *args_struct,
                                  Expression *call, Function *target, Expression *callee,
                                  int arg_count, int id, int line, int col, const char *scope_wg,
                                  const bool *is_nil_slice, const char **field_names) {
    Shape *struct_shape = new_shape(TYPE_STRUCT, line, col);
    struct_shape->struct_name = args_struct->name;
    struct_shape->structure = args_struct;
    Shape *ptr_shape = new_shape(TYPE_POINTER, line, col);
    ptr_shape->element = struct_shape;

    char pkg_name_buf[32];
    snprintf(pkg_name_buf, sizeof pkg_name_buf, "@go_pkg_%d", id);
    const char *pkg_name = arena_copy_text(pkg_name_buf, strlen(pkg_name_buf));

    statement->kind = STATEMENT_BLOCK;
    statement->block = (PointerList){0};
    statement->is_unsafe = true;

    scopes_push(&checker->scopes);
    Expression *alloc_expr = new_expression(EXPRESSION_NEW, line, col);
    alloc_expr->allocation.element = clone_shape(struct_shape);
    Statement *decl_pkg = new_statement(STATEMENT_DECLARATION, line, col);
    decl_pkg->declaration.name = pkg_name;
    decl_pkg->declaration.shape = clone_shape(ptr_shape);
    decl_pkg->declaration.type = TYPE_POINTER;
    decl_pkg->declaration.initial = alloc_expr;
    check_statement(checker, decl_pkg);
    arena_list_push(&statement->block, decl_pkg);

    if (scope_wg != NULL) {
        Expression *addr_wg = new_expression(EXPRESSION_ADDRESS, line, col);
        addr_wg->unary.operand = lower_go_make_name_expr(scope_wg, line, col);
        Statement *set_wg = new_statement(STATEMENT_ASSIGNMENT, line, col);
        set_wg->assignment.operator = OP_ASSIGN;
        set_wg->assignment.target = lower_go_make_field_expr(lower_go_make_name_expr(pkg_name, line, col), "@scope_wg", line, col);
        set_wg->assignment.value = addr_wg;
        check_statement(checker, set_wg);
        arena_list_push(&statement->block, set_wg);
    }

    if (callee != NULL) {
        Statement *set_fn = new_statement(STATEMENT_ASSIGNMENT, line, col);
        set_fn->assignment.operator = OP_ASSIGN;
        set_fn->assignment.target = lower_go_make_field_expr(lower_go_make_name_expr(pkg_name, line, col), "fn", line, col);
        set_fn->assignment.value = callee;
        check_statement(checker, set_fn);
        arena_list_push(&statement->block, set_fn);
    }

    for (int i = 0; i < arg_count; i++) {
        if (is_nil_slice[i]) {
            continue;
        }
        const Shape *param_shape = target != NULL ? LIST_AT(target->parameters, Parameter, i)->shape
                                                  : LIST_AT(callee->shape->parameters, Shape, i);
        Expression *arg = LIST_AT(call->call.arguments, Expression, i);
        if (param_shape->kind == TYPE_STRUCT && arg->type != TYPE_POINTER) {
            Expression *addr = new_expression(EXPRESSION_ADDRESS, line, col);
            addr->unary.operand = arg;
            arg = addr;
        }
        Statement *set_arg = new_statement(STATEMENT_ASSIGNMENT, line, col);
        set_arg->assignment.operator = OP_ASSIGN;
        set_arg->assignment.target = lower_go_make_field_expr(lower_go_make_name_expr(pkg_name, line, col), field_names[i], line, col);
        set_arg->assignment.value = arg;
        check_statement(checker, set_arg);
        arena_list_push(&statement->block, set_arg);
    }

    Expression *pkg_int = new_expression(EXPRESSION_CAST, line, col);
    pkg_int->cast.shape = new_shape(TYPE_LONG, line, col);
    pkg_int->cast.target = TYPE_LONG;
    pkg_int->cast.operand = lower_go_make_name_expr(pkg_name, line, col);
    check_expression(checker, pkg_int);

    if (scope_wg != NULL) {
        Statement *add_stmt = lower_go_make_wg_call("wait_group_add", scope_wg, true, line, col);
        check_statement(checker, add_stmt);
        arena_list_push(&statement->block, add_stmt);
    }

    Expression *spawn_call = new_expression(EXPRESSION_CALL, line, col);
    spawn_call->call.name = spawn_fn->name;
    spawn_call->call.target = spawn_fn;
    Expression *fn_ref = new_expression(EXPRESSION_FUNCTION, line, col);
    fn_ref->function_value = thunk;
    fn_ref->type = TYPE_FUNCTION;
    fn_ref->shape = function_shape(thunk, line, col);
    arena_list_push(&spawn_call->call.arguments, fn_ref);
    arena_list_push(&spawn_call->call.arguments, pkg_int);
    spawn_call->type = TYPE_VOID;
    spawn_call->shape = spawn_fn->return_shape;
    Statement *spawn_stmt = new_statement(STATEMENT_CALL, line, col);
    spawn_stmt->call = spawn_call;
    arena_list_push(&statement->block, spawn_stmt);
    scopes_pop(&checker->scopes);
}
