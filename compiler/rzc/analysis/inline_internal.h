#pragma once

#include "analysis/analysis.h"

typedef struct {
    const Symbol *from;
    Symbol *to;
} InlineSymMap;

typedef struct {
    Function *caller;
    InlineSymMap *map;
    int map_count;
    Symbol *ret_sym;
    const Shape *ret_shape;
    int call_line;
    int call_col;
    bool use_break;
} InlineCloner;

typedef struct {
    const Symbol *symbol;
    bool has_const;
    int64_t const_val;
    const Symbol *copy_of;
} OptBinding;

typedef struct {
    OptBinding items[64];
    int count;
    TargetCPU cpu;
} OptEnv;

Statement *inline_clone_stmt(InlineCloner *c, const Statement *stmt);
Expression *inline_clone_expr(InlineCloner *c, const Expression *expr);
void inline_function_calls(Function *caller, int *id_counter);
Expression *opt_simplify_expr(OptEnv *env, Expression *expr);
void opt_env_kill(OptEnv *env, const Symbol *sym);
void opt_env_kill_written(OptEnv *env, const Statement *stmt);
void opt_env_set_const(OptEnv *env, const Symbol *sym, int64_t val);
void opt_env_set_copy(OptEnv *env, const Symbol *sym, const Symbol *src);
void opt_function_body(Function *function, TargetCPU cpu);
void pack_internal_structs(Program *program);
void escape_alloc_program(Program *program);
