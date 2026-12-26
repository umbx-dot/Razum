#include "codegen/pairwise_double_loop_internal.h"

#include <stdlib.h>
#include <string.h>

static const char *const VECTOR_NAMES[PAIRWISE_REGISTERS] = {
    "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7",
    "xmm8", "xmm9", "xmm10", "xmm11", "xmm12", "xmm13", "xmm14", "xmm15"
};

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

bool pairwise_plan_registers(const FunctionContext *context, const PairwiseDoubleLoop *loop, PairwiseRegs *regs) {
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
            if (pairwise_expr_uses_symbol(e, loop->temps[t])) {
                regs->temp_last_use[t] = s;
                if (s >= loop->temp_count) {
                    regs->temp_for_writes[t] = true;
                }
            }
        }
    }
    for (int i = 0; i < loop->invariant_count; i++) {
        for (int w = 0; w < loop->write_count; w++) {
            if (pairwise_expr_uses_symbol(loop->writes[w].value, loop->invariants[i])) {
                regs->inv_for_writes = true;
            }
        }
    }
    for (int i = 0; i < loop->invariant_count; i++) {
        regs->inv_reg[i] = alloc_reg(regs);
    }
    for (int s = 0; s < total_steps; s++) {
        const Expression *e = s < loop->temp_count ? loop->temp_inits[s] : loop->writes[s - loop->temp_count].value;
        int depth = pairwise_expr_depth(loop, e);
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
    if (pairwise_can_cache_write_arrays(loop)) {
        for (int a = 0; a < loop->write_array_count; a++) {
            int need = pairwise_array_write_regs_needed(loop, loop->write_arrays[a]);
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

void pairwise_ensure_function_saved(FunctionContext *context, int phys) {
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
