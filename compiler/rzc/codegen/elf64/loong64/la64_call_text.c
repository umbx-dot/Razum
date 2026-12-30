#include "codegen/elf64/loong64/la64_internal.h"

#include <string.h>

static bool la64_emit_call_math_time(LA64Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    const char *name = expr->call.name;
    int argc = expr->call.arguments.count;
    if (strcmp(name, "sqrt") == 0 && argc == 1) {
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        la64_emit_cast(ctx, LIST_AT(expr->call.arguments, Expression, 0)->type, TYPE_DOUBLE);
        la64_b4(c, 0x01144800u);
        return true;
    }
    if ((strcmp(name, "floor") == 0 || strcmp(name, "ceil") == 0 || strcmp(name, "trunc") == 0) && argc == 1) {
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        la64_emit_cast(ctx, LIST_AT(expr->call.arguments, Expression, 0)->type, TYPE_DOUBLE);
        uint32_t op = strcmp(name, "floor") == 0 ? 0x011A2801u :
                      strcmp(name, "ceil") == 0 ? 0x011A6801u : 0x011AA801u;
        la64_b4(c, op);
        la64_b4(c, 0x011D2820u);
        return true;
    }
    if (strcmp(name, "time__NowUnixMs") == 0 ||
        strcmp(name, "time__NowMonotonicNs") == 0 ||
        strcmp(name, "time_monotonic_ns") == 0) {
        bool is_ms = strcmp(name, "time__NowUnixMs") == 0;
        la64_b4(c, 0x02FFC063u);
        la64_li64(c, 4, is_ms ? 0 : 1);
        la64_b4(c, 0x00150065u);
        la64_li64(c, 11, 113);
        la64_b4(c, 0x002B0000u);
        la64_b4(c, 0x28C00064u);
        la64_b4(c, 0x28C02065u);
        if (is_ms) {
            la64_li64(c, 12, 1000);
            la64_b4(c, 0x001DB084u);
            la64_li64(c, 12, 1000000);
            la64_b4(c, 0x002330A5u);
            la64_b4(c, 0x00109484u);
        } else {
            la64_li64(c, 12, 1000000000ULL);
            la64_b4(c, 0x001DB084u);
            la64_b4(c, 0x00109484u);
        }
        la64_b4(c, 0x02C04063u);
        return true;
    }
    if (strcmp(name, "time__Sleep") == 0 && argc == 1) {
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        la64_b4(c, 0x02FFC063u);
        la64_li64(c, 12, 1000);
        la64_b4(c, 0x00233085u);
        la64_b4(c, 0x0023B086u);
        la64_li64(c, 12, 1000000);
        la64_b4(c, 0x001DB0C6u);
        la64_b4(c, 0x29C00065u);
        la64_b4(c, 0x29C02066u);
        la64_b4(c, 0x00150064u);
        la64_li64(c, 5, 0);
        la64_li64(c, 11, 101);
        la64_b4(c, 0x002B0000u);
        la64_b4(c, 0x02C04063u);
        return true;
    }
    return false;
}

static void la64_emit_slice_and_arg(LA64Ctx *ctx, const Expression *expr, bool is_fp, int rt_lbl) {
    TextBuffer *c = &ctx->code;
    la64_emit_slice_value(ctx, LIST_AT(expr->call.arguments, Expression, 0));
    la64_push_a0(c);
    la64_push_reg(c, 5);
    la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
    if (!is_fp) { la64_b4(c, 0x00150086u); }
    la64_pop_a1(c);
    la64_pop_a0(c);
    la64_bl(ctx, rt_lbl);
}

static void la64_emit_3_args_call(LA64Ctx *ctx, const Expression *expr, int rt_lbl) {
    TextBuffer *c = &ctx->code;
    la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
    la64_push_a0(c);
    la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
    la64_push_a0(c);
    la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 2));
    la64_b4(c, 0x00150086u);
    la64_pop_a1(c);
    la64_pop_a0(c);
    la64_bl(ctx, rt_lbl);
}

bool la64_emit_call_text(LA64Ctx *ctx, const Expression *expr) {
    if (la64_emit_call_math_time(ctx, expr) || la64_emit_call_stdio(ctx, expr)) {
        return true;
    }
    TextBuffer *c = &ctx->code;
    const char *name = expr->call.name;
    int argc = expr->call.arguments.count;
    if (strcmp(name, "length") == 0 && argc == 1) {
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        la64_bl(ctx, ctx->rt_strlen);
        return true;
    }
    if ((strcmp(name, "compare") == 0 || strcmp(name, "find_char") == 0) && argc == 2) {
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        la64_push_a0(c);
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        la64_b4(c, 0x00150085u);
        la64_pop_a0(c);
        la64_bl(ctx, strcmp(name, "compare") == 0 ? ctx->rt_strcmp : ctx->rt_find_char);
        return true;
    }
    if (strcmp(name, "copy") == 0 && argc == 2) { la64_emit_slice_and_arg(ctx, expr, false, ctx->rt_text_copy); return true; }
    if (strcmp(name, "concat") == 0 && argc == 2) { la64_emit_slice_and_arg(ctx, expr, false, ctx->rt_text_concat); return true; }
    if (strcmp(name, "text_find_byte") == 0 && argc == 2) { la64_emit_slice_and_arg(ctx, expr, false, ctx->rt_find_byte); return true; }
    if (strcmp(name, "int_to_text") == 0 && argc == 2) { la64_emit_slice_and_arg(ctx, expr, false, ctx->rt_int_to_text); return true; }
    if (strcmp(name, "ulong_to_text") == 0 && argc == 2) { la64_emit_slice_and_arg(ctx, expr, false, ctx->rt_ulong_to_text); return true; }
    if (strcmp(name, "double_to_text") == 0 && argc == 2) { la64_emit_slice_and_arg(ctx, expr, true, ctx->rt_double_to_text); return true; }
    if (strcmp(name, "http_find") == 0 && argc == 3) { la64_emit_3_args_call(ctx, expr, ctx->rt_find_byte); return true; }
    if (strcmp(name, "json_ascii_end") == 0 && argc == 3) { la64_emit_3_args_call(ctx, expr, ctx->rt_json_ascii_end); return true; }
    if (strcmp(name, "parse_int") == 0 && argc == 1) {
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        la64_bl(ctx, ctx->rt_parse_int);
        return true;
    }
    if (strcmp(name, "parse_double") == 0 && argc == 1) {
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        la64_bl(ctx, ctx->rt_parse_double);
        return true;
    }
    return false;
}
