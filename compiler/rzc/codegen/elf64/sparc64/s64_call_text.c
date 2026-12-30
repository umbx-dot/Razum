#include "codegen/elf64/sparc64/s64_internal.h"

#include <string.h>

static bool s64_emit_call_math_time(S64Ctx *ctx, const Expression *expr) {
    const char *name = expr->call.name;
    int argc = expr->call.arguments.count;
    if (strcmp(name, "sqrt") == 0 && argc == 1) {
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s64_emit_cast(ctx, LIST_AT(expr->call.arguments, Expression, 0)->type, TYPE_DOUBLE);
        s64_fp1(ctx, SF_RES, 0, 0x2Au, SF_RES);
        return true;
    }
    if ((strcmp(name, "floor") == 0 || strcmp(name, "ceil") == 0 || strcmp(name, "trunc") == 0) && argc == 1) {
        int done = s64_new_label(ctx);
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s64_emit_cast(ctx, LIST_AT(expr->call.arguments, Expression, 0)->type, TYPE_DOUBLE);
        s64_f_to_x(ctx, S_G2, SF_RES);
        s64_x_to_f(ctx, SF_TMP, S_G2);
        if (strcmp(name, "floor") == 0) {
            s64_fp2(ctx, SF_TMP, 0x52u, SF_RES);
            s64_b4(&ctx->code, (0xDu << 25) | (5u << 22) | (1u << 19) | 3u);
            s64_nop(ctx);
            s64_alu_i(ctx, 0x04u, S_G2, S_G2, 1);
        } else if (strcmp(name, "ceil") == 0) {
            s64_fp2(ctx, SF_TMP, 0x52u, SF_RES);
            s64_b4(&ctx->code, (0xBu << 25) | (5u << 22) | (1u << 19) | 3u);
            s64_nop(ctx);
            s64_alu_i(ctx, 0x00u, S_G2, S_G2, 1);
        }
        s64_bind_label(ctx, done);
        s64_x_to_f(ctx, SF_RES, S_G2);
        return true;
    }
    if (strcmp(name, "time__NowUnixMs") == 0 ||
        strcmp(name, "time__NowMonotonicNs") == 0 ||
        strcmp(name, "time_monotonic_ns") == 0) {
        bool is_ms = strcmp(name, "time__NowUnixMs") == 0;
        s64_alu_i(ctx, 0x04u, S_SP, S_SP, 16);
        s64_li64(ctx, S_O0, is_ms ? 0 : 1);
        s64_sp_addr(ctx, S_O1, 0);
        s64_li64(ctx, S_G1, S64_SYS_CLOCK_GETTIME);
        s64_syscall(ctx);
        s64_ldx(ctx, S_O0, S_SP, S64_BIAS);
        s64_ldx(ctx, S_G2, S_SP, S64_BIAS + 8);
        if (is_ms) {
            s64_li64(ctx, S_G3, 1000);
            s64_alu_r(ctx, 0x09u, S_O0, S_O0, S_G3);
            s64_li64(ctx, S_G3, 1000000);
            s64_alu_r(ctx, 0x0Du, S_G2, S_G2, S_G3);
            s64_alu_r(ctx, 0x00u, S_O0, S_O0, S_G2);
        } else {
            s64_li64(ctx, S_G3, 1000000000ULL);
            s64_alu_r(ctx, 0x09u, S_O0, S_O0, S_G3);
            s64_alu_r(ctx, 0x00u, S_O0, S_O0, S_G2);
        }
        s64_alu_i(ctx, 0x00u, S_SP, S_SP, 16);
        return true;
    }
    if (strcmp(name, "time__Sleep") == 0 && argc == 1) {
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s64_alu_i(ctx, 0x04u, S_SP, S_SP, 16);
        s64_li64(ctx, S_G2, 1000);
        s64_alu_r(ctx, 0x0Du, S_G3, S_O0, S_G2);
        s64_alu_r(ctx, 0x09u, S_G4, S_G3, S_G2);
        s64_alu_r(ctx, 0x04u, S_G4, S_O0, S_G4);
        s64_li64(ctx, S_G2, 1000000);
        s64_alu_r(ctx, 0x09u, S_G4, S_G4, S_G2);
        s64_stx(ctx, S_G3, S_SP, S64_BIAS);
        s64_stx(ctx, S_G4, S_SP, S64_BIAS + 8);
        s64_sp_addr(ctx, S_O0, 0);
        s64_li64(ctx, S_O1, 0);
        s64_li64(ctx, S_G1, S64_SYS_NANOSLEEP);
        s64_syscall(ctx);
        s64_alu_i(ctx, 0x00u, S_SP, S_SP, 16);
        return true;
    }
    return false;
}

static void s64_emit_slice_and_arg(S64Ctx *ctx, const Expression *expr, bool is_fp, int rt_lbl) {
    s64_emit_slice_value(ctx, LIST_AT(expr->call.arguments, Expression, 0));
    s64_push(ctx, S_O0);
    s64_push(ctx, S_O1);
    s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
    if (!is_fp) { s64_mov(ctx, S_O2, S_O0); }
    s64_pop(ctx, S_O1);
    s64_pop(ctx, S_O0);
    s64_call(ctx, rt_lbl);
}

static void s64_emit_3_args_call(S64Ctx *ctx, const Expression *expr, int rt_lbl) {
    s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
    s64_push(ctx, S_O0);
    s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
    s64_push(ctx, S_O0);
    s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 2));
    s64_mov(ctx, S_O2, S_O0);
    s64_pop(ctx, S_O1);
    s64_pop(ctx, S_O0);
    s64_call(ctx, rt_lbl);
}

bool s64_emit_call_text(S64Ctx *ctx, const Expression *expr) {
    if (s64_emit_call_math_time(ctx, expr) || s64_emit_call_stdio(ctx, expr)) { return true; }
    const char *name = expr->call.name;
    int argc = expr->call.arguments.count;
    if (strcmp(name, "length") == 0 && argc == 1) {
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s64_call(ctx, ctx->rt_strlen);
        return true;
    }
    if ((strcmp(name, "compare") == 0 || strcmp(name, "find_char") == 0) && argc == 2) {
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s64_push(ctx, S_O0);
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        s64_mov(ctx, S_O1, S_O0);
        s64_pop(ctx, S_O0);
        s64_call(ctx, strcmp(name, "compare") == 0 ? ctx->rt_strcmp : ctx->rt_find_char);
        return true;
    }
    if (strcmp(name, "copy") == 0 && argc == 2) { s64_emit_slice_and_arg(ctx, expr, false, ctx->rt_text_copy); return true; }
    if (strcmp(name, "concat") == 0 && argc == 2) { s64_emit_slice_and_arg(ctx, expr, false, ctx->rt_text_concat); return true; }
    if (strcmp(name, "text_find_byte") == 0 && argc == 2) { s64_emit_slice_and_arg(ctx, expr, false, ctx->rt_find_byte); return true; }
    if (strcmp(name, "int_to_text") == 0 && argc == 2) { s64_emit_slice_and_arg(ctx, expr, false, ctx->rt_int_to_text); return true; }
    if (strcmp(name, "ulong_to_text") == 0 && argc == 2) { s64_emit_slice_and_arg(ctx, expr, false, ctx->rt_ulong_to_text); return true; }
    if (strcmp(name, "double_to_text") == 0 && argc == 2) { s64_emit_slice_and_arg(ctx, expr, true, ctx->rt_double_to_text); return true; }
    if (strcmp(name, "http_find") == 0 && argc == 3) { s64_emit_3_args_call(ctx, expr, ctx->rt_find_byte); return true; }
    if (strcmp(name, "json_ascii_end") == 0 && argc == 3) { s64_emit_3_args_call(ctx, expr, ctx->rt_json_ascii_end); return true; }
    if (strcmp(name, "parse_int") == 0 && argc == 1) {
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s64_call(ctx, ctx->rt_parse_int);
        return true;
    }
    if (strcmp(name, "parse_double") == 0 && argc == 1) {
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s64_call(ctx, ctx->rt_parse_double);
        return true;
    }
    return false;
}
