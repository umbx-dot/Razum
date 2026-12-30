#include "codegen/elf64/ppc64/ppc_internal.h"

#include <string.h>

static void ppc_emit_llsc_op(PPCCtx *ctx, bool is_word, bool is_add) {
    int loop = ppc_new_label(ctx);
    ppc_emit(ctx, 0x7C2004ACu);
    ppc_bind_label(ctx, loop);
    ppc_emit(ctx, (31u << 26) | (PPC_T0 << 21) | (PPC_A0 << 11) | ((is_word ? 20u : 84u) << 1));
    if (is_add) {
        ppc_add(ctx, PPC_T1, PPC_T0, PPC_A1);
    } else {
        ppc_mr(ctx, PPC_T1, PPC_A1);
    }
    ppc_emit(ctx, (31u << 26) | (PPC_T1 << 21) | (PPC_A0 << 11) | ((is_word ? 150u : 214u) << 1) | 1u);
    ppc_bcond(ctx, 2, false, loop);
    ppc_emit(ctx, 0x7C0004ACu);
    ppc_mr(ctx, PPC_A0, PPC_T0);
    if (is_word) {
        ppc_emit(ctx, (31u << 26) | (PPC_A0 << 21) | (PPC_A0 << 16) | (986u << 1));
    }
}

static void ppc_emit_cas_loop(PPCCtx *ctx, bool is_word, bool return_bool) {
    int loop = ppc_new_label(ctx);
    int fail = ppc_new_label(ctx);
    int done = ppc_new_label(ctx);
    if (is_word) {
        ppc_emit(ctx, (30u << 26) | (PPC_A1 << 21) | (PPC_A1 << 16) | (1u << 5));
    }
    ppc_bind_label(ctx, loop);
    ppc_emit(ctx, (31u << 26) | (PPC_T0 << 21) | (PPC_A0 << 11) | ((is_word ? 20u : 84u) << 1));
    ppc_cmpd(ctx, PPC_T0, PPC_A1);
    ppc_bcond(ctx, 2, false, fail);
    ppc_emit(ctx, (31u << 26) | (PPC_A2 << 21) | (PPC_A0 << 11) | ((is_word ? 150u : 214u) << 1) | 1u);
    ppc_bcond(ctx, 2, false, loop);
    ppc_emit(ctx, 0x7C0004ACu);
    if (return_bool) { ppc_li64(ctx, PPC_A0, 1); }
    else { ppc_mr(ctx, PPC_A0, PPC_T0); }
    ppc_b(ctx, done);
    ppc_bind_label(ctx, fail);
    ppc_emit(ctx, 0x7C0004ACu);
    if (return_bool) { ppc_li64(ctx, PPC_A0, 0); }
    else { ppc_mr(ctx, PPC_A0, PPC_T0); }
    ppc_bind_label(ctx, done);
    if (is_word && !return_bool) {
        ppc_emit(ctx, (31u << 26) | (PPC_A0 << 21) | (PPC_A0 << 16) | (986u << 1));
    }
}

static void ppc_load_3_args(PPCCtx *ctx, const Expression *expr) {
    ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
    ppc_push_a0(ctx);
    ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
    ppc_push_a0(ctx);
    ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 2));
    ppc_mr(ctx, PPC_A2, PPC_A0);
    ppc_pop_a1(ctx);
    ppc_pop_a0(ctx);
}

static void ppc_load_2_args(PPCCtx *ctx, const Expression *expr) {
    ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
    ppc_push_a0(ctx);
    ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
    ppc_mr(ctx, PPC_A1, PPC_A0);
    ppc_pop_a0(ctx);
}

bool ppc_emit_call_atomic(PPCCtx *ctx, const Expression *expr) {
    const char *name = expr->call.name;
    if (name == NULL) {
        return false;
    }
    int argc = expr->call.arguments.count;
    if (strcmp(name, "atomic_load") == 0 && argc == 1) {
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_ld(ctx, PPC_A0, PPC_A0, 0);
        ppc_emit(ctx, 0x7C0004ACu);
        return true;
    }
    if (strcmp(name, "atomic_store") == 0 && argc == 2) {
        ppc_load_2_args(ctx, expr);
        ppc_emit(ctx, 0x7C0004ACu);
        ppc_std(ctx, PPC_A1, PPC_A0, 0);
        ppc_emit(ctx, 0x7C0004ACu);
        return true;
    }
    if (strcmp(name, "atomic_add") == 0 && argc == 2) {
        ppc_load_2_args(ctx, expr);
        ppc_emit_llsc_op(ctx, false, true);
        return true;
    }
    if (strcmp(name, "atomic_exchange") == 0 && argc == 2) {
        ppc_load_2_args(ctx, expr);
        ppc_emit_llsc_op(ctx, false, false);
        return true;
    }
    if (strcmp(name, "atomic_compare_exchange") == 0 && argc == 3) {
        ppc_load_3_args(ctx, expr);
        ppc_emit_cas_loop(ctx, false, true);
        return true;
    }
    if (strcmp(name, "atomic_pause") == 0) {
        ppc_emit(ctx, 0x7F7BDB78u);
        return true;
    }
    if (strcmp(name, "futex_load") == 0 && argc == 1) {
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_emit(ctx, (58u << 26) | (PPC_A0 << 21) | (PPC_A0 << 16) | 2u);
        ppc_emit(ctx, 0x7C0004ACu);
        return true;
    }
    if (strcmp(name, "futex_exchange") == 0 && argc == 2) {
        ppc_load_2_args(ctx, expr);
        ppc_emit_llsc_op(ctx, true, false);
        return true;
    }
    if (strcmp(name, "futex_compare_exchange") == 0 && argc == 3) {
        ppc_load_3_args(ctx, expr);
        ppc_emit_cas_loop(ctx, true, false);
        return true;
    }
    if (strcmp(name, "futex_begin_wait") == 0 && argc == 1) {
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_li64(ctx, PPC_A1, 0x100000000ULL);
        ppc_emit_llsc_op(ctx, false, true);
        ppc_emit(ctx, (31u << 26) | (PPC_A0 << 21) | (PPC_A0 << 16) | (986u << 1));
        return true;
    }
    if (strcmp(name, "futex_end_wait") == 0 && argc == 1) {
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_addi(ctx, PPC_A0, PPC_A0, 4);
        ppc_li64(ctx, PPC_A1, (uint64_t)-1);
        ppc_emit_llsc_op(ctx, true, true);
        return true;
    }
    if (strcmp(name, "futex_advance_if_waiting") == 0 && argc == 1) {
        int no_wait = ppc_new_label(ctx);
        int done = ppc_new_label(ctx);
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_emit(ctx, (32u << 26) | (PPC_T0 << 21) | (PPC_A0 << 16) | 4u);
        ppc_cmpdi(ctx, PPC_T0, 0);
        ppc_bcond(ctx, 2, true, no_wait);
        ppc_li64(ctx, PPC_A1, 1);
        ppc_emit_llsc_op(ctx, true, true);
        ppc_li64(ctx, PPC_A0, 1);
        ppc_b(ctx, done);
        ppc_bind_label(ctx, no_wait);
        ppc_li64(ctx, PPC_A0, 0);
        ppc_bind_label(ctx, done);
        return true;
    }
    if (strcmp(name, "thread_clone") == 0 && argc == 3) {
        int done = ppc_new_label(ctx);
        ppc_load_3_args(ctx, expr);
        ppc_addi(ctx, PPC_T0, PPC_A0, -16);
        ppc_std(ctx, PPC_A1, PPC_T0, 0);
        ppc_std(ctx, PPC_A2, PPC_T0, 8);
        ppc_mr(ctx, PPC_A1, PPC_T0);
        ppc_li64(ctx, PPC_A0, 0x10F00ULL);
        ppc_li64(ctx, PPC_A2, 0);
        ppc_li64(ctx, PPC_A3, 0);
        ppc_li64(ctx, PPC_A4, 0);
        ppc_li64(ctx, PPC_R0, 120);
        ppc_syscall(ctx);
        ppc_bcond_zero(ctx, false, done);
        ppc_ld(ctx, PPC_T1, PPC_SP, 0);
        ppc_ld(ctx, PPC_A0, PPC_SP, 8);
        ppc_sp_free(ctx, 16);
        ppc_emit(ctx, (31u << 26) | (PPC_T1 << 21) | 0x000903A6u);
        ppc_emit(ctx, 0x4E800421u);
        ppc_li64(ctx, PPC_A0, 0);
        ppc_li64(ctx, PPC_R0, 1);
        ppc_syscall(ctx);
        ppc_bind_label(ctx, done);
        return true;
    }
    if ((strcmp(name, "__rz_go_spawn") == 0 || strcmp(name, "__rz_coro_spawn") == 0) && argc == 2) {
        ppc_load_2_args(ctx, expr);
        ppc_bl(ctx, ctx->rt_go_spawn);
        return true;
    }
    return false;
}
