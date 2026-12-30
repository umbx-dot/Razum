#include "codegen/elf64/sparc64/s64_internal.h"

static void s64_adr_fix(S64Ctx *ctx, S64FixKind kind, uint8_t rd, uint32_t target) {
    s64_add_fixup(ctx, (S64Fixup){kind, (uint32_t)ctx->code.length, target, rd});
    s64_b4(&ctx->code, ((uint32_t)rd << 25) | (4u << 22));
    s64_alu_i(ctx, 0x02u, rd, rd, 0);
    s64_sh_i(ctx, 0x25u, rd, rd, 32);
    s64_b4(&ctx->code, ((uint32_t)S_G5 << 25) | (4u << 22));
    s64_alu_i(ctx, 0x02u, S_G5, S_G5, 0);
    s64_alu_r(ctx, 0x02u, rd, rd, S_G5);
}

void s64_adr_rodata(S64Ctx *ctx, uint8_t rd, uint32_t off) { s64_adr_fix(ctx, S64_FIX_RODATA, rd, off); }
void s64_adr_data(S64Ctx *ctx, uint8_t rd, uint32_t off) { s64_adr_fix(ctx, S64_FIX_DATA, rd, off); }
void s64_adr_code(S64Ctx *ctx, uint8_t rd, int lbl) { s64_adr_fix(ctx, S64_FIX_CODE, rd, (uint32_t)lbl); }

void s64_call(S64Ctx *ctx, int lbl) {
    s64_add_fixup(ctx, (S64Fixup){S64_FIX_CALL, (uint32_t)ctx->code.length, (uint32_t)lbl, 0});
    s64_b4(&ctx->code, 1u << 30);
    s64_nop(ctx);
}

void s64_b(S64Ctx *ctx, int lbl) {
    s64_add_fixup(ctx, (S64Fixup){S64_FIX_BA, (uint32_t)ctx->code.length, (uint32_t)lbl, 0});
    s64_b4(&ctx->code, (8u << 25) | (2u << 22));
    s64_nop(ctx);
}

void s64_jmpl_reg(S64Ctx *ctx, uint8_t rs1, uint8_t rd) {
    s64_alu_i(ctx, 0x38u, rd, rs1, 0);
    s64_nop(ctx);
}

void s64_ret_leaf(S64Ctx *ctx) {
    s64_alu_i(ctx, 0x38u, S_G0, S_O7, 8);
    s64_nop(ctx);
}

void s64_save(S64Ctx *ctx, int32_t frame) {
    if (frame <= 4096) {
        s64_alu_i(ctx, 0x3Cu, S_SP, S_SP, (int16_t)(-frame));
    } else {
        s64_li64(ctx, S_G1, (uint64_t)(-(int64_t)frame));
        s64_alu_r(ctx, 0x3Cu, S_SP, S_SP, S_G1);
    }
}

void s64_ret_restore(S64Ctx *ctx) {
    s64_mov(ctx, S_I0, S_O0);
    s64_mov(ctx, S_I1, S_O1);
    s64_alu_i(ctx, 0x38u, S_G0, S_I7, 8);
    s64_alu_r(ctx, 0x3Du, S_G0, S_G0, S_G0);
}

void s64_bpcc(S64Ctx *ctx, uint8_t cond, int32_t disp) {
    uint32_t w = ((uint32_t)cond << 25) | (1u << 22) | (2u << 20) | (1u << 19) | ((uint32_t)disp & 0x7FFFFu);
    s64_b4(&ctx->code, w);
}

void s64_syscall(S64Ctx *ctx) {
    s64_b4(&ctx->code, 0x91D0206Du);
    s64_bpcc(ctx, 0x0Du, 3);
    s64_nop(ctx);
    s64_alu_r(ctx, 0x04u, S_O0, S_G0, S_O0);
}

void s64_membar(S64Ctx *ctx) { s64_b4(&ctx->code, 0x8143E040u); }

void s64_cas(S64Ctx *ctx, bool is64, uint8_t rs1, uint8_t rs2, uint8_t rd) {
    uint32_t w = (3u << 30) | ((uint32_t)rd << 25) | ((is64 ? 0x3Eu : 0x3Cu) << 19) |
                 ((uint32_t)rs1 << 14) | (0x80u << 5) | rs2;
    s64_b4(&ctx->code, w);
}

void s64_bcond_zero(S64Ctx *ctx, bool eq_zero, int lbl) {
    s64_alu_r(ctx, 0x14u, S_G0, S_O0, S_G0);
    s64_bpcc(ctx, eq_zero ? 0x09u : 0x01u, 4);
    s64_nop(ctx);
    s64_b(ctx, lbl);
}

void s64_bcmp(S64Ctx *ctx, uint8_t cond, uint8_t rs1, uint8_t rs2, int lbl) {
    s64_alu_r(ctx, 0x14u, S_G0, rs1, rs2);
    s64_bpcc(ctx, cond ^ 0x08u, 4);
    s64_nop(ctx);
    s64_b(ctx, lbl);
}

void s64_fp1(S64Ctx *ctx, uint8_t fd, uint8_t rs1, uint16_t opf, uint8_t rs2) {
    uint32_t w = (2u << 30) | ((uint32_t)fd << 25) | (0x34u << 19) |
                 ((uint32_t)rs1 << 14) | ((uint32_t)opf << 5) | rs2;
    s64_b4(&ctx->code, w);
}

void s64_fp2(S64Ctx *ctx, uint8_t rs1, uint16_t opf, uint8_t rs2) {
    uint32_t w = (2u << 30) | (0x35u << 19) | ((uint32_t)rs1 << 14) | ((uint32_t)opf << 5) | rs2;
    s64_b4(&ctx->code, w);
}

void s64_f_to_x(S64Ctx *ctx, uint8_t rd, uint8_t fs) {
    s64_fp1(ctx, SF_TMP, 0, 0x82u, fs);
    s64_alu_i(ctx, 0x04u, S_SP, S_SP, 16);
    s64_std(ctx, SF_TMP, S_SP, S64_BIAS);
    s64_ldx(ctx, rd, S_SP, S64_BIAS);
    s64_alu_i(ctx, 0x00u, S_SP, S_SP, 16);
}

void s64_x_to_f(S64Ctx *ctx, uint8_t fd, uint8_t rs) {
    s64_alu_i(ctx, 0x04u, S_SP, S_SP, 16);
    s64_stx(ctx, rs, S_SP, S64_BIAS);
    s64_ldd(ctx, fd, S_SP, S64_BIAS);
    s64_alu_i(ctx, 0x00u, S_SP, S_SP, 16);
    s64_fp1(ctx, fd, 0, 0x88u, fd);
}

void s64_load_o0(S64Ctx *ctx, ValueType t) {
    switch (t) {
        case TYPE_BOOL:
        case TYPE_CHAR:
        case TYPE_BYTE: s64_ld_i(ctx, 0x01u, S_O0, S_O0, 0); break;
        case TYPE_SBYTE: s64_ld_i(ctx, 0x09u, S_O0, S_O0, 0); break;
        case TYPE_SHORT: s64_ld_i(ctx, 0x0Au, S_O0, S_O0, 0); break;
        case TYPE_USHORT: s64_ld_i(ctx, 0x02u, S_O0, S_O0, 0); break;
        case TYPE_INT: s64_ld_i(ctx, 0x08u, S_O0, S_O0, 0); break;
        case TYPE_UINT: s64_ld_i(ctx, 0x00u, S_O0, S_O0, 0); break;
        case TYPE_FLOAT:
            s64_ld_i(ctx, 0x20u, SF_RES, S_O0, 0);
            s64_fp1(ctx, SF_RES, 0, 0xC9u, SF_RES);
            break;
        case TYPE_DOUBLE: s64_ldd(ctx, SF_RES, S_O0, 0); break;
        default: s64_ldx(ctx, S_O0, S_O0, 0); break;
    }
}

void s64_store_o1(S64Ctx *ctx, ValueType t) {
    switch (t) {
        case TYPE_BOOL:
        case TYPE_CHAR:
        case TYPE_BYTE:
        case TYPE_SBYTE: s64_st_i(ctx, 0x05u, S_O0, S_O1, 0); break;
        case TYPE_SHORT:
        case TYPE_USHORT: s64_st_i(ctx, 0x06u, S_O0, S_O1, 0); break;
        case TYPE_INT:
        case TYPE_UINT: s64_st_i(ctx, 0x04u, S_O0, S_O1, 0); break;
        case TYPE_FLOAT:
            s64_fp1(ctx, SF_TMP, 0, 0xC6u, SF_RES);
            s64_st_i(ctx, 0x24u, SF_TMP, S_O1, 0);
            break;
        case TYPE_DOUBLE: s64_std(ctx, SF_RES, S_O1, 0); break;
        default: s64_stx(ctx, S_O0, S_O1, 0); break;
    }
}

void s64_narrow_o0(S64Ctx *ctx, ValueType t) {
    switch (t) {
        case TYPE_BOOL:
            s64_alu_r(ctx, 0x14u, S_G0, S_O0, S_G0);
            s64_li64(ctx, S_O0, 1);
            s64_bpcc(ctx, 0x09u, 3);
            s64_nop(ctx);
            s64_li64(ctx, S_O0, 0);
            break;
        case TYPE_CHAR:
        case TYPE_BYTE: s64_alu_i(ctx, 0x01u, S_O0, S_O0, 0xFF); break;
        case TYPE_SBYTE: s64_sh_i(ctx, 0x25u, S_O0, S_O0, 56); s64_sh_i(ctx, 0x27u, S_O0, S_O0, 56); break;
        case TYPE_SHORT: s64_sh_i(ctx, 0x25u, S_O0, S_O0, 48); s64_sh_i(ctx, 0x27u, S_O0, S_O0, 48); break;
        case TYPE_USHORT: s64_sh_i(ctx, 0x25u, S_O0, S_O0, 48); s64_sh_i(ctx, 0x26u, S_O0, S_O0, 48); break;
        case TYPE_INT: s64_sh_i(ctx, 0x27u, S_O0, S_O0, 0); break;
        case TYPE_UINT: s64_sh_i(ctx, 0x25u, S_O0, S_O0, 32); s64_sh_i(ctx, 0x26u, S_O0, S_O0, 32); break;
        default: break;
    }
}

void s64_emit_cast(S64Ctx *ctx, ValueType from, ValueType to) {
    if (from == to || to == TYPE_VOID || to == TYPE_UNKNOWN) { return; }
    if (!is_floating(from) && is_floating(to)) {
        s64_x_to_f(ctx, SF_RES, S_O0);
        if (to == TYPE_FLOAT) {
            s64_fp1(ctx, SF_RES, 0, 0xC6u, SF_RES);
            s64_fp1(ctx, SF_RES, 0, 0xC9u, SF_RES);
        }
    } else if (is_floating(from) && !is_floating(to)) {
        s64_f_to_x(ctx, S_O0, SF_RES);
        s64_narrow_o0(ctx, to);
    } else if (is_floating(from) && is_floating(to)) {
        if (to == TYPE_FLOAT) {
            s64_fp1(ctx, SF_RES, 0, 0xC6u, SF_RES);
            s64_fp1(ctx, SF_RES, 0, 0xC9u, SF_RES);
        }
    } else if (to == TYPE_BOOL || is_integer(to) || to == TYPE_CHAR || to == TYPE_BYTE) {
        s64_narrow_o0(ctx, to);
    }
}
