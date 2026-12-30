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
    const Symbol *target;
    Operator op;
    const Symbol *left;
    const Symbol *right;
    bool right_const;
    int64_t right_val;
} OptCseEntry;

typedef struct IpaTable {
    int count;
    const Function **funcs;
    uint32_t *flags;
    uint32_t *param_esc;
    int32_t *stmts;
    int32_t *priority;
} IpaTable;

enum {
    IPA_IMPURE = 1,
    IPA_WRITES_GLOBAL = 2,
    IPA_READS_GLOBAL = 4,
    IPA_ALLOCATES = 8,
    IPA_HAS_ASM = 16,
    IPA_HAS_INDIRECT = 32,
    IPA_RECURSIVE = 64
};

typedef struct {
    OptBinding items[64];
    int count;
    OptCseEntry cse[32];
    int cse_count;
    const IpaTable *ipa;
    TargetCPU cpu;
} OptEnv;

typedef struct {
    IpaTable *ipa;
    int32_t *call_counts;
    int32_t *loop_calls;
    int32_t *edge_from;
    int32_t *edge_to;
    uint64_t *edge_pmap;
    int edge_count;
    int edge_cap;
} IpaBuilder;

IpaTable *ipa_build(const Program *program);
void ipa_scan_stmt(IpaBuilder *b, int fn_idx, const Statement *s, int loop_depth);
int ipa_find(const IpaTable *ipa, const Function *fn);
bool ipa_is_pure(const IpaTable *ipa, const Function *fn);
bool ipa_no_global_write(const IpaTable *ipa, const Function *fn);
bool ipa_param_non_escaping(const IpaTable *ipa, const Function *fn, int param_index);
int ipa_inline_priority(const IpaTable *ipa, const Function *fn);
bool ipa_is_recursive(const IpaTable *ipa, const Function *fn);
bool opt_expr_is_pure(const Expression *e, const IpaTable *ipa);
void opt_hoist_for_invariants(Statement *cur, PointerList *next_block, const IpaTable *ipa);

Statement *inline_clone_stmt(InlineCloner *c, const Statement *stmt);
Expression *inline_clone_expr(InlineCloner *c, const Expression *expr);
void inline_function_calls(Function *caller, const IpaTable *ipa, int *id_counter);
Expression *opt_simplify_expr(OptEnv *env, Expression *expr);
void opt_env_kill(OptEnv *env, const Symbol *sym);
void opt_env_kill_written(OptEnv *env, const Statement *stmt);
void opt_env_set_const(OptEnv *env, const Symbol *sym, int64_t val);
void opt_env_set_copy(OptEnv *env, const Symbol *sym, const Symbol *src);
void opt_env_record_cse(OptEnv *env, const Symbol *target, const Expression *expr);
const Symbol *opt_env_find_cse(const OptEnv *env, const Expression *expr);
void opt_dse_and_licm(Function *function, const IpaTable *ipa);
void opt_function_body(Function *function, const IpaTable *ipa, TargetCPU cpu);
void pack_internal_structs(Program *program);
void escape_alloc_program(Program *program, const IpaTable *ipa);
