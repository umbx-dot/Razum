#include "codegen/win32/arm64/wa64_internal.h"

WA64Var *wa64_find_var(WA64Ctx *ctx, const Symbol *sym) {
    for (int i = 0; i < ctx->var_count; i++) {
        if (ctx->vars[i].symbol == sym) {
            return &ctx->vars[i];
        }
    }
    return NULL;
}

int wa64_find_fn_label(const WA64Ctx *ctx, const Function *fn) {
    for (int i = 0; i < ctx->func_count; i++) {
        if (ctx->funcs[i].function == fn) {
            return ctx->funcs[i].label;
        }
    }
    return -1;
}

uint32_t wa64_find_glob_off(const WA64Ctx *ctx, const GlobalVariable *g) {
    for (int i = 0; i < ctx->global_count; i++) {
        if (ctx->globals[i].global == g) {
            return ctx->globals[i].offset;
        }
    }
    return 0;
}

void wa64_add_var(WA64Ctx *ctx, WA64Var v) {
    if (ctx->var_count == ctx->var_cap) {
        ctx->var_cap = ctx->var_cap == 0 ? 32 : ctx->var_cap * 2;
        ctx->vars = realloc(ctx->vars, (size_t)ctx->var_cap * sizeof *ctx->vars);
    }
    ctx->vars[ctx->var_count++] = v;
}

void wa64_emit_rt_io(WA64Ctx *ctx) {
    TextBuffer *c = &ctx->code;

    wa64_bind_label(ctx, ctx->rt_write);
    wa64_b4(c, 0xA9BC7BFDu);
    wa64_b4(c, 0x910003FDu);
    wa64_b4(c, 0xA90153F3u);
    wa64_b4(c, 0xAA0103F3u);
    wa64_b4(c, 0xAA0203F4u);
    wa64_call_iat(ctx, WIN_IAT_GET_STD_HANDLE);
    wa64_b4(c, 0xAA1303E1u);
    wa64_b4(c, 0xAA1403E2u);
    wa64_b4(c, 0x9100A3E3u);
    wa64_b4(c, 0xD2800004u);
    wa64_call_iat(ctx, WIN_IAT_WRITE_FILE);
    wa64_b4(c, 0xA94153F3u);
    wa64_b4(c, 0xA8C47BFDu);
    wa64_b4(c, 0xD65F03C0u);

    wa64_bind_label(ctx, ctx->rt_strlen);
    wa64_b4(c, 0xAA0003E1u);
    wa64_b4(c, 0xD2800000u);
    int l_done = wa64_new_label(ctx);
    wa64_b4(c, 0xF100003Fu);
    wa64_bcond(ctx, 0, l_done);
    int l_loop = wa64_new_label(ctx);
    wa64_bind_label(ctx, l_loop);
    wa64_b4(c, 0x38606822u);
    wa64_b4(c, 0x7100005Fu);
    wa64_bcond(ctx, 0, l_done);
    wa64_b4(c, 0x91000400u);
    wa64_b(ctx, l_loop);
    wa64_bind_label(ctx, l_done);
    wa64_b4(c, 0xD65F03C0u);

    wa64_bind_label(ctx, ctx->rt_write_cstr);
    wa64_b4(c, 0xA9BD7BFDu);
    wa64_b4(c, 0x910003FDu);
    wa64_b4(c, 0xA90153F3u);
    wa64_b4(c, 0xAA0003F3u);
    wa64_b4(c, 0xAA0103F4u);
    wa64_b4(c, 0xAA0103E0u);
    wa64_bl(ctx, ctx->rt_strlen);
    wa64_b4(c, 0xAA0003E2u);
    wa64_b4(c, 0xAA1303E0u);
    wa64_b4(c, 0xAA1403E1u);
    wa64_bl(ctx, ctx->rt_write);
    wa64_b4(c, 0xA94153F3u);
    wa64_b4(c, 0xA8C37BFDu);
    wa64_b4(c, 0xD65F03C0u);

    wa64_bind_label(ctx, ctx->rt_write_i64);
    wa64_b4(c, 0xA9BA7BFDu);
    wa64_b4(c, 0x910003FDu);
    wa64_b4(c, 0xA90153F3u);
    wa64_b4(c, 0xAA0003F3u);
    wa64_b4(c, 0xD2800014u);
    wa64_b4(c, 0xF100003Fu);
    int p_pos = wa64_new_label(ctx);
    wa64_bcond(ctx, 10, p_pos);
    wa64_b4(c, 0xCB0103E1u);
    wa64_b4(c, 0xD2800034u);
    wa64_bind_label(ctx, p_pos);
    wa64_b4(c, 0x910163E2u);
    wa64_b4(c, 0xAA0203E3u);
    wa64_b4(c, 0xD2800144u);
    int d_loop = wa64_new_label(ctx);
    wa64_bind_label(ctx, d_loop);
    wa64_b4(c, 0x9AC40825u);
    wa64_b4(c, 0x9B0404A6u);
    wa64_b4(c, 0xCB060026u);
    wa64_b4(c, 0x9100C0C6u);
    wa64_b4(c, 0xD1000442u);
    wa64_b4(c, 0x39000046u);
    wa64_b4(c, 0xAA0503E1u);
    wa64_b4(c, 0xF100003Fu);
    wa64_bcond(ctx, 1, d_loop);
    wa64_b4(c, 0xF100029Fu);
    int no_min = wa64_new_label(ctx);
    wa64_bcond(ctx, 0, no_min);
    wa64_b4(c, 0xD1000442u);
    wa64_b4(c, 0xD28005A6u);
    wa64_b4(c, 0x39000046u);
    wa64_bind_label(ctx, no_min);
    wa64_b4(c, 0xAA1303E0u);
    wa64_b4(c, 0xAA0203E1u);
    wa64_b4(c, 0xCB020062u);
    wa64_bl(ctx, ctx->rt_write);
    wa64_b4(c, 0xA94153F3u);
    wa64_b4(c, 0xA8C67BFDu);
    wa64_b4(c, 0xD65F03C0u);
}
