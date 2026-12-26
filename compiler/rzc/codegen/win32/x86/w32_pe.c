#include "codegen/win32/x86/w32_internal.h"

void w32_apply_fixups(W32Ctx *ctx, uint32_t rdata_rva, uint32_t data_rva, const W32IdataLayout *il) {
    for (int i = 0; i < ctx->fix_count; i++) {
        W32Fixup f = ctx->fixups[i];
        uint32_t val = 0;
        if (f.kind == W32_FIX_REL32_LABEL) {
            val = (uint32_t)(ctx->labels[f.target] - (int32_t)(f.code_offset + 4));
        } else if (f.kind == W32_FIX_RDATA_VA32) {
            val = W32_IMAGE_BASE + rdata_rva + il->rdata_payload_off + f.target;
        } else if (f.kind == W32_FIX_DATA_VA32) {
            val = W32_IMAGE_BASE + data_rva + f.target;
        } else if (f.kind == W32_FIX_IAT_VA32) {
            val = W32_IMAGE_BASE + rdata_rva + il->iat_off + f.target * 4u;
        } else if (f.kind == W32_FIX_CODE_VA32) {
            val = W32_IMAGE_BASE + W32_TEXT_RVA + (uint32_t)ctx->labels[f.target];
        }
        w32_put4(ctx->code.data + f.code_offset, val);
    }
}

TextBuffer w32_write_pe(const W32Ctx *ctx, const W32IdataLayout *il, const char *dll_name,
                        uint32_t text_vsize, uint32_t text_fsize, uint32_t rdata_rva) {
    uint32_t rdata_vsize = (uint32_t)il->idata.length;
    uint32_t rdata_fsize = w32_align_up(rdata_vsize, W32_FILE_ALIGN);
    uint32_t data_rva = rdata_rva + w32_align_up(rdata_vsize, W32_SECT_ALIGN);
    bool has_data = ctx->data.length > 0;
    uint32_t data_vsize = has_data ? (uint32_t)ctx->data.length : 0;
    uint32_t data_fsize = has_data ? w32_align_up(data_vsize, W32_FILE_ALIGN) : 0;
    uint32_t image_size = has_data ? data_rva + w32_align_up(data_vsize, W32_SECT_ALIGN) : data_rva;

    TextBuffer pe = {0};
    w32_b2(&pe, 0x5A4Du);
    for (int i = 2; i < 60; i++) {
        w32_b1(&pe, 0);
    }
    w32_b4(&pe, 0x80u);
    while (pe.length < 0x80u) {
        w32_b1(&pe, 0);
    }
    w32_b4(&pe, 0x00004550u);
    w32_b2(&pe, 0x014Cu);
    w32_b2(&pe, has_data ? 3u : 2u);
    w32_b4(&pe, 0);
    w32_b4(&pe, 0);
    w32_b4(&pe, 0);
    w32_b2(&pe, 224u);
    w32_b2(&pe, dll_name != NULL ? 0x2102u : 0x0102u);

    w32_b2(&pe, 0x010Bu);
    w32_b1(&pe, 0); w32_b1(&pe, 4);
    w32_b4(&pe, text_fsize);
    w32_b4(&pe, rdata_fsize + data_fsize);
    w32_b4(&pe, 0);
    w32_b4(&pe, W32_TEXT_RVA);
    w32_b4(&pe, W32_TEXT_RVA);
    w32_b4(&pe, rdata_rva);
    w32_b4(&pe, W32_IMAGE_BASE);
    w32_b4(&pe, W32_SECT_ALIGN);
    w32_b4(&pe, W32_FILE_ALIGN);
    w32_b2(&pe, 6); w32_b2(&pe, 0);
    w32_b2(&pe, 0); w32_b2(&pe, 0);
    w32_b2(&pe, 6); w32_b2(&pe, 0);
    w32_b4(&pe, 0);
    w32_b4(&pe, image_size);
    w32_b4(&pe, W32_FILE_ALIGN);
    w32_b4(&pe, 0);
    w32_b2(&pe, 3);
    w32_b2(&pe, 0x0100u);
    w32_b4(&pe, 0x100000u);
    w32_b4(&pe, 0x1000u);
    w32_b4(&pe, 0x100000u);
    w32_b4(&pe, 0x1000u);
    w32_b4(&pe, 0);
    w32_b4(&pe, 16);

    for (int i = 0; i < 16; i++) {
        if (i == 0 && il->exp_rva != 0) {
            w32_b4(&pe, il->exp_rva);
            w32_b4(&pe, il->exp_size);
        } else if (i == 1) {
            w32_b4(&pe, rdata_rva);
            w32_b4(&pe, il->idt_size);
        } else if (i == 12) {
            w32_b4(&pe, rdata_rva + il->iat_off);
            w32_b4(&pe, (WIN_IAT_COUNT + 1) * 4u);
        } else {
            w32_b4(&pe, 0);
            w32_b4(&pe, 0);
        }
    }

    uint32_t text_foff = W32_FILE_ALIGN;
    uint32_t rdata_foff = text_foff + text_fsize;
    uint32_t data_foff = rdata_foff + rdata_fsize;

    text_append_bytes(&pe, ".text\0\0\0", 8);
    w32_b4(&pe, text_vsize); w32_b4(&pe, W32_TEXT_RVA); w32_b4(&pe, text_fsize); w32_b4(&pe, text_foff);
    w32_b4(&pe, 0); w32_b4(&pe, 0); w32_b2(&pe, 0); w32_b2(&pe, 0); w32_b4(&pe, 0x60000020u);

    text_append_bytes(&pe, ".rdata\0\0", 8);
    w32_b4(&pe, rdata_vsize); w32_b4(&pe, rdata_rva); w32_b4(&pe, rdata_fsize); w32_b4(&pe, rdata_foff);
    w32_b4(&pe, 0); w32_b4(&pe, 0); w32_b2(&pe, 0); w32_b2(&pe, 0); w32_b4(&pe, 0x40000040u);

    if (has_data) {
        text_append_bytes(&pe, ".data\0\0\0", 8);
        w32_b4(&pe, data_vsize); w32_b4(&pe, data_rva); w32_b4(&pe, data_fsize); w32_b4(&pe, data_foff);
        w32_b4(&pe, 0); w32_b4(&pe, 0); w32_b2(&pe, 0); w32_b2(&pe, 0); w32_b4(&pe, 0xC0000040u);
    }

    while (pe.length < text_foff) { w32_b1(&pe, 0); }
    text_append_bytes(&pe, ctx->code.data, ctx->code.length);
    while (pe.length < rdata_foff) { w32_b1(&pe, 0); }
    text_append_bytes(&pe, il->idata.data, il->idata.length);
    while (pe.length < data_foff) { w32_b1(&pe, 0); }
    if (has_data) {
        text_append_bytes(&pe, ctx->data.data, ctx->data.length);
        while (pe.length < data_foff + data_fsize) { w32_b1(&pe, 0); }
    }
    return pe;
}
