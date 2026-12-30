#include "codegen/elf64/mips64/m64_internal.h"

void m64_nop(M64Ctx *ctx) { m64_b4(&ctx->code, ctx->le, 0x00000000u); }

void m64_r(M64Ctx *ctx, uint8_t rs, uint8_t rt, uint8_t rd, uint8_t sa, uint8_t fn) {
    uint32_t w = ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | ((uint32_t)rd << 11) |
                 ((uint32_t)sa << 6) | (uint32_t)fn;
    m64_b4(&ctx->code, ctx->le, w);
}

void m64_i(M64Ctx *ctx, uint8_t op, uint8_t rs, uint8_t rt, uint16_t imm) {
    uint32_t w = ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)imm;
    m64_b4(&ctx->code, ctx->le, w);
}

void m64_mov(M64Ctx *ctx, uint8_t rd, uint8_t rs) {
    if (rd != rs) { m64_r(ctx, rs, M_ZERO, rd, 0, 0x25u); }
}

void m64_daddiu(M64Ctx *ctx, uint8_t rt, uint8_t rs, int16_t imm) { m64_i(ctx, 0x19u, rs, rt, (uint16_t)imm); }
void m64_daddu(M64Ctx *ctx, uint8_t rd, uint8_t rs, uint8_t rt) { m64_r(ctx, rs, rt, rd, 0, 0x2Du); }
void m64_dsubu(M64Ctx *ctx, uint8_t rd, uint8_t rs, uint8_t rt) { m64_r(ctx, rs, rt, rd, 0, 0x2Fu); }

void m64_ld(M64Ctx *ctx, uint8_t rt, uint8_t base, int16_t off) { m64_i(ctx, 0x37u, base, rt, (uint16_t)off); }
void m64_sd(M64Ctx *ctx, uint8_t rt, uint8_t base, int16_t off) { m64_i(ctx, 0x3Fu, base, rt, (uint16_t)off); }
void m64_lb(M64Ctx *ctx, uint8_t rt, uint8_t base, int16_t off) { m64_i(ctx, 0x20u, base, rt, (uint16_t)off); }
void m64_lbu(M64Ctx *ctx, uint8_t rt, uint8_t base, int16_t off) { m64_i(ctx, 0x24u, base, rt, (uint16_t)off); }
void m64_lh(M64Ctx *ctx, uint8_t rt, uint8_t base, int16_t off) { m64_i(ctx, 0x21u, base, rt, (uint16_t)off); }
void m64_lhu(M64Ctx *ctx, uint8_t rt, uint8_t base, int16_t off) { m64_i(ctx, 0x25u, base, rt, (uint16_t)off); }
void m64_lw(M64Ctx *ctx, uint8_t rt, uint8_t base, int16_t off) { m64_i(ctx, 0x23u, base, rt, (uint16_t)off); }
void m64_lwu(M64Ctx *ctx, uint8_t rt, uint8_t base, int16_t off) { m64_i(ctx, 0x27u, base, rt, (uint16_t)off); }
void m64_sb(M64Ctx *ctx, uint8_t rt, uint8_t base, int16_t off) { m64_i(ctx, 0x28u, base, rt, (uint16_t)off); }
void m64_sh(M64Ctx *ctx, uint8_t rt, uint8_t base, int16_t off) { m64_i(ctx, 0x29u, base, rt, (uint16_t)off); }
void m64_sw(M64Ctx *ctx, uint8_t rt, uint8_t base, int16_t off) { m64_i(ctx, 0x2Bu, base, rt, (uint16_t)off); }

void m64_li64(M64Ctx *ctx, uint8_t rd, uint64_t val) {
    int64_t sv = (int64_t)val;
    if (sv >= -32768 && sv <= 32767) {
        m64_daddiu(ctx, rd, M_ZERO, (int16_t)sv);
        return;
    }
    if (val <= 0xFFFFu) {
        m64_i(ctx, 0x0Du, M_ZERO, rd, (uint16_t)val);
        return;
    }
    if (sv >= -2147483648LL && sv <= 2147483647LL) {
        m64_i(ctx, 0x0Fu, M_ZERO, rd, (uint16_t)(val >> 16));
        if ((val & 0xFFFFu) != 0) { m64_i(ctx, 0x0Du, rd, rd, (uint16_t)val); }
        return;
    }
    if (val <= 0xFFFFFFFFULL) {
        m64_i(ctx, 0x0Du, M_ZERO, rd, (uint16_t)(val >> 16));
        m64_r(ctx, 0, rd, rd, 16, 0x38u);
        if ((val & 0xFFFFu) != 0) { m64_i(ctx, 0x0Du, rd, rd, (uint16_t)val); }
        return;
    }
    m64_i(ctx, 0x0Fu, M_ZERO, rd, (uint16_t)(val >> 48));
    if (((val >> 32) & 0xFFFFu) != 0) { m64_i(ctx, 0x0Du, rd, rd, (uint16_t)(val >> 32)); }
    m64_r(ctx, 0, rd, rd, 16, 0x38u);
    if (((val >> 16) & 0xFFFFu) != 0) { m64_i(ctx, 0x0Du, rd, rd, (uint16_t)(val >> 16)); }
    m64_r(ctx, 0, rd, rd, 16, 0x38u);
    if ((val & 0xFFFFu) != 0) { m64_i(ctx, 0x0Du, rd, rd, (uint16_t)val); }
}

void m64_push(M64Ctx *ctx, uint8_t r) {
    m64_daddiu(ctx, M_SP, M_SP, -16);
    m64_sd(ctx, r, M_SP, 0);
}

void m64_pop(M64Ctx *ctx, uint8_t r) {
    m64_ld(ctx, r, M_SP, 0);
    m64_daddiu(ctx, M_SP, M_SP, 16);
}

void m64_push_f0(M64Ctx *ctx) {
    m64_daddiu(ctx, M_SP, M_SP, -16);
    m64_sdc1(ctx, MF_RES, M_SP, 0);
}

void m64_pop_f2(M64Ctx *ctx) {
    m64_ldc1(ctx, MF_TMP, M_SP, 0);
    m64_daddiu(ctx, M_SP, M_SP, 16);
}

void m64_sub_fp(M64Ctx *ctx, uint8_t rd, int32_t off) {
    if (off >= -32767 && off <= 32767) {
        m64_daddiu(ctx, rd, M_FP, (int16_t)(-off));
    } else {
        uint64_t mag = off >= 0 ? (uint64_t)off : (uint64_t)(-(int64_t)off);
        m64_li64(ctx, M_AT, mag);
        if (off >= 0) { m64_dsubu(ctx, rd, M_FP, M_AT); }
        else { m64_daddu(ctx, rd, M_FP, M_AT); }
    }
}

void m64_ld_fp(M64Ctx *ctx, uint8_t rd, int32_t off) {
    if (off >= -32767 && off <= 32767) {
        m64_ld(ctx, rd, M_FP, (int16_t)(-off));
    } else {
        m64_sub_fp(ctx, M_AT, off);
        m64_ld(ctx, rd, M_AT, 0);
    }
}

void m64_st_fp(M64Ctx *ctx, uint8_t rd, int32_t off) {
    if (off >= -32767 && off <= 32767) {
        m64_sd(ctx, rd, M_FP, (int16_t)(-off));
    } else {
        m64_sub_fp(ctx, M_AT, off);
        m64_sd(ctx, rd, M_AT, 0);
    }
}
