#include "codegen/elf64/ppc64/ppc_internal.h"

#include <string.h>

static bool ppc_emit_call_math_time(PPCCtx *ctx, const Expression *expr) {
    const char *name = expr->call.name;
    int argc = expr->call.arguments.count;
    if (strcmp(name, "sqrt") == 0 && argc == 1) {
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_emit_cast(ctx, LIST_AT(expr->call.arguments, Expression, 0)->type, TYPE_DOUBLE);
        ppc_emit(ctx, (63u << 26) | (1u << 21) | (1u << 11) | (22u << 1));
        return true;
    }
    if ((strcmp(name, "floor") == 0 || strcmp(name, "ceil") == 0 || strcmp(name, "trunc") == 0) && argc == 1) {
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_emit_cast(ctx, LIST_AT(expr->call.arguments, Expression, 0)->type, TYPE_DOUBLE);
        uint32_t xo = strcmp(name, "floor") == 0 ? 488u : strcmp(name, "ceil") == 0 ? 456u : 424u;
        ppc_emit(ctx, (63u << 26) | (1u << 21) | (1u << 11) | (xo << 1));
        return true;
    }
    if (strcmp(name, "time__NowUnixMs") == 0 ||
        strcmp(name, "time__NowMonotonicNs") == 0 ||
        strcmp(name, "time_monotonic_ns") == 0) {
        bool is_ms = strcmp(name, "time__NowUnixMs") == 0;
        ppc_sp_alloc(ctx, 16);
        ppc_li64(ctx, PPC_A0, is_ms ? 0 : 1);
        ppc_mr(ctx, PPC_A1, PPC_SP);
        ppc_li64(ctx, PPC_R0, 246);
        ppc_syscall(ctx);
        ppc_ld(ctx, PPC_A0, PPC_SP, 0);
        ppc_ld(ctx, PPC_A1, PPC_SP, 8);
        if (is_ms) {
            ppc_li64(ctx, PPC_T1, 1000);
            ppc_mulld(ctx, PPC_A0, PPC_A0, PPC_T1);
            ppc_li64(ctx, PPC_T1, 1000000);
            ppc_divdu(ctx, PPC_A1, PPC_A1, PPC_T1);
            ppc_add(ctx, PPC_A0, PPC_A0, PPC_A1);
        } else {
            ppc_li64(ctx, PPC_T1, 1000000000ULL);
            ppc_mulld(ctx, PPC_A0, PPC_A0, PPC_T1);
            ppc_add(ctx, PPC_A0, PPC_A0, PPC_A1);
        }
        ppc_sp_free(ctx, 16);
        return true;
    }
    if (strcmp(name, "time__Sleep") == 0 && argc == 1) {
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_sp_alloc(ctx, 16);
        ppc_li64(ctx, PPC_T1, 1000);
        ppc_divdu(ctx, PPC_A1, PPC_A0, PPC_T1);
        ppc_mulld(ctx, PPC_A2, PPC_A1, PPC_T1);
        ppc_sub(ctx, PPC_A2, PPC_A0, PPC_A2);
        ppc_li64(ctx, PPC_T1, 1000000);
        ppc_mulld(ctx, PPC_A2, PPC_A2, PPC_T1);
        ppc_std(ctx, PPC_A1, PPC_SP, 0);
        ppc_std(ctx, PPC_A2, PPC_SP, 8);
        ppc_mr(ctx, PPC_A0, PPC_SP);
        ppc_li64(ctx, PPC_A1, 0);
        ppc_li64(ctx, PPC_R0, 162);
        ppc_syscall(ctx);
        ppc_sp_free(ctx, 16);
        return true;
    }
    return false;
}

static void ppc_emit_slice_and_arg(PPCCtx *ctx, const Expression *expr, bool is_fp, int rt_lbl) {
    ppc_emit_slice_value(ctx, LIST_AT(expr->call.arguments, Expression, 0));
    ppc_push_a0(ctx);
    ppc_push_reg(ctx, PPC_A1);
    ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
    if (!is_fp) { ppc_mr(ctx, PPC_A2, PPC_A0); }
    ppc_pop_a1(ctx);
    ppc_pop_a0(ctx);
    ppc_bl(ctx, rt_lbl);
}

static void ppc_emit_3_args_call(PPCCtx *ctx, const Expression *expr, int rt_lbl) {
    ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
    ppc_push_a0(ctx);
    ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
    ppc_push_a0(ctx);
    ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 2));
    ppc_mr(ctx, PPC_A2, PPC_A0);
    ppc_pop_a1(ctx);
    ppc_pop_a0(ctx);
    ppc_bl(ctx, rt_lbl);
}

bool ppc_emit_call_text(PPCCtx *ctx, const Expression *expr) {
    if (ppc_emit_call_math_time(ctx, expr) || ppc_emit_call_stdio(ctx, expr)) {
        return true;
    }
    const char *name = expr->call.name;
    int argc = expr->call.arguments.count;
    if (strcmp(name, "length") == 0 && argc == 1) {
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_bl(ctx, ctx->rt_strlen);
        return true;
    }
    if ((strcmp(name, "compare") == 0 || strcmp(name, "find_char") == 0) && argc == 2) {
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_push_a0(ctx);
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        ppc_mr(ctx, PPC_A1, PPC_A0);
        ppc_pop_a0(ctx);
        ppc_bl(ctx, strcmp(name, "compare") == 0 ? ctx->rt_strcmp : ctx->rt_find_char);
        return true;
    }
    if (strcmp(name, "copy") == 0 && argc == 2) { ppc_emit_slice_and_arg(ctx, expr, false, ctx->rt_text_copy); return true; }
    if (strcmp(name, "concat") == 0 && argc == 2) { ppc_emit_slice_and_arg(ctx, expr, false, ctx->rt_text_concat); return true; }
    if (strcmp(name, "text_find_byte") == 0 && argc == 2) { ppc_emit_slice_and_arg(ctx, expr, false, ctx->rt_find_byte); return true; }
    if (strcmp(name, "int_to_text") == 0 && argc == 2) { ppc_emit_slice_and_arg(ctx, expr, false, ctx->rt_int_to_text); return true; }
    if (strcmp(name, "ulong_to_text") == 0 && argc == 2) { ppc_emit_slice_and_arg(ctx, expr, false, ctx->rt_ulong_to_text); return true; }
    if (strcmp(name, "double_to_text") == 0 && argc == 2) { ppc_emit_slice_and_arg(ctx, expr, true, ctx->rt_double_to_text); return true; }
    if (strcmp(name, "http_find") == 0 && argc == 3) { ppc_emit_3_args_call(ctx, expr, ctx->rt_find_byte); return true; }
    if (strcmp(name, "json_ascii_end") == 0 && argc == 3) { ppc_emit_3_args_call(ctx, expr, ctx->rt_json_ascii_end); return true; }
    if (strcmp(name, "parse_int") == 0 && argc == 1) {
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_bl(ctx, ctx->rt_parse_int);
        return true;
    }
    if (strcmp(name, "parse_double") == 0 && argc == 1) {
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_bl(ctx, ctx->rt_parse_double);
        return true;
    }
    return false;
}
