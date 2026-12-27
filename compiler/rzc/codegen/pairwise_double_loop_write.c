#include "codegen/pairwise_double_loop_internal.h"

#include <string.h>

static bool strictly_consecutive(const int *idx, int count) {
    for (int k = 1; k < count; k++) {
        if (idx[k] != idx[0] + k) {
            return false;
        }
    }
    return true;
}

void pairwise_emit_scalar_accum(FunctionContext *context, bool avx, Operator op, int acc, int src) {
    if (avx) {
        emit(context, op == OP_ADD ? "vaddsd xmm%d, xmm%d, xmm%d" : "vsubsd xmm%d, xmm%d, xmm%d", acc, acc, src);
    } else {
        emit(context, op == OP_ADD ? "addsd xmm%d, xmm%d" : "subsd xmm%d, xmm%d", acc, src);
    }
}

static bool all_same_idx(const int *idx, int count) {
    for (int k = 1; k < count; k++) {
        if (idx[k] != idx[0]) {
            return false;
        }
    }
    return count > 1;
}

static bool try_emit_consecutive_fma(FunctionContext *context, const PairwiseDoubleLoop *loop, const PairwiseRegs *regs,
                                     const PairBatch *batch, const PairwiseWrite *write, int acc) {
    if (!loop->avx || batch->active != batch->width) {
        return false;
    }
    const int *idx = write->use_j ? batch->j_idx : batch->i_idx;
    if (!strictly_consecutive(idx, batch->width)) {
        return false;
    }
    const Expression *v = write->value;
    if (v->kind != EXPRESSION_BINARY || v->binary.operator != OP_MULTIPLY) {
        return false;
    }
    int l = pairwise_named_phys_reg(loop, regs, v->binary.left);
    int r = pairwise_named_phys_reg(loop, regs, v->binary.right);
    if (l < 0 || r < 0) {
        return false;
    }
    const char *p = pairwise_reg_prefix(true, batch->width);
    const char *label = write->array->label;
    emit(context, "vmovupd %s%d, [rsp + %s + %d]", p, acc, label, idx[0] * 8);
    emit(context, "%s %s%d, %s%d, %s%d", write->op == OP_ADD ? "vfmadd231pd" : "vfnmadd231pd", p, acc, p, l, p, r);
    emit(context, "vmovupd [rsp + %s + %d], %s%d", label, idx[0] * 8, p, acc);
    return true;
}

static void emit_write_lanes(FunctionContext *context, bool avx, const PairBatch *batch, const PairwiseWrite *write,
                             int val, int acc, int lane_tmp, int hi_tmp) {
    const int *idx = write->use_j ? batch->j_idx : batch->i_idx;
    const char *label = write->array->label;
    if (batch->active == batch->width && strictly_consecutive(idx, batch->width)) {
        const char *p = pairwise_reg_prefix(avx, batch->width);
        emit(context, avx ? "vmovupd %s%d, [rsp + %s + %d]" : "movupd %s%d, [rsp + %s + %d]",
             p, acc, label, idx[0] * 8);
        pairwise_emit_packed_op(context, avx, batch->width, write->op, acc, acc, val);
        emit(context, avx ? "vmovupd [rsp + %s + %d], %s%d" : "movupd [rsp + %s + %d], %s%d",
             label, idx[0] * 8, p, acc);
        return;
    }
    if (avx && all_same_idx(idx, batch->active)) {
        emit(context, "vmovsd xmm%d, qword [rsp + %s + %d]", acc, label, idx[0] * 8);
        if (batch->active == 4) {
            emit(context, "vextractf128 xmm%d, ymm%d, 1", hi_tmp, val);
            emit(context, "vaddpd xmm%d, xmm%d, xmm%d", lane_tmp, val, hi_tmp);
            emit(context, "vunpckhpd xmm%d, xmm%d, xmm%d", hi_tmp, lane_tmp, lane_tmp);
            emit(context, "vaddsd xmm%d, xmm%d, xmm%d", lane_tmp, lane_tmp, hi_tmp);
            pairwise_emit_scalar_accum(context, true, write->op, acc, lane_tmp);
        } else {
            emit(context, "vunpckhpd xmm%d, xmm%d, xmm%d", lane_tmp, val, val);
            emit(context, "vaddsd xmm%d, xmm%d, xmm%d", lane_tmp, val, lane_tmp);
            pairwise_emit_scalar_accum(context, true, write->op, acc, lane_tmp);
        }
        emit(context, "vmovsd qword [rsp + %s + %d], xmm%d", label, idx[0] * 8, acc);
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
            pairwise_emit_scalar_accum(context, avx, write->op, acc, src);
        }
        emit(context, avx ? "vmovsd qword [rsp + %s + %d], xmm%d" : "movsd qword [rsp + %s + %d], xmm%d",
             label, target * 8, acc);
    }
}

void pairwise_emit_batch_temps(FunctionContext *context, const PairwiseDoubleLoop *loop, PairwiseRegs *regs,
                               const PairBatch *batch, bool spill_outputs) {
    memset(regs->reg_live, 0, sizeof regs->reg_live);
    for (int i = 0; i < loop->invariant_count; i++) {
        regs->reg_live[regs->inv_reg[i]] = true;
    }
    const char *p = pairwise_reg_prefix(loop->avx, batch->width);
    for (int s = 0; s < loop->temp_count; s++) {
        int dst_slot = regs->temp_reg[s];
        pairwise_emit_expr(context, loop, regs, batch, loop->temp_inits[s], dst_slot);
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

void pairwise_emit_batch_writes(FunctionContext *context, const PairwiseDoubleLoop *loop, PairwiseRegs *regs,
                                const PairBatch *batch, bool reload_inputs) {
    memset(regs->reg_live, 0, sizeof regs->reg_live);
    for (int i = 0; i < loop->invariant_count; i++) {
        regs->reg_live[regs->inv_reg[i]] = true;
    }
    const char *p = pairwise_reg_prefix(loop->avx, batch->width);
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
        int val_slot = pairwise_find_free_slot(regs, -1);
        regs->reg_live[val_slot] = true;
        if (!try_emit_consecutive_fma(context, loop, regs, batch, write, regs->pool[val_slot])) {
            pairwise_emit_expr(context, loop, regs, batch, write->value, val_slot);
            int acc_slot = pairwise_find_free_slot(regs, -1);
            regs->reg_live[acc_slot] = true;
            int lane_slot = pairwise_find_free_slot(regs, -1);
            regs->reg_live[lane_slot] = true;
            int hi_slot = pairwise_find_free_slot(regs, -1);
            emit_write_lanes(context, loop->avx, batch, write, regs->pool[val_slot], regs->pool[acc_slot],
                             regs->pool[lane_slot], regs->pool[hi_slot]);
            regs->reg_live[lane_slot] = false;
            regs->reg_live[acc_slot] = false;
        }
        regs->reg_live[val_slot] = false;
        for (int t = 0; t < loop->temp_count; t++) {
            if (regs->temp_last_use[t] == s) {
                regs->reg_live[regs->temp_reg[t]] = false;
            }
        }
    }
}
