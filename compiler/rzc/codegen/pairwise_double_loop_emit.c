#include "codegen/pairwise_double_loop_internal.h"

static void broadcast_invariants(FunctionContext *context, const PairwiseDoubleLoop *loop, const PairwiseRegs *regs,
                                 bool avx, int width, int *last_inv_width) {
    if (width != *last_inv_width) {
        for (int i = 0; i < loop->invariant_count; i++) {
            pairwise_broadcast_symbol(context, regs, avx, width, loop->invariants[i],
                                      regs->pool[regs->inv_reg[i]]);
        }
        *last_inv_width = width;
    }
}

static bool build_batches(const PairwiseDoubleLoop *loop, PairBatch *batches, int *batch_count, bool *used_ymm) {
    int pair_i[PAIRWISE_MAX_N * PAIRWISE_MAX_N / 2];
    int pair_j[PAIRWISE_MAX_N * PAIRWISE_MAX_N / 2];
    int pair_count = 0;
    for (int i = 0; i < loop->n; i++) {
        for (int j = i + 1; j < loop->n; j++) {
            pair_i[pair_count] = i;
            pair_j[pair_count] = j;
            pair_count++;
        }
    }
    int count = 0;
    int pos = 0;
    while (pos < pair_count && count < PAIRWISE_MAX_BATCHES) {
        PairBatch *b = &batches[count++];
        int rem = pair_count - pos;
        if (loop->avx && rem >= 4) {
            b->width = 4;
            b->active = 4;
            *used_ymm = true;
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
    *batch_count = count;
    return pos >= pair_count;
}

bool emit_pairwise_double_loop(FunctionContext *context, const Statement *statement) {
    PairwiseDoubleLoop loop = {.avx = context->program->zen3};
    if (!plan_pairwise_double_loop(&loop, statement)) {
        return false;
    }
    PairwiseRegs regs = {0};
    if (!pairwise_plan_registers(context, &loop, &regs)) {
        return false;
    }
    PairBatch batches[PAIRWISE_MAX_BATCHES] = {0};
    int batch_count = 0;
    bool used_ymm = false;
    if (!build_batches(&loop, batches, &batch_count, &used_ymm)) {
        return false;
    }
    for (int i = 0; i < regs.used_count; i++) {
        int phys = regs.pool[i];
        pairwise_ensure_function_saved(context, phys);
        if (regs.busy[phys]) {
            Operand slot = acquire_temp(context);
            (void)acquire_temp(context);
            regs.saved[phys] = slot;
            emit(context, "movups %s, xmm%d", slot.text + 6, phys);
        }
    }
    bool pipelined = loop.avx && batch_count > 1 && loop.temp_count > 0;
    bool cache_writes = pipelined && pairwise_can_cache_write_arrays(&loop);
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
            broadcast_invariants(context, &loop, &regs, true, batches[bi].width, &last_inv_width);
            pairwise_emit_batch_temps(context, &loop, &regs, &batches[bi], true);
        }
        pairwise_emit_cached_array_writes(context, &loop, &regs, batches, batch_count);
    } else if (pipelined) {
        for (int bi = batch_count - 1; bi >= 1; bi--) {
            broadcast_invariants(context, &loop, &regs, true, batches[bi].width, &last_inv_width);
            pairwise_emit_batch_temps(context, &loop, &regs, &batches[bi], true);
        }
        broadcast_invariants(context, &loop, &regs, true, batches[0].width, &last_inv_width);
        pairwise_emit_batch_temps(context, &loop, &regs, &batches[0], false);
        pairwise_emit_batch_writes(context, &loop, &regs, &batches[0], false);
        for (int bi = 1; bi < batch_count; bi++) {
            if (regs.inv_for_writes) {
                broadcast_invariants(context, &loop, &regs, true, batches[bi].width, &last_inv_width);
            }
            pairwise_emit_batch_writes(context, &loop, &regs, &batches[bi], true);
        }
    } else {
        for (int bi = 0; bi < batch_count; bi++) {
            broadcast_invariants(context, &loop, &regs, loop.avx, batches[bi].width, &last_inv_width);
            pairwise_emit_batch_temps(context, &loop, &regs, &batches[bi], false);
            pairwise_emit_batch_writes(context, &loop, &regs, &batches[bi], false);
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
