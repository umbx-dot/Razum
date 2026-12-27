#include "codegen/elf64/loong64/la64_internal.h"

#include <string.h>

void la64_emit_call(LA64Ctx *ctx, const Expression *expr) {
    if (la64_emit_call_io(ctx, expr) || la64_emit_call_fs(ctx, expr)) {
        return;
    }
    TextBuffer *c = &ctx->code;
    if (expr->call.name != NULL && (strcmp(expr->call.name, "__rz_go_spawn") == 0 || strcmp(expr->call.name, "__rz_coro_spawn") == 0) && expr->call.arguments.count == 2) {
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        la64_push_a0(c);
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        la64_b4(c, 0x00150085u);
        la64_pop_a0(c);
        la64_bl(ctx, ctx->rt_go_spawn);
        return;
    }
    if (expr->call.name != NULL &&
        ((strcmp(expr->call.name, "wait_group_add") == 0 && expr->call.arguments.count == 2) ||
         (strcmp(expr->call.name, "wait_group_done") == 0 && expr->call.arguments.count == 1))) {
        const Expression *wg = LIST_AT(expr->call.arguments, Expression, 0);
        if (wg->type == TYPE_STRUCT) { la64_emit_addr(ctx, wg); } else { la64_emit_expr(ctx, wg); }
        la64_push_a0(c);
        if (expr->call.arguments.count == 2) {
            la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        } else {
            la64_li64(c, 4, (uint64_t)-1);
        }
        la64_b4(c, 0x0015008Du);
        la64_pop_a0(c);
        la64_b4(c, 0x38693480u);
        return;
    }
    if (expr->call.name != NULL && strcmp(expr->call.name, "wait_group_wait") == 0 && expr->call.arguments.count == 1) {
        const Expression *wg = LIST_AT(expr->call.arguments, Expression, 0);
        if (wg->type == TYPE_STRUCT) { la64_emit_addr(ctx, wg); } else { la64_emit_expr(ctx, wg); }
        la64_push_a0(c);
        int loop = la64_new_label(ctx);
        int done = la64_new_label(ctx);
        la64_bind_label(ctx, loop);
        la64_b4(c, 0x28C0006Cu);
        la64_b4(c, 0x28C0018Du);
        la64_b4(c, 0x38720000u);
        la64_b4(c, 0x00123404u);
        la64_bcond_zero(ctx, true, done);
        la64_li64(c, 11, 124);
        la64_b4(c, 0x002B0000u);
        la64_b(ctx, loop);
        la64_bind_label(ctx, done);
        la64_pop_a0(c);
        return;
    }
    if (expr->call.name != NULL &&
        (strcmp(expr->call.name, "time__NowUnixMs") == 0 ||
         strcmp(expr->call.name, "time__NowMonotonicNs") == 0 ||
         strcmp(expr->call.name, "time_monotonic_ns") == 0)) {
        bool is_ms = strcmp(expr->call.name, "time__NowUnixMs") == 0;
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
        return;
    }
    if (expr->call.name != NULL && strcmp(expr->call.name, "time__Sleep") == 0 && expr->call.arguments.count == 1) {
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
        return;
    }
    if (expr->call.name != NULL &&
        (strcmp(expr->call.name, "system_call") == 0 || strcmp(expr->call.name, "system_call6") == 0) &&
        expr->call.arguments.count >= 5) {
        int argc = expr->call.arguments.count;
        for (int i = 0; i < argc; i++) {
            la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, i));
            la64_push_a0(c);
        }
        for (int i = argc - 1; i >= 1; i--) {
            la64_b4(c, 0x28C00060u | (uint32_t)(3 + i));
            la64_b4(c, 0x02C04063u);
        }
        la64_b4(c, 0x28C0006Bu);
        la64_b4(c, 0x02C04063u);
        la64_b4(c, 0x002B0000u);
        return;
    }
    if (expr->call.name != NULL && strcmp(expr->call.name, "length") == 0 && expr->call.arguments.count == 1) {
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        la64_bl(ctx, ctx->rt_strlen);
        return;
    }
    if (expr->call.name != NULL && strcmp(expr->call.name, "sqrt") == 0 && expr->call.arguments.count == 1) {
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        la64_emit_cast(ctx, LIST_AT(expr->call.arguments, Expression, 0)->type, TYPE_DOUBLE);
        la64_b4(c, 0x01144800u);
        return;
    }
    const Function *target = expr->call.target;
    int lbl = target != NULL ? la64_find_fn_label(ctx, target) : -1;
    if (lbl < 0) {
        ctx->has_error = true;
        return;
    }
    for (int i = 0; i < expr->call.arguments.count; i++) {
        const Expression *arg = LIST_AT(expr->call.arguments, Expression, i);
        const Parameter *p = LIST_AT(target->parameters, Parameter, i);
        if (la64_is_slice(p->shape)) {
            if (arg->shape != NULL && arg->shape->kind == TYPE_ARRAY && arg->shape->count >= 0) {
                la64_emit_addr(ctx, arg);
                la64_push_a0(c);
                la64_li64(c, 4, (uint64_t)arg->shape->count);
                la64_push_a0(c);
            } else if (arg->type == TYPE_CHAR) {
                la64_emit_expr(ctx, arg);
                la64_push_a0(c);
                la64_li64(c, 4, 1);
                la64_b4(c, 0x00150065u);
                la64_li64(c, 6, 1);
                la64_bl(ctx, ctx->rt_write);
                la64_b4(c, 0x02C04063u);
            } else {
                la64_emit_addr(ctx, arg);
                la64_b4(c, 0x28C00085u);
                la64_b4(c, 0x28C02086u);
                la64_b4(c, 0x001500A4u);
                la64_push_a0(c);
                la64_b4(c, 0x001500C4u);
                la64_push_a0(c);
            }
        } else if (is_floating(p->type)) {
            la64_emit_expr(ctx, arg);
            la64_emit_cast(ctx, arg->type, TYPE_DOUBLE);
            la64_push_f0(c);
        } else {
            la64_emit_expr(ctx, arg);
            la64_emit_cast(ctx, arg->type, p->type);
            la64_push_a0(c);
        }
    }
    int ireg = 4;
    int freg = 0;
    for (int i = 0; i < expr->call.arguments.count; i++) {
        const Parameter *p = LIST_AT(target->parameters, Parameter, i);
        if (la64_is_slice(p->shape)) { ireg += 2; }
        else if (is_floating(p->type)) { freg++; }
        else { ireg++; }
    }
    for (int i = expr->call.arguments.count - 1; i >= 0; i--) {
        const Parameter *p = LIST_AT(target->parameters, Parameter, i);
        if (la64_is_slice(p->shape)) {
            ireg--; la64_b4(c, 0x28C00060u | (uint32_t)ireg); la64_b4(c, 0x02C04063u);
            ireg--; la64_b4(c, 0x28C00060u | (uint32_t)ireg); la64_b4(c, 0x02C04063u);
        } else if (is_floating(p->type)) {
            freg--; la64_b4(c, 0x2B800060u | (uint32_t)freg); la64_b4(c, 0x02C04063u);
        } else {
            ireg--; la64_b4(c, 0x28C00060u | (uint32_t)ireg); la64_b4(c, 0x02C04063u);
        }
    }
    la64_bl(ctx, lbl);
}
