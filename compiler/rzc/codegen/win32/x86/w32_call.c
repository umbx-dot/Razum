#include "codegen/win32/x86/w32_internal.h"

void w32_emit_call(W32Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    if (expr->call.is_free) {
        if (expr->call.arguments.count == 1) {
            w32_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
            w32_b1(c, 0x50);
            w32_call_label(ctx, ctx->rt_free);
            w32_add_esp(c, 4);
        }
        return;
    }
    if (expr->call.is_print_sequence) {
        for (int i = 0; i < expr->call.arguments.count; i++) {
            w32_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, i));
        }
        return;
    }
    if (expr->call.is_print) {
        bool nl = expr->call.target != NULL && strncmp(expr->call.target->name, "print_", 6) == 0;
        for (int i = 0; i < expr->call.arguments.count; i++) {
            w32_emit_print_arg(ctx, LIST_AT(expr->call.arguments, Expression, i), -11);
        }
        if (nl) {
            uint32_t nl_off = w32_add_cstr(ctx, "\n", 1);
            w32_b1(c, 0x6A); w32_b1(c, 1);
            w32_mov_eax_rdata(ctx, nl_off);
            w32_b1(c, 0x50);
            w32_b1(c, 0x6A); w32_b1(c, (uint8_t)-11);
            w32_call_label(ctx, ctx->rt_write);
            w32_add_esp(c, 12);
        }
        return;
    }
    if (w32_emit_call_fs(ctx, expr) || w32_emit_call_sys(ctx, expr)) {
        return;
    }
    const Function *target = expr->call.target;
    int lbl = target != NULL ? w32_find_func_label(ctx, target) : -1;
    if (lbl < 0) {
        ctx->has_error = true;
        return;
    }
    int32_t arg_bytes = 0;
    for (int i = expr->call.arguments.count - 1; i >= 0; i--) {
        const Expression *arg = LIST_AT(expr->call.arguments, Expression, i);
        const Parameter *p = LIST_AT(target->parameters, Parameter, i);
        if (w32_is_slice(p->shape)) {
            w32_emit_slice_push(ctx, arg);
            arg_bytes += 8;
        } else if (is_floating(p->type)) {
            w32_emit_expr(ctx, arg);
            w32_emit_cast(ctx, arg->type, TYPE_DOUBLE);
            w32_sub_esp(c, 8);
            w32_b1(c, 0xF2); w32_b1(c, 0x0F); w32_b1(c, 0x11); w32_b1(c, 0x04); w32_b1(c, 0x24);
            arg_bytes += 8;
        } else {
            w32_emit_expr(ctx, arg);
            w32_emit_cast(ctx, arg->type, p->type);
            w32_b1(c, 0x50);
            arg_bytes += 4;
        }
    }
    w32_call_label(ctx, lbl);
    w32_add_esp(c, arg_bytes);
}
