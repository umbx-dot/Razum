#include "codegen/pairwise_double_loop_internal.h"

#include <string.h>

void pairwise_emit_cached_array_writes(FunctionContext *context, const PairwiseDoubleLoop *loop, PairwiseRegs *regs,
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
                if (loop->writes[w].array == array &&
                    pairwise_expr_uses_symbol(loop->writes[w].value, loop->invariants[i])) {
                    inv_needed[i] = true;
                    regs->inv_reg[i] = next_slot++;
                    regs->reg_live[regs->inv_reg[i]] = true;
                    break;
                }
            }
        }
        for (int t = 0; t < loop->temp_count; t++) {
            for (int w = 0; w < loop->write_count; w++) {
                if (loop->writes[w].array == array &&
                    pairwise_expr_uses_symbol(loop->writes[w].value, loop->temps[t])) {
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
            const char *p = pairwise_reg_prefix(true, batch->width);
            if (batch->width != last_w) {
                for (int i = 0; i < loop->invariant_count; i++) {
                    if (inv_needed[i]) {
                        pairwise_broadcast_symbol(context, regs, true, batch->width, loop->invariants[i],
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
                int val_slot = pairwise_find_free_slot(regs, -1);
                regs->reg_live[val_slot] = true;
                pairwise_emit_expr(context, loop, regs, batch, write->value, val_slot);
                int val = regs->pool[val_slot];
                int lane_slot = pairwise_find_free_slot(regs, -1);
                regs->reg_live[lane_slot] = true;
                int lane_tmp = regs->pool[lane_slot];
                int hi_slot = pairwise_find_free_slot(regs, -1);
                int hi_tmp = regs->pool[hi_slot];
                const int *idx = write->use_j ? batch->j_idx : batch->i_idx;
                bool all_same = batch->active > 1;
                for (int lane = 1; lane < batch->active; lane++) {
                    if (idx[lane] != idx[0]) {
                        all_same = false;
                        break;
                    }
                }
                if (all_same && batch->active == 4) {
                    emit(context, "vextractf128 xmm%d, ymm%d, 1", hi_tmp, val);
                    emit(context, "vaddpd xmm%d, xmm%d, xmm%d", lane_tmp, val, hi_tmp);
                    emit(context, "vunpckhpd xmm%d, xmm%d, xmm%d", hi_tmp, lane_tmp, lane_tmp);
                    emit(context, "vaddsd xmm%d, xmm%d, xmm%d", lane_tmp, lane_tmp, hi_tmp);
                    pairwise_emit_scalar_accum(context, true, write->op, acc_phys[idx[0]], lane_tmp);
                } else if (all_same && batch->active == 2) {
                    emit(context, "vunpckhpd xmm%d, xmm%d, xmm%d", lane_tmp, val, val);
                    emit(context, "vaddsd xmm%d, xmm%d, xmm%d", lane_tmp, val, lane_tmp);
                    pairwise_emit_scalar_accum(context, true, write->op, acc_phys[idx[0]], lane_tmp);
                } else {
                    if (batch->active > 2) {
                        emit(context, "vextractf128 xmm%d, ymm%d, 1", hi_tmp, val);
                    }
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
                        pairwise_emit_scalar_accum(context, true, write->op, acc_phys[idx[lane]], src);
                    }
                }
                regs->reg_live[lane_slot] = false;
                regs->reg_live[val_slot] = false;
            }
        }
        int k = 0;
        if (loop->n >= 5 && (loop->n % 4) == 1) {
            emit(context, "vmovsd qword [rsp + %s + 0], xmm%d", array->label, acc_phys[0]);
            k = 1;
        }
        while (k + 4 <= loop->n) {
            emit(context, "vunpcklpd xmm%d, xmm%d, xmm%d", acc_phys[k], acc_phys[k], acc_phys[k + 1]);
            emit(context, "vunpcklpd xmm%d, xmm%d, xmm%d", acc_phys[k + 2], acc_phys[k + 2], acc_phys[k + 3]);
            emit(context, "vinsertf128 ymm%d, ymm%d, xmm%d, 1", acc_phys[k], acc_phys[k], acc_phys[k + 2]);
            emit(context, "vmovupd [rsp + %s + %d], ymm%d", array->label, k * 8, acc_phys[k]);
            k += 4;
        }
        while (k < loop->n) {
            emit(context, "vmovsd qword [rsp + %s + %d], xmm%d", array->label, k * 8, acc_phys[k]);
            k++;
        }
    }
}
