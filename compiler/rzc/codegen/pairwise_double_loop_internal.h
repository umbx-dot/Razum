#pragma once

#include "codegen/pairwise_double_loop.h"

enum { PAIRWISE_MAX_BATCHES = 16 };

typedef struct {
    int pool[PAIRWISE_REGISTERS];
    bool busy[PAIRWISE_REGISTERS];
    int used_count;
    int inv_reg[PAIRWISE_MAX_INVARIANTS];
    int temp_reg[PAIRWISE_MAX_TEMPS];
    int temp_last_use[PAIRWISE_MAX_TEMPS];
    bool temp_for_writes[PAIRWISE_MAX_TEMPS];
    bool inv_for_writes;
    Operand saved[PAIRWISE_REGISTERS];
    bool reg_live[PAIRWISE_REGISTERS];
    int peak_used;
    bool overflow;
} PairwiseRegs;

typedef struct {
    int width;
    int active;
    int i_idx[4];
    int j_idx[4];
    Operand spill[PAIRWISE_MAX_TEMPS];
} PairBatch;

bool pairwise_expr_uses_symbol(const Expression *expr, const Symbol *sym);
int pairwise_expr_depth(const PairwiseDoubleLoop *loop, const Expression *expr);
int pairwise_array_write_regs_needed(const PairwiseDoubleLoop *loop, const Symbol *array);
bool pairwise_can_cache_write_arrays(const PairwiseDoubleLoop *loop);
bool pairwise_plan_registers(const FunctionContext *context, const PairwiseDoubleLoop *loop, PairwiseRegs *regs);
void pairwise_ensure_function_saved(FunctionContext *context, int phys);
const char *pairwise_reg_prefix(bool avx, int width);
void pairwise_broadcast_literal(FunctionContext *context, bool avx, int width, double value, int phys);
void pairwise_broadcast_symbol(FunctionContext *context, const PairwiseRegs *regs, bool avx, int width,
                               const Symbol *sym, int phys);
void pairwise_load_lanes(FunctionContext *context, bool avx, int width, const char *label, const int *idx,
                         int phys, int scratch_phys);
int pairwise_find_free_slot(const PairwiseRegs *regs, int exclude);
int pairwise_named_phys_reg(const PairwiseDoubleLoop *loop, const PairwiseRegs *regs, const Expression *expr);
void pairwise_emit_packed_op(FunctionContext *context, bool avx, int width, Operator op, int dst, int left, int right);
void pairwise_emit_expr(FunctionContext *context, const PairwiseDoubleLoop *loop, PairwiseRegs *regs,
                        const PairBatch *batch, const Expression *expr, int dst_slot);
void pairwise_emit_scalar_accum(FunctionContext *context, bool avx, Operator op, int acc, int src);
void pairwise_emit_batch_temps(FunctionContext *context, const PairwiseDoubleLoop *loop, PairwiseRegs *regs,
                               const PairBatch *batch, bool spill_outputs);
void pairwise_emit_batch_writes(FunctionContext *context, const PairwiseDoubleLoop *loop, PairwiseRegs *regs,
                                const PairBatch *batch, bool reload_inputs);
void pairwise_emit_cached_array_writes(FunctionContext *context, const PairwiseDoubleLoop *loop, PairwiseRegs *regs,
                                       const PairBatch *batches, int batch_count);
