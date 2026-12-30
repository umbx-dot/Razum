#include "codegen/elf64/sparc64/s64_internal.h"

static void s64_emit_write_num(S64Ctx *ctx, bool is_signed) {
    s64_save(ctx, 256);
    s64_mov(ctx, S_L0, S_I0);
    s64_mov(ctx, S_L1, S_I1);
    s64_li64(ctx, S_L2, 0);
    if (is_signed) {
        int i_pos = s64_new_label(ctx);
        s64_bcmp(ctx, 0x0Bu, S_L1, S_G0, i_pos);
        s64_alu_r(ctx, 0x04u, S_L1, S_G0, S_L1);
        s64_li64(ctx, S_L2, 1);
        s64_bind_label(ctx, i_pos);
    }
    s64_sub_fp(ctx, S_L3, 8);
    s64_mov(ctx, S_L4, S_L3);
    s64_li64(ctx, S_G2, 10);
    int i_loop = s64_new_label(ctx);
    s64_bind_label(ctx, i_loop);
    s64_alu_r(ctx, 0x0Du, S_G3, S_L1, S_G2);
    s64_alu_r(ctx, 0x09u, S_G4, S_G3, S_G2);
    s64_alu_r(ctx, 0x04u, S_G4, S_L1, S_G4);
    s64_alu_i(ctx, 0x00u, S_G4, S_G4, '0');
    s64_alu_i(ctx, 0x04u, S_L3, S_L3, 1);
    s64_st_i(ctx, 0x05u, S_G4, S_L3, 0);
    s64_mov(ctx, S_L1, S_G3);
    s64_bcmp(ctx, 0x09u, S_L1, S_G0, i_loop);
    if (is_signed) {
        int no_m = s64_new_label(ctx);
        s64_bcmp(ctx, 0x01u, S_L2, S_G0, no_m);
        s64_alu_i(ctx, 0x04u, S_L3, S_L3, 1);
        s64_li64(ctx, S_G4, '-');
        s64_st_i(ctx, 0x05u, S_G4, S_L3, 0);
        s64_bind_label(ctx, no_m);
    }
    s64_mov(ctx, S_O0, S_L0);
    s64_mov(ctx, S_O1, S_L3);
    s64_alu_r(ctx, 0x04u, S_O2, S_L4, S_L3);
    s64_call(ctx, ctx->rt_write);
    s64_ret_restore(ctx);
}

void s64_emit_rt_core(S64Ctx *ctx) {
    s64_bind_label(ctx, ctx->rt_write);
    s64_li64(ctx, S_G1, S64_SYS_WRITE);
    s64_syscall(ctx);
    s64_ret_leaf(ctx);

    s64_bind_label(ctx, ctx->rt_strlen);
    s64_mov(ctx, S_O1, S_O0);
    s64_li64(ctx, S_O0, 0);
    int sl_done = s64_new_label(ctx), sl_loop = s64_new_label(ctx);
    s64_bcmp(ctx, 0x01u, S_O1, S_G0, sl_done);
    s64_bind_label(ctx, sl_loop);
    s64_alu_r(ctx, 0x00u, S_G2, S_O1, S_O0);
    s64_ld_i(ctx, 0x01u, S_G2, S_G2, 0);
    s64_bcmp(ctx, 0x01u, S_G2, S_G0, sl_done);
    s64_alu_i(ctx, 0x00u, S_O0, S_O0, 1);
    s64_b(ctx, sl_loop);
    s64_bind_label(ctx, sl_done);
    s64_ret_leaf(ctx);

    s64_bind_label(ctx, ctx->rt_write_cstr);
    s64_save(ctx, 192);
    s64_mov(ctx, S_O0, S_I1);
    s64_call(ctx, ctx->rt_strlen);
    s64_mov(ctx, S_O2, S_O0);
    s64_mov(ctx, S_O0, S_I0);
    s64_mov(ctx, S_O1, S_I1);
    s64_call(ctx, ctx->rt_write);
    s64_ret_restore(ctx);

    s64_bind_label(ctx, ctx->rt_write_i64);
    s64_emit_write_num(ctx, true);

    s64_bind_label(ctx, ctx->rt_write_u64);
    s64_emit_write_num(ctx, false);

    s64_bind_label(ctx, ctx->rt_alloc);
    s64_mov(ctx, S_O1, S_O0);
    s64_li64(ctx, S_O0, 0);
    s64_li64(ctx, S_O2, 3);
    s64_li64(ctx, S_O3, 0x22);
    s64_li64(ctx, S_O4, (uint64_t)-1);
    s64_li64(ctx, S_O5, 0);
    s64_li64(ctx, S_G1, S64_SYS_MMAP);
    s64_syscall(ctx);
    s64_ret_leaf(ctx);

    s64_bind_label(ctx, ctx->rt_memcpy);
    s64_mov(ctx, S_G2, S_O0);
    int mc_loop = s64_new_label(ctx), mc_done = s64_new_label(ctx);
    s64_bind_label(ctx, mc_loop);
    s64_bcmp(ctx, 0x01u, S_O2, S_G0, mc_done);
    s64_ld_i(ctx, 0x01u, S_G3, S_O1, 0);
    s64_st_i(ctx, 0x05u, S_G3, S_G2, 0);
    s64_alu_i(ctx, 0x00u, S_G2, S_G2, 1);
    s64_alu_i(ctx, 0x00u, S_O1, S_O1, 1);
    s64_alu_i(ctx, 0x04u, S_O2, S_O2, 1);
    s64_b(ctx, mc_loop);
    s64_bind_label(ctx, mc_done);
    s64_ret_leaf(ctx);

    s64_bind_label(ctx, ctx->rt_memset);
    s64_mov(ctx, S_G2, S_O0);
    int ms_loop = s64_new_label(ctx), ms_done = s64_new_label(ctx);
    s64_bind_label(ctx, ms_loop);
    s64_bcmp(ctx, 0x01u, S_O2, S_G0, ms_done);
    s64_st_i(ctx, 0x05u, S_O1, S_G2, 0);
    s64_alu_i(ctx, 0x00u, S_G2, S_G2, 1);
    s64_alu_i(ctx, 0x04u, S_O2, S_O2, 1);
    s64_b(ctx, ms_loop);
    s64_bind_label(ctx, ms_done);
    s64_ret_leaf(ctx);
}
