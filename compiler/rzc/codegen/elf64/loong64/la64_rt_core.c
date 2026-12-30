#include "codegen/elf64/loong64/la64_internal.h"

static void la64_emit_write_num(LA64Ctx *ctx, bool is_signed) {
    TextBuffer *c = &ctx->code;
    la64_b4(c, 0x02FE8063u);
    la64_b4(c, 0x29C16061u);
    la64_b4(c, 0x29C14077u);
    la64_b4(c, 0x29C12078u);
    la64_b4(c, 0x00150097u);
    la64_b4(c, 0x03800018u);
    if (is_signed) {
        int i_pos = la64_new_label(ctx);
        la64_b4(c, 0x600008A0u);
        la64_b(ctx, i_pos);
        la64_b4(c, 0x00119405u);
        la64_b4(c, 0x03800418u);
        la64_bind_label(ctx, i_pos);
    }
    la64_b4(c, 0x02C10066u);
    la64_b4(c, 0x001500C7u);
    la64_li64(c, 8, 10);
    int i_loop = la64_new_label(ctx);
    la64_bind_label(ctx, i_loop);
    la64_b4(c, 0x002320A9u);
    la64_b4(c, 0x0023A0AAu);
    la64_b4(c, 0x02C0C14Au);
    la64_b4(c, 0x02FFFCC6u);
    la64_b4(c, 0x290000CAu);
    la64_b4(c, 0x00150125u);
    la64_b4(c, 0x580008A0u);
    la64_b(ctx, i_loop);
    if (is_signed) {
        int no_m = la64_new_label(ctx);
        la64_b4(c, 0x5C000B00u);
        la64_b(ctx, no_m);
        la64_b4(c, 0x02FFFCC6u);
        la64_b4(c, 0x0380B40Au);
        la64_b4(c, 0x290000CAu);
        la64_bind_label(ctx, no_m);
    }
    la64_b4(c, 0x001502E4u);
    la64_b4(c, 0x001500C5u);
    la64_b4(c, 0x001198E6u);
    la64_bl(ctx, ctx->rt_write);
    la64_b4(c, 0x28C16061u);
    la64_b4(c, 0x28C14077u);
    la64_b4(c, 0x28C12078u);
    la64_b4(c, 0x02C18063u);
    la64_b4(c, 0x4C000020u);
}

void la64_emit_rt_core(LA64Ctx *ctx) {
    TextBuffer *c = &ctx->code;

    la64_bind_label(ctx, ctx->rt_write);
    la64_li64(c, 11, 64);
    la64_b4(c, 0x002B0000u);
    la64_b4(c, 0x4C000020u);

    la64_bind_label(ctx, ctx->rt_strlen);
    la64_b4(c, 0x00150085u);
    la64_b4(c, 0x03800004u);
    int sl_done = la64_new_label(ctx);
    la64_b4(c, 0x5C0008A0u);
    la64_b(ctx, sl_done);
    int sl_loop = la64_new_label(ctx);
    la64_bind_label(ctx, sl_loop);
    la64_b4(c, 0x382010ACu);
    la64_b4(c, 0x5C000980u);
    la64_b(ctx, sl_done);
    la64_b4(c, 0x02C00484u);
    la64_b(ctx, sl_loop);
    la64_bind_label(ctx, sl_done);
    la64_b4(c, 0x4C000020u);

    la64_bind_label(ctx, ctx->rt_write_cstr);
    la64_b4(c, 0x02FF8063u);
    la64_b4(c, 0x29C06061u);
    la64_b4(c, 0x29C04077u);
    la64_b4(c, 0x29C02078u);
    la64_b4(c, 0x00150097u);
    la64_b4(c, 0x001500B8u);
    la64_b4(c, 0x001500A4u);
    la64_bl(ctx, ctx->rt_strlen);
    la64_b4(c, 0x00150086u);
    la64_b4(c, 0x001502E4u);
    la64_b4(c, 0x00150305u);
    la64_bl(ctx, ctx->rt_write);
    la64_b4(c, 0x28C06061u);
    la64_b4(c, 0x28C04077u);
    la64_b4(c, 0x28C02078u);
    la64_b4(c, 0x02C08063u);
    la64_b4(c, 0x4C000020u);

    la64_bind_label(ctx, ctx->rt_write_i64);
    la64_emit_write_num(ctx, true);

    la64_bind_label(ctx, ctx->rt_write_u64);
    la64_emit_write_num(ctx, false);

    la64_bind_label(ctx, ctx->rt_alloc);
    la64_b4(c, 0x00150085u);
    la64_b4(c, 0x03800004u);
    la64_b4(c, 0x03800C06u);
    la64_b4(c, 0x03808807u);
    la64_b4(c, 0x02FFFC08u);
    la64_b4(c, 0x03800009u);
    la64_li64(c, 11, 222);
    la64_b4(c, 0x002B0000u);
    la64_b4(c, 0x4C000020u);

    la64_bind_label(ctx, ctx->rt_memcpy);
    la64_b4(c, 0x0015008Cu);
    int mc_loop = la64_new_label(ctx);
    int mc_done = la64_new_label(ctx);
    la64_bind_label(ctx, mc_loop);
    la64_b4(c, 0x5C0008C0u);
    la64_b(ctx, mc_done);
    la64_b4(c, 0x2A0000ADu);
    la64_b4(c, 0x2900018Du);
    la64_b4(c, 0x02C0058Cu);
    la64_b4(c, 0x02C004A5u);
    la64_b4(c, 0x02FFFCC6u);
    la64_b(ctx, mc_loop);
    la64_bind_label(ctx, mc_done);
    la64_b4(c, 0x4C000020u);

    la64_bind_label(ctx, ctx->rt_memset);
    la64_b4(c, 0x0015008Cu);
    int ms_loop = la64_new_label(ctx);
    int ms_done = la64_new_label(ctx);
    la64_bind_label(ctx, ms_loop);
    la64_b4(c, 0x5C0008C0u);
    la64_b(ctx, ms_done);
    la64_b4(c, 0x29000185u);
    la64_b4(c, 0x02C0058Cu);
    la64_b4(c, 0x02FFFCC6u);
    la64_b(ctx, ms_loop);
    la64_bind_label(ctx, ms_done);
    la64_b4(c, 0x4C000020u);
}
