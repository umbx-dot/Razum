#include "codegen/codegen.h"

#include <stdlib.h>

#include "analysis/analysis.h"
#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"
#endif

static const char *const SAVED_REGISTERS[] = {"rbx", "rsi", "rdi", "r12", "r13", "r14", "r15"};
enum { SAVED_REGISTER_COUNT = sizeof SAVED_REGISTERS / sizeof SAVED_REGISTERS[0] };
static const char *const SAVED_VECTORS[] = {"xmm6", "xmm7", "xmm8", "xmm9", "xmm10", "xmm11", "xmm12", "xmm13", "xmm14", "xmm15"};
enum { SAVED_VECTOR_COUNT = sizeof SAVED_VECTORS / sizeof SAVED_VECTORS[0] };

typedef struct {
    LiveInterval *owner;
    bool active;
} RegSlot;

static int cmp_interval(const void *a, const void *b) {
    const LiveInterval *x = a;
    const LiveInterval *y = b;
    if (x->start != y->start) {
        return x->start < y->start ? -1 : 1;
    }
    if (x->pinned != y->pinned) {
        return x->pinned ? -1 : 1;
    }
    if (x->weight != y->weight) {
        return x->weight > y->weight ? -1 : 1;
    }
    return 0;
}

static void record_saved_reg(FunctionContext *context, bool is_float, int slot, const char *name) {
    if (is_float) {
        if (slot >= context->saved_vector_count) {
            for (int i = context->saved_vector_count; i <= slot; i++) {
                context->saved_vectors[i] = SAVED_VECTORS[i];
            }
            context->saved_vector_count = slot + 1;
        }
    } else {
        if (slot >= context->saved_count) {
            for (int i = context->saved_count; i <= slot; i++) {
                context->saved_registers[i] = SAVED_REGISTERS[i];
            }
            context->saved_count = slot + 1;
        }
    }
    (void)name;
}

static void linear_scan_bank(FunctionContext *context, LiveInterval *intervals, int count,
                             bool is_float, const char *const *regs, int reg_count) {
#ifdef RAZUM_NATIVE_FRONTEND
    int bank_idx[128];
    int32_t starts[128];
    int32_t ends[128];
    int32_t weights[128];
    int32_t pinned[128];
    int32_t slots_out[128];
    int n = 0;
    for (int i = 0; i < count && n < 128; i++) {
        if (intervals[i].is_float == is_float && intervals[i].start >= 0) {
            bank_idx[n] = i;
            starts[n] = intervals[i].start;
            ends[n] = intervals[i].end;
            weights[n] = intervals[i].weight;
            pinned[n] = intervals[i].pinned ? 1 : 0;
            n++;
        }
    }
    if (n > 0) {
        NativeRegallocRequest req = {
            .count = n, .reg_count = reg_count, .starts = starts, .ends = ends,
            .weights = weights, .pinned = pinned, .out_slot = slots_out,
        };
        int used = rzc_regalloc_bank(&req);
        for (int i = 0; i < n; i++) {
            int s = slots_out[i];
            if (s >= 0 && s < reg_count) {
                intervals[bank_idx[i]].symbol->register_name = regs[s];
            }
        }
        if (used > 0) {
            record_saved_reg(context, is_float, used - 1, regs[used - 1]);
        }
        return;
    }
#endif
    RegSlot slots[16] = {0};
    for (int i = 0; i < count; i++) {
        LiveInterval *cur = &intervals[i];
        if (cur->is_float != is_float || cur->start < 0) {
            continue;
        }
        int free_slot = -1;
        for (int r = 0; r < reg_count; r++) {
            if (slots[r].active && slots[r].owner->end < cur->start) {
                slots[r].active = false;
                slots[r].owner = NULL;
            }
            if (!slots[r].active && free_slot < 0) {
                free_slot = r;
            }
        }
        if (free_slot >= 0) {
            slots[free_slot].active = true;
            slots[free_slot].owner = cur;
            cur->symbol->register_name = regs[free_slot];
            record_saved_reg(context, is_float, free_slot, regs[free_slot]);
            continue;
        }
        if (cur->weight == 0) {
            continue;
        }
        int victim = -1;
        for (int r = 0; r < reg_count; r++) {
            if (slots[r].owner->pinned) {
                continue;
            }
            if (victim < 0 || slots[r].owner->weight < slots[victim].owner->weight ||
                (slots[r].owner->weight == slots[victim].owner->weight &&
                 slots[r].owner->end > slots[victim].owner->end)) {
                victim = r;
            }
        }
        if (victim >= 0 && cur->weight > 2 * slots[victim].owner->weight) {
            slots[victim].owner->symbol->register_name = NULL;
            slots[victim].owner = cur;
            cur->symbol->register_name = regs[victim];
        }
    }
}

void assign_registers(FunctionContext *context) {
    Function *function = context->function;
    if (!context->program->optimize || contains_asm(function->body)) {
        return;
    }
    int total = function->parameters.count + function->locals.count;
    if (total <= 0) {
        return;
    }
    LiveInterval stack_buf[128];
    LiveInterval *intervals = total <= 128 ? stack_buf : malloc((size_t)total * sizeof *intervals);
    int count = compute_live_intervals(function, intervals, total);
    qsort(intervals, (size_t)count, sizeof *intervals, cmp_interval);
    linear_scan_bank(context, intervals, count, false, SAVED_REGISTERS, SAVED_REGISTER_COUNT);
    linear_scan_bank(context, intervals, count, true, SAVED_VECTORS, SAVED_VECTOR_COUNT);
    if (intervals != stack_buf) {
        free(intervals);
    }
}

const char *reserve_loop_vector(FunctionContext *context, int index) {
    int slot = context->loop_vector_base + index;
    if (slot >= SAVED_VECTOR_COUNT) {
        return NULL;
    }
    context->saved_vectors[slot] = SAVED_VECTORS[slot];
    if (context->saved_vector_count <= slot) {
        context->saved_vector_count = slot + 1;
    }
    return SAVED_VECTORS[slot];
}
