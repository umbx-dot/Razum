#include "codegen/elf64/mips64/m64_internal.h"

static void m64_adr_fix(M64Ctx *ctx, M64FixKind kind, uint8_t rd, uint32_t target) {
    m64_add_fixup(ctx, (M64Fixup){kind, (uint32_t)ctx->code.length, target, rd});
    m64_i(ctx, 0x0Fu, M_ZERO, rd, 0);
    m64_i(ctx, 0x0Du, rd, rd, 0);
    m64_r(ctx, 0, rd, rd, 16, 0x38u);
    m64_i(ctx, 0x0Du, rd, rd, 0);
    m64_r(ctx, 0, rd, rd, 16, 0x38u);
    m64_i(ctx, 0x0Du, rd, rd, 0);
}

void m64_adr_rodata(M64Ctx *ctx, uint8_t rd, uint32_t off) { m64_adr_fix(ctx, M64_FIX_RODATA, rd, off); }
void m64_adr_data(M64Ctx *ctx, uint8_t rd, uint32_t off) { m64_adr_fix(ctx, M64_FIX_DATA, rd, off); }
void m64_adr_code(M64Ctx *ctx, uint8_t rd, int lbl) { m64_adr_fix(ctx, M64_FIX_CODE, rd, (uint32_t)lbl); }

void m64_jal(M64Ctx *ctx, int lbl) {
    m64_add_fixup(ctx, (M64Fixup){M64_FIX_JAL, (uint32_t)ctx->code.length, (uint32_t)lbl, 0});
    m64_b4(&ctx->code, ctx->le, ctx->is_lib ? 0x04110000u : 0x0C000000u);
    m64_nop(ctx);
}

void m64_b(M64Ctx *ctx, int lbl) {
    m64_add_fixup(ctx, (M64Fixup){M64_FIX_J, (uint32_t)ctx->code.length, (uint32_t)lbl, 0});
    m64_b4(&ctx->code, ctx->le, ctx->is_lib ? 0x10000000u : 0x08000000u);
    m64_nop(ctx);
}

void m64_jr(M64Ctx *ctx, uint8_t rs) {
    m64_r(ctx, rs, 0, 0, 0, 0x08u);
    m64_nop(ctx);
}

void m64_jalr(M64Ctx *ctx, uint8_t rs) {
    m64_r(ctx, rs, 0, M_RA, 0, 0x09u);
    m64_nop(ctx);
}

void m64_syscall(M64Ctx *ctx) {
    m64_b4(&ctx->code, ctx->le, 0x0000000Cu);
    m64_i(ctx, 0x04u, M_A3, M_ZERO, 2);
    m64_nop(ctx);
    m64_dsubu(ctx, M_V0, M_ZERO, M_V0);
}

void m64_sync(M64Ctx *ctx) { m64_b4(&ctx->code, ctx->le, 0x0000000Fu); }

void m64_bcond_zero(M64Ctx *ctx, bool eq_zero, int lbl) {
    m64_i(ctx, eq_zero ? 0x05u : 0x04u, M_V0, M_ZERO, 3);
    m64_nop(ctx);
    m64_b(ctx, lbl);
}

void m64_bcmp(M64Ctx *ctx, uint8_t op, uint8_t rs, uint8_t rt, int lbl) {
    uint8_t inv = op == 0x04u ? 0x05u : 0x04u;
    m64_i(ctx, inv, rs, rt, 3);
    m64_nop(ctx);
    m64_b(ctx, lbl);
}

void m64_bgez(M64Ctx *ctx, uint8_t rs, bool ge, int lbl) {
    m64_i(ctx, 0x01u, rs, ge ? 0x00u : 0x01u, 3);
    m64_nop(ctx);
    m64_b(ctx, lbl);
}

void m64_fp_op(M64Ctx *ctx, uint8_t fmt, uint8_t ft, uint8_t fs, uint8_t fd, uint8_t fn) {
    uint32_t w = (0x11u << 26) | ((uint32_t)fmt << 21) | ((uint32_t)ft << 16) |
                 ((uint32_t)fs << 11) | ((uint32_t)fd << 6) | (uint32_t)fn;
    m64_b4(&ctx->code, ctx->le, w);
}

void m64_dmfc1(M64Ctx *ctx, uint8_t rt, uint8_t fs) { m64_fp_op(ctx, 0x01u, rt, fs, 0, 0); }
void m64_dmtc1(M64Ctx *ctx, uint8_t rt, uint8_t fs) { m64_fp_op(ctx, 0x05u, rt, fs, 0, 0); }
void m64_ldc1(M64Ctx *ctx, uint8_t ft, uint8_t base, int16_t off) { m64_i(ctx, 0x35u, base, ft, (uint16_t)off); }
void m64_sdc1(M64Ctx *ctx, uint8_t ft, uint8_t base, int16_t off) { m64_i(ctx, 0x3Du, base, ft, (uint16_t)off); }
void m64_lwc1(M64Ctx *ctx, uint8_t ft, uint8_t base, int16_t off) { m64_i(ctx, 0x31u, base, ft, (uint16_t)off); }
void m64_swc1(M64Ctx *ctx, uint8_t ft, uint8_t base, int16_t off) { m64_i(ctx, 0x39u, base, ft, (uint16_t)off); }

void m64_load_v0(M64Ctx *ctx, ValueType t) {
    switch (t) {
        case TYPE_BOOL:
        case TYPE_CHAR:
        case TYPE_BYTE: m64_lbu(ctx, M_V0, M_V0, 0); break;
        case TYPE_SBYTE: m64_lb(ctx, M_V0, M_V0, 0); break;
        case TYPE_SHORT: m64_lh(ctx, M_V0, M_V0, 0); break;
        case TYPE_USHORT: m64_lhu(ctx, M_V0, M_V0, 0); break;
        case TYPE_INT: m64_lw(ctx, M_V0, M_V0, 0); break;
        case TYPE_UINT: m64_lwu(ctx, M_V0, M_V0, 0); break;
        case TYPE_FLOAT:
            m64_lwc1(ctx, MF_RES, M_V0, 0);
            m64_fp_op(ctx, 0x10u, 0, MF_RES, MF_RES, 0x21u);
            break;
        case TYPE_DOUBLE: m64_ldc1(ctx, MF_RES, M_V0, 0); break;
        default: m64_ld(ctx, M_V0, M_V0, 0); break;
    }
}

void m64_store_a1(M64Ctx *ctx, ValueType t) {
    switch (t) {
        case TYPE_BOOL:
        case TYPE_CHAR:
        case TYPE_BYTE:
        case TYPE_SBYTE: m64_sb(ctx, M_V0, M_A1, 0); break;
        case TYPE_SHORT:
        case TYPE_USHORT: m64_sh(ctx, M_V0, M_A1, 0); break;
        case TYPE_INT:
        case TYPE_UINT: m64_sw(ctx, M_V0, M_A1, 0); break;
        case TYPE_FLOAT:
            m64_fp_op(ctx, 0x11u, 0, MF_RES, MF_TMP, 0x20u);
            m64_swc1(ctx, MF_TMP, M_A1, 0);
            break;
        case TYPE_DOUBLE: m64_sdc1(ctx, MF_RES, M_A1, 0); break;
        default: m64_sd(ctx, M_V0, M_A1, 0); break;
    }
}

void m64_narrow_v0(M64Ctx *ctx, ValueType t) {
    switch (t) {
        case TYPE_BOOL: m64_r(ctx, M_ZERO, M_V0, M_V0, 0, 0x2Bu); break;
        case TYPE_CHAR:
        case TYPE_BYTE: m64_i(ctx, 0x0Cu, M_V0, M_V0, 0xFFu); break;
        case TYPE_SBYTE: m64_b4(&ctx->code, ctx->le, 0x7C000420u | ((uint32_t)M_V0 << 16) | ((uint32_t)M_V0 << 11)); break;
        case TYPE_SHORT: m64_b4(&ctx->code, ctx->le, 0x7C000620u | ((uint32_t)M_V0 << 16) | ((uint32_t)M_V0 << 11)); break;
        case TYPE_USHORT: m64_i(ctx, 0x0Cu, M_V0, M_V0, 0xFFFFu); break;
        case TYPE_INT: m64_r(ctx, 0, M_V0, M_V0, 0, 0x00u); break;
        case TYPE_UINT:
            m64_r(ctx, 0, M_V0, M_V0, 0, 0x3Cu);
            m64_r(ctx, 0, M_V0, M_V0, 0, 0x3Eu);
            break;
        default: break;
    }
}

void m64_emit_cast(M64Ctx *ctx, ValueType from, ValueType to) {
    if (from == to || to == TYPE_VOID || to == TYPE_UNKNOWN) { return; }
    if (!is_floating(from) && is_floating(to)) {
        m64_dmtc1(ctx, M_V0, MF_RES);
        m64_fp_op(ctx, 0x15u, 0, MF_RES, MF_RES, 0x21u);
        if (to == TYPE_FLOAT) {
            m64_fp_op(ctx, 0x11u, 0, MF_RES, MF_RES, 0x20u);
            m64_fp_op(ctx, 0x10u, 0, MF_RES, MF_RES, 0x21u);
        }
    } else if (is_floating(from) && !is_floating(to)) {
        m64_fp_op(ctx, 0x11u, 0, MF_RES, MF_TMP, 0x09u);
        m64_dmfc1(ctx, M_V0, MF_TMP);
        m64_narrow_v0(ctx, to);
    } else if (is_floating(from) && is_floating(to)) {
        if (to == TYPE_FLOAT) {
            m64_fp_op(ctx, 0x11u, 0, MF_RES, MF_RES, 0x20u);
            m64_fp_op(ctx, 0x10u, 0, MF_RES, MF_RES, 0x21u);
        }
    } else if (to == TYPE_BOOL || is_integer(to) || to == TYPE_CHAR || to == TYPE_BYTE) {
        m64_narrow_v0(ctx, to);
    }
}
