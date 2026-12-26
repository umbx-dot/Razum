#pragma once

#include "checking/checking.h"

typedef enum {
    NIL_MAYBE = 0,
    NIL_NON_NULL = 1,
    NIL_NULL = 2,
} NilState;

typedef struct {
    const Function *function;
    const Symbol **symbols;
    int count;
} NilContext;

typedef struct {
    NilState *states;
    bool reachable;
} NilFlow;

int check_nil_symbol_slot(const NilContext *ctx, const Symbol *symbol);
NilFlow check_nil_copy_flow(const NilContext *ctx, NilFlow source);
NilFlow check_nil_join_flow(const NilContext *ctx, NilFlow a, NilFlow b);
bool check_nil_is_nil_literal(const Expression *expr);
bool check_nil_is_non_nil_expr(const NilContext *ctx, NilFlow flow, const Expression *expr);
void check_nil_refine_condition(const NilContext *ctx, const Expression *cond, NilFlow *when_true, NilFlow *when_false);
void check_nil_require_non_nil(const NilContext *ctx, NilFlow flow, const Expression *ptr, const char *action);
void check_nil_expr(const NilContext *ctx, NilFlow flow, const Expression *expr);
