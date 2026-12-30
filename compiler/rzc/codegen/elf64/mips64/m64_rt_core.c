#include "codegen/elf64/mips64/m64_internal.h"

static void m64_emit_write_num(M64Ctx *ctx, bool is_signed) {
    m64_daddiu(ctx, M_SP, M_SP, -64);
    m64_sd(ctx, M_RA, M_SP, 56);
    m64_sd(ctx, M_S0, M_SP, 48);
    m64_sd(ctx, M_S1, M_SP, 40);
    m64_mov(ctx, M_S0, M_A0);
    m64_li64(ctx, M_S1, 0);
    if (is_signed) {
        int i_pos = m64_new_label(ctx);
        m64_bgez(ctx, M_A1, true, i_pos);
        m64_dsubu(ctx, M_A1, M_ZERO, M_A1);
        m64_li64(ctx, M_S1, 1);
        m64_bind_label(ctx, i_pos);
    }
    m64_daddiu(ctx, M_A2, M_SP, 32);
    m64_mov(ctx, M_A3, M_A2);
    m64_li64(ctx, M_T0, 10);
    int i_loop = m64_new_label(ctx);
    m64_bind_label(ctx, i_loop);
    m64_r(ctx, M_A1, M_T0, 0, 0, 0x1Fu);
    m64_r(ctx, 0, 0, M_T1, 0, 0x12u);
    m64_r(ctx, 0, 0, M_T2, 0, 0x10u);
    m64_daddiu(ctx, M_T2, M_T2, '0');
    m64_daddiu(ctx, M_A2, M_A2, -1);
    m64_sb(ctx, M_T2, M_A2, 0);
    m64_mov(ctx, M_A1, M_T1);
    m64_bcmp(ctx, 0x05u, M_A1, M_ZERO, i_loop);
    if (is_signed) {
        int no_m = m64_new_label(ctx);
        m64_bcmp(ctx, 0x04u, M_S1, M_ZERO, no_m);
        m64_daddiu(ctx, M_A2, M_A2, -1);
        m64_li64(ctx, M_T2, '-');
        m64_sb(ctx, M_T2, M_A2, 0);
        m64_bind_label(ctx, no_m);
    }
    m64_mov(ctx, M_A0, M_S0);
    m64_mov(ctx, M_A1, M_A2);
    m64_dsubu(ctx, M_A2, M_A3, M_A2);
    m64_jal(ctx, ctx->rt_write);
    m64_ld(ctx, M_RA, M_SP, 56);
    m64_ld(ctx, M_S0, M_SP, 48);
    m64_ld(ctx, M_S1, M_SP, 40);
    m64_daddiu(ctx, M_SP, M_SP, 64);
    m64_jr(ctx, M_RA);
}

void m64_emit_rt_core(M64Ctx *ctx) {
    m64_bind_label(ctx, ctx->rt_write);
    m64_li64(ctx, M_V0, M64_SYS_WRITE);
    m64_syscall(ctx);
    m64_jr(ctx, M_RA);

    m64_bind_label(ctx, ctx->rt_strlen);
    m64_mov(ctx, M_A1, M_A0);
    m64_li64(ctx, M_V0, 0);
    int sl_done = m64_new_label(ctx), sl_loop = m64_new_label(ctx);
    m64_bcmp(ctx, 0x04u, M_A1, M_ZERO, sl_done);
    m64_bind_label(ctx, sl_loop);
    m64_daddu(ctx, M_T0, M_A1, M_V0);
    m64_lbu(ctx, M_T0, M_T0, 0);
    m64_bcmp(ctx, 0x04u, M_T0, M_ZERO, sl_done);
    m64_daddiu(ctx, M_V0, M_V0, 1);
    m64_b(ctx, sl_loop);
    m64_bind_label(ctx, sl_done);
    m64_jr(ctx, M_RA);

    m64_bind_label(ctx, ctx->rt_write_cstr);
    m64_daddiu(ctx, M_SP, M_SP, -32);
    m64_sd(ctx, M_RA, M_SP, 24);
    m64_sd(ctx, M_S0, M_SP, 16);
    m64_sd(ctx, M_S1, M_SP, 8);
    m64_mov(ctx, M_S0, M_A0);
    m64_mov(ctx, M_S1, M_A1);
    m64_mov(ctx, M_A0, M_A1);
    m64_jal(ctx, ctx->rt_strlen);
    m64_mov(ctx, M_A2, M_V0);
    m64_mov(ctx, M_A0, M_S0);
    m64_mov(ctx, M_A1, M_S1);
    m64_jal(ctx, ctx->rt_write);
    m64_ld(ctx, M_RA, M_SP, 24);
    m64_ld(ctx, M_S0, M_SP, 16);
    m64_ld(ctx, M_S1, M_SP, 8);
    m64_daddiu(ctx, M_SP, M_SP, 32);
    m64_jr(ctx, M_RA);

    m64_bind_label(ctx, ctx->rt_write_i64);
    m64_emit_write_num(ctx, true);

    m64_bind_label(ctx, ctx->rt_write_u64);
    m64_emit_write_num(ctx, false);

    m64_bind_label(ctx, ctx->rt_alloc);
    m64_mov(ctx, M_A1, M_A0);
    m64_li64(ctx, M_A0, 0);
    m64_li64(ctx, M_A2, 3);
    m64_li64(ctx, M_A3, 0x802);
    m64_li64(ctx, M_A4, (uint64_t)-1);
    m64_li64(ctx, M_A5, 0);
    m64_li64(ctx, M_V0, M64_SYS_MMAP);
    m64_syscall(ctx);
    m64_jr(ctx, M_RA);

    m64_bind_label(ctx, ctx->rt_memcpy);
    m64_mov(ctx, M_V0, M_A0);
    m64_mov(ctx, M_T0, M_A0);
    int mc_loop = m64_new_label(ctx), mc_done = m64_new_label(ctx);
    m64_bind_label(ctx, mc_loop);
    m64_bcmp(ctx, 0x04u, M_A2, M_ZERO, mc_done);
    m64_lbu(ctx, M_T1, M_A1, 0);
    m64_sb(ctx, M_T1, M_T0, 0);
    m64_daddiu(ctx, M_T0, M_T0, 1);
    m64_daddiu(ctx, M_A1, M_A1, 1);
    m64_daddiu(ctx, M_A2, M_A2, -1);
    m64_b(ctx, mc_loop);
    m64_bind_label(ctx, mc_done);
    m64_jr(ctx, M_RA);

    m64_bind_label(ctx, ctx->rt_memset);
    m64_mov(ctx, M_V0, M_A0);
    m64_mov(ctx, M_T0, M_A0);
    int ms_loop = m64_new_label(ctx), ms_done = m64_new_label(ctx);
    m64_bind_label(ctx, ms_loop);
    m64_bcmp(ctx, 0x04u, M_A2, M_ZERO, ms_done);
    m64_sb(ctx, M_A1, M_T0, 0);
    m64_daddiu(ctx, M_T0, M_T0, 1);
    m64_daddiu(ctx, M_A2, M_A2, -1);
    m64_b(ctx, ms_loop);
    m64_bind_label(ctx, ms_done);
    m64_jr(ctx, M_RA);
}
