#include "codegen/elf64/mips64/m64_internal.h"

static void m64_emit_num_to_text(M64Ctx *ctx, bool is_signed) {
    m64_daddiu(ctx, M_SP, M_SP, -64);
    m64_sd(ctx, M_RA, M_SP, 56);
    m64_sd(ctx, M_S0, M_SP, 48);
    m64_sd(ctx, M_S1, M_SP, 40);
    m64_mov(ctx, M_S0, M_A0);
    m64_mov(ctx, M_S1, M_A1);
    int zret = m64_new_label(ctx), end = m64_new_label(ctx);
    m64_bcmp(ctx, 0x04u, M_S1, M_ZERO, zret);
    m64_li64(ctx, M_T3, 0);
    if (is_signed) {
        int pos = m64_new_label(ctx);
        m64_bgez(ctx, M_A2, true, pos);
        m64_dsubu(ctx, M_A2, M_ZERO, M_A2);
        m64_li64(ctx, M_T3, 1);
        m64_bind_label(ctx, pos);
    }
    m64_daddiu(ctx, M_T0, M_SP, 32);
    m64_mov(ctx, M_T1, M_T0);
    m64_li64(ctx, M_T2, 10);
    int dloop = m64_new_label(ctx);
    m64_bind_label(ctx, dloop);
    m64_r(ctx, M_A2, M_T2, 0, 0, 0x1Fu);
    m64_r(ctx, 0, 0, M_A3, 0, 0x12u);
    m64_r(ctx, 0, 0, M_T8, 0, 0x10u);
    m64_daddiu(ctx, M_T8, M_T8, '0');
    m64_daddiu(ctx, M_T0, M_T0, -1);
    m64_sb(ctx, M_T8, M_T0, 0);
    m64_mov(ctx, M_A2, M_A3);
    m64_bcmp(ctx, 0x05u, M_A2, M_ZERO, dloop);
    if (is_signed) {
        int nm = m64_new_label(ctx);
        m64_bcmp(ctx, 0x04u, M_T3, M_ZERO, nm);
        m64_daddiu(ctx, M_T0, M_T0, -1);
        m64_li64(ctx, M_T8, '-');
        m64_sb(ctx, M_T8, M_T0, 0);
        m64_bind_label(ctx, nm);
    }
    m64_daddiu(ctx, M_T3, M_S1, -1);
    m64_li64(ctx, M_V0, 0);
    int cloop = m64_new_label(ctx), cdone = m64_new_label(ctx);
    m64_bind_label(ctx, cloop);
    m64_bcmp(ctx, 0x04u, M_T0, M_T1, cdone);
    m64_r(ctx, M_V0, M_T3, M_T8, 0, 0x2Au);
    m64_bcmp(ctx, 0x04u, M_T8, M_ZERO, cdone);
    m64_lbu(ctx, M_T8, M_T0, 0);
    m64_daddu(ctx, M_T9, M_S0, M_V0);
    m64_sb(ctx, M_T8, M_T9, 0);
    m64_daddiu(ctx, M_T0, M_T0, 1);
    m64_daddiu(ctx, M_V0, M_V0, 1);
    m64_b(ctx, cloop);
    m64_bind_label(ctx, cdone);
    m64_daddu(ctx, M_T9, M_S0, M_V0);
    m64_sb(ctx, M_ZERO, M_T9, 0);
    m64_b(ctx, end);
    m64_bind_label(ctx, zret);
    m64_li64(ctx, M_V0, 0);
    m64_bind_label(ctx, end);
    m64_ld(ctx, M_RA, M_SP, 56);
    m64_ld(ctx, M_S0, M_SP, 48);
    m64_ld(ctx, M_S1, M_SP, 40);
    m64_daddiu(ctx, M_SP, M_SP, 64);
    m64_jr(ctx, M_RA);
}

void m64_emit_rt_fmt(M64Ctx *ctx) {
    m64_bind_label(ctx, ctx->rt_int_to_text);
    m64_emit_num_to_text(ctx, true);

    m64_bind_label(ctx, ctx->rt_ulong_to_text);
    m64_emit_num_to_text(ctx, false);

    m64_bind_label(ctx, ctx->rt_double_to_text);
    m64_daddiu(ctx, M_SP, M_SP, -16);
    m64_sd(ctx, M_RA, M_SP, 8);
    m64_fp_op(ctx, 0x11u, 0, MF_RES, MF_TMP, 0x09u);
    m64_dmfc1(ctx, M_A2, MF_TMP);
    m64_jal(ctx, ctx->rt_int_to_text);
    m64_ld(ctx, M_RA, M_SP, 8);
    m64_daddiu(ctx, M_SP, M_SP, 16);
    m64_jr(ctx, M_RA);

    m64_bind_label(ctx, ctx->rt_write_f64);
    m64_daddiu(ctx, M_SP, M_SP, -64);
    m64_sd(ctx, M_RA, M_SP, 56);
    m64_sd(ctx, M_S0, M_SP, 48);
    m64_mov(ctx, M_S0, M_A0);
    m64_mov(ctx, M_A0, M_SP);
    m64_li64(ctx, M_A1, 48);
    m64_jal(ctx, ctx->rt_double_to_text);
    m64_mov(ctx, M_A2, M_V0);
    m64_mov(ctx, M_A0, M_S0);
    m64_mov(ctx, M_A1, M_SP);
    m64_jal(ctx, ctx->rt_write);
    m64_ld(ctx, M_RA, M_SP, 56);
    m64_ld(ctx, M_S0, M_SP, 48);
    m64_daddiu(ctx, M_SP, M_SP, 64);
    m64_jr(ctx, M_RA);

    m64_bind_label(ctx, ctx->rt_parse_int);
    int pi_ws = m64_new_label(ctx), pi_sign = m64_new_label(ctx);
    int pi_neg = m64_new_label(ctx), pi_loop = m64_new_label(ctx);
    int pi_done = m64_new_label(ctx), pi_ret = m64_new_label(ctx);
    m64_mov(ctx, M_T0, M_A0);
    m64_li64(ctx, M_V0, 0);
    m64_li64(ctx, M_T1, 0);
    m64_bcmp(ctx, 0x04u, M_T0, M_ZERO, pi_done);
    m64_bind_label(ctx, pi_ws);
    m64_lbu(ctx, M_T2, M_T0, 0);
    m64_li64(ctx, M_T3, ' ');
    m64_bcmp(ctx, 0x05u, M_T2, M_T3, pi_sign);
    m64_daddiu(ctx, M_T0, M_T0, 1);
    m64_b(ctx, pi_ws);
    m64_bind_label(ctx, pi_sign);
    m64_li64(ctx, M_T3, '-');
    m64_bcmp(ctx, 0x04u, M_T2, M_T3, pi_neg);
    m64_li64(ctx, M_T3, '+');
    m64_bcmp(ctx, 0x05u, M_T2, M_T3, pi_loop);
    m64_daddiu(ctx, M_T0, M_T0, 1);
    m64_b(ctx, pi_loop);
    m64_bind_label(ctx, pi_neg);
    m64_li64(ctx, M_T1, 1);
    m64_daddiu(ctx, M_T0, M_T0, 1);
    m64_bind_label(ctx, pi_loop);
    m64_lbu(ctx, M_T2, M_T0, 0);
    m64_daddiu(ctx, M_T2, M_T2, -'0');
    m64_bgez(ctx, M_T2, false, pi_done);
    m64_li64(ctx, M_T3, 10);
    m64_r(ctx, M_T2, M_T3, M_T8, 0, 0x2Au);
    m64_bcmp(ctx, 0x04u, M_T8, M_ZERO, pi_done);
    m64_r(ctx, M_V0, M_T3, 0, 0, 0x1Cu);
    m64_r(ctx, 0, 0, M_V0, 0, 0x12u);
    m64_daddu(ctx, M_V0, M_V0, M_T2);
    m64_daddiu(ctx, M_T0, M_T0, 1);
    m64_b(ctx, pi_loop);
    m64_bind_label(ctx, pi_done);
    m64_bcmp(ctx, 0x04u, M_T1, M_ZERO, pi_ret);
    m64_dsubu(ctx, M_V0, M_ZERO, M_V0);
    m64_bind_label(ctx, pi_ret);
    m64_jr(ctx, M_RA);

    m64_bind_label(ctx, ctx->rt_parse_double);
    m64_daddiu(ctx, M_SP, M_SP, -16);
    m64_sd(ctx, M_RA, M_SP, 8);
    m64_jal(ctx, ctx->rt_parse_int);
    m64_dmtc1(ctx, M_V0, MF_RES);
    m64_fp_op(ctx, 0x15u, 0, MF_RES, MF_RES, 0x21u);
    m64_ld(ctx, M_RA, M_SP, 8);
    m64_daddiu(ctx, M_SP, M_SP, 16);
    m64_jr(ctx, M_RA);
}
