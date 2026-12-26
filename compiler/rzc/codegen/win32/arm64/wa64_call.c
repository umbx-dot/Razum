#include "codegen/win32/arm64/wa64_internal.h"

void wa64_emit_call(WA64Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    if (expr->call.is_free) {
        if (expr->call.arguments.count == 1) {
            wa64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
            wa64_bl(ctx, ctx->rt_free);
        }
        return;
    }
    if (expr->call.is_print_sequence) {
        for (int i = 0; i < expr->call.arguments.count; i++) {
            wa64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, i));
        }
        return;
    }
    if (expr->call.is_print) {
        bool nl = expr->call.target != NULL && strncmp(expr->call.target->name, "print_", 6) == 0;
        for (int i = 0; i < expr->call.arguments.count; i++) {
            const Expression *arg = LIST_AT(expr->call.arguments, Expression, i);
            if (arg->type == TYPE_STRING || owned_string(arg->shape)) {
                if (owned_string(arg->shape)) {
                    wa64_emit_addr(ctx, arg);
                    wa64_b4(c, 0xF9400000u);
                } else {
                    wa64_emit_expr(ctx, arg);
                }
                wa64_b4(c, 0xAA0003E1u);
                wa64_mov_imm(c, 0, (uint64_t)(uint32_t)-11);
                wa64_bl(ctx, ctx->rt_write_cstr);
            } else if (arg->type == TYPE_CHAR) {
                wa64_emit_expr(ctx, arg);
                wa64_push_x0(c);
                wa64_mov_imm(c, 0, (uint64_t)(uint32_t)-11);
                wa64_b4(c, 0x910003E1u);
                wa64_mov_imm(c, 2, 1);
                wa64_bl(ctx, ctx->rt_write);
                wa64_b4(c, 0x910043FFu);
            } else {
                wa64_emit_expr(ctx, arg);
                if (is_floating(arg->type)) {
                    wa64_b4(c, 0x9E780000u);
                }
                wa64_b4(c, 0xAA0003E1u);
                wa64_mov_imm(c, 0, (uint64_t)(uint32_t)-11);
                wa64_bl(ctx, ctx->rt_write_i64);
            }
        }
        if (nl) {
            wa64_mov_imm(c, 0, (uint64_t)(uint32_t)-11);
            wa64_adr_rdata(ctx, 1, wa64_add_cstr(ctx, "\n", 1));
            wa64_mov_imm(c, 2, 1);
            wa64_bl(ctx, ctx->rt_write);
        }
        return;
    }
    if (wa64_emit_call_sys(ctx, expr) || wa64_emit_call_fs(ctx, expr)) {
        return;
    }
    const Function *target = expr->call.target;
    int lbl = target != NULL ? wa64_find_fn_label(ctx, target) : -1;
    if (lbl < 0) {
        ctx->has_error = true;
        return;
    }
    int pushed = 0;
    for (int i = 0; i < expr->call.arguments.count; i++) {
        const Expression *arg = LIST_AT(expr->call.arguments, Expression, i);
        const Parameter *p = LIST_AT(target->parameters, Parameter, i);
        if (wa64_is_slice(p->shape)) {
            if (arg->shape != NULL && arg->shape->kind == TYPE_ARRAY && arg->shape->count >= 0) {
                wa64_emit_addr(ctx, arg);
                wa64_push_x0(c);
                wa64_mov_imm(c, 0, (uint64_t)arg->shape->count);
                wa64_push_x0(c);
            } else {
                wa64_emit_addr(ctx, arg);
                wa64_b4(c, 0xF9400001u);
                wa64_b4(c, 0xF9400402u);
                wa64_b4(c, 0xAA0103E0u);
                wa64_push_x0(c);
                wa64_b4(c, 0xAA0203E0u);
                wa64_push_x0(c);
            }
            pushed += 2;
        } else if (is_floating(p->type)) {
            wa64_emit_expr(ctx, arg);
            wa64_emit_cast(ctx, arg->type, TYPE_DOUBLE);
            wa64_push_d0(c);
            pushed++;
        } else {
            wa64_emit_expr(ctx, arg);
            wa64_emit_cast(ctx, arg->type, p->type);
            wa64_push_x0(c);
            pushed++;
        }
    }
    int ireg = 0;
    int freg = 0;
    for (int i = 0; i < expr->call.arguments.count; i++) {
        const Parameter *p = LIST_AT(target->parameters, Parameter, i);
        if (wa64_is_slice(p->shape)) {
            ireg += 2;
        } else if (is_floating(p->type)) {
            freg++;
        } else {
            ireg++;
        }
    }
    int ri = ireg;
    int rf = freg;
    for (int i = expr->call.arguments.count - 1; i >= 0; i--) {
        const Parameter *p = LIST_AT(target->parameters, Parameter, i);
        if (wa64_is_slice(p->shape)) {
            ri--;
            wa64_b4(c, 0xF84107E0u | (uint32_t)ri);
            ri--;
            wa64_b4(c, 0xF84107E0u | (uint32_t)ri);
        } else if (is_floating(p->type)) {
            rf--;
            wa64_b4(c, 0xFC4107E0u | (uint32_t)rf);
        } else {
            ri--;
            wa64_b4(c, 0xF84107E0u | (uint32_t)ri);
        }
    }
    (void)pushed;
    wa64_bl(ctx, lbl);
}
