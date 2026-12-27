#include "codegen/elf64/s390x/s390_internal.h"

#include <string.h>

void s390_emit_call(S390Ctx *ctx, const Expression *expr) {
    if (s390_emit_call_io(ctx, expr) || s390_emit_call_fs(ctx, expr)) {
        return;
    }
    TextBuffer *c = &ctx->code;
    if (expr->call.name != NULL && (strcmp(expr->call.name, "__rz_go_spawn") == 0 || strcmp(expr->call.name, "__rz_coro_spawn") == 0) && expr->call.arguments.count == 2) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_push_r2(c);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        s390_rre(c, 0xB904u, 3, 2);
        s390_pop_r2(c);
        s390_brasl(ctx, ctx->rt_go_spawn);
        return;
    }
    if (expr->call.name != NULL &&
        ((strcmp(expr->call.name, "wait_group_add") == 0 && expr->call.arguments.count == 2) ||
         (strcmp(expr->call.name, "wait_group_done") == 0 && expr->call.arguments.count == 1))) {
        const Expression *wg = LIST_AT(expr->call.arguments, Expression, 0);
        if (wg->type == TYPE_STRUCT) { s390_emit_addr(ctx, wg); } else { s390_emit_expr(ctx, wg); }
        s390_push_r2(c);
        if (expr->call.arguments.count == 2) {
            s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        } else {
            s390_li64(c, 2, (uint64_t)-1);
        }
        s390_rre(c, 0xB904u, 3, 2);
        s390_pop_r2(c);
        s390_rxy(c, 0xEB, 0xE8, 4, 3, 2, 0);
        return;
    }
    if (expr->call.name != NULL && strcmp(expr->call.name, "wait_group_wait") == 0 && expr->call.arguments.count == 1) {
        const Expression *wg = LIST_AT(expr->call.arguments, Expression, 0);
        if (wg->type == TYPE_STRUCT) { s390_emit_addr(ctx, wg); } else { s390_emit_expr(ctx, wg); }
        s390_push_r2(c);
        int loop = s390_new_label(ctx);
        int done = s390_new_label(ctx);
        s390_bind_label(ctx, loop);
        s390_rxy(c, 0xE3, 0x04, 3, 0, 15, 0);
        s390_rxy(c, 0xE3, 0x04, 3, 0, 3, 0);
        s390_rre(c, 0xB902u, 3, 3);
        s390_brcl(ctx, 0xC, done);
        s390_li64(c, 1, 158);
        s390_be2(c, 0x0A00u);
        s390_brcl(ctx, 0xF, loop);
        s390_bind_label(ctx, done);
        s390_pop_r2(c);
        return;
    }
    if (expr->call.name != NULL &&
        (strcmp(expr->call.name, "time__NowUnixMs") == 0 ||
         strcmp(expr->call.name, "time__NowMonotonicNs") == 0 ||
         strcmp(expr->call.name, "time_monotonic_ns") == 0)) {
        bool is_ms = strcmp(expr->call.name, "time__NowUnixMs") == 0;
        s390_agfi(c, 15, -16);
        s390_li64(c, 2, is_ms ? 0 : 1);
        s390_rre(c, 0xB904u, 3, 15);
        s390_li64(c, 1, 260);
        s390_be2(c, 0x0A00u);
        s390_rxy(c, 0xE3, 0x04, 2, 0, 15, 0);
        s390_rxy(c, 0xE3, 0x04, 5, 0, 15, 8);
        if (is_ms) {
            s390_li64(c, 3, 1000);
            s390_rre(c, 0xB90Cu, 2, 3);
            s390_li64(c, 4, 0);
            s390_li64(c, 3, 1000000);
            s390_rre(c, 0xB987u, 4, 3);
            s390_rre(c, 0xB908u, 2, 5);
        } else {
            s390_li64(c, 3, 1000000000ULL);
            s390_rre(c, 0xB90Cu, 2, 3);
            s390_rre(c, 0xB908u, 2, 5);
        }
        s390_agfi(c, 15, 16);
        return;
    }
    if (expr->call.name != NULL && strcmp(expr->call.name, "time__Sleep") == 0 && expr->call.arguments.count == 1) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_agfi(c, 15, -16);
        s390_rre(c, 0xB904u, 5, 2);
        s390_li64(c, 4, 0);
        s390_li64(c, 3, 1000);
        s390_rre(c, 0xB987u, 4, 3);
        s390_li64(c, 3, 1000000);
        s390_rre(c, 0xB90Cu, 4, 3);
        s390_rxy(c, 0xE3, 0x24, 5, 0, 15, 0);
        s390_rxy(c, 0xE3, 0x24, 4, 0, 15, 8);
        s390_rre(c, 0xB904u, 2, 15);
        s390_li64(c, 3, 0);
        s390_li64(c, 1, 162);
        s390_be2(c, 0x0A00u);
        s390_agfi(c, 15, 16);
        return;
    }
    if (expr->call.name != NULL && strcmp(expr->call.name, "sqrt") == 0 && expr->call.arguments.count == 1) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        if (!is_floating(LIST_AT(expr->call.arguments, Expression, 0)->type)) {
            s390_rre(c, 0xB3A5u, 0, 2);
        }
        s390_rre(c, 0xB315u, 0, 0);
        return;
    }
    if (expr->call.name != NULL &&
        (strcmp(expr->call.name, "system_call") == 0 || strcmp(expr->call.name, "system_call6") == 0) &&
        expr->call.arguments.count >= 5) {
        int argc = expr->call.arguments.count;
        for (int i = 0; i < argc; i++) {
            s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, i));
            s390_push_r2(c);
        }
        for (int i = argc - 1; i >= 1; i--) {
            s390_rxy(c, 0xE3, 0x04, (uint8_t)(1 + i), 0, 15, 0);
            s390_agfi(c, 15, 8);
        }
        s390_rxy(c, 0xE3, 0x04, 1, 0, 15, 0);
        s390_agfi(c, 15, 8);
        s390_be2(c, 0x0A00u);
        return;
    }
    if (expr->call.name != NULL && strcmp(expr->call.name, "length") == 0 && expr->call.arguments.count == 1) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_brasl(ctx, ctx->rt_strlen);
        return;
    }
    const Function *target = expr->call.target;
    int lbl = target != NULL ? s390_find_fn_label(ctx, target) : -1;
    if (lbl < 0) {
        ctx->has_error = true;
        return;
    }
    for (int i = 0; i < expr->call.arguments.count; i++) {
        const Expression *arg = LIST_AT(expr->call.arguments, Expression, i);
        const Parameter *p = LIST_AT(target->parameters, Parameter, i);
        if (s390_is_slice(p->shape)) {
            if (arg->shape != NULL && arg->shape->kind == TYPE_ARRAY && arg->shape->count >= 0) {
                s390_emit_addr(ctx, arg);
                s390_push_r2(c);
                s390_li64(c, 2, (uint64_t)arg->shape->count);
                s390_push_r2(c);
            } else {
                s390_emit_addr(ctx, arg);
                s390_rxy(c, 0xE3, 0x04, 3, 0, 2, 0);
                s390_rxy(c, 0xE3, 0x04, 4, 0, 2, 8);
                s390_rre(c, 0xB904u, 2, 3);
                s390_push_r2(c);
                s390_rre(c, 0xB904u, 2, 4);
                s390_push_r2(c);
            }
        } else {
            s390_emit_expr(ctx, arg);
            s390_push_r2(c);
        }
    }
    int ireg = 2;
    for (int i = 0; i < expr->call.arguments.count; i++) {
        ireg += s390_is_slice(LIST_AT(target->parameters, Parameter, i)->shape) ? 2 : 1;
    }
    for (int i = expr->call.arguments.count - 1; i >= 0; i--) {
        const Parameter *p = LIST_AT(target->parameters, Parameter, i);
        if (s390_is_slice(p->shape)) {
            ireg--; s390_rxy(c, 0xE3, 0x04, (uint8_t)ireg, 0, 15, 0); s390_agfi(c, 15, 8);
            ireg--; s390_rxy(c, 0xE3, 0x04, (uint8_t)ireg, 0, 15, 0); s390_agfi(c, 15, 8);
        } else {
            ireg--; s390_rxy(c, 0xE3, 0x04, (uint8_t)ireg, 0, 15, 0); s390_agfi(c, 15, 8);
        }
    }
    s390_brasl(ctx, lbl);
}
