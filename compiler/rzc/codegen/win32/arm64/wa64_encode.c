#include "codegen/win32/arm64/wa64_internal.h"

void wa64_b1(TextBuffer *b, uint8_t v) { text_append_bytes(b, (const char *)&v, 1); }

void wa64_b2(TextBuffer *b, uint16_t v) {
    uint8_t d[2] = {(uint8_t)(v & 0xFFu), (uint8_t)(v >> 8)};
    text_append_bytes(b, (const char *)d, 2);
}

void wa64_b4(TextBuffer *b, uint32_t v) {
    uint8_t d[4] = {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)};
    text_append_bytes(b, (const char *)d, 4);
}

void wa64_b8(TextBuffer *b, uint64_t v) {
    wa64_b4(b, (uint32_t)(v & 0xFFFFFFFFu));
    wa64_b4(b, (uint32_t)(v >> 32));
}

void wa64_put4(char *dst, uint32_t v) {
    dst[0] = (char)(v & 0xFFu);
    dst[1] = (char)((v >> 8) & 0xFFu);
    dst[2] = (char)((v >> 16) & 0xFFu);
    dst[3] = (char)((v >> 24) & 0xFFu);
}

void wa64_put8(char *dst, uint64_t v) {
    wa64_put4(dst, (uint32_t)(v & 0xFFFFFFFFu));
    wa64_put4(dst + 4, (uint32_t)(v >> 32));
}

uint32_t wa64_align_up(uint32_t v, uint32_t a) { return (v + a - 1u) & ~(a - 1u); }

int wa64_new_label(WA64Ctx *ctx) {
    if (ctx->label_count == ctx->label_cap) {
        ctx->label_cap = ctx->label_cap == 0 ? 64 : ctx->label_cap * 2;
        ctx->labels = realloc(ctx->labels, (size_t)ctx->label_cap * sizeof *ctx->labels);
    }
    int id = ctx->label_count++;
    ctx->labels[id] = -1;
    return id;
}

void wa64_bind_label(WA64Ctx *ctx, int id) { ctx->labels[id] = (int32_t)ctx->code.length; }

void wa64_add_fixup(WA64Ctx *ctx, WA64Fixup f) {
    if (ctx->fix_count == ctx->fix_cap) {
        ctx->fix_cap = ctx->fix_cap == 0 ? 64 : ctx->fix_cap * 2;
        ctx->fixups = realloc(ctx->fixups, (size_t)ctx->fix_cap * sizeof *ctx->fixups);
    }
    ctx->fixups[ctx->fix_count++] = f;
}

uint32_t wa64_add_cstr(WA64Ctx *ctx, const char *s, size_t len) {
    uint32_t off = (uint32_t)ctx->rdata.length;
    if (len > 0) {
        text_append_bytes(&ctx->rdata, s, len);
    }
    wa64_b1(&ctx->rdata, 0);
    return off;
}

uint32_t wa64_add_rdata8(WA64Ctx *ctx, const void *bytes) {
    while ((ctx->rdata.length & 7) != 0) {
        wa64_b1(&ctx->rdata, 0);
    }
    uint32_t off = (uint32_t)ctx->rdata.length;
    text_append_bytes(&ctx->rdata, (const char *)bytes, 8);
    return off;
}

void wa64_mov_imm(TextBuffer *c, uint8_t rd, uint64_t val) {
    wa64_b4(c, 0xD2800000u | ((uint32_t)(val & 0xFFFFu) << 5) | rd);
    if ((val >> 16) != 0) {
        wa64_b4(c, 0xF2A00000u | ((uint32_t)((val >> 16) & 0xFFFFu) << 5) | rd);
    }
    if ((val >> 32) != 0) {
        wa64_b4(c, 0xF2C00000u | ((uint32_t)((val >> 32) & 0xFFFFu) << 5) | rd);
    }
    if ((val >> 48) != 0) {
        wa64_b4(c, 0xF2E00000u | ((uint32_t)((val >> 48) & 0xFFFFu) << 5) | rd);
    }
}

void wa64_push_x0(TextBuffer *c) { wa64_b4(c, 0xF81F0FE0u); }
void wa64_pop_x1(TextBuffer *c) { wa64_b4(c, 0xF84107E1u); }
void wa64_pop_x0(TextBuffer *c) { wa64_b4(c, 0xF84107E0u); }
void wa64_push_d0(TextBuffer *c) { wa64_b4(c, 0xFC1F0FE0u); }
void wa64_pop_d1(TextBuffer *c) { wa64_b4(c, 0xFC4107E1u); }

void wa64_call_iat(WA64Ctx *ctx, uint32_t slot) {
    wa64_add_fixup(ctx, (WA64Fixup){WA64_FIX_IAT_LOAD, (uint32_t)ctx->code.length, slot, 16, 0});
    wa64_b4(&ctx->code, 0x90000010u);
    wa64_b4(&ctx->code, 0xF9400210u);
    wa64_b4(&ctx->code, 0xD63F0200u);
}

void wa64_adr_rdata(WA64Ctx *ctx, uint8_t rd, uint32_t off) {
    wa64_add_fixup(ctx, (WA64Fixup){WA64_FIX_ADR_RDATA, (uint32_t)ctx->code.length, off, rd, 0});
    wa64_b4(&ctx->code, 0x90000000u | rd);
    wa64_b4(&ctx->code, 0x91000000u | ((uint32_t)rd << 5) | rd);
}

void wa64_adr_data(WA64Ctx *ctx, uint8_t rd, uint32_t off) {
    wa64_add_fixup(ctx, (WA64Fixup){WA64_FIX_ADR_DATA, (uint32_t)ctx->code.length, off, rd, 0});
    wa64_b4(&ctx->code, 0x90000000u | rd);
    wa64_b4(&ctx->code, 0x91000000u | ((uint32_t)rd << 5) | rd);
}

void wa64_bl(WA64Ctx *ctx, int lbl) {
    wa64_add_fixup(ctx, (WA64Fixup){WA64_FIX_BL, (uint32_t)ctx->code.length, (uint32_t)lbl, 0, 0});
    wa64_b4(&ctx->code, 0x94000000u);
}

void wa64_b(WA64Ctx *ctx, int lbl) {
    wa64_add_fixup(ctx, (WA64Fixup){WA64_FIX_B, (uint32_t)ctx->code.length, (uint32_t)lbl, 0, 0});
    wa64_b4(&ctx->code, 0x14000000u);
}

void wa64_bcond(WA64Ctx *ctx, uint8_t cc, int lbl) {
    wa64_add_fixup(ctx, (WA64Fixup){WA64_FIX_BCOND, (uint32_t)ctx->code.length, (uint32_t)lbl, 0, cc});
    wa64_b4(&ctx->code, 0x54000000u | cc);
}

void wa64_sub_fp(TextBuffer *c, uint8_t rd, int32_t off) {
    if (off >= 0 && off < 4096) {
        wa64_b4(c, 0xD10003A0u | ((uint32_t)off << 10) | rd);
    } else if (off < 0 && -off < 4096) {
        wa64_b4(c, 0x910003A0u | ((uint32_t)(-off) << 10) | rd);
    } else {
        wa64_mov_imm(c, 9, (uint64_t)(off >= 0 ? off : -off));
        wa64_b4(c, (off >= 0 ? 0xCB0903A0u : 0x8B0903A0u) | rd);
    }
}

void wa64_load_x0(TextBuffer *c, ValueType t) {
    switch (t) {
        case TYPE_BOOL:
        case TYPE_CHAR:
        case TYPE_BYTE: wa64_b4(c, 0x39400000u); break;
        case TYPE_SBYTE: wa64_b4(c, 0x39800000u); break;
        case TYPE_SHORT: wa64_b4(c, 0x79800000u); break;
        case TYPE_USHORT: wa64_b4(c, 0x79400000u); break;
        case TYPE_INT: wa64_b4(c, 0xB9800000u); break;
        case TYPE_UINT: wa64_b4(c, 0xB9400000u); break;
        case TYPE_FLOAT:
            wa64_b4(c, 0xBD400000u);
            wa64_b4(c, 0x1E22C000u);
            break;
        case TYPE_DOUBLE: wa64_b4(c, 0xFD400000u); break;
        default: wa64_b4(c, 0xF9400000u); break;
    }
}

void wa64_store_x1(TextBuffer *c, ValueType t) {
    switch (t) {
        case TYPE_BOOL:
        case TYPE_CHAR:
        case TYPE_BYTE:
        case TYPE_SBYTE: wa64_b4(c, 0x39000020u); break;
        case TYPE_SHORT:
        case TYPE_USHORT: wa64_b4(c, 0x79000020u); break;
        case TYPE_INT:
        case TYPE_UINT: wa64_b4(c, 0xB9000020u); break;
        case TYPE_FLOAT:
            wa64_b4(c, 0x1E624000u);
            wa64_b4(c, 0xBD000020u);
            break;
        case TYPE_DOUBLE: wa64_b4(c, 0xFD000020u); break;
        default: wa64_b4(c, 0xF9000020u); break;
    }
}

bool wa64_is_slice(const Shape *s) { return s != NULL && s->kind == TYPE_ARRAY && s->count < 0; }
