#include "codegen/elf64/s390x/s390_internal.h"

void s390_rre(TextBuffer *c, uint16_t op, uint8_t r1, uint8_t r2) {
    s390_be2(c, op);
    s390_b1(c, 0);
    s390_b1(c, (uint8_t)((r1 << 4) | r2));
}

void s390_rrf(TextBuffer *c, uint16_t op, uint8_t m3, uint8_t m4, uint8_t r1, uint8_t r2) {
    s390_be2(c, op);
    s390_b1(c, (uint8_t)((m3 << 4) | m4));
    s390_b1(c, (uint8_t)((r1 << 4) | r2));
}

void s390_rs(TextBuffer *c, uint8_t op, uint8_t r1, uint8_t r3, uint8_t b2, uint16_t d12) {
    s390_b1(c, op);
    s390_b1(c, (uint8_t)((r1 << 4) | r3));
    s390_b1(c, (uint8_t)((b2 << 4) | ((d12 >> 8) & 0x0Fu)));
    s390_b1(c, (uint8_t)(d12 & 0xFFu));
}

void s390_rsy(TextBuffer *c, uint8_t op1, uint8_t op2, uint8_t r1, uint8_t r3, uint8_t b2, int32_t d20) {
    uint32_t dl = (uint32_t)d20 & 0xFFFu;
    uint32_t dh = ((uint32_t)d20 >> 12) & 0xFFu;
    s390_b1(c, op1);
    s390_b1(c, (uint8_t)((r1 << 4) | r3));
    s390_b1(c, (uint8_t)((b2 << 4) | (dl >> 8)));
    s390_b1(c, (uint8_t)(dl & 0xFFu));
    s390_b1(c, (uint8_t)dh);
    s390_b1(c, op2);
}

void s390_rxy(TextBuffer *c, uint8_t op1, uint8_t op2, uint8_t r1, uint8_t x2, uint8_t b2, int32_t d20) {
    s390_rsy(c, op1, op2, r1, x2, b2, d20);
}

void s390_li64(TextBuffer *c, uint8_t r, uint64_t val) {
    int64_t sv = (int64_t)val;
    if (sv >= -32768 && sv <= 32767) {
        s390_b1(c, 0xA7);
        s390_b1(c, (uint8_t)((r << 4) | 0x09u));
        s390_be2(c, (uint16_t)(int16_t)sv);
        return;
    }
    if (sv >= INT32_MIN && sv <= INT32_MAX) {
        s390_b1(c, 0xC0);
        s390_b1(c, (uint8_t)((r << 4) | 0x01u));
        s390_be4(c, (uint32_t)(int32_t)sv);
        return;
    }
    s390_b1(c, 0xC0); s390_b1(c, (uint8_t)((r << 4) | 0x0Cu)); s390_be4(c, (uint32_t)(val >> 32));
    s390_b1(c, 0xC0); s390_b1(c, (uint8_t)((r << 4) | 0x0Du)); s390_be4(c, (uint32_t)val);
}

void s390_agfi(TextBuffer *c, uint8_t r, int32_t imm) {
    if (imm == 0) { return; }
    s390_b1(c, 0xC2);
    s390_b1(c, (uint8_t)((r << 4) | 0x08u));
    s390_be4(c, (uint32_t)imm);
}

void s390_mem_barrier(TextBuffer *c) { s390_be2(c, 0x07E0u); }

void s390_narrow_r2(TextBuffer *c, ValueType t) {
    switch (t) {
        case TYPE_BOOL:
            s390_rre(c, 0xB902u, 2, 2);
            s390_li64(c, 2, 0);
            s390_b1(c, 0xA7); s390_b1(c, 0x84); s390_be2(c, 4);
            s390_li64(c, 2, 1);
            return;
        case TYPE_CHAR:
        case TYPE_BYTE: s390_rre(c, 0xB984u, 2, 2); return;
        case TYPE_SBYTE: s390_rre(c, 0xB906u, 2, 2); return;
        case TYPE_SHORT: s390_rre(c, 0xB907u, 2, 2); return;
        case TYPE_USHORT: s390_rre(c, 0xB985u, 2, 2); return;
        case TYPE_INT: s390_rre(c, 0xB914u, 2, 2); return;
        case TYPE_UINT: s390_rre(c, 0xB916u, 2, 2); return;
        default: return;
    }
}

void s390_push_r(TextBuffer *c, uint8_t r) {
    s390_agfi(c, 15, -8);
    s390_rxy(c, 0xE3, 0x24, r, 0, 15, 0);
}

void s390_pop_r(TextBuffer *c, uint8_t r) {
    s390_rxy(c, 0xE3, 0x04, r, 0, 15, 0);
    s390_agfi(c, 15, 8);
}

void s390_push_r2(TextBuffer *c) { s390_push_r(c, 2); }
void s390_pop_r3(TextBuffer *c) { s390_pop_r(c, 3); }
void s390_pop_r2(TextBuffer *c) { s390_pop_r(c, 2); }

void s390_push_f0(TextBuffer *c) {
    s390_agfi(c, 15, -8);
    s390_rxy(c, 0xED, 0x67, 0, 0, 15, 0);
}

void s390_pop_f2(TextBuffer *c) {
    s390_rxy(c, 0xED, 0x65, 2, 0, 15, 0);
    s390_agfi(c, 15, 8);
}

void s390_load_frame_g(TextBuffer *c, uint8_t r, int32_t disp) {
    if (disp >= -524288 && disp <= 524287) { s390_rxy(c, 0xE3, 0x04, r, 0, 11, disp); return; }
    s390_rre(c, 0xB904u, 1, 11); s390_agfi(c, 1, disp); s390_rxy(c, 0xE3, 0x04, r, 0, 1, 0);
}
void s390_store_frame_g(TextBuffer *c, uint8_t r, int32_t disp) {
    if (disp >= -524288 && disp <= 524287) { s390_rxy(c, 0xE3, 0x24, r, 0, 11, disp); return; }
    s390_rre(c, 0xB904u, 1, 11); s390_agfi(c, 1, disp); s390_rxy(c, 0xE3, 0x24, r, 0, 1, 0);
}
void s390_load_frame_f(TextBuffer *c, uint8_t fr, int32_t disp) {
    if (disp >= -524288 && disp <= 524287) { s390_rxy(c, 0xED, 0x65, fr, 0, 11, disp); return; }
    s390_rre(c, 0xB904u, 1, 11); s390_agfi(c, 1, disp); s390_rxy(c, 0xED, 0x65, fr, 0, 1, 0);
}
void s390_store_frame_f(TextBuffer *c, uint8_t fr, int32_t disp) {
    if (disp >= -524288 && disp <= 524287) { s390_rxy(c, 0xED, 0x67, fr, 0, 11, disp); return; }
    s390_rre(c, 0xB904u, 1, 11); s390_agfi(c, 1, disp); s390_rxy(c, 0xED, 0x67, fr, 0, 1, 0);
}

void s390_brasl(S390Ctx *ctx, int lbl) {
    s390_add_fixup(ctx, (S390Fixup){S390_FIX_REL32_LABEL, (uint32_t)ctx->code.length, (uint32_t)lbl});
    s390_b1(&ctx->code, 0xC0); s390_b1(&ctx->code, 0xE5); s390_be4(&ctx->code, 0);
}

void s390_brcl(S390Ctx *ctx, uint8_t mask, int lbl) {
    s390_add_fixup(ctx, (S390Fixup){S390_FIX_REL32_LABEL, (uint32_t)ctx->code.length, (uint32_t)lbl});
    s390_b1(&ctx->code, 0xC0); s390_b1(&ctx->code, (uint8_t)((mask << 4) | 0x04u)); s390_be4(&ctx->code, 0);
}

void s390_larl_rodata(S390Ctx *ctx, uint8_t r, uint32_t off) {
    s390_add_fixup(ctx, (S390Fixup){S390_FIX_LARL_RODATA, (uint32_t)ctx->code.length, off});
    s390_b1(&ctx->code, 0xC0); s390_b1(&ctx->code, (uint8_t)(r << 4)); s390_be4(&ctx->code, 0);
}

void s390_larl_data(S390Ctx *ctx, uint8_t r, uint32_t off) {
    s390_add_fixup(ctx, (S390Fixup){S390_FIX_LARL_DATA, (uint32_t)ctx->code.length, off});
    s390_b1(&ctx->code, 0xC0); s390_b1(&ctx->code, (uint8_t)(r << 4)); s390_be4(&ctx->code, 0);
}

void s390_larl_code(S390Ctx *ctx, uint8_t r, int lbl) {
    s390_add_fixup(ctx, (S390Fixup){S390_FIX_REL32_LABEL, (uint32_t)ctx->code.length, (uint32_t)lbl});
    s390_b1(&ctx->code, 0xC0); s390_b1(&ctx->code, (uint8_t)(r << 4)); s390_be4(&ctx->code, 0);
}

void s390_load_r2(TextBuffer *c, ValueType t) {
    switch (t) {
        case TYPE_BOOL:
        case TYPE_CHAR:
        case TYPE_BYTE: s390_rxy(c, 0xE3, 0x90, 2, 0, 2, 0); break;
        case TYPE_SBYTE: s390_rxy(c, 0xE3, 0x77, 2, 0, 2, 0); break;
        case TYPE_SHORT: s390_rxy(c, 0xE3, 0x15, 2, 0, 2, 0); break;
        case TYPE_USHORT: s390_rxy(c, 0xE3, 0x91, 2, 0, 2, 0); break;
        case TYPE_INT: s390_rxy(c, 0xE3, 0x14, 2, 0, 2, 0); break;
        case TYPE_UINT: s390_rxy(c, 0xE3, 0x16, 2, 0, 2, 0); break;
        case TYPE_FLOAT:
            s390_rxy(c, 0xED, 0x64, 0, 0, 2, 0);
            s390_rre(c, 0xB304u, 0, 0);
            break;
        case TYPE_DOUBLE: s390_rxy(c, 0xED, 0x65, 0, 0, 2, 0); break;
        default: s390_rxy(c, 0xE3, 0x04, 2, 0, 2, 0); break;
    }
}

void s390_store_r3(TextBuffer *c, ValueType t) {
    switch (t) {
        case TYPE_BOOL:
        case TYPE_CHAR:
        case TYPE_BYTE:
        case TYPE_SBYTE: s390_rxy(c, 0xE3, 0x72, 2, 0, 3, 0); break;
        case TYPE_SHORT:
        case TYPE_USHORT: s390_rxy(c, 0xE3, 0x70, 2, 0, 3, 0); break;
        case TYPE_INT:
        case TYPE_UINT: s390_rxy(c, 0xE3, 0x50, 2, 0, 3, 0); break;
        case TYPE_FLOAT:
            s390_be2(c, 0x2810u);
            s390_rre(c, 0xB344u, 1, 0);
            s390_rxy(c, 0xED, 0x66, 1, 0, 3, 0);
            break;
        case TYPE_DOUBLE: s390_rxy(c, 0xED, 0x67, 0, 0, 3, 0); break;
        default: s390_rxy(c, 0xE3, 0x24, 2, 0, 3, 0); break;
    }
}
