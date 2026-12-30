#include "codegen/elf64/mips64/m64_internal.h"

#include <string.h>

static bool m64_emit_call_math_time(M64Ctx *ctx, const Expression *expr) {
    const char *name = expr->call.name;
    int argc = expr->call.arguments.count;
    if (strcmp(name, "sqrt") == 0 && argc == 1) {
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        m64_emit_cast(ctx, LIST_AT(expr->call.arguments, Expression, 0)->type, TYPE_DOUBLE);
        m64_fp_op(ctx, 0x11u, 0, MF_RES, MF_RES, 0x04u);
        return true;
    }
    if ((strcmp(name, "floor") == 0 || strcmp(name, "ceil") == 0 || strcmp(name, "trunc") == 0) && argc == 1) {
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        m64_emit_cast(ctx, LIST_AT(expr->call.arguments, Expression, 0)->type, TYPE_DOUBLE);
        uint8_t fn = strcmp(name, "floor") == 0 ? 0x0Bu :
                     strcmp(name, "ceil") == 0 ? 0x0Au : 0x09u;
        m64_fp_op(ctx, 0x11u, 0, MF_RES, MF_TMP, fn);
        m64_fp_op(ctx, 0x15u, 0, MF_TMP, MF_RES, 0x21u);
        return true;
    }
    if (strcmp(name, "time__NowUnixMs") == 0 ||
        strcmp(name, "time__NowMonotonicNs") == 0 ||
        strcmp(name, "time_monotonic_ns") == 0) {
        bool is_ms = strcmp(name, "time__NowUnixMs") == 0;
        m64_daddiu(ctx, M_SP, M_SP, -16);
        m64_li64(ctx, M_A0, is_ms ? 0 : 1);
        m64_mov(ctx, M_A1, M_SP);
        m64_li64(ctx, M_V0, M64_SYS_CLOCK_GETTIME);
        m64_syscall(ctx);
        m64_ld(ctx, M_V0, M_SP, 0);
        m64_ld(ctx, M_T0, M_SP, 8);
        if (is_ms) {
            m64_li64(ctx, M_T1, 1000);
            m64_r(ctx, M_V0, M_T1, 0, 0, 0x1Cu);
            m64_r(ctx, 0, 0, M_V0, 0, 0x12u);
            m64_li64(ctx, M_T1, 1000000);
            m64_r(ctx, M_T0, M_T1, 0, 0, 0x1Fu);
            m64_r(ctx, 0, 0, M_T0, 0, 0x12u);
            m64_daddu(ctx, M_V0, M_V0, M_T0);
        } else {
            m64_li64(ctx, M_T1, 1000000000ULL);
            m64_r(ctx, M_V0, M_T1, 0, 0, 0x1Cu);
            m64_r(ctx, 0, 0, M_V0, 0, 0x12u);
            m64_daddu(ctx, M_V0, M_V0, M_T0);
        }
        m64_daddiu(ctx, M_SP, M_SP, 16);
        return true;
    }
    if (strcmp(name, "time__Sleep") == 0 && argc == 1) {
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        m64_daddiu(ctx, M_SP, M_SP, -16);
        m64_li64(ctx, M_T0, 1000);
        m64_r(ctx, M_V0, M_T0, 0, 0, 0x1Fu);
        m64_r(ctx, 0, 0, M_T1, 0, 0x12u);
        m64_r(ctx, 0, 0, M_T2, 0, 0x10u);
        m64_li64(ctx, M_T0, 1000000);
        m64_r(ctx, M_T2, M_T0, 0, 0, 0x1Cu);
        m64_r(ctx, 0, 0, M_T2, 0, 0x12u);
        m64_sd(ctx, M_T1, M_SP, 0);
        m64_sd(ctx, M_T2, M_SP, 8);
        m64_mov(ctx, M_A0, M_SP);
        m64_li64(ctx, M_A1, 0);
        m64_li64(ctx, M_V0, M64_SYS_NANOSLEEP);
        m64_syscall(ctx);
        m64_daddiu(ctx, M_SP, M_SP, 16);
        return true;
    }
    return false;
}

static void m64_emit_slice_and_arg(M64Ctx *ctx, const Expression *expr, bool is_fp, int rt_lbl) {
    m64_emit_slice_value(ctx, LIST_AT(expr->call.arguments, Expression, 0));
    m64_push(ctx, M_V0);
    m64_push(ctx, M_V1);
    m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
    if (!is_fp) { m64_mov(ctx, M_A2, M_V0); }
    m64_pop(ctx, M_A1);
    m64_pop(ctx, M_A0);
    m64_jal(ctx, rt_lbl);
}

static void m64_emit_3_args_call(M64Ctx *ctx, const Expression *expr, int rt_lbl) {
    m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
    m64_push(ctx, M_V0);
    m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
    m64_push(ctx, M_V0);
    m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 2));
    m64_mov(ctx, M_A2, M_V0);
    m64_pop(ctx, M_A1);
    m64_pop(ctx, M_A0);
    m64_jal(ctx, rt_lbl);
}

bool m64_emit_call_text(M64Ctx *ctx, const Expression *expr) {
    if (m64_emit_call_math_time(ctx, expr) || m64_emit_call_stdio(ctx, expr)) { return true; }
    const char *name = expr->call.name;
    int argc = expr->call.arguments.count;
    if (strcmp(name, "length") == 0 && argc == 1) {
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        m64_mov(ctx, M_A0, M_V0);
        m64_jal(ctx, ctx->rt_strlen);
        return true;
    }
    if ((strcmp(name, "compare") == 0 || strcmp(name, "find_char") == 0) && argc == 2) {
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        m64_push(ctx, M_V0);
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        m64_mov(ctx, M_A1, M_V0);
        m64_pop(ctx, M_A0);
        m64_jal(ctx, strcmp(name, "compare") == 0 ? ctx->rt_strcmp : ctx->rt_find_char);
        return true;
    }
    if (strcmp(name, "copy") == 0 && argc == 2) { m64_emit_slice_and_arg(ctx, expr, false, ctx->rt_text_copy); return true; }
    if (strcmp(name, "concat") == 0 && argc == 2) { m64_emit_slice_and_arg(ctx, expr, false, ctx->rt_text_concat); return true; }
    if (strcmp(name, "text_find_byte") == 0 && argc == 2) { m64_emit_slice_and_arg(ctx, expr, false, ctx->rt_find_byte); return true; }
    if (strcmp(name, "int_to_text") == 0 && argc == 2) { m64_emit_slice_and_arg(ctx, expr, false, ctx->rt_int_to_text); return true; }
    if (strcmp(name, "ulong_to_text") == 0 && argc == 2) { m64_emit_slice_and_arg(ctx, expr, false, ctx->rt_ulong_to_text); return true; }
    if (strcmp(name, "double_to_text") == 0 && argc == 2) { m64_emit_slice_and_arg(ctx, expr, true, ctx->rt_double_to_text); return true; }
    if (strcmp(name, "http_find") == 0 && argc == 3) { m64_emit_3_args_call(ctx, expr, ctx->rt_find_byte); return true; }
    if (strcmp(name, "json_ascii_end") == 0 && argc == 3) { m64_emit_3_args_call(ctx, expr, ctx->rt_json_ascii_end); return true; }
    if (strcmp(name, "parse_int") == 0 && argc == 1) {
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        m64_mov(ctx, M_A0, M_V0);
        m64_jal(ctx, ctx->rt_parse_int);
        return true;
    }
    if (strcmp(name, "parse_double") == 0 && argc == 1) {
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        m64_mov(ctx, M_A0, M_V0);
        m64_jal(ctx, ctx->rt_parse_double);
        return true;
    }
    return false;
}
