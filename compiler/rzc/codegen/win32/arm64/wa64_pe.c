#include "codegen/win32/arm64/wa64_internal.h"

static void wa64_patch_adrp_add(char *code, uint32_t off, uint32_t pc_rva, uint32_t target_rva, uint8_t rd, bool is_ldr) {
    uint64_t pc_page = (WA64_IMAGE_BASE + pc_rva) & ~0xFFFULL;
    uint64_t tgt_page = (WA64_IMAGE_BASE + target_rva) & ~0xFFFULL;
    int64_t page_delta = (int64_t)(tgt_page - pc_page) >> 12;
    uint32_t immlo = (uint32_t)(page_delta & 3);
    uint32_t immhi = (uint32_t)((page_delta >> 2) & 0x7FFFF);
    wa64_put4(code + off, 0x90000000u | (immlo << 29) | (immhi << 5) | rd);
    uint32_t lo12 = target_rva & 0xFFFu;
    if (is_ldr) {
        wa64_put4(code + off + 4, 0xF9400000u | ((lo12 >> 3) << 10) | ((uint32_t)rd << 5) | rd);
    } else {
        wa64_put4(code + off + 4, 0x91000000u | (lo12 << 10) | ((uint32_t)rd << 5) | rd);
    }
}

void wa64_apply_fixups(WA64Ctx *ctx, uint32_t rdata_rva, uint32_t data_rva, const WA64IdataLayout *il) {
    for (int i = 0; i < ctx->fix_count; i++) {
        WA64Fixup f = ctx->fixups[i];
        if (f.kind == WA64_FIX_BL || f.kind == WA64_FIX_B) {
            int32_t delta = (ctx->labels[f.target] - (int32_t)f.code_offset) >> 2;
            uint32_t base = f.kind == WA64_FIX_BL ? 0x94000000u : 0x14000000u;
            wa64_put4(ctx->code.data + f.code_offset, base | ((uint32_t)delta & 0x03FFFFFFu));
        } else if (f.kind == WA64_FIX_BCOND) {
            int32_t delta = (ctx->labels[f.target] - (int32_t)f.code_offset) >> 2;
            wa64_put4(ctx->code.data + f.code_offset, 0x54000000u | (((uint32_t)delta & 0x7FFFFu) << 5) | f.cc);
        } else if (f.kind == WA64_FIX_ADR_RDATA) {
            wa64_patch_adrp_add(ctx->code.data, f.code_offset, WA64_TEXT_RVA + f.code_offset,
                                rdata_rva + il->rdata_payload_off + f.target, f.reg, false);
        } else if (f.kind == WA64_FIX_ADR_DATA) {
            wa64_patch_adrp_add(ctx->code.data, f.code_offset, WA64_TEXT_RVA + f.code_offset,
                                data_rva + f.target, f.reg, false);
        } else if (f.kind == WA64_FIX_IAT_LOAD) {
            wa64_patch_adrp_add(ctx->code.data, f.code_offset, WA64_TEXT_RVA + f.code_offset,
                                rdata_rva + il->iat_off + f.target * 8u, f.reg, true);
        } else if (f.kind == WA64_FIX_ADR_CODE) {
            wa64_patch_adrp_add(ctx->code.data, f.code_offset, WA64_TEXT_RVA + f.code_offset,
                                WA64_TEXT_RVA + (uint32_t)ctx->labels[f.target], f.reg, false);
        }
    }
}

TextBuffer wa64_write_pe(const WA64Ctx *ctx, const WA64IdataLayout *il, const char *dll_name,
                         uint32_t text_vsize, uint32_t text_fsize, uint32_t rdata_rva) {
    uint32_t rdata_vsize = (uint32_t)il->idata.length;
    uint32_t rdata_fsize = wa64_align_up(rdata_vsize, WA64_FILE_ALIGN);
    uint32_t data_rva = rdata_rva + wa64_align_up(rdata_vsize, WA64_SECT_ALIGN);
    bool has_data = ctx->data.length > 0;
    uint32_t data_vsize = has_data ? (uint32_t)ctx->data.length : 0;
    uint32_t data_fsize = has_data ? wa64_align_up(data_vsize, WA64_FILE_ALIGN) : 0;
    uint32_t image_size = has_data ? data_rva + wa64_align_up(data_vsize, WA64_SECT_ALIGN) : data_rva;

    TextBuffer pe = {0};
    wa64_b2(&pe, 0x5A4Du);
    for (int i = 2; i < 60; i++) {
        wa64_b1(&pe, 0);
    }
    wa64_b4(&pe, 0x80u);
    while (pe.length < 0x80u) {
        wa64_b1(&pe, 0);
    }
    wa64_b4(&pe, 0x00004550u);
    wa64_b2(&pe, 0xAA64u);
    wa64_b2(&pe, has_data ? 3u : 2u);
    wa64_b4(&pe, 0);
    wa64_b4(&pe, 0);
    wa64_b4(&pe, 0);
    wa64_b2(&pe, 240u);
    wa64_b2(&pe, dll_name != NULL ? 0x2022u : 0x0022u);

    wa64_b2(&pe, 0x020Bu);
    wa64_b1(&pe, 0); wa64_b1(&pe, 4);
    wa64_b4(&pe, text_fsize);
    wa64_b4(&pe, rdata_fsize + data_fsize);
    wa64_b4(&pe, 0);
    wa64_b4(&pe, WA64_TEXT_RVA);
    wa64_b4(&pe, WA64_TEXT_RVA);
    wa64_b8(&pe, WA64_IMAGE_BASE);
    wa64_b4(&pe, WA64_SECT_ALIGN);
    wa64_b4(&pe, WA64_FILE_ALIGN);
    wa64_b2(&pe, 10); wa64_b2(&pe, 0);
    wa64_b2(&pe, 0); wa64_b2(&pe, 0);
    wa64_b2(&pe, 10); wa64_b2(&pe, 0);
    wa64_b4(&pe, 0);
    wa64_b4(&pe, image_size);
    wa64_b4(&pe, WA64_FILE_ALIGN);
    wa64_b4(&pe, 0);
    wa64_b2(&pe, 3);
    wa64_b2(&pe, 0x0160u);
    wa64_b8(&pe, 0x100000ULL);
    wa64_b8(&pe, 0x1000ULL);
    wa64_b8(&pe, 0x100000ULL);
    wa64_b8(&pe, 0x1000ULL);
    wa64_b4(&pe, 0);
    wa64_b4(&pe, 16);

    for (int i = 0; i < 16; i++) {
        if (i == 0 && il->exp_rva != 0) {
            wa64_b4(&pe, il->exp_rva);
            wa64_b4(&pe, il->exp_size);
        } else if (i == 1) {
            wa64_b4(&pe, rdata_rva);
            wa64_b4(&pe, il->idt_size);
        } else if (i == 12) {
            wa64_b4(&pe, rdata_rva + il->iat_off);
            wa64_b4(&pe, (WIN_IAT_COUNT + 1) * 8u);
        } else {
            wa64_b4(&pe, 0);
            wa64_b4(&pe, 0);
        }
    }

    uint32_t text_foff = WA64_FILE_ALIGN;
    uint32_t rdata_foff = text_foff + text_fsize;
    uint32_t data_foff = rdata_foff + rdata_fsize;

    text_append_bytes(&pe, ".text\0\0\0", 8);
    wa64_b4(&pe, text_vsize); wa64_b4(&pe, WA64_TEXT_RVA); wa64_b4(&pe, text_fsize); wa64_b4(&pe, text_foff);
    wa64_b4(&pe, 0); wa64_b4(&pe, 0); wa64_b2(&pe, 0); wa64_b2(&pe, 0); wa64_b4(&pe, 0x60000020u);

    text_append_bytes(&pe, ".rdata\0\0", 8);
    wa64_b4(&pe, rdata_vsize); wa64_b4(&pe, rdata_rva); wa64_b4(&pe, rdata_fsize); wa64_b4(&pe, rdata_foff);
    wa64_b4(&pe, 0); wa64_b4(&pe, 0); wa64_b2(&pe, 0); wa64_b2(&pe, 0); wa64_b4(&pe, 0x40000040u);

    if (has_data) {
        text_append_bytes(&pe, ".data\0\0\0", 8);
        wa64_b4(&pe, data_vsize); wa64_b4(&pe, data_rva); wa64_b4(&pe, data_fsize); wa64_b4(&pe, data_foff);
        wa64_b4(&pe, 0); wa64_b4(&pe, 0); wa64_b2(&pe, 0); wa64_b2(&pe, 0); wa64_b4(&pe, 0xC0000040u);
    }

    while (pe.length < text_foff) { wa64_b1(&pe, 0); }
    text_append_bytes(&pe, ctx->code.data, ctx->code.length);
    while (pe.length < rdata_foff) { wa64_b1(&pe, 0); }
    text_append_bytes(&pe, il->idata.data, il->idata.length);
    while (pe.length < data_foff) { wa64_b1(&pe, 0); }
    if (has_data) {
        text_append_bytes(&pe, ctx->data.data, ctx->data.length);
        while (pe.length < data_foff + data_fsize) { wa64_b1(&pe, 0); }
    }
    return pe;
}
