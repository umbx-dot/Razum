#include "codegen/elf64/loong64/la64_internal.h"

#include <string.h>

static void la64_emit_cas_loop(LA64Ctx *ctx, bool is_word, bool return_bool) {
    TextBuffer *c = &ctx->code;
    int loop = la64_new_label(ctx);
    int fail = la64_new_label(ctx);
    int done = la64_new_label(ctx);
    if (is_word) {
        la64_b4(c, 0x004080A5u);
    }
    la64_bind_label(ctx, loop);
    la64_b4(c, is_word ? 0x2000008Cu : 0x2200008Cu);
    la64_b4(c, 0x58000985u);
    la64_b(ctx, fail);
    la64_b4(c, 0x001500CDu);
    la64_b4(c, is_word ? 0x2100008Du : 0x2300008Du);
    la64_b4(c, 0x5C0009A0u);
    la64_b(ctx, loop);
    la64_b4(c, 0x38720000u);
    if (return_bool) {
        la64_b4(c, 0x03800404u);
    } else {
        la64_b4(c, 0x00150184u);
    }
    la64_b(ctx, done);
    la64_bind_label(ctx, fail);
    la64_b4(c, 0x38720000u);
    if (return_bool) {
        la64_b4(c, 0x00150004u);
    } else {
        la64_b4(c, 0x00150184u);
    }
    la64_bind_label(ctx, done);
}

static void la64_load_3_args(LA64Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
    la64_push_a0(c);
    la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
    la64_push_a0(c);
    la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 2));
    la64_b4(c, 0x00150086u);
    la64_pop_a1(c);
    la64_pop_a0(c);
}

static void la64_load_2_args(LA64Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
    la64_push_a0(c);
    la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
    la64_b4(c, 0x00150085u);
    la64_pop_a0(c);
}

bool la64_emit_call_atomic(LA64Ctx *ctx, const Expression *expr) {
    const char *name = expr->call.name;
    if (name == NULL) {
        return false;
    }
    TextBuffer *c = &ctx->code;
    int argc = expr->call.arguments.count;
    if (strcmp(name, "atomic_load") == 0 && argc == 1) {
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        la64_b4(c, 0x28C00084u);
        la64_b4(c, 0x38720000u);
        return true;
    }
    if (strcmp(name, "atomic_store") == 0 && argc == 2) {
        la64_load_2_args(ctx, expr);
        la64_b4(c, 0x38699480u);
        return true;
    }
    if (strcmp(name, "atomic_add") == 0 && argc == 2) {
        la64_load_2_args(ctx, expr);
        la64_b4(c, 0x386A948Eu);
        la64_b4(c, 0x001095C4u);
        return true;
    }
    if (strcmp(name, "atomic_exchange") == 0 && argc == 2) {
        la64_load_2_args(ctx, expr);
        la64_b4(c, 0x3869948Eu);
        la64_b4(c, 0x001501C4u);
        return true;
    }
    if (strcmp(name, "atomic_compare_exchange") == 0 && argc == 3) {
        la64_load_3_args(ctx, expr);
        la64_emit_cas_loop(ctx, false, true);
        return true;
    }
    if (strcmp(name, "atomic_pause") == 0) {
        la64_b4(c, 0x38720000u);
        return true;
    }
    if (strcmp(name, "futex_load") == 0 && argc == 1) {
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        la64_b4(c, 0x28800084u);
        la64_b4(c, 0x38720000u);
        return true;
    }
    if (strcmp(name, "futex_exchange") == 0 && argc == 2) {
        la64_load_2_args(ctx, expr);
        la64_b4(c, 0x3869148Eu);
        la64_b4(c, 0x004081C4u);
        return true;
    }
    if (strcmp(name, "futex_compare_exchange") == 0 && argc == 3) {
        la64_load_3_args(ctx, expr);
        la64_emit_cas_loop(ctx, true, false);
        return true;
    }
    if (strcmp(name, "futex_begin_wait") == 0 && argc == 1) {
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        la64_li64(c, 5, 0x100000000ULL);
        la64_b4(c, 0x386A948Eu);
        la64_b4(c, 0x004081C4u);
        return true;
    }
    if (strcmp(name, "futex_end_wait") == 0 && argc == 1) {
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        la64_b4(c, 0x02C0108Cu);
        la64_b4(c, 0x02BFFC0Du);
        la64_b4(c, 0x386A3580u);
        return true;
    }
    if (strcmp(name, "futex_advance_if_waiting") == 0 && argc == 1) {
        int no_wait = la64_new_label(ctx);
        int done = la64_new_label(ctx);
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        la64_b4(c, 0x2880108Cu);
        la64_b4(c, 0x5C000980u);
        la64_b(ctx, no_wait);
        la64_b4(c, 0x0280040Du);
        la64_b4(c, 0x386A3480u);
        la64_b4(c, 0x03800404u);
        la64_b(ctx, done);
        la64_bind_label(ctx, no_wait);
        la64_b4(c, 0x00150004u);
        la64_bind_label(ctx, done);
        return true;
    }
    if (strcmp(name, "thread_clone") == 0 && argc == 3) {
        int done = la64_new_label(ctx);
        la64_load_3_args(ctx, expr);
        la64_b4(c, 0x02FFC085u);
        la64_b4(c, 0x29C000A6u);
        la64_b4(c, 0x29C020A4u);
        la64_b4(c, 0x28C020A4u);
        la64_li64(c, 12, 0x10F00ULL);
        la64_b4(c, 0x00150184u);
        la64_li64(c, 6, 0);
        la64_li64(c, 7, 0);
        la64_li64(c, 8, 0);
        la64_li64(c, 11, 220);
        la64_b4(c, 0x002B0000u);
        la64_b4(c, 0x58000880u);
        la64_b(ctx, done);
        la64_b4(c, 0x28C0006Cu);
        la64_b4(c, 0x28C02064u);
        la64_b4(c, 0x02C04063u);
        la64_b4(c, 0x4C000181u);
        la64_li64(c, 4, 0);
        la64_li64(c, 11, 93);
        la64_b4(c, 0x002B0000u);
        la64_bind_label(ctx, done);
        return true;
    }
    if ((strcmp(name, "__rz_go_spawn") == 0 || strcmp(name, "__rz_coro_spawn") == 0) && argc == 2) {
        la64_load_2_args(ctx, expr);
        la64_bl(ctx, ctx->rt_go_spawn);
        return true;
    }
    return false;
}
