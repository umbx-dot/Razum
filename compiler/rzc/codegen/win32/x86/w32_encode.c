#include "codegen/win32/x86/w32_internal.h"

void w32_b1(TextBuffer *b, uint8_t v) { text_append_bytes(b, (const char *)&v, 1); }

void w32_b2(TextBuffer *b, uint16_t v) {
    uint8_t d[2] = {(uint8_t)(v & 0xFFu), (uint8_t)(v >> 8)};
    text_append_bytes(b, (const char *)d, 2);
}

void w32_b4(TextBuffer *b, uint32_t v) {
    uint8_t d[4] = {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)};
    text_append_bytes(b, (const char *)d, 4);
}

void w32_put4(char *dst, uint32_t v) {
    dst[0] = (char)(v & 0xFFu);
    dst[1] = (char)((v >> 8) & 0xFFu);
    dst[2] = (char)((v >> 16) & 0xFFu);
    dst[3] = (char)((v >> 24) & 0xFFu);
}

uint32_t w32_align_up(uint32_t v, uint32_t a) { return (v + a - 1u) & ~(a - 1u); }

int w32_new_label(W32Ctx *ctx) {
    if (ctx->label_count == ctx->label_cap) {
        ctx->label_cap = ctx->label_cap == 0 ? 64 : ctx->label_cap * 2;
        ctx->labels = realloc(ctx->labels, (size_t)ctx->label_cap * sizeof *ctx->labels);
    }
    int id = ctx->label_count++;
    ctx->labels[id] = -1;
    return id;
}

void w32_bind_label(W32Ctx *ctx, int id) {
    ctx->labels[id] = (int32_t)ctx->code.length;
}

void w32_add_fixup(W32Ctx *ctx, W32FixKind kind, uint32_t code_offset, uint32_t target) {
    if (ctx->fix_count == ctx->fix_cap) {
        ctx->fix_cap = ctx->fix_cap == 0 ? 64 : ctx->fix_cap * 2;
        ctx->fixups = realloc(ctx->fixups, (size_t)ctx->fix_cap * sizeof *ctx->fixups);
    }
    ctx->fixups[ctx->fix_count++] = (W32Fixup){kind, code_offset, target};
}

uint32_t w32_add_rdata(W32Ctx *ctx, const void *bytes, size_t len) {
    uint32_t off = (uint32_t)ctx->rdata.length;
    if (len > 0) {
        text_append_bytes(&ctx->rdata, (const char *)bytes, len);
    }
    return off;
}

uint32_t w32_add_cstr(W32Ctx *ctx, const char *s, size_t len) {
    uint32_t off = (uint32_t)ctx->rdata.length;
    if (len > 0) {
        text_append_bytes(&ctx->rdata, s, len);
    }
    w32_b1(&ctx->rdata, 0);
    return off;
}

void w32_call_iat(W32Ctx *ctx, uint32_t slot) {
    w32_b1(&ctx->code, 0xFF);
    w32_b1(&ctx->code, 0x15);
    w32_add_fixup(ctx, W32_FIX_IAT_VA32, (uint32_t)ctx->code.length, slot);
    w32_b4(&ctx->code, 0);
}

void w32_call_label(W32Ctx *ctx, int label) {
    w32_b1(&ctx->code, 0xE8);
    w32_add_fixup(ctx, W32_FIX_REL32_LABEL, (uint32_t)ctx->code.length, (uint32_t)label);
    w32_b4(&ctx->code, 0);
}

void w32_jmp(W32Ctx *ctx, int label) {
    w32_b1(&ctx->code, 0xE9);
    w32_add_fixup(ctx, W32_FIX_REL32_LABEL, (uint32_t)ctx->code.length, (uint32_t)label);
    w32_b4(&ctx->code, 0);
}

void w32_jcc(W32Ctx *ctx, uint8_t cc, int label) {
    w32_b1(&ctx->code, 0x0F);
    w32_b1(&ctx->code, (uint8_t)(0x80u | cc));
    w32_add_fixup(ctx, W32_FIX_REL32_LABEL, (uint32_t)ctx->code.length, (uint32_t)label);
    w32_b4(&ctx->code, 0);
}

void w32_mov_eax_rdata(W32Ctx *ctx, uint32_t off) {
    w32_b1(&ctx->code, 0xB8);
    w32_add_fixup(ctx, W32_FIX_RDATA_VA32, (uint32_t)ctx->code.length, off);
    w32_b4(&ctx->code, 0);
}

void w32_mov_eax_data(W32Ctx *ctx, uint32_t off) {
    w32_b1(&ctx->code, 0xB8);
    w32_add_fixup(ctx, W32_FIX_DATA_VA32, (uint32_t)ctx->code.length, off);
    w32_b4(&ctx->code, 0);
}

void w32_mov_reg_imm32(TextBuffer *c, uint8_t reg, uint32_t v) {
    w32_b1(c, (uint8_t)(0xB8u + reg));
    w32_b4(c, v);
}

void w32_add_esp(TextBuffer *c, int32_t n) {
    if (n == 0) {
        return;
    }
    w32_b1(c, 0x81);
    w32_b1(c, 0xC4);
    w32_b4(c, (uint32_t)n);
}

void w32_sub_esp(TextBuffer *c, int32_t n) {
    if (n == 0) {
        return;
    }
    w32_b1(c, 0x81);
    w32_b1(c, 0xEC);
    w32_b4(c, (uint32_t)n);
}

void w32_lea_ebp(TextBuffer *c, uint8_t reg, int32_t disp) {
    w32_b1(c, 0x8D);
    w32_b1(c, (uint8_t)(0x85u | (reg << 3)));
    w32_b4(c, (uint32_t)disp);
}

void w32_load_from_eax(TextBuffer *c, ValueType t) {
    switch (t) {
        case TYPE_BOOL:
        case TYPE_CHAR:
        case TYPE_BYTE:
            w32_b1(c, 0x0F); w32_b1(c, 0xB6); w32_b1(c, 0x00);
            break;
        case TYPE_SBYTE:
            w32_b1(c, 0x0F); w32_b1(c, 0xBE); w32_b1(c, 0x00);
            break;
        case TYPE_SHORT:
            w32_b1(c, 0x0F); w32_b1(c, 0xBF); w32_b1(c, 0x00);
            break;
        case TYPE_USHORT:
            w32_b1(c, 0x0F); w32_b1(c, 0xB7); w32_b1(c, 0x00);
            break;
        case TYPE_FLOAT:
            w32_b1(c, 0xF3); w32_b1(c, 0x0F); w32_b1(c, 0x10); w32_b1(c, 0x00);
            w32_b1(c, 0xF3); w32_b1(c, 0x0F); w32_b1(c, 0x5A); w32_b1(c, 0xC0);
            break;
        case TYPE_DOUBLE:
            w32_b1(c, 0xF2); w32_b1(c, 0x0F); w32_b1(c, 0x10); w32_b1(c, 0x00);
            break;
        default:
            w32_b1(c, 0x8B); w32_b1(c, 0x00);
            break;
    }
}

void w32_store_at_ecx(TextBuffer *c, ValueType t) {
    switch (t) {
        case TYPE_BOOL:
        case TYPE_CHAR:
        case TYPE_BYTE:
        case TYPE_SBYTE:
            w32_b1(c, 0x88); w32_b1(c, 0x01);
            break;
        case TYPE_SHORT:
        case TYPE_USHORT:
            w32_b1(c, 0x66); w32_b1(c, 0x89); w32_b1(c, 0x01);
            break;
        case TYPE_FLOAT:
            w32_b1(c, 0xF2); w32_b1(c, 0x0F); w32_b1(c, 0x5A); w32_b1(c, 0xC0);
            w32_b1(c, 0xF3); w32_b1(c, 0x0F); w32_b1(c, 0x11); w32_b1(c, 0x01);
            break;
        case TYPE_DOUBLE:
            w32_b1(c, 0xF2); w32_b1(c, 0x0F); w32_b1(c, 0x11); w32_b1(c, 0x01);
            break;
        default:
            w32_b1(c, 0x89); w32_b1(c, 0x01);
            break;
    }
}

bool w32_is_slice(const Shape *s) {
    return s != NULL && s->kind == TYPE_ARRAY && s->count < 0;
}

bool w32_is_unsigned(ValueType t) {
    return t == TYPE_BOOL || t == TYPE_CHAR || t == TYPE_BYTE ||
           t == TYPE_USHORT || t == TYPE_UINT || t == TYPE_ULONG ||
           t == TYPE_POINTER || t == TYPE_STRING || t == TYPE_FUNCTION;
}
