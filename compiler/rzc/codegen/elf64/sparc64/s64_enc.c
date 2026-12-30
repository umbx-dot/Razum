#include "codegen/elf64/sparc64/s64_internal.h"

void s64_nop(S64Ctx *ctx) { s64_b4(&ctx->code, 0x01000000u); }

void s64_alu_r(S64Ctx *ctx, uint8_t op3, uint8_t rd, uint8_t rs1, uint8_t rs2) {
    uint32_t w = (2u << 30) | ((uint32_t)rd << 25) | ((uint32_t)op3 << 19) | ((uint32_t)rs1 << 14) | rs2;
    s64_b4(&ctx->code, w);
}

void s64_alu_i(S64Ctx *ctx, uint8_t op3, uint8_t rd, uint8_t rs1, int16_t imm) {
    uint32_t w = (2u << 30) | ((uint32_t)rd << 25) | ((uint32_t)op3 << 19) |
                 ((uint32_t)rs1 << 14) | (1u << 13) | ((uint32_t)imm & 0x1FFFu);
    s64_b4(&ctx->code, w);
}

void s64_sh_r(S64Ctx *ctx, uint8_t op3, uint8_t rd, uint8_t rs1, uint8_t rs2) {
    uint32_t w = (2u << 30) | ((uint32_t)rd << 25) | ((uint32_t)op3 << 19) |
                 ((uint32_t)rs1 << 14) | (1u << 12) | rs2;
    s64_b4(&ctx->code, w);
}

void s64_sh_i(S64Ctx *ctx, uint8_t op3, uint8_t rd, uint8_t rs1, uint8_t sh) {
    uint32_t w = (2u << 30) | ((uint32_t)rd << 25) | ((uint32_t)op3 << 19) |
                 ((uint32_t)rs1 << 14) | (1u << 13) | (1u << 12) | ((uint32_t)sh & 0x3Fu);
    s64_b4(&ctx->code, w);
}

void s64_mov(S64Ctx *ctx, uint8_t rd, uint8_t rs) {
    if (rd != rs) { s64_alu_r(ctx, 0x02u, rd, S_G0, rs); }
}

void s64_li64(S64Ctx *ctx, uint8_t rd, uint64_t val) {
    int64_t sv = (int64_t)val;
    if (sv >= -4096 && sv <= 4095) {
        s64_alu_i(ctx, 0x02u, rd, S_G0, (int16_t)sv);
        return;
    }
    if (val <= 0xFFFFFFFFULL) {
        s64_b4(&ctx->code, ((uint32_t)rd << 25) | (4u << 22) | ((uint32_t)(val >> 10) & 0x3FFFFFu));
        if ((val & 0x3FFu) != 0) { s64_alu_i(ctx, 0x02u, rd, rd, (int16_t)(val & 0x3FFu)); }
        return;
    }
    uint32_t hi = (uint32_t)(val >> 32), lo = (uint32_t)val;
    s64_b4(&ctx->code, ((uint32_t)rd << 25) | (4u << 22) | ((hi >> 10) & 0x3FFFFFu));
    if ((hi & 0x3FFu) != 0) { s64_alu_i(ctx, 0x02u, rd, rd, (int16_t)(hi & 0x3FFu)); }
    s64_sh_i(ctx, 0x25u, rd, rd, 32);
    if (lo != 0) {
        s64_b4(&ctx->code, ((uint32_t)S_G5 << 25) | (4u << 22) | ((lo >> 10) & 0x3FFFFFu));
        if ((lo & 0x3FFu) != 0) { s64_alu_i(ctx, 0x02u, S_G5, S_G5, (int16_t)(lo & 0x3FFu)); }
        s64_alu_r(ctx, 0x02u, rd, rd, S_G5);
    }
}

void s64_ld_i(S64Ctx *ctx, uint8_t op3, uint8_t rd, uint8_t rs1, int32_t off) {
    if (off >= -4096 && off <= 4095) {
        uint32_t w = (3u << 30) | ((uint32_t)rd << 25) | ((uint32_t)op3 << 19) |
                     ((uint32_t)rs1 << 14) | (1u << 13) | ((uint32_t)off & 0x1FFFu);
        s64_b4(&ctx->code, w);
    } else {
        s64_li64(ctx, S_G5, (uint64_t)(int64_t)off);
        uint32_t w = (3u << 30) | ((uint32_t)rd << 25) | ((uint32_t)op3 << 19) |
                     ((uint32_t)rs1 << 14) | S_G5;
        s64_b4(&ctx->code, w);
    }
}

void s64_st_i(S64Ctx *ctx, uint8_t op3, uint8_t rd, uint8_t rs1, int32_t off) {
    if (off >= -4096 && off <= 4095) {
        uint32_t w = (3u << 30) | ((uint32_t)rd << 25) | ((uint32_t)op3 << 19) |
                     ((uint32_t)rs1 << 14) | (1u << 13) | ((uint32_t)off & 0x1FFFu);
        s64_b4(&ctx->code, w);
    } else {
        s64_li64(ctx, S_G5, (uint64_t)(int64_t)off);
        uint32_t w = (3u << 30) | ((uint32_t)rd << 25) | ((uint32_t)op3 << 19) |
                     ((uint32_t)rs1 << 14) | S_G5;
        s64_b4(&ctx->code, w);
    }
}

void s64_ldx(S64Ctx *ctx, uint8_t rd, uint8_t base, int32_t off) { s64_ld_i(ctx, 0x0Bu, rd, base, off); }
void s64_stx(S64Ctx *ctx, uint8_t rd, uint8_t base, int32_t off) { s64_st_i(ctx, 0x0Eu, rd, base, off); }
void s64_ldd(S64Ctx *ctx, uint8_t fd, uint8_t base, int32_t off) { s64_ld_i(ctx, 0x23u, fd, base, off); }
void s64_std(S64Ctx *ctx, uint8_t fd, uint8_t base, int32_t off) { s64_st_i(ctx, 0x27u, fd, base, off); }

void s64_push(S64Ctx *ctx, uint8_t r) {
    s64_alu_i(ctx, 0x04u, S_SP, S_SP, 16);
    s64_stx(ctx, r, S_SP, S64_BIAS);
}

void s64_pop(S64Ctx *ctx, uint8_t r) {
    s64_ldx(ctx, r, S_SP, S64_BIAS);
    s64_alu_i(ctx, 0x00u, S_SP, S_SP, 16);
}

void s64_push_f0(S64Ctx *ctx) {
    s64_alu_i(ctx, 0x04u, S_SP, S_SP, 16);
    s64_std(ctx, SF_RES, S_SP, S64_BIAS);
}

void s64_pop_f2(S64Ctx *ctx) {
    s64_ldd(ctx, SF_TMP, S_SP, S64_BIAS);
    s64_alu_i(ctx, 0x00u, S_SP, S_SP, 16);
}

void s64_sp_addr(S64Ctx *ctx, uint8_t rd, int32_t off) {
    int32_t total = S64_BIAS + off;
    if (total >= -4096 && total <= 4095) {
        s64_alu_i(ctx, 0x00u, rd, S_SP, (int16_t)total);
    } else {
        s64_li64(ctx, S_G5, (uint64_t)(int64_t)total);
        s64_alu_r(ctx, 0x00u, rd, S_SP, S_G5);
    }
}

void s64_sub_fp(S64Ctx *ctx, uint8_t rd, int32_t off) {
    int32_t total = S64_BIAS - off;
    if (total >= -4096 && total <= 4095) {
        s64_alu_i(ctx, 0x00u, rd, S_FP, (int16_t)total);
    } else {
        s64_li64(ctx, S_G5, (uint64_t)(int64_t)total);
        s64_alu_r(ctx, 0x00u, rd, S_FP, S_G5);
    }
}

void s64_ld_fp(S64Ctx *ctx, uint8_t rd, int32_t off) { s64_ldx(ctx, rd, S_FP, S64_BIAS - off); }
void s64_st_fp(S64Ctx *ctx, uint8_t rd, int32_t off) { s64_stx(ctx, rd, S_FP, S64_BIAS - off); }
