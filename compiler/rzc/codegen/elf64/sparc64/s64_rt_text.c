#include "codegen/elf64/sparc64/s64_internal.h"

static void s64_emit_copy_tail(S64Ctx *ctx) {
    int loop = s64_new_label(ctx), done = s64_new_label(ctx);
    s64_bind_label(ctx, loop);
    s64_bcmp(ctx, 0x01u, S_G3, S_G0, done);
    s64_ld_i(ctx, 0x01u, S_G4, S_O2, 0);
    s64_bcmp(ctx, 0x01u, S_G4, S_G0, done);
    s64_st_i(ctx, 0x05u, S_G4, S_G2, 0);
    s64_alu_i(ctx, 0x00u, S_G2, S_G2, 1);
    s64_alu_i(ctx, 0x00u, S_O2, S_O2, 1);
    s64_alu_i(ctx, 0x04u, S_G3, S_G3, 1);
    s64_b(ctx, loop);
    s64_bind_label(ctx, done);
    s64_st_i(ctx, 0x05u, S_G0, S_G2, 0);
    s64_alu_r(ctx, 0x04u, S_O0, S_G2, S_O0);
    s64_ret_leaf(ctx);
}

void s64_emit_rt_text(S64Ctx *ctx) {
    s64_bind_label(ctx, ctx->rt_strcmp);
    int sc_loop = s64_new_label(ctx), sc_diff = s64_new_label(ctx), sc_eq = s64_new_label(ctx);
    s64_bind_label(ctx, sc_loop);
    s64_ld_i(ctx, 0x01u, S_G2, S_O0, 0);
    s64_ld_i(ctx, 0x01u, S_G3, S_O1, 0);
    s64_bcmp(ctx, 0x09u, S_G2, S_G3, sc_diff);
    s64_bcmp(ctx, 0x01u, S_G2, S_G0, sc_eq);
    s64_alu_i(ctx, 0x00u, S_O0, S_O0, 1);
    s64_alu_i(ctx, 0x00u, S_O1, S_O1, 1);
    s64_b(ctx, sc_loop);
    s64_bind_label(ctx, sc_diff);
    s64_alu_r(ctx, 0x04u, S_O0, S_G2, S_G3);
    s64_ret_leaf(ctx);
    s64_bind_label(ctx, sc_eq);
    s64_li64(ctx, S_O0, 0);
    s64_ret_leaf(ctx);

    s64_bind_label(ctx, ctx->rt_text_copy);
    int tc_ret0 = s64_new_label(ctx);
    s64_bcmp(ctx, 0x01u, S_O1, S_G0, tc_ret0);
    s64_mov(ctx, S_G2, S_O0);
    s64_alu_i(ctx, 0x04u, S_G3, S_O1, 1);
    s64_emit_copy_tail(ctx);
    s64_bind_label(ctx, tc_ret0);
    s64_li64(ctx, S_O0, 0);
    s64_ret_leaf(ctx);

    s64_bind_label(ctx, ctx->rt_text_concat);
    int ca_ret0 = s64_new_label(ctx), ca_skip = s64_new_label(ctx), ca_copy = s64_new_label(ctx);
    s64_bcmp(ctx, 0x01u, S_O1, S_G0, ca_ret0);
    s64_mov(ctx, S_G2, S_O0);
    s64_alu_i(ctx, 0x04u, S_G3, S_O1, 1);
    s64_bind_label(ctx, ca_skip);
    s64_bcmp(ctx, 0x01u, S_G3, S_G0, ca_copy);
    s64_ld_i(ctx, 0x01u, S_G4, S_G2, 0);
    s64_bcmp(ctx, 0x01u, S_G4, S_G0, ca_copy);
    s64_alu_i(ctx, 0x00u, S_G2, S_G2, 1);
    s64_alu_i(ctx, 0x04u, S_G3, S_G3, 1);
    s64_b(ctx, ca_skip);
    s64_bind_label(ctx, ca_copy);
    s64_emit_copy_tail(ctx);
    s64_bind_label(ctx, ca_ret0);
    s64_li64(ctx, S_O0, 0);
    s64_ret_leaf(ctx);

    s64_bind_label(ctx, ctx->rt_find_char);
    int fc_loop = s64_new_label(ctx), fc_hit = s64_new_label(ctx), fc_miss = s64_new_label(ctx);
    s64_bcmp(ctx, 0x01u, S_O0, S_G0, fc_miss);
    s64_alu_i(ctx, 0x01u, S_O1, S_O1, 0xFF);
    s64_bcmp(ctx, 0x01u, S_O1, S_G0, fc_miss);
    s64_mov(ctx, S_G2, S_O0);
    s64_bind_label(ctx, fc_loop);
    s64_ld_i(ctx, 0x01u, S_G3, S_G2, 0);
    s64_bcmp(ctx, 0x01u, S_G3, S_O1, fc_hit);
    s64_bcmp(ctx, 0x01u, S_G3, S_G0, fc_miss);
    s64_alu_i(ctx, 0x00u, S_G2, S_G2, 1);
    s64_b(ctx, fc_loop);
    s64_bind_label(ctx, fc_hit);
    s64_alu_r(ctx, 0x04u, S_O0, S_G2, S_O0);
    s64_ret_leaf(ctx);
    s64_bind_label(ctx, fc_miss);
    s64_li64(ctx, S_O0, (uint64_t)-1);
    s64_ret_leaf(ctx);

    s64_bind_label(ctx, ctx->rt_find_byte);
    int fb_loop = s64_new_label(ctx), fb_hit = s64_new_label(ctx), fb_miss = s64_new_label(ctx);
    s64_alu_i(ctx, 0x01u, S_O2, S_O2, 0xFF);
    s64_mov(ctx, S_G2, S_O0);
    s64_bind_label(ctx, fb_loop);
    s64_bcmp(ctx, 0x01u, S_O1, S_G0, fb_miss);
    s64_ld_i(ctx, 0x01u, S_G3, S_G2, 0);
    s64_bcmp(ctx, 0x01u, S_G3, S_O2, fb_hit);
    s64_alu_i(ctx, 0x00u, S_G2, S_G2, 1);
    s64_alu_i(ctx, 0x04u, S_O1, S_O1, 1);
    s64_b(ctx, fb_loop);
    s64_bind_label(ctx, fb_hit);
    s64_alu_r(ctx, 0x04u, S_O0, S_G2, S_O0);
    s64_ret_leaf(ctx);
    s64_bind_label(ctx, fb_miss);
    s64_li64(ctx, S_O0, (uint64_t)-1);
    s64_ret_leaf(ctx);

    s64_bind_label(ctx, ctx->rt_json_ascii_end);
    int ja_loop = s64_new_label(ctx), ja_done = s64_new_label(ctx);
    s64_mov(ctx, S_G2, S_O2);
    s64_bind_label(ctx, ja_loop);
    s64_bcmp(ctx, 0x0Bu, S_G2, S_O1, ja_done);
    s64_alu_r(ctx, 0x00u, S_G3, S_O0, S_G2);
    s64_ld_i(ctx, 0x01u, S_G3, S_G3, 0);
    s64_li64(ctx, S_G4, '"');
    s64_bcmp(ctx, 0x01u, S_G3, S_G4, ja_done);
    s64_li64(ctx, S_G4, '\\');
    s64_bcmp(ctx, 0x01u, S_G3, S_G4, ja_done);
    s64_li64(ctx, S_G4, 32);
    s64_bcmp(ctx, 0x03u, S_G3, S_G4, ja_done);
    s64_li64(ctx, S_G4, 128);
    s64_bcmp(ctx, 0x0Bu, S_G3, S_G4, ja_done);
    s64_alu_i(ctx, 0x00u, S_G2, S_G2, 1);
    s64_b(ctx, ja_loop);
    s64_bind_label(ctx, ja_done);
    s64_mov(ctx, S_O0, S_G2);
    s64_ret_leaf(ctx);
}
