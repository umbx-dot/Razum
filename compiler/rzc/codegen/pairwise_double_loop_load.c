#include "codegen/pairwise_double_loop_internal.h"

#include <stdlib.h>
#include <string.h>

const char *pairwise_reg_prefix(bool avx, int width) {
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

void pairwise_broadcast_literal(FunctionContext *context, bool avx, int width, double value, int phys) {
    const char *p = pairwise_reg_prefix(avx, width);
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

void pairwise_broadcast_symbol(FunctionContext *context, const PairwiseRegs *regs, bool avx, int width,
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
    } else if (avx && b == a + 1) {
        emit(context, "vmovupd xmm%d, [rsp + %s + %d]", phys, label, a * 8);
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

void pairwise_load_lanes(FunctionContext *context, bool avx, int width, const char *label, const int *idx,
                         int phys, int scratch_phys) {
    if (width == 2) {
        emit_load_pair_xmm(context, avx, label, idx[0], idx[1], phys);
        return;
    }
    if (idx[0] == idx[1] && idx[1] == idx[2] && idx[2] == idx[3]) {
        emit(context, "vbroadcastsd ymm%d, qword [rsp + %s + %d]", phys, label, idx[0] * 8);
        return;
    }
    if (idx[1] == idx[0] + 1 && idx[2] == idx[0] + 2 && idx[3] == idx[0] + 3) {
        emit(context, "vmovupd ymm%d, [rsp + %s + %d]", phys, label, idx[0] * 8);
        return;
    }
    emit_load_pair_xmm(context, true, label, idx[0], idx[1], phys);
    emit_load_pair_xmm(context, true, label, idx[2], idx[3], scratch_phys);
    emit(context, "vinsertf128 ymm%d, ymm%d, xmm%d, 1", phys, phys, scratch_phys);
}

int pairwise_find_free_slot(const PairwiseRegs *regs, int exclude) {
    for (int i = 0; i < PAIRWISE_REGISTERS; i++) {
        if (!regs->reg_live[i] && i != exclude) {
            return i;
        }
    }
    return 0;
}

int pairwise_named_phys_reg(const PairwiseDoubleLoop *loop, const PairwiseRegs *regs, const Expression *expr) {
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
