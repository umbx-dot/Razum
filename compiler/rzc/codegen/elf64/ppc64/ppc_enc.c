#include "codegen/elf64/ppc64/ppc_internal.h"

void ppc_li64(PPCCtx *ctx, uint8_t rd, uint64_t val) {
    int64_t sval = (int64_t)val;
    if (sval >= -32768 && sval <= 32767) {
        ppc_emit(ctx, (14u << 26) | ((uint32_t)rd << 21) | ((uint32_t)val & 0xFFFFu));
        return;
    }
    if (sval >= -2147483648LL && sval <= 2147483647LL) {
        ppc_emit(ctx, (15u << 26) | ((uint32_t)rd << 21) | ((uint32_t)(val >> 16) & 0xFFFFu));
        if ((val & 0xFFFFu) != 0) {
            ppc_emit(ctx, (24u << 26) | ((uint32_t)rd << 21) | ((uint32_t)rd << 16) | ((uint32_t)val & 0xFFFFu));
        }
        return;
    }
    if ((val >> 32) == 0) {
        ppc_emit(ctx, (14u << 26) | ((uint32_t)rd << 21));
        ppc_emit(ctx, (25u << 26) | ((uint32_t)rd << 21) | ((uint32_t)rd << 16) | ((uint32_t)(val >> 16) & 0xFFFFu));
        if ((val & 0xFFFFu) != 0) {
            ppc_emit(ctx, (24u << 26) | ((uint32_t)rd << 21) | ((uint32_t)rd << 16) | ((uint32_t)val & 0xFFFFu));
        }
        return;
    }
    ppc_emit(ctx, (15u << 26) | ((uint32_t)rd << 21) | ((uint32_t)(val >> 48) & 0xFFFFu));
    if (((val >> 32) & 0xFFFFu) != 0) {
        ppc_emit(ctx, (24u << 26) | ((uint32_t)rd << 21) | ((uint32_t)rd << 16) | ((uint32_t)(val >> 32) & 0xFFFFu));
    }
    ppc_emit(ctx, (30u << 26) | ((uint32_t)rd << 21) | ((uint32_t)rd << 16) | (31u << 6) | 6u);
    if (((val >> 16) & 0xFFFFu) != 0) {
        ppc_emit(ctx, (25u << 26) | ((uint32_t)rd << 21) | ((uint32_t)rd << 16) | ((uint32_t)(val >> 16) & 0xFFFFu));
    }
    if ((val & 0xFFFFu) != 0) {
        ppc_emit(ctx, (24u << 26) | ((uint32_t)rd << 21) | ((uint32_t)rd << 16) | ((uint32_t)val & 0xFFFFu));
    }
}

void ppc_mr(PPCCtx *ctx, uint8_t rd, uint8_t rs) {
    if (rd != rs) {
        ppc_emit(ctx, (31u << 26) | ((uint32_t)rs << 21) | ((uint32_t)rd << 16) | ((uint32_t)rs << 11) | (444u << 1));
    }
}

void ppc_addi(PPCCtx *ctx, uint8_t rd, uint8_t ra, int32_t simm) {
    if (simm == 0) {
        ppc_mr(ctx, rd, ra);
        return;
    }
    if (simm >= -32768 && simm <= 32767) {
        ppc_emit(ctx, (14u << 26) | ((uint32_t)rd << 21) | ((uint32_t)ra << 16) | ((uint32_t)simm & 0xFFFFu));
    } else {
        ppc_li64(ctx, PPC_T1, (uint64_t)(int64_t)simm);
        ppc_add(ctx, rd, ra, PPC_T1);
    }
}

void ppc_add(PPCCtx *ctx, uint8_t rd, uint8_t ra, uint8_t rb) {
    ppc_emit(ctx, (31u << 26) | ((uint32_t)rd << 21) | ((uint32_t)ra << 16) | ((uint32_t)rb << 11) | (266u << 1));
}

void ppc_sub(PPCCtx *ctx, uint8_t rd, uint8_t ra, uint8_t rb) {
    ppc_emit(ctx, (31u << 26) | ((uint32_t)rd << 21) | ((uint32_t)rb << 16) | ((uint32_t)ra << 11) | (40u << 1));
}

void ppc_neg(PPCCtx *ctx, uint8_t rd, uint8_t ra) {
    ppc_emit(ctx, (31u << 26) | ((uint32_t)rd << 21) | ((uint32_t)ra << 16) | (104u << 1));
}

void ppc_mulld(PPCCtx *ctx, uint8_t rd, uint8_t ra, uint8_t rb) {
    ppc_emit(ctx, (31u << 26) | ((uint32_t)rd << 21) | ((uint32_t)ra << 16) | ((uint32_t)rb << 11) | (233u << 1));
}

void ppc_divd(PPCCtx *ctx, uint8_t rd, uint8_t ra, uint8_t rb) {
    ppc_emit(ctx, (31u << 26) | ((uint32_t)rd << 21) | ((uint32_t)ra << 16) | ((uint32_t)rb << 11) | (489u << 1));
}

void ppc_divdu(PPCCtx *ctx, uint8_t rd, uint8_t ra, uint8_t rb) {
    ppc_emit(ctx, (31u << 26) | ((uint32_t)rd << 21) | ((uint32_t)ra << 16) | ((uint32_t)rb << 11) | (457u << 1));
}

void ppc_ld(PPCCtx *ctx, uint8_t rd, uint8_t ra, int32_t disp) {
    if (disp >= -32768 && disp <= 32764 && (disp & 3) == 0) {
        ppc_emit(ctx, (58u << 26) | ((uint32_t)rd << 21) | ((uint32_t)ra << 16) | ((uint32_t)disp & 0xFFFCu));
    } else {
        ppc_li64(ctx, PPC_T1, (uint64_t)(int64_t)disp);
        ppc_emit(ctx, (31u << 26) | ((uint32_t)rd << 21) | ((uint32_t)ra << 16) | (PPC_T1 << 11) | (21u << 1));
    }
}

void ppc_std(PPCCtx *ctx, uint8_t rs, uint8_t ra, int32_t disp) {
    if (disp >= -32768 && disp <= 32764 && (disp & 3) == 0) {
        ppc_emit(ctx, (62u << 26) | ((uint32_t)rs << 21) | ((uint32_t)ra << 16) | ((uint32_t)disp & 0xFFFCu));
    } else {
        ppc_li64(ctx, PPC_T1, (uint64_t)(int64_t)disp);
        ppc_emit(ctx, (31u << 26) | ((uint32_t)rs << 21) | ((uint32_t)ra << 16) | (PPC_T1 << 11) | (149u << 1));
    }
}

void ppc_lbz(PPCCtx *ctx, uint8_t rd, uint8_t ra, int32_t disp) {
    if (disp >= -32768 && disp <= 32767) {
        ppc_emit(ctx, (34u << 26) | ((uint32_t)rd << 21) | ((uint32_t)ra << 16) | ((uint32_t)disp & 0xFFFFu));
    } else {
        ppc_li64(ctx, PPC_T1, (uint64_t)(int64_t)disp);
        ppc_emit(ctx, (31u << 26) | ((uint32_t)rd << 21) | ((uint32_t)ra << 16) | (PPC_T1 << 11) | (87u << 1));
    }
}

void ppc_stb(PPCCtx *ctx, uint8_t rs, uint8_t ra, int32_t disp) {
    if (disp >= -32768 && disp <= 32767) {
        ppc_emit(ctx, (38u << 26) | ((uint32_t)rs << 21) | ((uint32_t)ra << 16) | ((uint32_t)disp & 0xFFFFu));
    } else {
        ppc_li64(ctx, PPC_T1, (uint64_t)(int64_t)disp);
        ppc_emit(ctx, (31u << 26) | ((uint32_t)rs << 21) | ((uint32_t)ra << 16) | (PPC_T1 << 11) | (215u << 1));
    }
}

void ppc_lfd(PPCCtx *ctx, uint8_t frd, uint8_t ra, int32_t disp) {
    if (disp >= -32768 && disp <= 32767) {
        ppc_emit(ctx, (50u << 26) | ((uint32_t)frd << 21) | ((uint32_t)ra << 16) | ((uint32_t)disp & 0xFFFFu));
    } else {
        ppc_li64(ctx, PPC_T1, (uint64_t)(int64_t)disp);
        ppc_emit(ctx, (31u << 26) | ((uint32_t)frd << 21) | ((uint32_t)ra << 16) | (PPC_T1 << 11) | (599u << 1));
    }
}

void ppc_stfd(PPCCtx *ctx, uint8_t frs, uint8_t ra, int32_t disp) {
    if (disp >= -32768 && disp <= 32767) {
        ppc_emit(ctx, (54u << 26) | ((uint32_t)frs << 21) | ((uint32_t)ra << 16) | ((uint32_t)disp & 0xFFFFu));
    } else {
        ppc_li64(ctx, PPC_T1, (uint64_t)(int64_t)disp);
        ppc_emit(ctx, (31u << 26) | ((uint32_t)frs << 21) | ((uint32_t)ra << 16) | (PPC_T1 << 11) | (727u << 1));
    }
}

void ppc_push_reg(PPCCtx *ctx, uint8_t r) {
    ppc_emit(ctx, (62u << 26) | ((uint32_t)r << 21) | (PPC_SP << 16) | ((-8u) & 0xFFFCu) | 1u);
}

void ppc_pop_reg(PPCCtx *ctx, uint8_t r) {
    ppc_ld(ctx, r, PPC_SP, 0);
    ppc_addi(ctx, PPC_SP, PPC_SP, 8);
}

void ppc_push_a0(PPCCtx *ctx) { ppc_push_reg(ctx, PPC_A0); }
void ppc_pop_a1(PPCCtx *ctx) { ppc_pop_reg(ctx, PPC_A1); }
void ppc_pop_a0(PPCCtx *ctx) { ppc_pop_reg(ctx, PPC_A0); }

void ppc_push_f1(PPCCtx *ctx) {
    ppc_emit(ctx, (55u << 26) | (1u << 21) | (PPC_SP << 16) | ((-8u) & 0xFFFFu));
}

void ppc_pop_f2(PPCCtx *ctx) {
    ppc_lfd(ctx, 2, PPC_SP, 0);
    ppc_addi(ctx, PPC_SP, PPC_SP, 8);
}

void ppc_sp_alloc(PPCCtx *ctx, int32_t bytes) {
    if (bytes <= 0) { return; }
    if (bytes <= 32768 && (bytes & 3) == 0) {
        ppc_emit(ctx, (62u << 26) | (PPC_SP << 21) | (PPC_SP << 16) | ((uint32_t)(-bytes) & 0xFFFCu) | 1u);
    } else {
        ppc_li64(ctx, PPC_T1, (uint64_t)(-(int64_t)bytes));
        ppc_emit(ctx, (31u << 26) | (PPC_SP << 21) | (PPC_SP << 16) | (PPC_T1 << 11) | (181u << 1));
    }
}

void ppc_sp_free(PPCCtx *ctx, int32_t bytes) {
    if (bytes <= 0) { return; }
    ppc_addi(ctx, PPC_SP, PPC_SP, bytes);
}

void ppc_sub_fp(PPCCtx *ctx, uint8_t rd, int32_t off) { ppc_addi(ctx, rd, PPC_FP, -(24 + off)); }
void ppc_ld_fp(PPCCtx *ctx, uint8_t rd, int32_t off) { ppc_ld(ctx, rd, PPC_FP, -(24 + off)); }
void ppc_st_fp(PPCCtx *ctx, uint8_t rs, int32_t off) { ppc_std(ctx, rs, PPC_FP, -(24 + off)); }

void ppc_prologue_leaf(PPCCtx *ctx, int32_t frame) {
    ppc_mr(ctx, PPC_T0, PPC_SP);
    ppc_sp_alloc(ctx, frame);
    ppc_emit(ctx, (31u << 26) | 0x000802A6u);
    ppc_std(ctx, PPC_R0, PPC_T0, -8);
    ppc_std(ctx, PPC_FP, PPC_T0, -16);
    ppc_mr(ctx, PPC_FP, PPC_T0);
}

void ppc_epilogue_leaf(PPCCtx *ctx) {
    ppc_mr(ctx, PPC_SP, PPC_FP);
    ppc_ld(ctx, PPC_R0, PPC_SP, -8);
    ppc_emit(ctx, (31u << 26) | 0x000803A6u);
    ppc_ld(ctx, PPC_FP, PPC_SP, -16);
    ppc_emit(ctx, 0x4E800020u);
}

void ppc_syscall(PPCCtx *ctx) {
    ppc_emit(ctx, 0x44000002u);
    ppc_emit(ctx, 0x40830008u);
    ppc_neg(ctx, PPC_A0, PPC_A0);
}
