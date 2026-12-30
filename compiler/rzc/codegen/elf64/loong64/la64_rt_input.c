#include "codegen/elf64/loong64/la64_internal.h"

void la64_emit_rt_input(LA64Ctx *ctx) {
    TextBuffer *c = &ctx->code;

    la64_bind_label(ctx, ctx->rt_read_input);
    la64_b4(c, 0x0015008Cu);
    la64_b4(c, 0x001500ADu);
    int ri_eof = la64_new_label(ctx);
    int ri_loop = la64_new_label(ctx);
    int ri_end = la64_new_label(ctx);
    la64_b4(c, 0x5C0009A0u);
    la64_b(ctx, ri_eof);
    la64_b4(c, 0x02FFFDA0u | 13u);
    la64_li64(c, 14, 0);
    la64_bind_label(ctx, ri_loop);
    la64_b4(c, 0x600009CDu);
    la64_b(ctx, ri_end);
    la64_b4(c, 0x02FFC063u);
    la64_li64(c, 4, 0);
    la64_b4(c, 0x00150065u);
    la64_li64(c, 6, 1);
    la64_li64(c, 11, 63);
    la64_b4(c, 0x002B0000u);
    la64_b4(c, 0x2A00006Fu);
    la64_b4(c, 0x02C04063u);
    la64_b4(c, 0x60000804u);
    la64_b(ctx, ri_end);
    la64_li64(c, 16, '\n');
    la64_b4(c, 0x5C0009F0u);
    la64_b(ctx, ri_end);
    la64_b4(c, 0x0010B991u);
    la64_b4(c, 0x2900022Fu);
    la64_b4(c, 0x02C005CEu);
    la64_b(ctx, ri_loop);
    la64_bind_label(ctx, ri_end);
    la64_b4(c, 0x0010B991u);
    la64_b4(c, 0x29000220u);
    la64_li64(c, 4, 1);
    la64_b4(c, 0x4C000020u);
    la64_bind_label(ctx, ri_eof);
    la64_li64(c, 4, 0);
    la64_b4(c, 0x4C000020u);

    la64_bind_label(ctx, ctx->rt_read_int);
    la64_b4(c, 0x02FEC063u);
    la64_b4(c, 0x29C12061u);
    la64_b4(c, 0x00150064u);
    la64_li64(c, 5, 64);
    la64_bl(ctx, ctx->rt_read_input);
    la64_b4(c, 0x00150064u);
    la64_bl(ctx, ctx->rt_parse_int);
    la64_b4(c, 0x28C12061u);
    la64_b4(c, 0x02C14063u);
    la64_b4(c, 0x4C000020u);

    la64_bind_label(ctx, ctx->rt_read_double);
    la64_b4(c, 0x02FEC063u);
    la64_b4(c, 0x29C12061u);
    la64_b4(c, 0x00150064u);
    la64_li64(c, 5, 64);
    la64_bl(ctx, ctx->rt_read_input);
    la64_b4(c, 0x00150064u);
    la64_bl(ctx, ctx->rt_parse_double);
    la64_b4(c, 0x28C12061u);
    la64_b4(c, 0x02C14063u);
    la64_b4(c, 0x4C000020u);
}
