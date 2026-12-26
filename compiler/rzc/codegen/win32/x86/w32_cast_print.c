#include "codegen/win32/x86/w32_internal.h"

void w32_emit_cast(W32Ctx *ctx, ValueType from, ValueType to) {
    if (from == to) {
        return;
    }
    TextBuffer *c = &ctx->code;
    bool ff = is_floating(from);
    bool tf = is_floating(to);
    if (!ff && tf) {
        w32_b1(c, 0xF2); w32_b1(c, 0x0F); w32_b1(c, 0x2A); w32_b1(c, 0xC0);
        return;
    }
    if (ff && !tf) {
        w32_b1(c, 0xF2); w32_b1(c, 0x0F); w32_b1(c, 0x2C); w32_b1(c, 0xC0);
        return;
    }
    if (!ff && !tf) {
        if (to == TYPE_BOOL) {
            w32_b1(c, 0x85); w32_b1(c, 0xC0);
            w32_b1(c, 0x0F); w32_b1(c, 0x95); w32_b1(c, 0xC0);
            w32_b1(c, 0x0F); w32_b1(c, 0xB6); w32_b1(c, 0xC0);
        } else if (to == TYPE_BYTE || to == TYPE_CHAR) {
            w32_b1(c, 0x0F); w32_b1(c, 0xB6); w32_b1(c, 0xC0);
        } else if (to == TYPE_SBYTE) {
            w32_b1(c, 0x0F); w32_b1(c, 0xBE); w32_b1(c, 0xC0);
        } else if (to == TYPE_SHORT) {
            w32_b1(c, 0x0F); w32_b1(c, 0xBF); w32_b1(c, 0xC0);
        } else if (to == TYPE_USHORT) {
            w32_b1(c, 0x0F); w32_b1(c, 0xB7); w32_b1(c, 0xC0);
        }
    }
}

void w32_emit_print_arg(W32Ctx *ctx, const Expression *arg, int32_t fd_id) {
    TextBuffer *c = &ctx->code;
    if (arg->type == TYPE_STRING || owned_string(arg->shape)) {
        if (owned_string(arg->shape)) {
            w32_emit_addr(ctx, arg);
            w32_b1(c, 0x8B); w32_b1(c, 0x00);
        } else {
            w32_emit_expr(ctx, arg);
        }
        w32_b1(c, 0x50);
        w32_b1(c, 0x6A); w32_b1(c, (uint8_t)fd_id);
        w32_call_label(ctx, ctx->rt_write_cstr);
        w32_add_esp(c, 8);
        return;
    }
    if (arg->type == TYPE_BOOL) {
        uint32_t t_off = w32_add_cstr(ctx, "true", 4);
        uint32_t f_off = w32_add_cstr(ctx, "false", 5);
        int l_f = w32_new_label(ctx);
        int l_end = w32_new_label(ctx);
        w32_emit_expr(ctx, arg);
        w32_b1(c, 0x85); w32_b1(c, 0xC0);
        w32_jcc(ctx, 4, l_f);
        w32_b1(c, 0x6A); w32_b1(c, 4);
        w32_mov_eax_rdata(ctx, t_off);
        w32_b1(c, 0x50);
        w32_b1(c, 0x6A); w32_b1(c, (uint8_t)fd_id);
        w32_call_label(ctx, ctx->rt_write);
        w32_add_esp(c, 12);
        w32_jmp(ctx, l_end);
        w32_bind_label(ctx, l_f);
        w32_b1(c, 0x6A); w32_b1(c, 5);
        w32_mov_eax_rdata(ctx, f_off);
        w32_b1(c, 0x50);
        w32_b1(c, 0x6A); w32_b1(c, (uint8_t)fd_id);
        w32_call_label(ctx, ctx->rt_write);
        w32_add_esp(c, 12);
        w32_bind_label(ctx, l_end);
        return;
    }
    if (arg->type == TYPE_CHAR) {
        w32_emit_expr(ctx, arg);
        w32_b1(c, 0x50);
        w32_b1(c, 0x89); w32_b1(c, 0xE1);
        w32_b1(c, 0x6A); w32_b1(c, 1);
        w32_b1(c, 0x51);
        w32_b1(c, 0x6A); w32_b1(c, (uint8_t)fd_id);
        w32_call_label(ctx, ctx->rt_write);
        w32_add_esp(c, 16);
        return;
    }
    if (is_floating(arg->type)) {
        w32_emit_expr(ctx, arg);
        w32_sub_esp(c, 8);
        w32_b1(c, 0xF2); w32_b1(c, 0x0F); w32_b1(c, 0x11); w32_b1(c, 0x04); w32_b1(c, 0x24);
        w32_b1(c, 0x6A); w32_b1(c, (uint8_t)fd_id);
        w32_call_label(ctx, ctx->rt_write_f64);
        w32_add_esp(c, 12);
        return;
    }
    w32_emit_expr(ctx, arg);
    w32_b1(c, 0x50);
    w32_b1(c, 0x6A); w32_b1(c, (uint8_t)fd_id);
    w32_call_label(ctx, w32_is_unsigned(arg->type) ? ctx->rt_write_u32 : ctx->rt_write_i32);
    w32_add_esp(c, 8);
}

void w32_emit_slice_push(W32Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    if (expr->kind == EXPRESSION_INT && expr->int_literal.value == 0) {
        w32_b1(c, 0x6A); w32_b1(c, 0x00);
        w32_b1(c, 0x6A); w32_b1(c, 0x00);
        return;
    }
    if (expr->shape != NULL && expr->shape->kind == TYPE_ARRAY && expr->shape->count >= 0) {
        w32_mov_reg_imm32(c, 0, (uint32_t)expr->shape->count);
        w32_b1(c, 0x50);
        w32_emit_addr(ctx, expr);
        w32_b1(c, 0x50);
        return;
    }
    w32_emit_addr(ctx, expr);
    w32_b1(c, 0xFF); w32_b1(c, 0x70); w32_b1(c, 0x08);
    w32_b1(c, 0xFF); w32_b1(c, 0x30);
}
