#pragma once

#include <stdint.h>

#ifdef RAZUM_ARM64_ENCODER
#include "codegen/internal/internal.h"

#define A64_NOP 0xd503201fu
#define A64_RET 0xd65f03c0u
#define A64_WFI 0xd503207fu
#define A64_YIELD 0xd503203fu

static inline uint32_t a64_mov_x(int rd, int rm) {
    return 0xaa0003e0u | ((uint32_t)rm << 16) | (uint32_t)rd;
}

static inline uint32_t a64_mov_w(int rd, int rm) {
    return 0x2a0003e0u | ((uint32_t)rm << 16) | (uint32_t)rd;
}

static inline uint32_t a64_movz_x(int rd, uint16_t imm, int hw) {
    return 0xd2800000u | ((uint32_t)hw << 21) | ((uint32_t)imm << 5) | (uint32_t)rd;
}

static inline uint32_t a64_movk_x(int rd, uint16_t imm, int hw) {
    return 0xf2800000u | ((uint32_t)hw << 21) | ((uint32_t)imm << 5) | (uint32_t)rd;
}

static inline uint32_t a64_movn_x(int rd, uint16_t imm) {
    return 0x92800000u | ((uint32_t)imm << 5) | (uint32_t)rd;
}

static inline uint32_t a64_movz_w(int rd, uint16_t imm) {
    return 0x52800000u | ((uint32_t)imm << 5) | (uint32_t)rd;
}

static inline uint32_t a64_ldr_x(int rt, int rn, uint32_t off) {
    return 0xf9400000u | ((off >> 3) << 10) | ((uint32_t)rn << 5) | (uint32_t)rt;
}

static inline uint32_t a64_str_x(int rt, int rn, uint32_t off) {
    return 0xf9000000u | ((off >> 3) << 10) | ((uint32_t)rn << 5) | (uint32_t)rt;
}

static inline uint32_t a64_ldr_w(int rt, int rn, uint32_t off) {
    return 0xb9400000u | ((off >> 2) << 10) | ((uint32_t)rn << 5) | (uint32_t)rt;
}

static inline uint32_t a64_str_w(int rt, int rn, uint32_t off) {
    return 0xb9000000u | ((off >> 2) << 10) | ((uint32_t)rn << 5) | (uint32_t)rt;
}

static inline uint32_t a64_ldrh(int rt, int rn, uint32_t off) {
    return 0x79400000u | ((off >> 1) << 10) | ((uint32_t)rn << 5) | (uint32_t)rt;
}

static inline uint32_t a64_strh(int rt, int rn, uint32_t off) {
    return 0x79000000u | ((off >> 1) << 10) | ((uint32_t)rn << 5) | (uint32_t)rt;
}

static inline uint32_t a64_ldrb(int rt, int rn, uint32_t off) {
    return 0x39400000u | (off << 10) | ((uint32_t)rn << 5) | (uint32_t)rt;
}

static inline uint32_t a64_strb(int rt, int rn, uint32_t off) {
    return 0x39000000u | (off << 10) | ((uint32_t)rn << 5) | (uint32_t)rt;
}

static inline uint32_t a64_add_xi(int rd, int rn, uint32_t imm) {
    return 0x91000000u | (imm << 10) | ((uint32_t)rn << 5) | (uint32_t)rd;
}

static inline uint32_t a64_sub_xi(int rd, int rn, uint32_t imm) {
    return 0xd1000000u | (imm << 10) | ((uint32_t)rn << 5) | (uint32_t)rd;
}

static inline uint32_t a64_add_x(int rd, int rn, int rm) {
    return 0x8b000000u | ((uint32_t)rm << 16) | ((uint32_t)rn << 5) | (uint32_t)rd;
}

static inline uint32_t a64_sub_x(int rd, int rn, int rm) {
    return 0xcb000000u | ((uint32_t)rm << 16) | ((uint32_t)rn << 5) | (uint32_t)rd;
}

static inline uint32_t a64_mul_x(int rd, int rn, int rm) {
    return 0x9b007c00u | ((uint32_t)rm << 16) | ((uint32_t)rn << 5) | (uint32_t)rd;
}

static inline uint32_t a64_udiv_x(int rd, int rn, int rm) {
    return 0x9ac00800u | ((uint32_t)rm << 16) | ((uint32_t)rn << 5) | (uint32_t)rd;
}

static inline uint32_t a64_eor_x(int rd, int rn, int rm) {
    return 0xca000000u | ((uint32_t)rm << 16) | ((uint32_t)rn << 5) | (uint32_t)rd;
}

static inline uint32_t a64_orr_x(int rd, int rn, int rm) {
    return 0xaa000000u | ((uint32_t)rm << 16) | ((uint32_t)rn << 5) | (uint32_t)rd;
}

static inline uint32_t a64_and_x(int rd, int rn, int rm) {
    return 0x8a000000u | ((uint32_t)rm << 16) | ((uint32_t)rn << 5) | (uint32_t)rd;
}

static inline uint32_t a64_sxtw_x(int rd, int rn) {
    return 0x93407c00u | ((uint32_t)rn << 5) | (uint32_t)rd;
}

static inline uint32_t a64_lsl_x(int rd, int rn, uint32_t shift) {
    uint32_t immr = (64u - shift) & 63u;
    uint32_t imms = 63u - shift;
    return 0xd3400000u | (immr << 16) | (imms << 10) | ((uint32_t)rn << 5) | (uint32_t)rd;
}

static inline uint32_t a64_lsr_x(int rd, int rn, uint32_t shift) {
    return 0xd340fc00u | (shift << 16) | ((uint32_t)rn << 5) | (uint32_t)rd;
}

static inline uint32_t a64_cmp_xi(int rn, uint32_t imm) {
    return 0xf100001fu | (imm << 10) | ((uint32_t)rn << 5);
}

static inline uint32_t a64_cmp_wi(int rn, uint32_t imm) {
    return 0x7100001fu | (imm << 10) | ((uint32_t)rn << 5);
}

static inline uint32_t a64_cmp_x(int rn, int rm) {
    return 0xeb00001fu | ((uint32_t)rm << 16) | ((uint32_t)rn << 5);
}

static inline uint32_t a64_blr(int rn) {
    return 0xd63f0000u | ((uint32_t)rn << 5);
}

static inline uint32_t a64_br(int rn) {
    return 0xd61f0000u | ((uint32_t)rn << 5);
}

static inline uint32_t a64_stp_pre(int r1, int r2, int rn, int32_t off) {
    return 0xa9800000u | ((((uint32_t)(off >> 3)) & 0x7fu) << 15) |
           ((uint32_t)r2 << 10) | ((uint32_t)rn << 5) | (uint32_t)r1;
}

static inline uint32_t a64_ldp_post(int r1, int r2, int rn, int32_t off) {
    return 0xa8c00000u | ((((uint32_t)(off >> 3)) & 0x7fu) << 15) |
           ((uint32_t)r2 << 10) | ((uint32_t)rn << 5) | (uint32_t)r1;
}

static inline uint32_t a64_stp(int r1, int r2, int rn, uint32_t off) {
    return 0xa9000000u | ((off >> 3) << 15) |
           ((uint32_t)r2 << 10) | ((uint32_t)rn << 5) | (uint32_t)r1;
}

static inline uint32_t a64_ldp(int r1, int r2, int rn, uint32_t off) {
    return 0xa9400000u | ((off >> 3) << 15) |
           ((uint32_t)r2 << 10) | ((uint32_t)rn << 5) | (uint32_t)r1;
}

static inline uint32_t a64_mrs_cntvct(int rt) {
    return 0xd53be040u | (uint32_t)rt;
}

static inline uint32_t a64_mrs_cntfrq(int rt) {
    return 0xd53be000u | (uint32_t)rt;
}

static inline uint32_t a64_strh_post(int rt, int rn, uint32_t imm) {
    return 0x78000400u | ((imm & 0x1ffu) << 12) | ((uint32_t)rn << 5) | (uint32_t)rt;
}

static inline uint32_t a64_strb_post(int rt, int rn, uint32_t imm) {
    return 0x38000400u | ((imm & 0x1ffu) << 12) | ((uint32_t)rn << 5) | (uint32_t)rt;
}

static inline uint32_t a64_ldrb_post(int rt, int rn, uint32_t imm) {
    return 0x38400400u | ((imm & 0x1ffu) << 12) | ((uint32_t)rn << 5) | (uint32_t)rt;
}

static inline void uefi_emit_w(InternalProgram *p, uint32_t w) {
    internal_instruction(p, ENCODER_ARM64_ASM_WORD, 0, w);
}

static inline void uefi_emit_bss_ptr(InternalProgram *p, uint32_t off) {
    internal_instruction_extra(p, ENCODER_ARM64_GLOBAL_ADDRESS, ENCODER_ARM64_SCRATCH, off, 1);
}

static inline void uefi_emit_mov64(InternalProgram *p, int rd, uint64_t val) {
    uefi_emit_w(p, a64_movz_x(rd, (uint16_t)(val & 0xffffu), 0));
    for (int hw = 1; hw < 4; hw++) {
        uint16_t part = (uint16_t)((val >> (hw * 16)) & 0xffffu);
        if (part != 0) {
            uefi_emit_w(p, a64_movk_x(rd, part, hw));
        }
    }
}

#endif
