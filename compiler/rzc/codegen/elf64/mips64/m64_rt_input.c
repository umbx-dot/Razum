#include "codegen/elf64/mips64/m64_internal.h"

void m64_emit_rt_input(M64Ctx *ctx) {
    m64_bind_label(ctx, ctx->rt_read_input);
    m64_mov(ctx, M_T0, M_A0);
    m64_mov(ctx, M_T1, M_A1);
    int ri_eof = m64_new_label(ctx), ri_loop = m64_new_label(ctx), ri_end = m64_new_label(ctx);
    m64_bcmp(ctx, 0x04u, M_T1, M_ZERO, ri_eof);
    m64_daddiu(ctx, M_T1, M_T1, -1);
    m64_li64(ctx, M_T2, 0);
    m64_bind_label(ctx, ri_loop);
    m64_r(ctx, M_T2, M_T1, M_T3, 0, 0x2Au);
    m64_bcmp(ctx, 0x04u, M_T3, M_ZERO, ri_end);
    m64_daddiu(ctx, M_SP, M_SP, -16);
    m64_li64(ctx, M_A0, 0);
    m64_mov(ctx, M_A1, M_SP);
    m64_li64(ctx, M_A2, 1);
    m64_li64(ctx, M_V0, M64_SYS_READ);
    m64_syscall(ctx);
    m64_lbu(ctx, M_T3, M_SP, 0);
    m64_daddiu(ctx, M_SP, M_SP, 16);
    m64_i(ctx, 0x07u, M_V0, M_ZERO, 3);
    m64_nop(ctx);
    m64_b(ctx, ri_end);
    m64_li64(ctx, M_T8, '\n');
    m64_bcmp(ctx, 0x04u, M_T3, M_T8, ri_end);
    m64_daddu(ctx, M_T9, M_T0, M_T2);
    m64_sb(ctx, M_T3, M_T9, 0);
    m64_daddiu(ctx, M_T2, M_T2, 1);
    m64_b(ctx, ri_loop);
    m64_bind_label(ctx, ri_end);
    m64_daddu(ctx, M_T9, M_T0, M_T2);
    m64_sb(ctx, M_ZERO, M_T9, 0);
    m64_li64(ctx, M_V0, 1);
    m64_jr(ctx, M_RA);
    m64_bind_label(ctx, ri_eof);
    m64_li64(ctx, M_V0, 0);
    m64_jr(ctx, M_RA);

    m64_bind_label(ctx, ctx->rt_read_int);
    m64_daddiu(ctx, M_SP, M_SP, -80);
    m64_sd(ctx, M_RA, M_SP, 72);
    m64_mov(ctx, M_A0, M_SP);
    m64_li64(ctx, M_A1, 64);
    m64_jal(ctx, ctx->rt_read_input);
    m64_mov(ctx, M_A0, M_SP);
    m64_jal(ctx, ctx->rt_parse_int);
    m64_ld(ctx, M_RA, M_SP, 72);
    m64_daddiu(ctx, M_SP, M_SP, 80);
    m64_jr(ctx, M_RA);

    m64_bind_label(ctx, ctx->rt_read_double);
    m64_daddiu(ctx, M_SP, M_SP, -80);
    m64_sd(ctx, M_RA, M_SP, 72);
    m64_mov(ctx, M_A0, M_SP);
    m64_li64(ctx, M_A1, 64);
    m64_jal(ctx, ctx->rt_read_input);
    m64_mov(ctx, M_A0, M_SP);
    m64_jal(ctx, ctx->rt_parse_double);
    m64_ld(ctx, M_RA, M_SP, 72);
    m64_daddiu(ctx, M_SP, M_SP, 80);
    m64_jr(ctx, M_RA);
}
