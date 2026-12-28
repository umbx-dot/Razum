#pragma once

#include <limits.h>
#include <stdint.h>

#include "verify/verify.h"

enum {
    V_MAX_VARS = 48,
    V_MAX_OBLIGATIONS = 512,
    V_MAX_PATHS = 64,
};

#define V_INF (INT64_MAX / 4)

typedef enum {
    V_PROVED,
    V_DISPROVED,
    V_UNKNOWN,
} VStatus;

typedef struct {
    const Symbol *symbol;
    const char *name;
    ValueType type;
    bool is_param;
    bool is_result;
    bool is_len;
    int64_t lo;
    int64_t hi;
    int64_t type_min;
    int64_t type_max;
} VVar;

typedef struct {
    VVar vars[V_MAX_VARS];
    int count;
    int64_t diff[V_MAX_VARS][V_MAX_VARS];
    bool unsat;
} VState;

typedef struct {
    const char *func_name;
    const char *kind;
    char desc[160];
    char counterexample[256];
    int line;
    VStatus status;
} VObligation;

typedef struct {
    Expression *expr;
    bool failed;
} VElideEntry;

typedef struct {
    const Program *program;
    const Function *function;
    VObligation items[V_MAX_OBLIGATIONS];
    int count;
    int paths_used;
    bool elide_mode;
    bool trust_requires;
    const Function *proved_callees[64];
    int proved_callee_count;
    VElideEntry elide[256];
    int elide_count;
} VContext;

bool v_add_ok(int64_t a, int64_t b, int64_t *out);
bool v_sub_ok(int64_t a, int64_t b, int64_t *out);
bool v_mul_ok(int64_t a, int64_t b, int64_t *out);
void vtype_bounds(ValueType type, int64_t *lo, int64_t *hi);
void vstate_init(VState *s);
int vstate_find(const VState *s, const Symbol *sym, bool is_len);
int vstate_find_result(const VState *s);
int vstate_add_var(VState *s, const Symbol *sym, const char *name, ValueType type, bool is_param, bool is_len);
void vstate_set_bounds(VState *s, int idx, int64_t lo, int64_t hi);
void vstate_add_diff(VState *s, int x, int y, int64_t c);
void vstate_kill_var(VState *s, int idx);
void vstate_close(VState *s);
void vstate_join(VState *dst, const VState *a, const VState *b);
bool vstate_solve_model(const VState *s, int64_t *vals);
void vformat_model(const VState *s, const int64_t *vals, char *out, size_t cap);

int vexpr_var_index(const VState *s, const Expression *expr);
bool vextract_linear(const VState *s, const Expression *expr, int *var, int64_t *offset);
bool veval_interval(const VState *s, const Expression *expr, int64_t *lo, int64_t *hi, bool *overflow);
bool veval_concrete(const VState *s, const int64_t *vals, const Expression *expr, int64_t *out, bool *overflow);
void vstate_assume_cond(VState *s, const Expression *expr, bool truth);
void vstate_assign_expr(VState *s, int dst, const Expression *rhs);
VStatus vprove_cond(const VState *s, const Expression *cond, char *ce_buf, size_t ce_cap);
bool vprove_fast(const VState *s, const Expression *cond);
void velide_record(VContext *ctx, Expression *expr, bool proved);
bool vcallee_is_proved(const VContext *ctx, const Function *fn);
void vexpr_text(const Expression *expr, char *out, size_t cap);
void vrecord(VContext *ctx, const char *kind, const char *desc, int line, VStatus status, const char *ce);
void vcheck_expr_safety(VContext *ctx, const VState *s, const Expression *expr);
void vcheck_ensures_on_return(VContext *ctx, const VState *s, const Expression *ret_val, int line);
void vcheck_call_contracts(VContext *ctx, VState *s, const Expression *call, int dst_idx);
void vverify_function(VContext *ctx, const Function *fn);
