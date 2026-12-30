#include "codegen/elf64/ppc64/ppc_internal.h"

static void ppc_adr_fix(PPCCtx *ctx, PPCFixKind kind, uint8_t rd, uint32_t target) {
    ppc_add_fixup(ctx, (PPCFixup){kind, (uint32_t)ctx->code.length, target, rd});
    ppc_emit(ctx, (15u << 26) | ((uint32_t)rd << 21));
    ppc_emit(ctx, (24u << 26) | ((uint32_t)rd << 21) | ((uint32_t)rd << 16));
    ppc_emit(ctx, (30u << 26) | ((uint32_t)rd << 21) | ((uint32_t)rd << 16) | (31u << 6) | 6u);
    ppc_emit(ctx, (25u << 26) | ((uint32_t)rd << 21) | ((uint32_t)rd << 16));
    ppc_emit(ctx, (24u << 26) | ((uint32_t)rd << 21) | ((uint32_t)rd << 16));
}

void ppc_adr_rodata(PPCCtx *ctx, uint8_t rd, uint32_t off) { ppc_adr_fix(ctx, PPC_FIX_RODATA, rd, off); }
void ppc_adr_data(PPCCtx *ctx, uint8_t rd, uint32_t off) { ppc_adr_fix(ctx, PPC_FIX_DATA, rd, off); }
void ppc_adr_code(PPCCtx *ctx, uint8_t rd, int lbl) { ppc_adr_fix(ctx, PPC_FIX_CODE, rd, (uint32_t)lbl); }

void ppc_bl(PPCCtx *ctx, int lbl) {
    ppc_add_fixup(ctx, (PPCFixup){PPC_FIX_BL, (uint32_t)ctx->code.length, (uint32_t)lbl, 0});
    ppc_emit(ctx, (18u << 26) | 1u);
}

void ppc_b(PPCCtx *ctx, int lbl) {
    ppc_add_fixup(ctx, (PPCFixup){PPC_FIX_B, (uint32_t)ctx->code.length, (uint32_t)lbl, 0});
    ppc_emit(ctx, (18u << 26));
}

void ppc_bcond(PPCCtx *ctx, uint32_t cr_bit, bool if_set, int lbl) {
    uint32_t bo = if_set ? 4u : 12u;
    ppc_emit(ctx, (16u << 26) | (bo << 21) | (cr_bit << 16) | 8u);
    ppc_b(ctx, lbl);
}

void ppc_bcond_zero(PPCCtx *ctx, bool eq_zero, int lbl) {
    ppc_cmpdi(ctx, PPC_A0, 0);
    ppc_bcond(ctx, 2, eq_zero, lbl);
}

void ppc_cmpd(PPCCtx *ctx, uint8_t ra, uint8_t rb) {
    ppc_emit(ctx, (31u << 26) | (1u << 21) | ((uint32_t)ra << 16) | ((uint32_t)rb << 11));
}

void ppc_cmpld(PPCCtx *ctx, uint8_t ra, uint8_t rb) {
    ppc_emit(ctx, (31u << 26) | (1u << 21) | ((uint32_t)ra << 16) | ((uint32_t)rb << 11) | (32u << 1));
}

void ppc_cmpdi(PPCCtx *ctx, uint8_t ra, int32_t simm) {
    ppc_emit(ctx, (11u << 26) | (1u << 21) | ((uint32_t)ra << 16) | ((uint32_t)simm & 0xFFFFu));
}

void ppc_cmpldi(PPCCtx *ctx, uint8_t ra, uint32_t uimm) {
    ppc_emit(ctx, (10u << 26) | (1u << 21) | ((uint32_t)ra << 16) | (uimm & 0xFFFFu));
}

void ppc_load_a0(PPCCtx *ctx, ValueType t) {
    switch (t) {
        case TYPE_BOOL:
        case TYPE_CHAR:
        case TYPE_BYTE: ppc_lbz(ctx, PPC_A0, PPC_A0, 0); break;
        case TYPE_SBYTE:
            ppc_lbz(ctx, PPC_A0, PPC_A0, 0);
            ppc_emit(ctx, (31u << 26) | (PPC_A0 << 21) | (PPC_A0 << 16) | (954u << 1));
            break;
        case TYPE_SHORT: ppc_emit(ctx, (42u << 26) | (PPC_A0 << 21) | (PPC_A0 << 16)); break;
        case TYPE_USHORT: ppc_emit(ctx, (40u << 26) | (PPC_A0 << 21) | (PPC_A0 << 16)); break;
        case TYPE_INT: ppc_emit(ctx, (58u << 26) | (PPC_A0 << 21) | (PPC_A0 << 16) | 2u); break;
        case TYPE_UINT: ppc_emit(ctx, (32u << 26) | (PPC_A0 << 21) | (PPC_A0 << 16)); break;
        case TYPE_FLOAT: ppc_emit(ctx, (48u << 26) | (1u << 21) | (PPC_A0 << 16)); break;
        case TYPE_DOUBLE: ppc_lfd(ctx, 1, PPC_A0, 0); break;
        default: ppc_ld(ctx, PPC_A0, PPC_A0, 0); break;
    }
}

void ppc_store_a1(PPCCtx *ctx, ValueType t) {
    switch (t) {
        case TYPE_BOOL:
        case TYPE_CHAR:
        case TYPE_BYTE:
        case TYPE_SBYTE: ppc_stb(ctx, PPC_A0, PPC_A1, 0); break;
        case TYPE_SHORT:
        case TYPE_USHORT: ppc_emit(ctx, (44u << 26) | (PPC_A0 << 21) | (PPC_A1 << 16)); break;
        case TYPE_INT:
        case TYPE_UINT: ppc_emit(ctx, (36u << 26) | (PPC_A0 << 21) | (PPC_A1 << 16)); break;
        case TYPE_FLOAT:
            ppc_emit(ctx, (63u << 26) | (1u << 21) | (1u << 11) | (12u << 1));
            ppc_emit(ctx, (52u << 26) | (1u << 21) | (PPC_A1 << 16));
            break;
        case TYPE_DOUBLE: ppc_stfd(ctx, 1, PPC_A1, 0); break;
        default: ppc_std(ctx, PPC_A0, PPC_A1, 0); break;
    }
}

void ppc_narrow_a0(PPCCtx *ctx, ValueType t) {
    switch (t) {
        case TYPE_BOOL:
            ppc_emit(ctx, (31u << 26) | (PPC_A0 << 21) | (PPC_A0 << 16) | (58u << 1));
            ppc_emit(ctx, (30u << 26) | (PPC_A0 << 21) | (PPC_A0 << 16) | (58u << 11) | (6u << 6) | 2u);
            ppc_emit(ctx, (26u << 26) | (PPC_A0 << 21) | (PPC_A0 << 16) | 1u);
            break;
        case TYPE_CHAR:
        case TYPE_BYTE:
            ppc_emit(ctx, (28u << 26) | (PPC_A0 << 21) | (PPC_A0 << 16) | 0xFFu);
            break;
        case TYPE_SBYTE:
            ppc_emit(ctx, (31u << 26) | (PPC_A0 << 21) | (PPC_A0 << 16) | (954u << 1));
            break;
        case TYPE_SHORT:
            ppc_emit(ctx, (31u << 26) | (PPC_A0 << 21) | (PPC_A0 << 16) | (922u << 1));
            break;
        case TYPE_USHORT:
            ppc_emit(ctx, (28u << 26) | (PPC_A0 << 21) | (PPC_A0 << 16) | 0xFFFFu);
            break;
        case TYPE_INT:
            ppc_emit(ctx, (31u << 26) | (PPC_A0 << 21) | (PPC_A0 << 16) | (986u << 1));
            break;
        case TYPE_UINT:
            ppc_emit(ctx, (30u << 26) | (PPC_A0 << 21) | (PPC_A0 << 16) | (1u << 5));
            break;
        default: break;
    }
}

void ppc_emit_cast(PPCCtx *ctx, ValueType from, ValueType to) {
    if (from == to || to == TYPE_VOID || to == TYPE_UNKNOWN) {
        return;
    }
    if (!is_floating(from) && is_floating(to)) {
        ppc_push_a0(ctx);
        ppc_lfd(ctx, 1, PPC_SP, 0);
        ppc_addi(ctx, PPC_SP, PPC_SP, 8);
        ppc_emit(ctx, (63u << 26) | (1u << 21) | (1u << 11) | (846u << 1));
        if (to == TYPE_FLOAT) {
            ppc_emit(ctx, (63u << 26) | (1u << 21) | (1u << 11) | (12u << 1));
        }
    } else if (is_floating(from) && !is_floating(to)) {
        ppc_emit(ctx, (63u << 26) | (1u << 21) | (1u << 11) | (815u << 1));
        ppc_push_f1(ctx);
        ppc_pop_a0(ctx);
        ppc_narrow_a0(ctx, to);
    } else if (is_floating(from) && is_floating(to)) {
        if (to == TYPE_FLOAT) {
            ppc_emit(ctx, (63u << 26) | (1u << 21) | (1u << 11) | (12u << 1));
        }
    } else if (to == TYPE_BOOL || is_integer(to) || to == TYPE_CHAR || to == TYPE_BYTE) {
        ppc_narrow_a0(ctx, to);
    }
}

void ppc_emit_int_cmp(PPCCtx *ctx, Operator op, bool uns) {
    if (uns) { ppc_cmpld(ctx, PPC_A0, PPC_A1); }
    else { ppc_cmpd(ctx, PPC_A0, PPC_A1); }
    uint32_t sh = 3;
    bool inv = false;
    switch (op) {
        case OP_EQUAL: sh = 3; inv = false; break;
        case OP_NOT_EQUAL: sh = 3; inv = true; break;
        case OP_LESS: sh = 1; inv = false; break;
        case OP_GREATER: sh = 2; inv = false; break;
        case OP_LESS_EQUAL: sh = 2; inv = true; break;
        default: sh = 1; inv = true; break;
    }
    ppc_emit(ctx, (31u << 26) | (PPC_A0 << 21) | (19u << 1));
    ppc_emit(ctx, (21u << 26) | (PPC_A0 << 21) | (PPC_A0 << 16) | (sh << 11) | (31u << 6) | (31u << 1));
    if (inv) {
        ppc_emit(ctx, (26u << 26) | (PPC_A0 << 21) | (PPC_A0 << 16) | 1u);
    }
}

void ppc_emit_fp_binop(PPCCtx *ctx, Operator op, ValueType ot) {
    if (op == OP_ADD) { ppc_emit(ctx, (63u << 26) | (1u << 21) | (1u << 16) | (2u << 11) | (21u << 1)); }
    else if (op == OP_SUBTRACT) { ppc_emit(ctx, (63u << 26) | (1u << 21) | (1u << 16) | (2u << 11) | (20u << 1)); }
    else if (op == OP_MULTIPLY) { ppc_emit(ctx, (63u << 26) | (1u << 21) | (1u << 16) | (2u << 6) | (25u << 1)); }
    else if (op == OP_DIVIDE) { ppc_emit(ctx, (63u << 26) | (1u << 21) | (1u << 16) | (2u << 11) | (18u << 1)); }
    else {
        ppc_emit(ctx, (63u << 26) | (1u << 16) | (2u << 11));
        uint32_t sh = 3;
        bool inv = false;
        if (op == OP_EQUAL) { sh = 3; }
        else if (op == OP_NOT_EQUAL) { sh = 3; inv = true; }
        else if (op == OP_LESS) { sh = 1; }
        else if (op == OP_GREATER) { sh = 2; }
        else if (op == OP_LESS_EQUAL) { ppc_emit(ctx, (19u << 26) | (2u << 21) | (2u << 11) | (449u << 1)); }
        else { ppc_emit(ctx, (19u << 26) | (2u << 21) | (1u << 16) | (2u << 11) | (449u << 1)); }
        ppc_emit(ctx, (31u << 26) | (PPC_A0 << 21) | (19u << 1));
        ppc_emit(ctx, (21u << 26) | (PPC_A0 << 21) | (PPC_A0 << 16) | (sh << 11) | (31u << 6) | (31u << 1));
        if (inv) { ppc_emit(ctx, (26u << 26) | (PPC_A0 << 21) | (PPC_A0 << 16) | 1u); }
        return;
    }
    if (ot == TYPE_FLOAT) {
        ppc_emit(ctx, (63u << 26) | (1u << 21) | (1u << 11) | (12u << 1));
    }
}
