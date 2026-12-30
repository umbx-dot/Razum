#include "codegen/elf64/sparc64/s64_internal.h"

static void s64_emit_num_to_text(S64Ctx *ctx, bool is_signed) {
    s64_save(ctx, 256);
    s64_mov(ctx, S_L0, S_I0);
    s64_mov(ctx, S_L1, S_I1);
    s64_mov(ctx, S_L2, S_I2);
    int zret = s64_new_label(ctx), end = s64_new_label(ctx);
    s64_bcmp(ctx, 0x01u, S_L1, S_G0, zret);
    s64_li64(ctx, S_L3, 0);
    if (is_signed) {
        int pos = s64_new_label(ctx);
        s64_bcmp(ctx, 0x0Bu, S_L2, S_G0, pos);
        s64_alu_r(ctx, 0x04u, S_L2, S_G0, S_L2);
        s64_li64(ctx, S_L3, 1);
        s64_bind_label(ctx, pos);
    }
    s64_sub_fp(ctx, S_L4, 8);
    s64_mov(ctx, S_L5, S_L4);
    s64_li64(ctx, S_G2, 10);
    int dloop = s64_new_label(ctx);
    s64_bind_label(ctx, dloop);
    s64_alu_r(ctx, 0x0Du, S_G3, S_L2, S_G2);
    s64_alu_r(ctx, 0x09u, S_G4, S_G3, S_G2);
    s64_alu_r(ctx, 0x04u, S_G4, S_L2, S_G4);
    s64_alu_i(ctx, 0x00u, S_G4, S_G4, '0');
    s64_alu_i(ctx, 0x04u, S_L4, S_L4, 1);
    s64_st_i(ctx, 0x05u, S_G4, S_L4, 0);
    s64_mov(ctx, S_L2, S_G3);
    s64_bcmp(ctx, 0x09u, S_L2, S_G0, dloop);
    if (is_signed) {
        int nm = s64_new_label(ctx);
        s64_bcmp(ctx, 0x01u, S_L3, S_G0, nm);
        s64_alu_i(ctx, 0x04u, S_L4, S_L4, 1);
        s64_li64(ctx, S_G4, '-');
        s64_st_i(ctx, 0x05u, S_G4, S_L4, 0);
        s64_bind_label(ctx, nm);
    }
    s64_alu_i(ctx, 0x04u, S_L3, S_L1, 1);
    s64_li64(ctx, S_O0, 0);
    int cloop = s64_new_label(ctx), cdone = s64_new_label(ctx);
    s64_bind_label(ctx, cloop);
    s64_bcmp(ctx, 0x01u, S_L4, S_L5, cdone);
    s64_bcmp(ctx, 0x0Bu, S_O0, S_L3, cdone);
    s64_ld_i(ctx, 0x01u, S_G4, S_L4, 0);
    s64_alu_r(ctx, 0x00u, S_G5, S_L0, S_O0);
    s64_st_i(ctx, 0x05u, S_G4, S_G5, 0);
    s64_alu_i(ctx, 0x00u, S_L4, S_L4, 1);
    s64_alu_i(ctx, 0x00u, S_O0, S_O0, 1);
    s64_b(ctx, cloop);
    s64_bind_label(ctx, cdone);
    s64_alu_r(ctx, 0x00u, S_G5, S_L0, S_O0);
    s64_st_i(ctx, 0x05u, S_G0, S_G5, 0);
    s64_b(ctx, end);
    s64_bind_label(ctx, zret);
    s64_li64(ctx, S_O0, 0);
    s64_bind_label(ctx, end);
    s64_ret_restore(ctx);
}

void s64_emit_rt_fmt(S64Ctx *ctx) {
    s64_bind_label(ctx, ctx->rt_int_to_text);
    s64_emit_num_to_text(ctx, true);

    s64_bind_label(ctx, ctx->rt_ulong_to_text);
    s64_emit_num_to_text(ctx, false);

    s64_bind_label(ctx, ctx->rt_double_to_text);
    s64_save(ctx, 192);
    s64_mov(ctx, S_O0, S_I0);
    s64_mov(ctx, S_O1, S_I1);
    s64_f_to_x(ctx, S_O2, SF_RES);
    s64_call(ctx, ctx->rt_int_to_text);
    s64_ret_restore(ctx);

    s64_bind_label(ctx, ctx->rt_write_f64);
    s64_save(ctx, 256);
    s64_sub_fp(ctx, S_O0, 48);
    s64_li64(ctx, S_O1, 48);
    s64_call(ctx, ctx->rt_double_to_text);
    s64_mov(ctx, S_O2, S_O0);
    s64_mov(ctx, S_O0, S_I0);
    s64_sub_fp(ctx, S_O1, 48);
    s64_call(ctx, ctx->rt_write);
    s64_ret_restore(ctx);

    s64_bind_label(ctx, ctx->rt_parse_int);
    int pi_ws = s64_new_label(ctx), pi_sign = s64_new_label(ctx);
    int pi_neg = s64_new_label(ctx), pi_loop = s64_new_label(ctx);
    int pi_done = s64_new_label(ctx), pi_ret = s64_new_label(ctx);
    s64_mov(ctx, S_G2, S_O0);
    s64_li64(ctx, S_O0, 0);
    s64_li64(ctx, S_G3, 0);
    s64_bcmp(ctx, 0x01u, S_G2, S_G0, pi_done);
    s64_bind_label(ctx, pi_ws);
    s64_ld_i(ctx, 0x01u, S_G4, S_G2, 0);
    s64_li64(ctx, S_G5, ' ');
    s64_bcmp(ctx, 0x09u, S_G4, S_G5, pi_sign);
    s64_alu_i(ctx, 0x00u, S_G2, S_G2, 1);
    s64_b(ctx, pi_ws);
    s64_bind_label(ctx, pi_sign);
    s64_li64(ctx, S_G5, '-');
    s64_bcmp(ctx, 0x01u, S_G4, S_G5, pi_neg);
    s64_li64(ctx, S_G5, '+');
    s64_bcmp(ctx, 0x09u, S_G4, S_G5, pi_loop);
    s64_alu_i(ctx, 0x00u, S_G2, S_G2, 1);
    s64_b(ctx, pi_loop);
    s64_bind_label(ctx, pi_neg);
    s64_li64(ctx, S_G3, 1);
    s64_alu_i(ctx, 0x00u, S_G2, S_G2, 1);
    s64_bind_label(ctx, pi_loop);
    s64_ld_i(ctx, 0x01u, S_G4, S_G2, 0);
    s64_alu_i(ctx, 0x04u, S_G4, S_G4, '0');
    s64_bcmp(ctx, 0x03u, S_G4, S_G0, pi_done);
    s64_li64(ctx, S_G5, 10);
    s64_bcmp(ctx, 0x0Bu, S_G4, S_G5, pi_done);
    s64_alu_r(ctx, 0x09u, S_O0, S_O0, S_G5);
    s64_alu_r(ctx, 0x00u, S_O0, S_O0, S_G4);
    s64_alu_i(ctx, 0x00u, S_G2, S_G2, 1);
    s64_b(ctx, pi_loop);
    s64_bind_label(ctx, pi_done);
    s64_bcmp(ctx, 0x01u, S_G3, S_G0, pi_ret);
    s64_alu_r(ctx, 0x04u, S_O0, S_G0, S_O0);
    s64_bind_label(ctx, pi_ret);
    s64_ret_leaf(ctx);

    s64_bind_label(ctx, ctx->rt_parse_double);
    s64_save(ctx, 192);
    s64_mov(ctx, S_O0, S_I0);
    s64_call(ctx, ctx->rt_parse_int);
    s64_x_to_f(ctx, SF_RES, S_O0);
    s64_ret_restore(ctx);
}
