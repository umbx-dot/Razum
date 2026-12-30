#include "codegen/elf64/s390x/s390_internal.h"

void s390_emit_rt_misc(S390Ctx *ctx) {
    TextBuffer *c = &ctx->code;

    s390_bind_label(ctx, ctx->rt_json_ascii_end);
    int ja_loop = s390_new_label(ctx);
    int ja_done = s390_new_label(ctx);
    s390_rre(c, 0xB904u, 5, 2);
    s390_rre(c, 0xB904u, 2, 4);
    s390_bind_label(ctx, ja_loop);
    s390_rre(c, 0xB920u, 2, 3);
    s390_brcl(ctx, 10, ja_done);
    s390_rxy(c, 0xE3, 0x90, 6, 2, 5, 0);
    s390_li64(c, 4, 0x22);
    s390_rre(c, 0xB920u, 6, 4);
    s390_brcl(ctx, 8, ja_done);
    s390_li64(c, 4, 0x5C);
    s390_rre(c, 0xB920u, 6, 4);
    s390_brcl(ctx, 8, ja_done);
    s390_li64(c, 4, 0x20);
    s390_rre(c, 0xB920u, 6, 4);
    s390_brcl(ctx, 4, ja_done);
    s390_li64(c, 4, 0x7F);
    s390_rre(c, 0xB920u, 6, 4);
    s390_brcl(ctx, 10, ja_done);
    s390_agfi(c, 2, 1);
    s390_brcl(ctx, 15, ja_loop);
    s390_bind_label(ctx, ja_done);
    s390_be2(c, 0x07FEu);

    s390_bind_label(ctx, ctx->rt_copy_u32);
    int c32_l = s390_new_label(ctx);
    int c32_d = s390_new_label(ctx);
    s390_rre(c, 0xB902u, 4, 4);
    s390_brcl(ctx, 12, c32_d);
    s390_bind_label(ctx, c32_l);
    s390_rxy(c, 0xE3, 0x16, 5, 0, 3, 0);
    s390_rxy(c, 0xE3, 0x50, 5, 0, 2, 0);
    s390_agfi(c, 2, 4);
    s390_agfi(c, 3, 4);
    s390_agfi(c, 4, -1);
    s390_brcl(ctx, 7, c32_l);
    s390_bind_label(ctx, c32_d);
    s390_be2(c, 0x07FEu);

    s390_bind_label(ctx, ctx->rt_fill_u32);
    int f32_l = s390_new_label(ctx);
    int f32_d = s390_new_label(ctx);
    s390_rre(c, 0xB902u, 3, 3);
    s390_brcl(ctx, 12, f32_d);
    s390_bind_label(ctx, f32_l);
    s390_rxy(c, 0xE3, 0x50, 4, 0, 2, 0);
    s390_agfi(c, 2, 4);
    s390_agfi(c, 3, -1);
    s390_brcl(ctx, 7, f32_l);
    s390_bind_label(ctx, f32_d);
    s390_be2(c, 0x07FEu);
}
