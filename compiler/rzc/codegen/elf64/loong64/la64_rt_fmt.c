#include "codegen/elf64/loong64/la64_internal.h"

static void la64_emit_num_to_text(LA64Ctx *ctx, bool is_signed) {
    TextBuffer *c = &ctx->code;
    la64_b4(c, 0x02FF0063u);
    la64_b4(c, 0x29C0E061u);
    la64_b4(c, 0x29C0C077u);
    la64_b4(c, 0x29C0A078u);
    la64_b4(c, 0x00150097u);
    la64_b4(c, 0x001500B8u);
    int zret = la64_new_label(ctx);
    la64_b4(c, 0x5C0008A0u);
    la64_b(ctx, zret);
    la64_li64(c, 16, 0);
    if (is_signed) {
        int pos = la64_new_label(ctx);
        la64_b4(c, 0x600008C0u);
        la64_b(ctx, pos);
        la64_b4(c, 0x00119806u);
        la64_li64(c, 16, 1);
        la64_bind_label(ctx, pos);
    }
    la64_b4(c, 0x02C08067u);
    la64_b4(c, 0x001500ECu);
    la64_li64(c, 8, 10);
    int dloop = la64_new_label(ctx);
    la64_bind_label(ctx, dloop);
    la64_b4(c, 0x002320C9u);
    la64_b4(c, 0x0023A0CAu);
    la64_b4(c, 0x02C0C14Au);
    la64_b4(c, 0x02FFFCE7u);
    la64_b4(c, 0x290000EAu);
    la64_b4(c, 0x00150126u);
    la64_b4(c, 0x580008C0u);
    la64_b(ctx, dloop);
    if (is_signed) {
        int nm = la64_new_label(ctx);
        la64_b4(c, 0x5C000A00u);
        la64_b(ctx, nm);
        la64_b4(c, 0x02FFFCE7u);
        la64_b4(c, 0x0380B40Au);
        la64_b4(c, 0x290000EAu);
        la64_bind_label(ctx, nm);
    }
    la64_b4(c, 0x02FFF311u);
    la64_li64(c, 4, 0);
    int cloop = la64_new_label(ctx);
    int cdone = la64_new_label(ctx);
    la64_bind_label(ctx, cloop);
    la64_b4(c, 0x5C0008Ecu);
    la64_b(ctx, cdone);
    la64_b4(c, 0x60000891u);
    la64_b(ctx, cdone);
    la64_b4(c, 0x2A0000EAu);
    la64_b4(c, 0x001092EDu);
    la64_b4(c, 0x290001AAu);
    la64_b4(c, 0x02C004E7u);
    la64_b4(c, 0x02C00484u);
    la64_b(ctx, cloop);
    la64_bind_label(ctx, cdone);
    la64_b4(c, 0x001092EDu);
    la64_b4(c, 0x290001A0u);
    int end = la64_new_label(ctx);
    la64_b(ctx, end);
    la64_bind_label(ctx, zret);
    la64_li64(c, 4, 0);
    la64_bind_label(ctx, end);
    la64_b4(c, 0x28C0E061u);
    la64_b4(c, 0x28C0C077u);
    la64_b4(c, 0x28C0A078u);
    la64_b4(c, 0x02C10063u);
    la64_b4(c, 0x4C000020u);
}

void la64_emit_rt_fmt(LA64Ctx *ctx) {
    TextBuffer *c = &ctx->code;

    la64_bind_label(ctx, ctx->rt_int_to_text);
    la64_emit_num_to_text(ctx, true);

    la64_bind_label(ctx, ctx->rt_ulong_to_text);
    la64_emit_num_to_text(ctx, false);

    la64_bind_label(ctx, ctx->rt_double_to_text);
    la64_b4(c, 0x02FF8063u);
    la64_b4(c, 0x29C06061u);
    la64_b4(c, 0x29C04077u);
    la64_b4(c, 0x29C02078u);
    la64_b4(c, 0x00150097u);
    la64_b4(c, 0x001500B8u);
    la64_b4(c, 0x011AA800u);
    la64_b4(c, 0x0114B806u);
    la64_bl(ctx, ctx->rt_int_to_text);
    la64_b4(c, 0x28C06061u);
    la64_b4(c, 0x28C04077u);
    la64_b4(c, 0x28C02078u);
    la64_b4(c, 0x02C08063u);
    la64_b4(c, 0x4C000020u);

    la64_bind_label(ctx, ctx->rt_write_f64);
    la64_b4(c, 0x02FE8063u);
    la64_b4(c, 0x29C16061u);
    la64_b4(c, 0x29C14077u);
    la64_b4(c, 0x00150097u);
    la64_b4(c, 0x00150064u);
    la64_li64(c, 5, 48);
    la64_bl(ctx, ctx->rt_double_to_text);
    la64_b4(c, 0x00150086u);
    la64_b4(c, 0x001502E4u);
    la64_b4(c, 0x00150065u);
    la64_bl(ctx, ctx->rt_write);
    la64_b4(c, 0x28C16061u);
    la64_b4(c, 0x28C14077u);
    la64_b4(c, 0x02C18063u);
    la64_b4(c, 0x4C000020u);

    la64_bind_label(ctx, ctx->rt_parse_int);
    int pi_ws = la64_new_label(ctx);
    int pi_sign = la64_new_label(ctx);
    int pi_neg = la64_new_label(ctx);
    int pi_loop = la64_new_label(ctx);
    int pi_done = la64_new_label(ctx);
    la64_b4(c, 0x0015008Cu);
    la64_li64(c, 4, 0);
    la64_li64(c, 13, 0);
    la64_b4(c, 0x5C000980u);
    la64_b(ctx, pi_done);
    la64_bind_label(ctx, pi_ws);
    la64_b4(c, 0x2A00018Eu);
    la64_li64(c, 15, 32);
    la64_b4(c, 0x5C0009CFu);
    la64_b(ctx, pi_sign);
    la64_b4(c, 0x02C0058Cu);
    la64_b(ctx, pi_ws);
    la64_bind_label(ctx, pi_sign);
    la64_li64(c, 15, '-');
    la64_b4(c, 0x5C0009CFu);
    la64_b(ctx, pi_neg);
    la64_li64(c, 15, '+');
    la64_b4(c, 0x5C0009CFu);
    la64_b(ctx, pi_loop);
    la64_b4(c, 0x02C0058Cu);
    la64_b(ctx, pi_loop);
    la64_bind_label(ctx, pi_neg);
    la64_li64(c, 13, 1);
    la64_b4(c, 0x02C0058Cu);
    la64_bind_label(ctx, pi_loop);
    la64_b4(c, 0x2A00018Eu);
    la64_b4(c, 0x02BF41CEu);
    la64_b4(c, 0x640009C0u);
    la64_b(ctx, pi_done);
    la64_li64(c, 15, 10);
    la64_b4(c, 0x600009CFu);
    la64_b(ctx, pi_done);
    la64_b4(c, 0x001DBC84u);
    la64_b4(c, 0x0010B884u);
    la64_b4(c, 0x02C0058Cu);
    la64_b(ctx, pi_loop);
    la64_bind_label(ctx, pi_done);
    int pi_ret = la64_new_label(ctx);
    la64_b4(c, 0x5C0009A0u);
    la64_b(ctx, pi_ret);
    la64_b4(c, 0x00119004u);
    la64_bind_label(ctx, pi_ret);
    la64_b4(c, 0x4C000020u);

    la64_bind_label(ctx, ctx->rt_parse_double);
    la64_b4(c, 0x02FFC063u);
    la64_b4(c, 0x29C02061u);
    la64_bl(ctx, ctx->rt_parse_int);
    la64_b4(c, 0x0114A880u);
    la64_b4(c, 0x011D2800u);
    la64_b4(c, 0x28C02061u);
    la64_b4(c, 0x02C04063u);
    la64_b4(c, 0x4C000020u);
}
