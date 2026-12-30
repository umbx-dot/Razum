#include "codegen/elf64/loong64/la64_internal.h"

void la64_li64(TextBuffer *c, uint8_t rd, uint64_t val) {
    uint32_t b0 = (uint32_t)(val & 0xFFFu);
    uint32_t b1v = (uint32_t)((val >> 12) & 0xFFFFFu);
    uint32_t b2v = (uint32_t)((val >> 32) & 0xFFFFFu);
    uint32_t b3v = (uint32_t)((val >> 52) & 0xFFFu);
    if (val <= 0xFFFu) {
        la64_b4(c, 0x03800000u | (b0 << 10) | rd);
        return;
    }
    la64_b4(c, 0x14000000u | (b1v << 5) | rd);
    if (b0 != 0) {
        la64_b4(c, 0x03800000u | (b0 << 10) | ((uint32_t)rd << 5) | rd);
    }
    if ((val >> 32) != 0 || (val & 0x80000000ULL) != 0) {
        la64_b4(c, 0x16000000u | (b2v << 5) | rd);
        if (b3v != 0) {
            la64_b4(c, 0x03000000u | (b3v << 10) | ((uint32_t)rd << 5) | rd);
        }
    }
}

void la64_push_reg(TextBuffer *c, uint8_t r) {
    la64_b4(c, 0x02FFC063u);
    la64_b4(c, 0x29C00060u | r);
}

void la64_pop_reg(TextBuffer *c, uint8_t r) {
    la64_b4(c, 0x28C00060u | r);
    la64_b4(c, 0x02C04063u);
}

void la64_push_a0(TextBuffer *c) { la64_push_reg(c, 4); }
void la64_pop_a1(TextBuffer *c) { la64_pop_reg(c, 5); }
void la64_pop_a0(TextBuffer *c) { la64_pop_reg(c, 4); }

void la64_push_f0(TextBuffer *c) {
    la64_b4(c, 0x02FFC063u);
    la64_b4(c, 0x2BC00060u);
}

void la64_pop_f1(TextBuffer *c) {
    la64_b4(c, 0x2B800061u);
    la64_b4(c, 0x02C04063u);
}

void la64_sub_fp(TextBuffer *c, uint8_t rd, int32_t off) {
    if (off >= -2047 && off <= 2047) {
        uint32_t imm = (uint32_t)(-off) & 0xFFFu;
        la64_b4(c, 0x02C00000u | (imm << 10) | (22u << 5) | rd);
    } else {
        uint64_t mag = off >= 0 ? (uint64_t)off : (uint64_t)(-(int64_t)off);
        la64_li64(c, 12, mag);
        la64_b4(c, (off >= 0 ? 0x00118000u : 0x00108000u) | (12u << 10) | (22u << 5) | rd);
    }
}

void la64_ld_fp(TextBuffer *c, uint8_t rd, int32_t off) {
    if (off >= -2047 && off <= 2047) {
        la64_b4(c, 0x28C00000u | (((uint32_t)(-off) & 0xFFFu) << 10) | (22u << 5) | rd);
    } else {
        la64_sub_fp(c, 12, off);
        la64_b4(c, 0x28C00180u | rd);
    }
}

void la64_st_fp(TextBuffer *c, uint8_t rd, int32_t off) {
    if (off >= -2047 && off <= 2047) {
        la64_b4(c, 0x29C00000u | (((uint32_t)(-off) & 0xFFFu) << 10) | (22u << 5) | rd);
    } else {
        la64_sub_fp(c, 12, off);
        la64_b4(c, 0x29C00180u | rd);
    }
}

static void la64_adr_fix(LA64Ctx *ctx, LA64FixKind kind, uint8_t rd, uint32_t target) {
    la64_add_fixup(ctx, (LA64Fixup){kind, (uint32_t)ctx->code.length, target, rd});
    la64_b4(&ctx->code, 0x1A000000u | rd);
    la64_b4(&ctx->code, 0x02C00000u | ((uint32_t)rd << 5) | rd);
}

void la64_adr_rodata(LA64Ctx *ctx, uint8_t rd, uint32_t off) { la64_adr_fix(ctx, LA64_FIX_RODATA, rd, off); }
void la64_adr_data(LA64Ctx *ctx, uint8_t rd, uint32_t off) { la64_adr_fix(ctx, LA64_FIX_DATA, rd, off); }
void la64_adr_code(LA64Ctx *ctx, uint8_t rd, int lbl) { la64_adr_fix(ctx, LA64_FIX_CODE, rd, (uint32_t)lbl); }

void la64_bl(LA64Ctx *ctx, int lbl) {
    la64_add_fixup(ctx, (LA64Fixup){LA64_FIX_BL, (uint32_t)ctx->code.length, (uint32_t)lbl, 0});
    la64_b4(&ctx->code, 0x54000000u);
}

void la64_b(LA64Ctx *ctx, int lbl) {
    la64_add_fixup(ctx, (LA64Fixup){LA64_FIX_B, (uint32_t)ctx->code.length, (uint32_t)lbl, 0});
    la64_b4(&ctx->code, 0x50000000u);
}

void la64_bcond_zero(LA64Ctx *ctx, bool eq_zero, int lbl) {
    la64_b4(&ctx->code, (eq_zero ? 0x5C000080u : 0x58000080u) | 0x00000800u);
    la64_b(ctx, lbl);
}

void la64_load_a0(TextBuffer *c, ValueType t) {
    switch (t) {
        case TYPE_BOOL:
        case TYPE_CHAR:
        case TYPE_BYTE: la64_b4(c, 0x2A000084u); break;
        case TYPE_SBYTE: la64_b4(c, 0x28000084u); break;
        case TYPE_SHORT: la64_b4(c, 0x28400084u); break;
        case TYPE_USHORT: la64_b4(c, 0x2A400084u); break;
        case TYPE_INT: la64_b4(c, 0x28800084u); break;
        case TYPE_UINT: la64_b4(c, 0x2A800084u); break;
        case TYPE_FLOAT:
            la64_b4(c, 0x2B000080u);
            la64_b4(c, 0x01192400u);
            break;
        case TYPE_DOUBLE: la64_b4(c, 0x2B800080u); break;
        default: la64_b4(c, 0x28C00084u); break;
    }
}

void la64_store_a1(TextBuffer *c, ValueType t) {
    switch (t) {
        case TYPE_BOOL:
        case TYPE_CHAR:
        case TYPE_BYTE:
        case TYPE_SBYTE: la64_b4(c, 0x290000A4u); break;
        case TYPE_SHORT:
        case TYPE_USHORT: la64_b4(c, 0x294000A4u); break;
        case TYPE_INT:
        case TYPE_UINT: la64_b4(c, 0x298000A4u); break;
        case TYPE_FLOAT:
            la64_b4(c, 0x01191800u);
            la64_b4(c, 0x2B4000A0u);
            break;
        case TYPE_DOUBLE: la64_b4(c, 0x2BC000A0u); break;
        default: la64_b4(c, 0x29C000A4u); break;
    }
}

void la64_narrow_a0(TextBuffer *c, ValueType t) {
    switch (t) {
        case TYPE_BOOL: la64_b4(c, 0x00129004u); break;
        case TYPE_CHAR:
        case TYPE_BYTE: la64_b4(c, 0x00C70084u); break;
        case TYPE_SBYTE: la64_b4(c, 0x00005C84u); break;
        case TYPE_SHORT: la64_b4(c, 0x00005884u); break;
        case TYPE_USHORT: la64_b4(c, 0x00CF0084u); break;
        case TYPE_INT: la64_b4(c, 0x00408084u); break;
        case TYPE_UINT: la64_b4(c, 0x00DF0084u); break;
        default: break;
    }
}

void la64_emit_cast(LA64Ctx *ctx, ValueType from, ValueType to) {
    if (from == to || to == TYPE_VOID || to == TYPE_UNKNOWN) {
        return;
    }
    TextBuffer *c = &ctx->code;
    if (!is_floating(from) && is_floating(to)) {
        la64_b4(c, 0x0114A880u);
        la64_b4(c, 0x011D2800u);
        if (to == TYPE_FLOAT) {
            la64_b4(c, 0x01191800u);
            la64_b4(c, 0x01192400u);
        }
    } else if (is_floating(from) && !is_floating(to)) {
        la64_b4(c, 0x011AA800u);
        la64_b4(c, 0x0114B804u);
        la64_narrow_a0(c, to);
    } else if (is_floating(from) && is_floating(to)) {
        if (to == TYPE_FLOAT) {
            la64_b4(c, 0x01191800u);
            la64_b4(c, 0x01192400u);
        }
    } else if (to == TYPE_BOOL || is_integer(to) || to == TYPE_CHAR || to == TYPE_BYTE) {
        la64_narrow_a0(c, to);
    }
}
