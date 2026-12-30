#include "codegen/elf64/sparc64/s64_internal.h"

#include <string.h>

static void s64_load_2_args(S64Ctx *ctx, const Expression *expr) {
    s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
    s64_push(ctx, S_O0);
    s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
    s64_mov(ctx, S_O1, S_O0);
    s64_pop(ctx, S_O0);
}

static void s64_load_3_args(S64Ctx *ctx, const Expression *expr) {
    s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
    s64_push(ctx, S_O0);
    s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
    s64_push(ctx, S_O0);
    s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 2));
    s64_mov(ctx, S_O2, S_O0);
    s64_pop(ctx, S_O1);
    s64_pop(ctx, S_O0);
}

static void s64_emit_cas_loop(S64Ctx *ctx, bool is_word, bool return_bool) {
    if (is_word) { s64_sh_i(ctx, 0x26u, S_O1, S_O1, 0); }
    s64_membar(ctx);
    s64_mov(ctx, S_G2, S_O2);
    s64_cas(ctx, !is_word, S_O0, S_O1, S_G2);
    s64_membar(ctx);
    if (return_bool) {
        s64_alu_r(ctx, 0x14u, S_G0, S_G2, S_O1);
        s64_li64(ctx, S_O0, 1);
        s64_bpcc(ctx, 0x01u, 3);
        s64_nop(ctx);
        s64_li64(ctx, S_O0, 0);
    } else {
        s64_mov(ctx, S_O0, S_G2);
        if (is_word) { s64_sh_i(ctx, 0x27u, S_O0, S_O0, 0); }
    }
}

static void s64_emit_amo(S64Ctx *ctx, bool is_word, bool is_add) {
    int loop = s64_new_label(ctx);
    s64_membar(ctx);
    s64_bind_label(ctx, loop);
    if (is_word) { s64_ld_i(ctx, 0x00u, S_G2, S_O0, 0); }
    else { s64_ldx(ctx, S_G2, S_O0, 0); }
    if (is_add) { s64_alu_r(ctx, 0x00u, S_G3, S_G2, S_O1); }
    else { s64_mov(ctx, S_G3, S_O1); }
    s64_cas(ctx, !is_word, S_O0, S_G2, S_G3);
    s64_bcmp(ctx, 0x09u, S_G3, S_G2, loop);
    s64_membar(ctx);
    s64_mov(ctx, S_O0, S_G2);
}

bool s64_emit_call_atomic(S64Ctx *ctx, const Expression *expr) {
    const char *name = expr->call.name;
    if (name == NULL) { return false; }
    int argc = expr->call.arguments.count;
    if (strcmp(name, "atomic_load") == 0 && argc == 1) {
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s64_ldx(ctx, S_O0, S_O0, 0);
        s64_membar(ctx);
        return true;
    }
    if (strcmp(name, "atomic_store") == 0 && argc == 2) {
        s64_load_2_args(ctx, expr);
        s64_membar(ctx);
        s64_stx(ctx, S_O1, S_O0, 0);
        s64_membar(ctx);
        return true;
    }
    if (strcmp(name, "atomic_add") == 0 && argc == 2) {
        s64_load_2_args(ctx, expr);
        s64_emit_amo(ctx, false, true);
        return true;
    }
    if (strcmp(name, "atomic_exchange") == 0 && argc == 2) {
        s64_load_2_args(ctx, expr);
        s64_emit_amo(ctx, false, false);
        return true;
    }
    if (strcmp(name, "atomic_compare_exchange") == 0 && argc == 3) {
        s64_load_3_args(ctx, expr);
        s64_emit_cas_loop(ctx, false, true);
        return true;
    }
    if (strcmp(name, "atomic_pause") == 0) {
        s64_membar(ctx);
        return true;
    }
    if (strcmp(name, "futex_load") == 0 && argc == 1) {
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s64_ld_i(ctx, 0x08u, S_O0, S_O0, 0);
        s64_membar(ctx);
        return true;
    }
    if (strcmp(name, "futex_exchange") == 0 && argc == 2) {
        s64_load_2_args(ctx, expr);
        s64_emit_amo(ctx, true, false);
        s64_sh_i(ctx, 0x27u, S_O0, S_O0, 0);
        return true;
    }
    if (strcmp(name, "futex_compare_exchange") == 0 && argc == 3) {
        s64_load_3_args(ctx, expr);
        s64_emit_cas_loop(ctx, true, false);
        return true;
    }
    if (strcmp(name, "futex_begin_wait") == 0 && argc == 1) {
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s64_li64(ctx, S_O1, 0x100000000ULL);
        s64_emit_amo(ctx, false, true);
        s64_sh_i(ctx, 0x27u, S_O0, S_O0, 0);
        return true;
    }
    if (strcmp(name, "futex_end_wait") == 0 && argc == 1) {
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s64_alu_i(ctx, 0x00u, S_O0, S_O0, 4);
        s64_li64(ctx, S_O1, (uint64_t)-1);
        s64_emit_amo(ctx, true, true);
        return true;
    }
    if (strcmp(name, "futex_advance_if_waiting") == 0 && argc == 1) {
        int no_wait = s64_new_label(ctx), done = s64_new_label(ctx);
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s64_ld_i(ctx, 0x08u, S_G2, S_O0, 4);
        s64_bcmp(ctx, 0x01u, S_G2, S_G0, no_wait);
        s64_li64(ctx, S_O1, 1);
        s64_emit_amo(ctx, true, true);
        s64_li64(ctx, S_O0, 1);
        s64_b(ctx, done);
        s64_bind_label(ctx, no_wait);
        s64_li64(ctx, S_O0, 0);
        s64_bind_label(ctx, done);
        return true;
    }
    if (strcmp(name, "thread_clone") == 0 && argc == 3) {
        int done = s64_new_label(ctx);
        s64_load_3_args(ctx, expr);
        s64_alu_i(ctx, 0x04u, S_O1, S_O1, 192);
        s64_stx(ctx, S_O2, S_O1, 176);
        s64_stx(ctx, S_O0, S_O1, 184);
        s64_li64(ctx, S_G2, S64_BIAS);
        s64_alu_r(ctx, 0x04u, S_O1, S_O1, S_G2);
        s64_li64(ctx, S_O0, 0x10F00ULL);
        s64_li64(ctx, S_O2, 0);
        s64_li64(ctx, S_O3, 0);
        s64_li64(ctx, S_O4, 0);
        s64_li64(ctx, S_G1, S64_SYS_CLONE);
        s64_syscall(ctx);
        s64_bcond_zero(ctx, false, done);
        s64_ldx(ctx, S_G1, S_SP, S64_BIAS + 176);
        s64_ldx(ctx, S_O0, S_SP, S64_BIAS + 184);
        s64_jmpl_reg(ctx, S_G1, S_O7);
        s64_li64(ctx, S_O0, 0);
        s64_li64(ctx, S_G1, S64_SYS_EXIT);
        s64_syscall(ctx);
        s64_bind_label(ctx, done);
        return true;
    }
    if ((strcmp(name, "__rz_go_spawn") == 0 || strcmp(name, "__rz_coro_spawn") == 0) && argc == 2) {
        s64_load_2_args(ctx, expr);
        s64_call(ctx, ctx->rt_go_spawn);
        return true;
    }
    return false;
}
