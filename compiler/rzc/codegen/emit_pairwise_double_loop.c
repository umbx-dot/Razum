#include "codegen/pairwise_double_loop.h"

#include <stdlib.h>
#include <string.h>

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

static const char *const VECTOR_NAMES[PAIRWISE_REGISTERS] = {
    "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7",
    "xmm8", "xmm9", "xmm10", "xmm11", "xmm12", "xmm13", "xmm14", "xmm15"
};

static bool expr_uses_symbol(const Expression *expr, const Symbol *sym) {
    if (expr == NULL) {
        return false;
    }
    switch (expr->kind) {
        case EXPRESSION_NAME:
            return expr->name.symbol == sym;
        case EXPRESSION_UNARY:
            return expr_uses_symbol(expr->unary.operand, sym);
        case EXPRESSION_BINARY:
            return expr_uses_symbol(expr->binary.left, sym) || expr_uses_symbol(expr->binary.right, sym);
        case EXPRESSION_CALL:
            return expr_uses_symbol(LIST_AT(expr->call.arguments, Expression, 0), sym);
        default:
            return false;
    }
}

static int expr_depth(const PairwiseDoubleLoop *loop, const Expression *expr) {
    switch (expr->kind) {
        case EXPRESSION_DOUBLE:
        case EXPRESSION_NAME:
            return 1;
        case EXPRESSION_INDEX:
            return loop->avx ? 2 : 1;
        case EXPRESSION_UNARY:
            return expr_depth(loop, expr->unary.operand) + 1;
        case EXPRESSION_CALL:
            return expr_depth(loop, LIST_AT(expr->call.arguments, Expression, 0));
        case EXPRESSION_BINARY: {
            int l = expr_depth(loop, expr->binary.left);
            int r = expr_depth(loop, expr->binary.right);
            int need = l > r + 1 ? l : r + 1;
            return need < 2 ? 2 : need;
        }
        default:
            return 1;
    }
}

static bool is_inner_temp(const PairwiseDoubleLoop *loop, const Symbol *sym) {
    for (int i = 0; i < loop->temp_count; i++) {
        if (loop->temps[i] == sym) {
            return true;
        }
    }
    return false;
}

static void mark_busy_symbol(const PairwiseDoubleLoop *loop, PairwiseRegs *regs, const Symbol *sym) {
    if (sym->register_name == NULL || strncmp(sym->register_name, "xmm", 3) != 0) {
        return;
    }
    if (is_inner_temp(loop, sym)) {
        return;
    }
    int r = atoi(sym->register_name + 3);
    if (r >= PAIRWISE_FIRST_SAVED && r < PAIRWISE_REGISTERS) {
        regs->busy[r] = true;
    }
}

static int alloc_reg(PairwiseRegs *regs) {
    for (int i = 0; i < PAIRWISE_REGISTERS; i++) {
        if (!regs->reg_live[i]) {
            regs->reg_live[i] = true;
            if (i + 1 > regs->peak_used) {
                regs->peak_used = i + 1;
            }
            return i;
        }
    }
    regs->overflow = true;
    return 0;
}

static void free_reg(PairwiseRegs *regs, int slot) {
    if (slot >= 0 && slot < PAIRWISE_REGISTERS) {
        regs->reg_live[slot] = false;
    }
}

static int array_write_regs_needed(const PairwiseDoubleLoop *loop, const Symbol *array) {
    int inv = 0;
    for (int i = 0; i < loop->invariant_count; i++) {
        for (int w = 0; w < loop->write_count; w++) {
            if (loop->writes[w].array == array && expr_uses_symbol(loop->writes[w].value, loop->invariants[i])) {
                inv++;
                break;
            }
        }
    }
    int temps = 0;
    for (int t = 0; t < loop->temp_count; t++) {
        for (int w = 0; w < loop->write_count; w++) {
            if (loop->writes[w].array == array && expr_uses_symbol(loop->writes[w].value, loop->temps[t])) {
                temps++;
                break;
            }
        }
    }
    int max_depth = 2;
    for (int w = 0; w < loop->write_count; w++) {
        if (loop->writes[w].array == array) {
            int d = expr_depth(loop, loop->writes[w].value);
            if (d > max_depth) {
                max_depth = d;
            }
        }
    }
    int scratch = max_depth > 3 ? max_depth : 3;
    return loop->n + inv + temps + scratch;
}

static bool can_cache_write_arrays(const PairwiseDoubleLoop *loop) {
    if (!loop->avx || loop->n > 6 || loop->temp_count == 0) {
        return false;
    }
    for (int a = 0; a < loop->write_array_count; a++) {
        if (array_write_regs_needed(loop, loop->write_arrays[a]) > PAIRWISE_REGISTERS) {
            return false;
        }
    }
    return true;
}

static bool plan_registers(const FunctionContext *context, const PairwiseDoubleLoop *loop, PairwiseRegs *regs) {
    const Function *fn = context->function;
    for (int i = 0; i < fn->parameters.count; i++) {
        mark_busy_symbol(loop, regs, LIST_AT(fn->parameters, Parameter, i)->symbol);
    }
    for (int i = 0; i < fn->locals.count; i++) {
        mark_busy_symbol(loop, regs, LIST_AT(fn->locals, Symbol, i));
    }
    int count = 0;
    for (int r = 0; r < PAIRWISE_REGISTERS; r++) {
        if (!regs->busy[r]) {
            regs->pool[count++] = r;
        }
    }
    for (int r = 0; r < PAIRWISE_REGISTERS; r++) {
        if (regs->busy[r]) {
            regs->pool[count++] = r;
        }
    }
    int total_steps = loop->temp_count + loop->write_count;
    for (int t = 0; t < loop->temp_count; t++) {
        regs->temp_last_use[t] = t;
        for (int s = t + 1; s < total_steps; s++) {
            const Expression *e = s < loop->temp_count ? loop->temp_inits[s] : loop->writes[s - loop->temp_count].value;
            if (expr_uses_symbol(e, loop->temps[t])) {
                regs->temp_last_use[t] = s;
                if (s >= loop->temp_count) {
                    regs->temp_for_writes[t] = true;
                }
            }
        }
    }
    for (int i = 0; i < loop->invariant_count; i++) {
        for (int w = 0; w < loop->write_count; w++) {
            if (expr_uses_symbol(loop->writes[w].value, loop->invariants[i])) {
                regs->inv_for_writes = true;
            }
        }
    }
    for (int i = 0; i < loop->invariant_count; i++) {
        regs->inv_reg[i] = alloc_reg(regs);
    }
    for (int s = 0; s < total_steps; s++) {
        const Expression *e = s < loop->temp_count ? loop->temp_inits[s] : loop->writes[s - loop->temp_count].value;
        int depth = expr_depth(loop, e);
        int extra = s < loop->temp_count ? depth : (depth > 4 ? depth : 4);
        int free_slots = 0;
        for (int r = 0; r < PAIRWISE_REGISTERS; r++) {
            if (!regs->reg_live[r]) {
                free_slots++;
            }
        }
        if (free_slots < extra) {
            return false;
        }
        int peak = 0;
        int needed = extra;
        for (int r = 0; r < PAIRWISE_REGISTERS && needed > 0; r++) {
            if (!regs->reg_live[r]) {
                peak = r + 1;
                needed--;
            }
        }
        if (peak > regs->peak_used) {
            regs->peak_used = peak;
        }
        if (s < loop->temp_count) {
            regs->temp_reg[s] = alloc_reg(regs);
        }
        for (int t = 0; t <= s && t < loop->temp_count; t++) {
            if (regs->temp_last_use[t] == s) {
                free_reg(regs, regs->temp_reg[t]);
            }
        }
    }
    if (can_cache_write_arrays(loop)) {
        for (int a = 0; a < loop->write_array_count; a++) {
            int need = array_write_regs_needed(loop, loop->write_arrays[a]);
            if (need > regs->peak_used) {
                regs->peak_used = need;
            }
        }
    }
    if (regs->overflow || regs->peak_used > PAIRWISE_REGISTERS) {
        return false;
    }
    regs->used_count = regs->peak_used;
    return true;
}

static void ensure_function_saved(FunctionContext *context, int phys) {
    if (phys < PAIRWISE_FIRST_SAVED) {
        return;
    }
    const char *name = VECTOR_NAMES[phys];
    for (int i = 0; i < context->saved_vector_count; i++) {
        if (strcmp(context->saved_vectors[i], name) == 0) {
            return;
        }
    }
    if (context->saved_vector_count < PAIRWISE_REGISTERS - PAIRWISE_FIRST_SAVED) {
        context->saved_vectors[context->saved_vector_count++] = name;
    }
}

static const char *reg_prefix(bool avx, int width) {
    return (avx && width == 4) ? "ymm" : "xmm";
}

static void emit_broadcast_operand(FunctionContext *context, bool avx, int width, const char *src, int phys) {
    if (avx && width == 4) {
        emit(context, "vbroadcastsd ymm%d, %s", phys, src);
    } else if (avx) {
        emit(context, "vmovddup xmm%d, %s", phys, src);
    } else {
        if (strncmp(src, "xmm", 3) == 0) {
            emit(context, "movapd xmm%d, %s", phys, src);
        } else {
            emit(context, "movsd xmm%d, %s", phys, src);
        }
        emit(context, "unpcklpd xmm%d, xmm%d", phys, phys);
    }
}

static void emit_broadcast_literal(FunctionContext *context, bool avx, int width, double value, int phys) {
    const char *p = reg_prefix(avx, width);
    if (double_bits(value) == 0) {
        if (avx) {
            emit(context, "vxorpd %s%d, %s%d, %s%d", p, phys, p, phys, p, phys);
        } else {
            emit(context, "xorpd xmm%d, xmm%d", phys, phys);
        }
        return;
    }
    Operand op = {0};
    Expression lit = {.kind = EXPRESSION_DOUBLE, .double_literal = value};
    (void)double_operand(context->program, &lit, &op);
    emit_broadcast_operand(context, avx, width, op.text, phys);
}

static void emit_broadcast_symbol(FunctionContext *context, const PairwiseRegs *regs, bool avx, int width,
                                  const Symbol *sym, int phys) {
    Operand src = memory_operand(sym);
    if (sym->register_name != NULL && strncmp(sym->register_name, "xmm", 3) == 0) {
        int r = atoi(sym->register_name + 3);
        if (regs->saved[r].text[0] != '\0') {
            src = regs->saved[r];
        }
    }
    emit_broadcast_operand(context, avx, width, src.text, phys);
}

static void emit_load_pair_xmm(FunctionContext *context, bool avx, const char *label, int a, int b, int phys) {
    if (b == a) {
        if (avx) {
            emit(context, "vmovddup xmm%d, qword [rsp + %s + %d]", phys, label, a * 8);
        } else {
            emit(context, "movsd xmm%d, qword [rsp + %s + %d]", phys, label, a * 8);
            emit(context, "unpcklpd xmm%d, xmm%d", phys, phys);
        }
    } else if (avx) {
        emit(context, "vmovsd xmm%d, qword [rsp + %s + %d]", phys, label, a * 8);
        emit(context, "vmovhpd xmm%d, xmm%d, qword [rsp + %s + %d]", phys, phys, label, b * 8);
    } else if (b == a + 1) {
        emit(context, "movupd xmm%d, [rsp + %s + %d]", phys, label, a * 8);
    } else {
        emit(context, "movsd xmm%d, qword [rsp + %s + %d]", phys, label, a * 8);
        emit(context, "movhpd xmm%d, qword [rsp + %s + %d]", phys, label, b * 8);
    }
}

static void emit_load_lanes(FunctionContext *context, bool avx, int width, const char *label, const int *idx,
                            int phys, int scratch_phys) {
    if (width == 2) {
        emit_load_pair_xmm(context, avx, label, idx[0], idx[1], phys);
        return;
    }
    if (idx[0] == idx[1] && idx[1] == idx[2] && idx[2] == idx[3]) {
        emit(context, "vbroadcastsd ymm%d, qword [rsp + %s + %d]", phys, label, idx[0] * 8);
        return;
    }
    emit_load_pair_xmm(context, true, label, idx[0], idx[1], phys);
    emit_load_pair_xmm(context, true, label, idx[2], idx[3], scratch_phys);
    emit(context, "vinsertf128 ymm%d, ymm%d, xmm%d, 1", phys, phys, scratch_phys);
}

static int find_free_slot(const PairwiseRegs *regs, int exclude) {
    for (int i = 0; i < PAIRWISE_REGISTERS; i++) {
        if (!regs->reg_live[i] && i != exclude) {
            return i;
        }
    }
    return 0;
}

static int named_phys_reg(const PairwiseDoubleLoop *loop, const PairwiseRegs *regs, const Expression *expr) {
    if (expr->kind != EXPRESSION_NAME) {
        return -1;
    }
    const Symbol *sym = expr->name.symbol;
    for (int i = 0; i < loop->temp_count; i++) {
        if (loop->temps[i] == sym) {
            return regs->pool[regs->temp_reg[i]];
        }
    }
    for (int i = 0; i < loop->invariant_count; i++) {
        if (loop->invariants[i] == sym) {
            return regs->pool[regs->inv_reg[i]];
        }
    }
    return -1;
}

static void emit_packed_op(FunctionContext *context, bool avx, int width, Operator op, int dst, int left, int right) {
    const char *p = reg_prefix(avx, width);
    const char *name = op == OP_ADD ? "addpd" : op == OP_SUBTRACT ? "subpd" : op == OP_MULTIPLY ? "mulpd" : "divpd";
    if (avx) {
        emit(context, "v%s %s%d, %s%d, %s%d", name, p, dst, p, left, p, right);
    } else {
        if (dst != left) {
            emit(context, "movapd xmm%d, xmm%d", dst, left);
        }
        emit(context, "%s xmm%d, xmm%d", name, dst, right);
    }
}

static void emit_expr(FunctionContext *context, const PairwiseDoubleLoop *loop, PairwiseRegs *regs,
                      const PairBatch *batch, const Expression *expr, int dst_slot) {
    int dst = regs->pool[dst_slot];
    const char *p = reg_prefix(loop->avx, batch->width);
    switch (expr->kind) {
        case EXPRESSION_DOUBLE:
            emit_broadcast_literal(context, loop->avx, batch->width, expr->double_literal, dst);
            return;
        case EXPRESSION_NAME: {
            int src = named_phys_reg(loop, regs, expr);
            if (src >= 0 && src != dst) {
                emit(context, loop->avx ? "vmovapd %s%d, %s%d" : "movapd %s%d, %s%d", p, dst, p, src);
            }
            return;
        }
        case EXPRESSION_INDEX: {
            const Symbol *base = expr->index.base->name.symbol;
            bool use_j = expr->index.index->name.symbol == loop->inner_index;
            int scratch_slot = find_free_slot(regs, dst_slot);
            emit_load_lanes(context, loop->avx, batch->width, base->label,
                            use_j ? batch->j_idx : batch->i_idx, dst, regs->pool[scratch_slot]);
            return;
        }
        case EXPRESSION_UNARY: {
            int src = named_phys_reg(loop, regs, expr->unary.operand);
            int op_reg = src;
            if (op_reg < 0) {
                emit_expr(context, loop, regs, batch, expr->unary.operand, dst_slot);
                op_reg = dst;
            }
            int scratch_slot = find_free_slot(regs, dst_slot);
            int scratch = regs->pool[scratch_slot];
            emit_broadcast_literal(context, loop->avx, batch->width, -0.0, scratch);
            if (loop->avx) {
                emit(context, "vxorpd %s%d, %s%d, %s%d", p, dst, p, op_reg, p, scratch);
            } else {
                if (dst != op_reg) {
                    emit(context, "movapd xmm%d, xmm%d", dst, op_reg);
                }
                emit(context, "xorpd xmm%d, xmm%d", dst, scratch);
            }
            return;
        }
        case EXPRESSION_CALL: {
            const Expression *arg = LIST_AT(expr->call.arguments, Expression, 0);
            int src = named_phys_reg(loop, regs, arg);
            if (src >= 0) {
                emit(context, loop->avx ? "vsqrtpd %s%d, %s%d" : "sqrtpd %s%d, %s%d", p, dst, p, src);
            } else {
                emit_expr(context, loop, regs, batch, arg, dst_slot);
                emit(context, loop->avx ? "vsqrtpd %s%d, %s%d" : "sqrtpd %s%d, %s%d", p, dst, p, dst);
            }
            return;
        }
        case EXPRESSION_BINARY: {
            int l_named = named_phys_reg(loop, regs, expr->binary.left);
            int r_named = named_phys_reg(loop, regs, expr->binary.right);
            if (l_named >= 0 && r_named >= 0) {
                emit_packed_op(context, loop->avx, batch->width, expr->binary.operator, dst, l_named, r_named);
                return;
            }
            int saved_live = regs->reg_live[dst_slot];
            regs->reg_live[dst_slot] = true;
            if (l_named >= 0 && loop->avx) {
                emit_expr(context, loop, regs, batch, expr->binary.right, dst_slot);
                emit_packed_op(context, loop->avx, batch->width, expr->binary.operator, dst, l_named, dst);
            } else if (l_named >= 0) {
                int rhs_slot = find_free_slot(regs, dst_slot);
                regs->reg_live[rhs_slot] = true;
                emit_expr(context, loop, regs, batch, expr->binary.right, rhs_slot);
                emit_packed_op(context, loop->avx, batch->width, expr->binary.operator, dst, l_named, regs->pool[rhs_slot]);
                regs->reg_live[rhs_slot] = false;
            } else if (r_named >= 0) {
                emit_expr(context, loop, regs, batch, expr->binary.left, dst_slot);
                emit_packed_op(context, loop->avx, batch->width, expr->binary.operator, dst, dst, r_named);
            } else {
                emit_expr(context, loop, regs, batch, expr->binary.left, dst_slot);
                int rhs_slot = find_free_slot(regs, dst_slot);
                regs->reg_live[rhs_slot] = true;
                emit_expr(context, loop, regs, batch, expr->binary.right, rhs_slot);
                emit_packed_op(context, loop->avx, batch->width, expr->binary.operator, dst, dst, regs->pool[rhs_slot]);
                regs->reg_live[rhs_slot] = false;
            }
            regs->reg_live[dst_slot] = saved_live;
            return;
        }
        default:
            return;
    }
}

static bool strictly_consecutive(const int *idx, int count) {
    for (int k = 1; k < count; k++) {
        if (idx[k] != idx[0] + k) {
            return false;
        }
    }
    return true;
}

static void emit_scalar_accum(FunctionContext *context, bool avx, Operator op, int acc, int src) {
    if (avx) {
        emit(context, op == OP_ADD ? "vaddsd xmm%d, xmm%d, xmm%d" : "vsubsd xmm%d, xmm%d, xmm%d", acc, acc, src);
    } else {
        emit(context, op == OP_ADD ? "addsd xmm%d, xmm%d" : "subsd xmm%d, xmm%d", acc, src);
    }
}

static void emit_write_lanes(FunctionContext *context, bool avx, const PairBatch *batch, const PairwiseWrite *write,
                             int val, int acc, int lane_tmp, int hi_tmp) {
    const int *idx = write->use_j ? batch->j_idx : batch->i_idx;
    const char *label = write->array->label;
    if (batch->active == batch->width && strictly_consecutive(idx, batch->width)) {
        const char *p = reg_prefix(avx, batch->width);
        emit(context, avx ? "vmovupd %s%d, [rsp + %s + %d]" : "movupd %s%d, [rsp + %s + %d]",
             p, acc, label, idx[0] * 8);
        emit_packed_op(context, avx, batch->width, write->op, acc, acc, val);
        emit(context, avx ? "vmovupd [rsp + %s + %d], %s%d" : "movupd [rsp + %s + %d], %s%d",
             label, idx[0] * 8, p, acc);
        return;
    }
    if (batch->active > 2) {
        emit(context, "vextractf128 xmm%d, ymm%d, 1", hi_tmp, val);
    }
    bool done[4] = {false, false, false, false};
    for (int first = 0; first < batch->active; first++) {
        if (done[first]) {
            continue;
        }
        int target = idx[first];
        emit(context, avx ? "vmovsd xmm%d, qword [rsp + %s + %d]" : "movsd xmm%d, qword [rsp + %s + %d]",
             acc, label, target * 8);
        for (int lane = first; lane < batch->active; lane++) {
            if (idx[lane] != target) {
                continue;
            }
            done[lane] = true;
            int src = val;
            if (lane == 1) {
                if (avx) {
                    emit(context, "vunpckhpd xmm%d, xmm%d, xmm%d", lane_tmp, val, val);
                } else {
                    emit(context, "movapd xmm%d, xmm%d", lane_tmp, val);
                    emit(context, "unpckhpd xmm%d, xmm%d", lane_tmp, lane_tmp);
                }
                src = lane_tmp;
            } else if (lane == 2) {
                src = hi_tmp;
            } else if (lane == 3) {
                emit(context, "vunpckhpd xmm%d, xmm%d, xmm%d", lane_tmp, hi_tmp, hi_tmp);
                src = lane_tmp;
            }
            emit_scalar_accum(context, avx, write->op, acc, src);
        }
        emit(context, avx ? "vmovsd qword [rsp + %s + %d], xmm%d" : "movsd qword [rsp + %s + %d], xmm%d",
             label, target * 8, acc);
    }
}

static void emit_batch_temps(FunctionContext *context, const PairwiseDoubleLoop *loop, PairwiseRegs *regs,
                             const PairBatch *batch, bool spill_outputs) {
    memset(regs->reg_live, 0, sizeof regs->reg_live);
    for (int i = 0; i < loop->invariant_count; i++) {
        regs->reg_live[regs->inv_reg[i]] = true;
    }
    const char *p = reg_prefix(loop->avx, batch->width);
    for (int s = 0; s < loop->temp_count; s++) {
        int dst_slot = regs->temp_reg[s];
        emit_expr(context, loop, regs, batch, loop->temp_inits[s], dst_slot);
        regs->reg_live[dst_slot] = true;
        if (spill_outputs && regs->temp_for_writes[s]) {
            emit(context, loop->avx ? "vmovupd %s, %s%d" : "movupd %s, %s%d",
                 batch->spill[s].text + 6, p, regs->pool[dst_slot]);
        }
        for (int t = 0; t <= s; t++) {
            if (regs->temp_last_use[t] == s) {
                regs->reg_live[regs->temp_reg[t]] = false;
            }
        }
    }
}

static void emit_batch_writes(FunctionContext *context, const PairwiseDoubleLoop *loop, PairwiseRegs *regs,
                              const PairBatch *batch, bool reload_inputs) {
    memset(regs->reg_live, 0, sizeof regs->reg_live);
    for (int i = 0; i < loop->invariant_count; i++) {
        regs->reg_live[regs->inv_reg[i]] = true;
    }
    const char *p = reg_prefix(loop->avx, batch->width);
    for (int t = 0; t < loop->temp_count; t++) {
        if (regs->temp_for_writes[t]) {
            int slot = regs->temp_reg[t];
            regs->reg_live[slot] = true;
            if (reload_inputs) {
                emit(context, loop->avx ? "vmovupd %s%d, %s" : "movupd %s%d, %s",
                     p, regs->pool[slot], batch->spill[t].text + 6);
            }
        }
    }
    for (int w = 0; w < loop->write_count; w++) {
        int s = loop->temp_count + w;
        const PairwiseWrite *write = &loop->writes[w];
        int val_slot = find_free_slot(regs, -1);
        regs->reg_live[val_slot] = true;
        emit_expr(context, loop, regs, batch, write->value, val_slot);
        int acc_slot = find_free_slot(regs, -1);
        regs->reg_live[acc_slot] = true;
        int lane_slot = find_free_slot(regs, -1);
        regs->reg_live[lane_slot] = true;
        int hi_slot = find_free_slot(regs, -1);
        emit_write_lanes(context, loop->avx, batch, write, regs->pool[val_slot], regs->pool[acc_slot],
                         regs->pool[lane_slot], regs->pool[hi_slot]);
        regs->reg_live[lane_slot] = false;
        regs->reg_live[acc_slot] = false;
        regs->reg_live[val_slot] = false;
        for (int t = 0; t < loop->temp_count; t++) {
            if (regs->temp_last_use[t] == s) {
                regs->reg_live[regs->temp_reg[t]] = false;
            }
        }
    }
}

static void emit_cached_array_writes(FunctionContext *context, const PairwiseDoubleLoop *loop, PairwiseRegs *regs,
                                     const PairBatch *batches, int batch_count) {
    for (int a = 0; a < loop->write_array_count; a++) {
        const Symbol *array = loop->write_arrays[a];
        memset(regs->reg_live, 0, sizeof regs->reg_live);
        int acc_phys[PAIRWISE_MAX_N];
        for (int k = 0; k < loop->n; k++) {
            regs->reg_live[k] = true;
            acc_phys[k] = regs->pool[k];
            emit(context, "vmovsd xmm%d, qword [rsp + %s + %d]", acc_phys[k], array->label, k * 8);
        }
        bool inv_needed[PAIRWISE_MAX_INVARIANTS] = {false};
        bool temp_needed[PAIRWISE_MAX_TEMPS] = {false};
        int next_slot = loop->n;
        for (int i = 0; i < loop->invariant_count; i++) {
            for (int w = 0; w < loop->write_count; w++) {
                if (loop->writes[w].array == array && expr_uses_symbol(loop->writes[w].value, loop->invariants[i])) {
                    inv_needed[i] = true;
                    regs->inv_reg[i] = next_slot++;
                    regs->reg_live[regs->inv_reg[i]] = true;
                    break;
                }
            }
        }
        for (int t = 0; t < loop->temp_count; t++) {
            for (int w = 0; w < loop->write_count; w++) {
                if (loop->writes[w].array == array && expr_uses_symbol(loop->writes[w].value, loop->temps[t])) {
                    temp_needed[t] = true;
                    regs->temp_reg[t] = next_slot++;
                    regs->reg_live[regs->temp_reg[t]] = true;
                    break;
                }
            }
        }
        int last_w = 0;
        for (int bi = 0; bi < batch_count; bi++) {
            const PairBatch *batch = &batches[bi];
            const char *p = reg_prefix(true, batch->width);
            if (batch->width != last_w) {
                for (int i = 0; i < loop->invariant_count; i++) {
                    if (inv_needed[i]) {
                        emit_broadcast_symbol(context, regs, true, batch->width, loop->invariants[i],
                                              regs->pool[regs->inv_reg[i]]);
                    }
                }
                last_w = batch->width;
            }
            for (int t = 0; t < loop->temp_count; t++) {
                if (temp_needed[t]) {
                    emit(context, "vmovupd %s%d, %s", p, regs->pool[regs->temp_reg[t]], batch->spill[t].text + 6);
                }
            }
            for (int w = 0; w < loop->write_count; w++) {
                const PairwiseWrite *write = &loop->writes[w];
                if (write->array != array) {
                    continue;
                }
                int val_slot = find_free_slot(regs, -1);
                regs->reg_live[val_slot] = true;
                emit_expr(context, loop, regs, batch, write->value, val_slot);
                int val = regs->pool[val_slot];
                int lane_slot = find_free_slot(regs, -1);
                regs->reg_live[lane_slot] = true;
                int lane_tmp = regs->pool[lane_slot];
                int hi_slot = find_free_slot(regs, -1);
                int hi_tmp = regs->pool[hi_slot];
                if (batch->active > 2) {
                    emit(context, "vextractf128 xmm%d, ymm%d, 1", hi_tmp, val);
                }
                const int *idx = write->use_j ? batch->j_idx : batch->i_idx;
                for (int lane = 0; lane < batch->active; lane++) {
                    int src = val;
                    if (lane == 1) {
                        emit(context, "vunpckhpd xmm%d, xmm%d, xmm%d", lane_tmp, val, val);
                        src = lane_tmp;
                    } else if (lane == 2) {
                        src = hi_tmp;
                    } else if (lane == 3) {
                        emit(context, "vunpckhpd xmm%d, xmm%d, xmm%d", lane_tmp, hi_tmp, hi_tmp);
                        src = lane_tmp;
                    }
                    emit_scalar_accum(context, true, write->op, acc_phys[idx[lane]], src);
                }
                regs->reg_live[lane_slot] = false;
                regs->reg_live[val_slot] = false;
            }
        }
        for (int k = 0; k < loop->n; k++) {
            emit(context, "vmovsd qword [rsp + %s + %d], xmm%d", array->label, k * 8, acc_phys[k]);
        }
    }
}

bool emit_pairwise_double_loop(FunctionContext *context, const Statement *statement) {
    PairwiseDoubleLoop loop = {.avx = context->program->zen3};
    if (!plan_pairwise_double_loop(&loop, statement)) {
        return false;
    }
    PairwiseRegs regs = {0};
    if (!plan_registers(context, &loop, &regs)) {
        return false;
    }
    int pair_i[PAIRWISE_MAX_N * PAIRWISE_MAX_N / 2];
    int pair_j[PAIRWISE_MAX_N * PAIRWISE_MAX_N / 2];
    int pair_count = 0;
    for (int i = 0; i < loop.n; i++) {
        for (int j = i + 1; j < loop.n; j++) {
            pair_i[pair_count] = i;
            pair_j[pair_count] = j;
            pair_count++;
        }
    }
    PairBatch batches[PAIRWISE_MAX_BATCHES] = {0};
    int batch_count = 0;
    bool used_ymm = false;
    int pos = 0;
    while (pos < pair_count && batch_count < PAIRWISE_MAX_BATCHES) {
        PairBatch *b = &batches[batch_count++];
        int rem = pair_count - pos;
        if (loop.avx && rem >= 4) {
            b->width = 4;
            b->active = 4;
            used_ymm = true;
        } else if (rem >= 2) {
            b->width = 2;
            b->active = 2;
        } else {
            b->width = 2;
            b->active = 1;
        }
        for (int k = 0; k < b->active; k++) {
            b->i_idx[k] = pair_i[pos + k];
            b->j_idx[k] = pair_j[pos + k];
        }
        if (b->active == 1) {
            b->i_idx[1] = b->i_idx[0];
            b->j_idx[1] = b->j_idx[0];
        }
        pos += b->active;
    }
    if (pos < pair_count) {
        return false;
    }
    for (int i = 0; i < regs.used_count; i++) {
        int phys = regs.pool[i];
        ensure_function_saved(context, phys);
        if (regs.busy[phys]) {
            Operand slot = acquire_temp(context);
            (void)acquire_temp(context);
            regs.saved[phys] = slot;
            emit(context, "movups %s, xmm%d", slot.text + 6, phys);
        }
    }
    bool pipelined = loop.avx && batch_count > 1 && loop.temp_count > 0;
    bool cache_writes = pipelined && can_cache_write_arrays(&loop);
    int spill_temps = 0;
    if (pipelined) {
        int first_spill = cache_writes ? 0 : 1;
        for (int bi = first_spill; bi < batch_count; bi++) {
            int slots = batches[bi].width;
            for (int t = 0; t < loop.temp_count; t++) {
                if (regs.temp_for_writes[t]) {
                    batches[bi].spill[t] = acquire_temp(context);
                    for (int q = 1; q < slots; q++) {
                        (void)acquire_temp(context);
                    }
                    spill_temps += slots;
                }
            }
        }
    }
    int last_inv_width = 0;
    if (cache_writes) {
        for (int bi = 0; bi < batch_count; bi++) {
            if (batches[bi].width != last_inv_width) {
                for (int i = 0; i < loop.invariant_count; i++) {
                    emit_broadcast_symbol(context, &regs, true, batches[bi].width, loop.invariants[i],
                                          regs.pool[regs.inv_reg[i]]);
                }
                last_inv_width = batches[bi].width;
            }
            emit_batch_temps(context, &loop, &regs, &batches[bi], true);
        }
        emit_cached_array_writes(context, &loop, &regs, batches, batch_count);
    } else if (pipelined) {
        for (int bi = batch_count - 1; bi >= 1; bi--) {
            if (batches[bi].width != last_inv_width) {
                for (int i = 0; i < loop.invariant_count; i++) {
                    emit_broadcast_symbol(context, &regs, true, batches[bi].width, loop.invariants[i],
                                          regs.pool[regs.inv_reg[i]]);
                }
                last_inv_width = batches[bi].width;
            }
            emit_batch_temps(context, &loop, &regs, &batches[bi], true);
        }
        if (batches[0].width != last_inv_width) {
            for (int i = 0; i < loop.invariant_count; i++) {
                emit_broadcast_symbol(context, &regs, true, batches[0].width, loop.invariants[i],
                                      regs.pool[regs.inv_reg[i]]);
            }
            last_inv_width = batches[0].width;
        }
        emit_batch_temps(context, &loop, &regs, &batches[0], false);
        emit_batch_writes(context, &loop, &regs, &batches[0], false);
        for (int bi = 1; bi < batch_count; bi++) {
            if (regs.inv_for_writes && batches[bi].width != last_inv_width) {
                for (int i = 0; i < loop.invariant_count; i++) {
                    emit_broadcast_symbol(context, &regs, true, batches[bi].width, loop.invariants[i],
                                          regs.pool[regs.inv_reg[i]]);
                }
                last_inv_width = batches[bi].width;
            }
            emit_batch_writes(context, &loop, &regs, &batches[bi], true);
        }
    } else {
        for (int bi = 0; bi < batch_count; bi++) {
            if (batches[bi].width != last_inv_width) {
                for (int i = 0; i < loop.invariant_count; i++) {
                    emit_broadcast_symbol(context, &regs, loop.avx, batches[bi].width, loop.invariants[i],
                                          regs.pool[regs.inv_reg[i]]);
                }
                last_inv_width = batches[bi].width;
            }
            emit_batch_temps(context, &loop, &regs, &batches[bi], false);
            emit_batch_writes(context, &loop, &regs, &batches[bi], false);
        }
    }
    if (used_ymm) {
        emit(context, "vzeroupper");
    }
    for (int q = 0; q < spill_temps; q++) {
        release_temp(context);
    }
    for (int i = regs.used_count - 1; i >= 0; i--) {
        int phys = regs.pool[i];
        if (regs.busy[phys]) {
            emit(context, "movups xmm%d, %s", phys, regs.saved[phys].text + 6);
            release_temp(context);
            release_temp(context);
        }
    }
    return true;
}
