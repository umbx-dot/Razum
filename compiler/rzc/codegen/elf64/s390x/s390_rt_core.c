#include "codegen/elf64/s390x/s390_internal.h"

static void emit_rt_write_uint_body(S390Ctx *ctx, bool is_signed) {
    TextBuffer *c = &ctx->code;
    s390_agfi(c, 15, -64);
    s390_rxy(c, 0xE3, 0x24, 14, 0, 15, 0);
    s390_rxy(c, 0xE3, 0x24, 7, 0, 15, 8);
    s390_rxy(c, 0xE3, 0x24, 8, 0, 15, 16);
    s390_rxy(c, 0xE3, 0x24, 9, 0, 15, 24);
    s390_rxy(c, 0xE3, 0x24, 10, 0, 15, 32);
    s390_rre(c, 0xB904u, 7, 2);
    s390_li64(c, 8, 0);
    if (is_signed) {
        s390_rre(c, 0xB902u, 3, 3);
        int i_pos = s390_new_label(ctx);
        s390_brcl(ctx, 10, i_pos);
        s390_rre(c, 0xB903u, 3, 3);
        s390_li64(c, 8, 1);
        s390_bind_label(ctx, i_pos);
    }
    s390_rre(c, 0xB904u, 6, 15);
    s390_agfi(c, 6, 62);
    s390_rre(c, 0xB904u, 9, 6);
    s390_li64(c, 10, 10);
    int i_loop = s390_new_label(ctx);
    s390_bind_label(ctx, i_loop);
    s390_rre(c, 0xB904u, 5, 3);
    s390_li64(c, 4, 0);
    s390_rre(c, 0xB987u, 4, 10);
    s390_agfi(c, 4, 48);
    s390_agfi(c, 6, -1);
    s390_rxy(c, 0xE3, 0x72, 4, 0, 6, 0);
    s390_rre(c, 0xB904u, 3, 5);
    s390_rre(c, 0xB902u, 3, 3);
    s390_brcl(ctx, 7, i_loop);
    if (is_signed) {
        s390_rre(c, 0xB902u, 8, 8);
        int no_m = s390_new_label(ctx);
        s390_brcl(ctx, 8, no_m);
        s390_agfi(c, 6, -1);
        s390_li64(c, 4, 45);
        s390_rxy(c, 0xE3, 0x72, 4, 0, 6, 0);
        s390_bind_label(ctx, no_m);
    }
    s390_rre(c, 0xB904u, 2, 7);
    s390_rre(c, 0xB904u, 3, 6);
    s390_rre(c, 0xB904u, 4, 9);
    s390_rre(c, 0xB909u, 4, 6);
    s390_brasl(ctx, ctx->rt_write);
    s390_rxy(c, 0xE3, 0x04, 14, 0, 15, 0);
    s390_rxy(c, 0xE3, 0x04, 7, 0, 15, 8);
    s390_rxy(c, 0xE3, 0x04, 8, 0, 15, 16);
    s390_rxy(c, 0xE3, 0x04, 9, 0, 15, 24);
    s390_rxy(c, 0xE3, 0x04, 10, 0, 15, 32);
    s390_agfi(c, 15, 64);
    s390_be2(c, 0x07FEu);
}

void s390_emit_rt_core(S390Ctx *ctx) {
    TextBuffer *c = &ctx->code;

    s390_bind_label(ctx, ctx->rt_write);
    s390_li64(c, 1, 4);
    s390_be2(c, 0x0A00u);
    s390_be2(c, 0x07FEu);

    s390_bind_label(ctx, ctx->rt_strlen);
    s390_rre(c, 0xB904u, 3, 2);
    s390_li64(c, 2, 0);
    int sl_done = s390_new_label(ctx);
    s390_rre(c, 0xB902u, 3, 3);
    s390_brcl(ctx, 8, sl_done);
    int sl_loop = s390_new_label(ctx);
    s390_bind_label(ctx, sl_loop);
    s390_rxy(c, 0xE3, 0x90, 4, 2, 3, 0);
    s390_rre(c, 0xB902u, 4, 4);
    s390_brcl(ctx, 8, sl_done);
    s390_agfi(c, 2, 1);
    s390_brcl(ctx, 15, sl_loop);
    s390_bind_label(ctx, sl_done);
    s390_be2(c, 0x07FEu);

    s390_bind_label(ctx, ctx->rt_write_cstr);
    s390_agfi(c, 15, -32);
    s390_rxy(c, 0xE3, 0x24, 14, 0, 15, 0);
    s390_rxy(c, 0xE3, 0x24, 7, 0, 15, 8);
    s390_rxy(c, 0xE3, 0x24, 8, 0, 15, 16);
    s390_rre(c, 0xB904u, 7, 2);
    s390_rre(c, 0xB904u, 8, 3);
    s390_rre(c, 0xB904u, 2, 3);
    s390_brasl(ctx, ctx->rt_strlen);
    s390_rre(c, 0xB904u, 4, 2);
    s390_rre(c, 0xB904u, 2, 7);
    s390_rre(c, 0xB904u, 3, 8);
    s390_brasl(ctx, ctx->rt_write);
    s390_rxy(c, 0xE3, 0x04, 14, 0, 15, 0);
    s390_rxy(c, 0xE3, 0x04, 7, 0, 15, 8);
    s390_rxy(c, 0xE3, 0x04, 8, 0, 15, 16);
    s390_agfi(c, 15, 32);
    s390_be2(c, 0x07FEu);

    s390_bind_label(ctx, ctx->rt_write_i64);
    emit_rt_write_uint_body(ctx, true);

    s390_bind_label(ctx, ctx->rt_write_u64);
    emit_rt_write_uint_body(ctx, false);

    s390_bind_label(ctx, ctx->rt_alloc);
    s390_agfi(c, 15, -24);
    s390_rxy(c, 0xE3, 0x24, 7, 0, 15, 0);
    s390_rxy(c, 0xE3, 0x24, 8, 0, 15, 8);
    s390_rxy(c, 0xE3, 0x24, 9, 0, 15, 16);
    s390_rre(c, 0xB904u, 7, 2);
    s390_rre(c, 0xB902u, 7, 7);
    int al_ok = s390_new_label(ctx);
    s390_brcl(ctx, 2, al_ok);
    s390_li64(c, 7, 16);
    s390_bind_label(ctx, al_ok);
    s390_li64(c, 2, 0);
    s390_li64(c, 1, 45);
    s390_be2(c, 0x0A00u);
    s390_rre(c, 0xB904u, 8, 2);
    s390_agfi(c, 8, 15);
    s390_li64(c, 3, (uint64_t)-16);
    s390_rre(c, 0xB980u, 8, 3);
    s390_agfi(c, 7, 15);
    s390_rre(c, 0xB980u, 7, 3);
    s390_rre(c, 0xB904u, 9, 8);
    s390_rre(c, 0xB908u, 9, 7);
    s390_rre(c, 0xB904u, 2, 9);
    s390_li64(c, 1, 45);
    s390_be2(c, 0x0A00u);
    s390_rre(c, 0xB921u, 2, 9);
    int al_good = s390_new_label(ctx);
    s390_brcl(ctx, 10, al_good);
    s390_li64(c, 2, 0);
    int al_end = s390_new_label(ctx);
    s390_brcl(ctx, 15, al_end);
    s390_bind_label(ctx, al_good);
    s390_rre(c, 0xB904u, 2, 8);
    s390_bind_label(ctx, al_end);
    s390_rxy(c, 0xE3, 0x04, 7, 0, 15, 0);
    s390_rxy(c, 0xE3, 0x04, 8, 0, 15, 8);
    s390_rxy(c, 0xE3, 0x04, 9, 0, 15, 16);
    s390_agfi(c, 15, 24);
    s390_be2(c, 0x07FEu);

    s390_bind_label(ctx, ctx->rt_memcpy);
    int mc_done = s390_new_label(ctx);
    int mc_loop = s390_new_label(ctx);
    s390_rre(c, 0xB902u, 4, 4);
    s390_brcl(ctx, 12, mc_done);
    s390_bind_label(ctx, mc_loop);
    s390_rxy(c, 0xE3, 0x90, 5, 0, 3, 0);
    s390_rxy(c, 0xE3, 0x72, 5, 0, 2, 0);
    s390_agfi(c, 2, 1);
    s390_agfi(c, 3, 1);
    s390_agfi(c, 4, -1);
    s390_brcl(ctx, 7, mc_loop);
    s390_bind_label(ctx, mc_done);
    s390_be2(c, 0x07FEu);

    s390_bind_label(ctx, ctx->rt_memset);
    int ms_done = s390_new_label(ctx);
    int ms_loop = s390_new_label(ctx);
    s390_rre(c, 0xB902u, 3, 3);
    s390_brcl(ctx, 12, ms_done);
    s390_li64(c, 4, 0);
    s390_bind_label(ctx, ms_loop);
    s390_rxy(c, 0xE3, 0x72, 4, 0, 2, 0);
    s390_agfi(c, 2, 1);
    s390_agfi(c, 3, -1);
    s390_brcl(ctx, 7, ms_loop);
    s390_bind_label(ctx, ms_done);
    s390_be2(c, 0x07FEu);

    s390_bind_label(ctx, ctx->rt_bounds_trap);
    s390_li64(c, 2, 134);
    s390_li64(c, 1, 248);
    s390_be2(c, 0x0A00u);
}
