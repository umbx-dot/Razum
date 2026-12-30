#include "codegen/elf64/mips64/m64_internal.h"

#include <string.h>

static void m64_emit_ll(M64Ctx *ctx, bool is_word, uint8_t rt, uint8_t base) {
    m64_i(ctx, is_word ? 0x30u : 0x34u, base, rt, 0);
}

static void m64_emit_sc(M64Ctx *ctx, bool is_word, uint8_t rt, uint8_t base) {
    m64_i(ctx, is_word ? 0x38u : 0x3Cu, base, rt, 0);
}

static void m64_emit_cas_loop(M64Ctx *ctx, bool is_word, bool return_bool) {
    int loop = m64_new_label(ctx);
    int fail = m64_new_label(ctx);
    int done = m64_new_label(ctx);
    if (is_word) { m64_r(ctx, 0, M_A1, M_A1, 0, 0x00u); }
    m64_sync(ctx);
    m64_bind_label(ctx, loop);
    m64_emit_ll(ctx, is_word, M_T0, M_A0);
    m64_bcmp(ctx, 0x05u, M_T0, M_A1, fail);
    m64_mov(ctx, M_T1, M_A2);
    m64_emit_sc(ctx, is_word, M_T1, M_A0);
    m64_bcmp(ctx, 0x04u, M_T1, M_ZERO, loop);
    m64_sync(ctx);
    if (return_bool) { m64_li64(ctx, M_V0, 1); }
    else { m64_mov(ctx, M_V0, M_T0); }
    m64_b(ctx, done);
    m64_bind_label(ctx, fail);
    m64_sync(ctx);
    if (return_bool) { m64_li64(ctx, M_V0, 0); }
    else { m64_mov(ctx, M_V0, M_T0); }
    m64_bind_label(ctx, done);
}

static void m64_load_2_args(M64Ctx *ctx, const Expression *expr) {
    m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
    m64_push(ctx, M_V0);
    m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
    m64_mov(ctx, M_A1, M_V0);
    m64_pop(ctx, M_A0);
}

static void m64_load_3_args(M64Ctx *ctx, const Expression *expr) {
    m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
    m64_push(ctx, M_V0);
    m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
    m64_push(ctx, M_V0);
    m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 2));
    m64_mov(ctx, M_A2, M_V0);
    m64_pop(ctx, M_A1);
    m64_pop(ctx, M_A0);
}

static void m64_emit_amo(M64Ctx *ctx, bool is_word, bool is_add) {
    int loop = m64_new_label(ctx);
    m64_sync(ctx);
    m64_bind_label(ctx, loop);
    m64_emit_ll(ctx, is_word, M_T0, M_A0);
    if (is_add) { m64_daddu(ctx, M_T1, M_T0, M_A1); }
    else { m64_mov(ctx, M_T1, M_A1); }
    m64_emit_sc(ctx, is_word, M_T1, M_A0);
    m64_bcmp(ctx, 0x04u, M_T1, M_ZERO, loop);
    m64_sync(ctx);
    m64_mov(ctx, M_V0, M_T0);
}

bool m64_emit_call_atomic(M64Ctx *ctx, const Expression *expr) {
    const char *name = expr->call.name;
    if (name == NULL) { return false; }
    int argc = expr->call.arguments.count;
    if (strcmp(name, "atomic_load") == 0 && argc == 1) {
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        m64_ld(ctx, M_V0, M_V0, 0);
        m64_sync(ctx);
        return true;
    }
    if (strcmp(name, "atomic_store") == 0 && argc == 2) {
        m64_load_2_args(ctx, expr);
        m64_sync(ctx);
        m64_sd(ctx, M_A1, M_A0, 0);
        m64_sync(ctx);
        return true;
    }
    if (strcmp(name, "atomic_add") == 0 && argc == 2) {
        m64_load_2_args(ctx, expr);
        m64_emit_amo(ctx, false, true);
        return true;
    }
    if (strcmp(name, "atomic_exchange") == 0 && argc == 2) {
        m64_load_2_args(ctx, expr);
        m64_emit_amo(ctx, false, false);
        return true;
    }
    if (strcmp(name, "atomic_compare_exchange") == 0 && argc == 3) {
        m64_load_3_args(ctx, expr);
        m64_emit_cas_loop(ctx, false, true);
        return true;
    }
    if (strcmp(name, "atomic_pause") == 0) {
        m64_sync(ctx);
        return true;
    }
    if (strcmp(name, "futex_load") == 0 && argc == 1) {
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        m64_lw(ctx, M_V0, M_V0, 0);
        m64_sync(ctx);
        return true;
    }
    if (strcmp(name, "futex_exchange") == 0 && argc == 2) {
        m64_load_2_args(ctx, expr);
        m64_emit_amo(ctx, true, false);
        m64_r(ctx, 0, M_V0, M_V0, 0, 0x00u);
        return true;
    }
    if (strcmp(name, "futex_compare_exchange") == 0 && argc == 3) {
        m64_load_3_args(ctx, expr);
        m64_emit_cas_loop(ctx, true, false);
        return true;
    }
    if (strcmp(name, "futex_begin_wait") == 0 && argc == 1) {
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        m64_mov(ctx, M_A0, M_V0);
        m64_li64(ctx, M_A1, 0x100000000ULL);
        m64_emit_amo(ctx, false, true);
        m64_r(ctx, 0, M_V0, M_V0, 0, 0x00u);
        return true;
    }
    if (strcmp(name, "futex_end_wait") == 0 && argc == 1) {
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        m64_daddiu(ctx, M_A0, M_V0, 4);
        m64_li64(ctx, M_A1, (uint64_t)-1);
        m64_emit_amo(ctx, true, true);
        return true;
    }
    if (strcmp(name, "futex_advance_if_waiting") == 0 && argc == 1) {
        int no_wait = m64_new_label(ctx), done = m64_new_label(ctx);
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        m64_mov(ctx, M_A0, M_V0);
        m64_lw(ctx, M_T0, M_A0, 4);
        m64_bcmp(ctx, 0x04u, M_T0, M_ZERO, no_wait);
        m64_li64(ctx, M_A1, 1);
        m64_emit_amo(ctx, true, true);
        m64_li64(ctx, M_V0, 1);
        m64_b(ctx, done);
        m64_bind_label(ctx, no_wait);
        m64_li64(ctx, M_V0, 0);
        m64_bind_label(ctx, done);
        return true;
    }
    if (strcmp(name, "thread_clone") == 0 && argc == 3) {
        int done = m64_new_label(ctx);
        m64_load_3_args(ctx, expr);
        m64_daddiu(ctx, M_A1, M_A1, -16);
        m64_sd(ctx, M_A2, M_A1, 0);
        m64_sd(ctx, M_A0, M_A1, 8);
        m64_li64(ctx, M_A0, 0x10F00ULL);
        m64_li64(ctx, M_A2, 0);
        m64_li64(ctx, M_A3, 0);
        m64_li64(ctx, M_A4, 0);
        m64_li64(ctx, M_V0, M64_SYS_CLONE);
        m64_syscall(ctx);
        m64_bcond_zero(ctx, false, done);
        m64_ld(ctx, M_T9, M_SP, 0);
        m64_ld(ctx, M_A0, M_SP, 8);
        m64_daddiu(ctx, M_SP, M_SP, 16);
        m64_jalr(ctx, M_T9);
        m64_li64(ctx, M_A0, 0);
        m64_li64(ctx, M_V0, M64_SYS_EXIT);
        m64_syscall(ctx);
        m64_bind_label(ctx, done);
        return true;
    }
    if ((strcmp(name, "__rz_go_spawn") == 0 || strcmp(name, "__rz_coro_spawn") == 0) && argc == 2) {
        m64_load_2_args(ctx, expr);
        m64_jal(ctx, ctx->rt_go_spawn);
        return true;
    }
    return false;
}
