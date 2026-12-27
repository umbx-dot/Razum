#pragma once

#include "checking/checking.h"

typedef struct {
    const Checker *checker;
    PointerList locals;
    PointerList captures;
} CaptureScan;

typedef struct {
    const Symbol *symbol;
    bool is_mut;
    int line;
    int col;
} GoScopeBorrow;

void lower_go_scan_stmt(CaptureScan *scan, const Statement *stmt);
void lower_go_register_function(Program *program, Function *function);
void lower_go_register_struct(Program *program, StructType *record);
void lower_go_check_synthesized_body(void *data);
Expression *lower_go_make_name_expr(const char *name, int line, int col);
Expression *lower_go_make_field_expr(Expression *base, const char *field, int line, int col);
Shape *lower_go_packed_field_shape(const Shape *param_shape, const Expression *arg, int line, int col);
void lower_go_inline_body(Checker *checker, Statement *statement);
void lower_go_scope(Checker *checker, Statement *statement);
void lower_go_ensure_wait_group(Program *program);
Statement *lower_go_make_wg_call(const char *fn_name, const char *wg_name, bool has_delta, int line, int col);
void check_go_call_safety(Checker *checker, const Expression *call, const Function *target, int line, int col);
bool go_stmt_mutates_param(const Statement *stmt, const Symbol *param, int depth);
Function *lower_go_create_thunk(Checker *checker, int id, int line, int col);
StructType *lower_go_build_args_struct(Program *program, Function *thunk, Expression *call,
                                       Function *target, Expression *callee, int arg_count,
                                       int id, int line, int col, const char *scope_wg,
                                       bool *is_nil_slice, const char **field_names);
void lower_go_populate_thunk(Program *program, Function *thunk, StructType *args_struct,
                             Expression *call, Function *target, Expression *callee,
                             int arg_count, int line, int col, const char *scope_wg,
                             const bool *is_nil_slice, const char **field_names);
void lower_go_emit_pack_and_spawn(Checker *checker, Statement *statement, Function *thunk,
                                  Function *spawn_fn, StructType *args_struct,
                                  Expression *call, Function *target, Expression *callee,
                                  int arg_count, int id, int line, int col, const char *scope_wg,
                                  const bool *is_nil_slice, const char **field_names);
