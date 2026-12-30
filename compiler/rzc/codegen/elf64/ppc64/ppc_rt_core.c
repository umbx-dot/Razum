#include "codegen/elf64/ppc64/ppc_internal.h"

static void ppc_emit_write_num(PPCCtx *ctx, bool is_signed) {
    ppc_mr(ctx, PPC_T0, PPC_SP);
    ppc_sp_alloc(ctx, 96);
    ppc_emit(ctx, (31u << 26) | 0x000802A6u);
    ppc_std(ctx, PPC_R0, PPC_T0, -8);
    ppc_std(ctx, 24, PPC_T0, -16);
    ppc_std(ctx, 25, PPC_T0, -24);
    ppc_mr(ctx, 24, PPC_A0);
    ppc_li64(ctx, 25, 0);
    if (is_signed) {
        int i_pos = ppc_new_label(ctx);
        ppc_cmpdi(ctx, PPC_A1, 0);
        ppc_bcond(ctx, 0, false, i_pos);
        ppc_neg(ctx, PPC_A1, PPC_A1);
        ppc_li64(ctx, 25, 1);
        ppc_bind_label(ctx, i_pos);
    }
    ppc_addi(ctx, PPC_A2, PPC_SP, 64);
    ppc_mr(ctx, PPC_A3, PPC_A2);
    ppc_li64(ctx, PPC_A4, 10);
    int i_loop = ppc_new_label(ctx);
    ppc_bind_label(ctx, i_loop);
    ppc_divdu(ctx, PPC_A5, PPC_A1, PPC_A4);
    ppc_mulld(ctx, PPC_A6, PPC_A5, PPC_A4);
    ppc_sub(ctx, PPC_A6, PPC_A1, PPC_A6);
    ppc_addi(ctx, PPC_A6, PPC_A6, '0');
    ppc_addi(ctx, PPC_A2, PPC_A2, -1);
    ppc_stb(ctx, PPC_A6, PPC_A2, 0);
    ppc_mr(ctx, PPC_A1, PPC_A5);
    ppc_cmpdi(ctx, PPC_A1, 0);
    ppc_bcond(ctx, 2, false, i_loop);
    if (is_signed) {
        int no_m = ppc_new_label(ctx);
        ppc_cmpdi(ctx, 25, 0);
        ppc_bcond(ctx, 2, true, no_m);
        ppc_addi(ctx, PPC_A2, PPC_A2, -1);
        ppc_li64(ctx, PPC_A6, '-');
        ppc_stb(ctx, PPC_A6, PPC_A2, 0);
        ppc_bind_label(ctx, no_m);
    }
    ppc_mr(ctx, PPC_A0, 24);
    ppc_mr(ctx, PPC_A1, PPC_A2);
    ppc_sub(ctx, PPC_A2, PPC_A3, PPC_A2);
    ppc_bl(ctx, ctx->rt_write);
    ppc_ld(ctx, PPC_R0, PPC_SP, 88);
    ppc_emit(ctx, (31u << 26) | 0x000803A6u);
    ppc_ld(ctx, 24, PPC_SP, 80);
    ppc_ld(ctx, 25, PPC_SP, 72);
    ppc_sp_free(ctx, 96);
    ppc_emit(ctx, 0x4E800020u);
}

void ppc_emit_rt_core(PPCCtx *ctx) {
    ppc_bind_label(ctx, ctx->rt_write);
    ppc_li64(ctx, PPC_R0, 4);
    ppc_syscall(ctx);
    ppc_emit(ctx, 0x4E800020u);

    ppc_bind_label(ctx, ctx->rt_strlen);
    ppc_mr(ctx, PPC_A1, PPC_A0);
    ppc_li64(ctx, PPC_A0, 0);
    int sl_done = ppc_new_label(ctx);
    ppc_cmpdi(ctx, PPC_A1, 0);
    ppc_bcond(ctx, 2, true, sl_done);
    int sl_loop = ppc_new_label(ctx);
    ppc_bind_label(ctx, sl_loop);
    ppc_emit(ctx, (31u << 26) | (PPC_T1 << 21) | (PPC_A1 << 16) | (PPC_A0 << 11) | (87u << 1));
    ppc_cmpdi(ctx, PPC_T1, 0);
    ppc_bcond(ctx, 2, true, sl_done);
    ppc_addi(ctx, PPC_A0, PPC_A0, 1);
    ppc_b(ctx, sl_loop);
    ppc_bind_label(ctx, sl_done);
    ppc_emit(ctx, 0x4E800020u);

    ppc_bind_label(ctx, ctx->rt_write_cstr);
    ppc_mr(ctx, PPC_T0, PPC_SP);
    ppc_sp_alloc(ctx, 32);
    ppc_emit(ctx, (31u << 26) | 0x000802A6u);
    ppc_std(ctx, PPC_R0, PPC_T0, -8);
    ppc_std(ctx, 24, PPC_T0, -16);
    ppc_std(ctx, 25, PPC_T0, -24);
    ppc_mr(ctx, 24, PPC_A0);
    ppc_mr(ctx, 25, PPC_A1);
    ppc_mr(ctx, PPC_A0, PPC_A1);
    ppc_bl(ctx, ctx->rt_strlen);
    ppc_mr(ctx, PPC_A2, PPC_A0);
    ppc_mr(ctx, PPC_A0, 24);
    ppc_mr(ctx, PPC_A1, 25);
    ppc_bl(ctx, ctx->rt_write);
    ppc_ld(ctx, PPC_R0, PPC_SP, 24);
    ppc_emit(ctx, (31u << 26) | 0x000803A6u);
    ppc_ld(ctx, 24, PPC_SP, 16);
    ppc_ld(ctx, 25, PPC_SP, 8);
    ppc_sp_free(ctx, 32);
    ppc_emit(ctx, 0x4E800020u);

    ppc_bind_label(ctx, ctx->rt_write_i64);
    ppc_emit_write_num(ctx, true);

    ppc_bind_label(ctx, ctx->rt_write_u64);
    ppc_emit_write_num(ctx, false);

    ppc_bind_label(ctx, ctx->rt_alloc);
    ppc_mr(ctx, PPC_A1, PPC_A0);
    ppc_li64(ctx, PPC_A0, 0);
    ppc_li64(ctx, PPC_A2, 3);
    ppc_li64(ctx, PPC_A3, 0x22);
    ppc_li64(ctx, PPC_A4, (uint64_t)-1);
    ppc_li64(ctx, PPC_A5, 0);
    ppc_li64(ctx, PPC_R0, 90);
    ppc_syscall(ctx);
    ppc_emit(ctx, 0x4E800020u);

    ppc_bind_label(ctx, ctx->rt_memcpy);
    ppc_mr(ctx, PPC_T1, PPC_A0);
    int mc_loop = ppc_new_label(ctx);
    int mc_done = ppc_new_label(ctx);
    ppc_bind_label(ctx, mc_loop);
    ppc_cmpdi(ctx, PPC_A2, 0);
    ppc_bcond(ctx, 2, true, mc_done);
    ppc_lbz(ctx, PPC_T0, PPC_A1, 0);
    ppc_stb(ctx, PPC_T0, PPC_T1, 0);
    ppc_addi(ctx, PPC_T1, PPC_T1, 1);
    ppc_addi(ctx, PPC_A1, PPC_A1, 1);
    ppc_addi(ctx, PPC_A2, PPC_A2, -1);
    ppc_b(ctx, mc_loop);
    ppc_bind_label(ctx, mc_done);
    ppc_emit(ctx, 0x4E800020u);

    ppc_bind_label(ctx, ctx->rt_memset);
    ppc_mr(ctx, PPC_T1, PPC_A0);
    int ms_loop = ppc_new_label(ctx);
    int ms_done = ppc_new_label(ctx);
    ppc_bind_label(ctx, ms_loop);
    ppc_cmpdi(ctx, PPC_A2, 0);
    ppc_bcond(ctx, 2, true, ms_done);
    ppc_stb(ctx, PPC_A1, PPC_T1, 0);
    ppc_addi(ctx, PPC_T1, PPC_T1, 1);
    ppc_addi(ctx, PPC_A2, PPC_A2, -1);
    ppc_b(ctx, ms_loop);
    ppc_bind_label(ctx, ms_done);
    ppc_emit(ctx, 0x4E800020u);
}
