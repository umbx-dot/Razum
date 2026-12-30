#include "codegen/elf64/sparc64/s64_internal.h"

void s64_emit_rt_input(S64Ctx *ctx) {
    s64_bind_label(ctx, ctx->rt_read_input);
    s64_save(ctx, 208);
    s64_mov(ctx, S_L0, S_I0);
    s64_mov(ctx, S_L1, S_I1);
    int ri_eof = s64_new_label(ctx), ri_loop = s64_new_label(ctx), ri_end = s64_new_label(ctx);
    s64_bcmp(ctx, 0x01u, S_L1, S_G0, ri_eof);
    s64_alu_i(ctx, 0x04u, S_L1, S_L1, 1);
    s64_li64(ctx, S_L2, 0);
    s64_bind_label(ctx, ri_loop);
    s64_bcmp(ctx, 0x0Bu, S_L2, S_L1, ri_end);
    s64_li64(ctx, S_O0, 0);
    s64_sub_fp(ctx, S_O1, 8);
    s64_li64(ctx, S_O2, 1);
    s64_li64(ctx, S_G1, S64_SYS_READ);
    s64_syscall(ctx);
    s64_bcmp(ctx, 0x02u, S_O0, S_G0, ri_end);
    s64_sub_fp(ctx, S_G2, 8);
    s64_ld_i(ctx, 0x01u, S_G2, S_G2, 0);
    s64_li64(ctx, S_G3, '\n');
    s64_bcmp(ctx, 0x01u, S_G2, S_G3, ri_end);
    s64_alu_r(ctx, 0x00u, S_G4, S_L0, S_L2);
    s64_st_i(ctx, 0x05u, S_G2, S_G4, 0);
    s64_alu_i(ctx, 0x00u, S_L2, S_L2, 1);
    s64_b(ctx, ri_loop);
    s64_bind_label(ctx, ri_end);
    s64_alu_r(ctx, 0x00u, S_G4, S_L0, S_L2);
    s64_st_i(ctx, 0x05u, S_G0, S_G4, 0);
    s64_li64(ctx, S_O0, 1);
    s64_ret_restore(ctx);
    s64_bind_label(ctx, ri_eof);
    s64_li64(ctx, S_O0, 0);
    s64_ret_restore(ctx);

    s64_bind_label(ctx, ctx->rt_read_int);
    s64_save(ctx, 256);
    s64_sub_fp(ctx, S_O0, 64);
    s64_li64(ctx, S_O1, 64);
    s64_call(ctx, ctx->rt_read_input);
    s64_sub_fp(ctx, S_O0, 64);
    s64_call(ctx, ctx->rt_parse_int);
    s64_ret_restore(ctx);

    s64_bind_label(ctx, ctx->rt_read_double);
    s64_save(ctx, 256);
    s64_sub_fp(ctx, S_O0, 64);
    s64_li64(ctx, S_O1, 64);
    s64_call(ctx, ctx->rt_read_input);
    s64_sub_fp(ctx, S_O0, 64);
    s64_call(ctx, ctx->rt_parse_double);
    s64_ret_restore(ctx);
}
