#include "codegen/win32/x86/w32_internal.h"

W32Var *w32_find_var(W32Ctx *ctx, const Symbol *sym) {
    for (int i = 0; i < ctx->var_count; i++) {
        if (ctx->vars[i].symbol == sym) {
            return &ctx->vars[i];
        }
    }
    return NULL;
}

int w32_find_func_label(const W32Ctx *ctx, const Function *fn) {
    for (int i = 0; i < ctx->func_count; i++) {
        if (ctx->funcs[i].function == fn) {
            return ctx->funcs[i].label;
        }
    }
    return -1;
}

uint32_t w32_find_global_offset(const W32Ctx *ctx, const GlobalVariable *g) {
    for (int i = 0; i < ctx->global_count; i++) {
        if (ctx->globals[i].global == g) {
            return ctx->globals[i].offset;
        }
    }
    return 0;
}

void w32_add_var(W32Ctx *ctx, W32Var v) {
    if (ctx->var_count == ctx->var_cap) {
        ctx->var_cap = ctx->var_cap == 0 ? 32 : ctx->var_cap * 2;
        ctx->vars = realloc(ctx->vars, (size_t)ctx->var_cap * sizeof *ctx->vars);
    }
    ctx->vars[ctx->var_count++] = v;
}

void w32_emit_rt_io(W32Ctx *ctx) {
    TextBuffer *c = &ctx->code;

    w32_bind_label(ctx, ctx->rt_write);
    w32_b1(c, 0x55);
    w32_b1(c, 0x89); w32_b1(c, 0xE5);
    w32_sub_esp(c, 8);
    w32_b1(c, 0xFF); w32_b1(c, 0x75); w32_b1(c, 0x08);
    w32_call_iat(ctx, WIN_IAT_GET_STD_HANDLE);
    w32_b1(c, 0x6A); w32_b1(c, 0x00);
    w32_lea_ebp(c, 2, -4);
    w32_b1(c, 0x52);
    w32_b1(c, 0xFF); w32_b1(c, 0x75); w32_b1(c, 0x10);
    w32_b1(c, 0xFF); w32_b1(c, 0x75); w32_b1(c, 0x0C);
    w32_b1(c, 0x50);
    w32_call_iat(ctx, WIN_IAT_WRITE_FILE);
    w32_b1(c, 0x89); w32_b1(c, 0xEC);
    w32_b1(c, 0x5D);
    w32_b1(c, 0xC3);

    w32_bind_label(ctx, ctx->rt_strlen);
    w32_b1(c, 0x8B); w32_b1(c, 0x4C); w32_b1(c, 0x24); w32_b1(c, 0x04);
    w32_b1(c, 0x31); w32_b1(c, 0xC0);
    int sl_loop = w32_new_label(ctx);
    int sl_done = w32_new_label(ctx);
    w32_b1(c, 0x85); w32_b1(c, 0xC9);
    w32_jcc(ctx, 4, sl_done);
    w32_bind_label(ctx, sl_loop);
    w32_b1(c, 0x80); w32_b1(c, 0x3C); w32_b1(c, 0x01); w32_b1(c, 0x00);
    w32_jcc(ctx, 4, sl_done);
    w32_b1(c, 0x40);
    w32_jmp(ctx, sl_loop);
    w32_bind_label(ctx, sl_done);
    w32_b1(c, 0xC3);

    w32_bind_label(ctx, ctx->rt_write_cstr);
    w32_b1(c, 0x55);
    w32_b1(c, 0x89); w32_b1(c, 0xE5);
    w32_b1(c, 0xFF); w32_b1(c, 0x75); w32_b1(c, 0x0C);
    w32_call_label(ctx, ctx->rt_strlen);
    w32_add_esp(c, 4);
    w32_b1(c, 0x50);
    w32_b1(c, 0xFF); w32_b1(c, 0x75); w32_b1(c, 0x0C);
    w32_b1(c, 0xFF); w32_b1(c, 0x75); w32_b1(c, 0x08);
    w32_call_label(ctx, ctx->rt_write);
    w32_add_esp(c, 12);
    w32_b1(c, 0x5D);
    w32_b1(c, 0xC3);

    w32_bind_label(ctx, ctx->rt_write_u32);
    w32_b1(c, 0x55);
    w32_b1(c, 0x89); w32_b1(c, 0xE5);
    w32_b1(c, 0x53);
    w32_b1(c, 0x56);
    w32_b1(c, 0x57);
    w32_sub_esp(c, 32);
    w32_b1(c, 0x8B); w32_b1(c, 0x45); w32_b1(c, 0x0C);
    w32_lea_ebp(c, 7, -13);
    w32_b1(c, 0x89); w32_b1(c, 0xFE);
    w32_mov_reg_imm32(c, 3, 10);
    int u_loop = w32_new_label(ctx);
    w32_bind_label(ctx, u_loop);
    w32_b1(c, 0x31); w32_b1(c, 0xD2);
    w32_b1(c, 0xF7); w32_b1(c, 0xF3);
    w32_b1(c, 0x80); w32_b1(c, 0xC2); w32_b1(c, 0x30);
    w32_b1(c, 0x4F);
    w32_b1(c, 0x88); w32_b1(c, 0x17);
    w32_b1(c, 0x85); w32_b1(c, 0xC0);
    w32_jcc(ctx, 5, u_loop);
    w32_b1(c, 0x29); w32_b1(c, 0xFE);
    w32_b1(c, 0x56);
    w32_b1(c, 0x57);
    w32_b1(c, 0xFF); w32_b1(c, 0x75); w32_b1(c, 0x08);
    w32_call_label(ctx, ctx->rt_write);
    w32_add_esp(c, 44);
    w32_b1(c, 0x5F);
    w32_b1(c, 0x5E);
    w32_b1(c, 0x5B);
    w32_b1(c, 0x5D);
    w32_b1(c, 0xC3);

    w32_bind_label(ctx, ctx->rt_write_i32);
    w32_b1(c, 0x55);
    w32_b1(c, 0x89); w32_b1(c, 0xE5);
    w32_b1(c, 0x53);
    w32_b1(c, 0x56);
    w32_b1(c, 0x57);
    w32_sub_esp(c, 32);
    w32_b1(c, 0x8B); w32_b1(c, 0x45); w32_b1(c, 0x0C);
    w32_b1(c, 0x31); w32_b1(c, 0xC9);
    w32_b1(c, 0x85); w32_b1(c, 0xC0);
    int i_pos = w32_new_label(ctx);
    w32_jcc(ctx, 13, i_pos);
    w32_b1(c, 0xF7); w32_b1(c, 0xD8);
    w32_mov_reg_imm32(c, 1, 1);
    w32_bind_label(ctx, i_pos);
    w32_b1(c, 0x51);
    w32_lea_ebp(c, 7, -13);
    w32_b1(c, 0x89); w32_b1(c, 0xFE);
    w32_mov_reg_imm32(c, 3, 10);
    int i_loop = w32_new_label(ctx);
    w32_bind_label(ctx, i_loop);
    w32_b1(c, 0x31); w32_b1(c, 0xD2);
    w32_b1(c, 0xF7); w32_b1(c, 0xF3);
    w32_b1(c, 0x80); w32_b1(c, 0xC2); w32_b1(c, 0x30);
    w32_b1(c, 0x4F);
    w32_b1(c, 0x88); w32_b1(c, 0x17);
    w32_b1(c, 0x85); w32_b1(c, 0xC0);
    w32_jcc(ctx, 5, i_loop);
    w32_b1(c, 0x59);
    w32_b1(c, 0x85); w32_b1(c, 0xC9);
    int i_no_sign = w32_new_label(ctx);
    w32_jcc(ctx, 4, i_no_sign);
    w32_b1(c, 0x4F);
    w32_b1(c, 0xC6); w32_b1(c, 0x07); w32_b1(c, 0x2D);
    w32_bind_label(ctx, i_no_sign);
    w32_b1(c, 0x29); w32_b1(c, 0xFE);
    w32_b1(c, 0x56);
    w32_b1(c, 0x57);
    w32_b1(c, 0xFF); w32_b1(c, 0x75); w32_b1(c, 0x08);
    w32_call_label(ctx, ctx->rt_write);
    w32_add_esp(c, 44);
    w32_b1(c, 0x5F);
    w32_b1(c, 0x5E);
    w32_b1(c, 0x5B);
    w32_b1(c, 0x5D);
    w32_b1(c, 0xC3);
}
