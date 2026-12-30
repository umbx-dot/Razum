#include "codegen/elf64/mips64/m64_internal.h"

static void m64_emit_copy_tail(M64Ctx *ctx) {
    int loop = m64_new_label(ctx), done = m64_new_label(ctx);
    m64_bind_label(ctx, loop);
    m64_bcmp(ctx, 0x04u, M_T1, M_ZERO, done);
    m64_lbu(ctx, M_T2, M_A2, 0);
    m64_bcmp(ctx, 0x04u, M_T2, M_ZERO, done);
    m64_sb(ctx, M_T2, M_T0, 0);
    m64_daddiu(ctx, M_T0, M_T0, 1);
    m64_daddiu(ctx, M_A2, M_A2, 1);
    m64_daddiu(ctx, M_T1, M_T1, -1);
    m64_b(ctx, loop);
    m64_bind_label(ctx, done);
    m64_sb(ctx, M_ZERO, M_T0, 0);
    m64_dsubu(ctx, M_V0, M_T0, M_A0);
    m64_jr(ctx, M_RA);
}

void m64_emit_rt_text(M64Ctx *ctx) {
    m64_bind_label(ctx, ctx->rt_strcmp);
    int sc_loop = m64_new_label(ctx), sc_diff = m64_new_label(ctx), sc_eq = m64_new_label(ctx);
    m64_bind_label(ctx, sc_loop);
    m64_lbu(ctx, M_T0, M_A0, 0);
    m64_lbu(ctx, M_T1, M_A1, 0);
    m64_bcmp(ctx, 0x05u, M_T0, M_T1, sc_diff);
    m64_bcmp(ctx, 0x04u, M_T0, M_ZERO, sc_eq);
    m64_daddiu(ctx, M_A0, M_A0, 1);
    m64_daddiu(ctx, M_A1, M_A1, 1);
    m64_b(ctx, sc_loop);
    m64_bind_label(ctx, sc_diff);
    m64_dsubu(ctx, M_V0, M_T0, M_T1);
    m64_jr(ctx, M_RA);
    m64_bind_label(ctx, sc_eq);
    m64_li64(ctx, M_V0, 0);
    m64_jr(ctx, M_RA);

    m64_bind_label(ctx, ctx->rt_text_copy);
    int tc_ret0 = m64_new_label(ctx);
    m64_bcmp(ctx, 0x04u, M_A1, M_ZERO, tc_ret0);
    m64_mov(ctx, M_T0, M_A0);
    m64_daddiu(ctx, M_T1, M_A1, -1);
    m64_emit_copy_tail(ctx);
    m64_bind_label(ctx, tc_ret0);
    m64_li64(ctx, M_V0, 0);
    m64_jr(ctx, M_RA);

    m64_bind_label(ctx, ctx->rt_text_concat);
    int ca_ret0 = m64_new_label(ctx), ca_skip = m64_new_label(ctx), ca_copy = m64_new_label(ctx);
    m64_bcmp(ctx, 0x04u, M_A1, M_ZERO, ca_ret0);
    m64_mov(ctx, M_T0, M_A0);
    m64_daddiu(ctx, M_T1, M_A1, -1);
    m64_bind_label(ctx, ca_skip);
    m64_bcmp(ctx, 0x04u, M_T1, M_ZERO, ca_copy);
    m64_lbu(ctx, M_T2, M_T0, 0);
    m64_bcmp(ctx, 0x04u, M_T2, M_ZERO, ca_copy);
    m64_daddiu(ctx, M_T0, M_T0, 1);
    m64_daddiu(ctx, M_T1, M_T1, -1);
    m64_b(ctx, ca_skip);
    m64_bind_label(ctx, ca_copy);
    m64_emit_copy_tail(ctx);
    m64_bind_label(ctx, ca_ret0);
    m64_li64(ctx, M_V0, 0);
    m64_jr(ctx, M_RA);

    m64_bind_label(ctx, ctx->rt_find_char);
    int fc_loop = m64_new_label(ctx), fc_hit = m64_new_label(ctx), fc_miss = m64_new_label(ctx);
    m64_bcmp(ctx, 0x04u, M_A0, M_ZERO, fc_miss);
    m64_i(ctx, 0x0Cu, M_A1, M_A1, 0xFFu);
    m64_bcmp(ctx, 0x04u, M_A1, M_ZERO, fc_miss);
    m64_mov(ctx, M_T0, M_A0);
    m64_bind_label(ctx, fc_loop);
    m64_lbu(ctx, M_T1, M_T0, 0);
    m64_bcmp(ctx, 0x04u, M_T1, M_A1, fc_hit);
    m64_bcmp(ctx, 0x04u, M_T1, M_ZERO, fc_miss);
    m64_daddiu(ctx, M_T0, M_T0, 1);
    m64_b(ctx, fc_loop);
    m64_bind_label(ctx, fc_hit);
    m64_dsubu(ctx, M_V0, M_T0, M_A0);
    m64_jr(ctx, M_RA);
    m64_bind_label(ctx, fc_miss);
    m64_li64(ctx, M_V0, (uint64_t)-1);
    m64_jr(ctx, M_RA);

    m64_bind_label(ctx, ctx->rt_find_byte);
    int fb_loop = m64_new_label(ctx), fb_hit = m64_new_label(ctx), fb_miss = m64_new_label(ctx);
    m64_i(ctx, 0x0Cu, M_A2, M_A2, 0xFFu);
    m64_mov(ctx, M_T0, M_A0);
    m64_bind_label(ctx, fb_loop);
    m64_bcmp(ctx, 0x04u, M_A1, M_ZERO, fb_miss);
    m64_lbu(ctx, M_T1, M_T0, 0);
    m64_bcmp(ctx, 0x04u, M_T1, M_A2, fb_hit);
    m64_daddiu(ctx, M_T0, M_T0, 1);
    m64_daddiu(ctx, M_A1, M_A1, -1);
    m64_b(ctx, fb_loop);
    m64_bind_label(ctx, fb_hit);
    m64_dsubu(ctx, M_V0, M_T0, M_A0);
    m64_jr(ctx, M_RA);
    m64_bind_label(ctx, fb_miss);
    m64_li64(ctx, M_V0, (uint64_t)-1);
    m64_jr(ctx, M_RA);

    m64_bind_label(ctx, ctx->rt_json_ascii_end);
    int ja_loop = m64_new_label(ctx), ja_done = m64_new_label(ctx);
    m64_mov(ctx, M_T0, M_A2);
    m64_bind_label(ctx, ja_loop);
    m64_r(ctx, M_T0, M_A1, M_T1, 0, 0x2Au);
    m64_bcmp(ctx, 0x04u, M_T1, M_ZERO, ja_done);
    m64_daddu(ctx, M_T1, M_A0, M_T0);
    m64_lbu(ctx, M_T1, M_T1, 0);
    m64_li64(ctx, M_T2, '"');
    m64_bcmp(ctx, 0x04u, M_T1, M_T2, ja_done);
    m64_li64(ctx, M_T2, '\\');
    m64_bcmp(ctx, 0x04u, M_T1, M_T2, ja_done);
    m64_daddiu(ctx, M_T2, M_T1, -32);
    m64_bgez(ctx, M_T2, false, ja_done);
    m64_daddiu(ctx, M_T2, M_T1, -128);
    m64_bgez(ctx, M_T2, true, ja_done);
    m64_daddiu(ctx, M_T0, M_T0, 1);
    m64_b(ctx, ja_loop);
    m64_bind_label(ctx, ja_done);
    m64_mov(ctx, M_V0, M_T0);
    m64_jr(ctx, M_RA);
}
