#include "codegen/elf64/sparc64/s64_internal.h"

void s64_emit_addr(S64Ctx *ctx, const Expression *expr) {
    if (expr->kind == EXPRESSION_NAME) {
        const Symbol *sym = expr->name.symbol;
        if (sym->kind == SYMBOL_GLOBAL) {
            s64_adr_data(ctx, S_O0, s64_find_glob_off(ctx, sym->global));
            return;
        }
        S64Var *v = s64_find_var(ctx, sym);
        if (v != NULL) {
            if (v->is_ref) { s64_ld_fp(ctx, S_O0, v->offset); }
            else { s64_sub_fp(ctx, S_O0, v->offset); }
            return;
        }
        ctx->has_error = true;
        return;
    }
    if (expr->kind == EXPRESSION_DEREF) { s64_emit_expr(ctx, expr->unary.operand); return; }
    if (expr->kind == EXPRESSION_FIELD) {
        if (expr->field.base->type == TYPE_POINTER) { s64_emit_expr(ctx, expr->field.base); }
        else { s64_emit_addr(ctx, expr->field.base); }
        if (expr->field.field != NULL && expr->field.field->offset != 0) {
            s64_li64(ctx, S_G2, (uint64_t)(int64_t)expr->field.field->offset);
            s64_alu_r(ctx, 0x00u, S_O0, S_O0, S_G2);
        }
        return;
    }
    if (expr->kind == EXPRESSION_INDEX) {
        const Shape *bs = expr->index.base->shape;
        if (bs != NULL && bs->kind == TYPE_ARRAY && bs->count >= 0) { s64_emit_addr(ctx, expr->index.base); }
        else if (bs != NULL && bs->kind == TYPE_ARRAY) { s64_emit_slice_value(ctx, expr->index.base); }
        else { s64_emit_expr(ctx, expr->index.base); }
        s64_push(ctx, S_O0);
        s64_emit_expr(ctx, expr->index.index);
        int esize = expr->shape != NULL ? shape_size(expr->shape) : type_info(expr->type)->size;
        if (esize > 1) {
            if (ctx->program->optimize && ((uint32_t)esize & ((uint32_t)esize - 1u)) == 0u) {
                uint32_t sh = 0, t = (uint32_t)esize;
                while (t > 1u) { t >>= 1; sh++; }
                s64_alu_i(ctx, 0x25u, S_O0, S_O0, (int16_t)(0x1000u | sh));
            } else {
                s64_li64(ctx, S_G2, (uint64_t)esize);
                s64_alu_r(ctx, 0x09u, S_O0, S_O0, S_G2);
            }
        }
        s64_pop(ctx, S_G3);
        s64_alu_r(ctx, 0x00u, S_O0, S_G3, S_O0);
        return;
    }
    if (expr->kind == EXPRESSION_CALL) {
        if (s64_is_sret(expr->shape)) {
            int32_t tmp = s64_alloc_sret_tmp(ctx, shape_size(expr->shape));
            s64_emit_call_into(ctx, expr, tmp, false);
            s64_sub_fp(ctx, S_O0, tmp);
            return;
        }
        s64_emit_call(ctx, expr);
        return;
    }
    if (expr->kind == EXPRESSION_LIST) { s64_emit_list_expr(ctx, expr); return; }
    if (expr->kind == EXPRESSION_CONDITIONAL) {
        int l_false = s64_new_label(ctx), l_end = s64_new_label(ctx);
        s64_emit_expr(ctx, expr->conditional.condition);
        s64_bcond_zero(ctx, true, l_false);
        s64_emit_addr(ctx, expr->conditional.when_true);
        s64_b(ctx, l_end);
        s64_bind_label(ctx, l_false);
        s64_emit_addr(ctx, expr->conditional.when_false);
        s64_bind_label(ctx, l_end);
        return;
    }
    if (expr->kind == EXPRESSION_STRING) {
        s64_adr_rodata(ctx, S_O0, s64_add_cstr(ctx, expr->string.bytes, expr->string.length));
        return;
    }
    ctx->has_error = true;
}

static void s64_emit_fcmp(S64Ctx *ctx, Operator op) {
    uint8_t cond = 0x9u;
    switch (op) {
        case OP_EQUAL: cond = 0x9u; break;
        case OP_NOT_EQUAL: cond = 0x1u; break;
        case OP_LESS: cond = 0x4u; break;
        case OP_LESS_EQUAL: cond = 0xDu; break;
        case OP_GREATER: cond = 0x6u; break;
        default: cond = 0xBu; break;
    }
    s64_fp2(ctx, SF_TMP, 0x52u, SF_RES);
    s64_li64(ctx, S_O0, 1);
    s64_b4(&ctx->code, ((uint32_t)cond << 25) | (5u << 22) | (1u << 19) | 3u);
    s64_nop(ctx);
    s64_li64(ctx, S_O0, 0);
}

static void s64_emit_icmp(S64Ctx *ctx, uint8_t cond) {
    s64_alu_r(ctx, 0x14u, S_G0, S_G2, S_G3);
    s64_li64(ctx, S_O0, 1);
    s64_bpcc(ctx, cond, 3);
    s64_nop(ctx);
    s64_li64(ctx, S_O0, 0);
}

void s64_emit_binary(S64Ctx *ctx, const Expression *expr) {
    Operator op = expr->binary.operator;
    if (op == OP_AND || op == OP_OR) {
        int l_short = s64_new_label(ctx), l_end = s64_new_label(ctx);
        s64_emit_expr(ctx, expr->binary.left);
        s64_bcond_zero(ctx, op == OP_AND, l_short);
        s64_emit_expr(ctx, expr->binary.right);
        s64_narrow_o0(ctx, TYPE_BOOL);
        s64_b(ctx, l_end);
        s64_bind_label(ctx, l_short);
        s64_li64(ctx, S_O0, op == OP_AND ? 0 : 1);
        s64_bind_label(ctx, l_end);
        return;
    }
    ValueType ot = expr->binary.operation;
    if (is_floating(ot)) {
        s64_emit_expr(ctx, expr->binary.left);
        s64_emit_cast(ctx, expr->binary.left->type, ot);
        s64_push_f0(ctx);
        s64_emit_expr(ctx, expr->binary.right);
        s64_emit_cast(ctx, expr->binary.right->type, ot);
        s64_pop_f2(ctx);
        switch (op) {
            case OP_ADD: s64_fp1(ctx, SF_RES, SF_TMP, 0x42u, SF_RES); break;
            case OP_SUBTRACT: s64_fp1(ctx, SF_RES, SF_TMP, 0x46u, SF_RES); break;
            case OP_MULTIPLY: s64_fp1(ctx, SF_RES, SF_TMP, 0x4Au, SF_RES); break;
            case OP_DIVIDE: s64_fp1(ctx, SF_RES, SF_TMP, 0x4Eu, SF_RES); break;
            default: s64_emit_fcmp(ctx, op); return;
        }
        if (ot == TYPE_FLOAT) {
            s64_fp1(ctx, SF_RES, 0, 0xC6u, SF_RES);
            s64_fp1(ctx, SF_RES, 0, 0xC9u, SF_RES);
        }
        return;
    }
    s64_emit_expr(ctx, expr->binary.left);
    s64_emit_cast(ctx, expr->binary.left->type, ot);
    s64_push(ctx, S_O0);
    s64_emit_expr(ctx, expr->binary.right);
    s64_emit_cast(ctx, expr->binary.right->type, ot);
    s64_mov(ctx, S_G3, S_O0);
    s64_pop(ctx, S_G2);
    bool uns = ot == TYPE_UINT || ot == TYPE_ULONG || ot == TYPE_BYTE ||
               ot == TYPE_CHAR || ot == TYPE_USHORT || ot == TYPE_POINTER;
    switch (op) {
        case OP_ADD: s64_alu_r(ctx, 0x00u, S_O0, S_G2, S_G3); break;
        case OP_SUBTRACT: s64_alu_r(ctx, 0x04u, S_O0, S_G2, S_G3); break;
        case OP_MULTIPLY: s64_alu_r(ctx, 0x09u, S_O0, S_G2, S_G3); break;
        case OP_DIVIDE: s64_alu_r(ctx, uns ? 0x0Du : 0x2Du, S_O0, S_G2, S_G3); break;
        case OP_REMAINDER:
            s64_alu_r(ctx, uns ? 0x0Du : 0x2Du, S_G4, S_G2, S_G3);
            s64_alu_r(ctx, 0x09u, S_G4, S_G4, S_G3);
            s64_alu_r(ctx, 0x04u, S_O0, S_G2, S_G4);
            break;
        case OP_BIT_AND: s64_alu_r(ctx, 0x01u, S_O0, S_G2, S_G3); break;
        case OP_BIT_OR: s64_alu_r(ctx, 0x02u, S_O0, S_G2, S_G3); break;
        case OP_BIT_XOR: s64_alu_r(ctx, 0x03u, S_O0, S_G2, S_G3); break;
        case OP_SHIFT_LEFT: s64_sh_r(ctx, 0x25u, S_O0, S_G2, S_G3); break;
        case OP_SHIFT_RIGHT: s64_sh_r(ctx, uns ? 0x26u : 0x27u, S_O0, S_G2, S_G3); break;
        case OP_EQUAL: s64_emit_icmp(ctx, 0x01u); return;
        case OP_NOT_EQUAL: s64_emit_icmp(ctx, 0x09u); return;
        case OP_LESS: s64_emit_icmp(ctx, uns ? 0x05u : 0x03u); return;
        case OP_GREATER: s64_emit_icmp(ctx, uns ? 0x0Cu : 0x0Au); return;
        case OP_LESS_EQUAL: s64_emit_icmp(ctx, uns ? 0x04u : 0x02u); return;
        case OP_GREATER_EQUAL: s64_emit_icmp(ctx, uns ? 0x0Du : 0x0Bu); return;
        default: ctx->has_error = true; return;
    }
    if (is_integer(ot) && type_info(ot)->size < 8) { s64_narrow_o0(ctx, ot); }
}
