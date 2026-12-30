#include "codegen/elf64/mips64/m64_internal.h"

void m64_emit_addr(M64Ctx *ctx, const Expression *expr) {
    if (expr->kind == EXPRESSION_NAME) {
        const Symbol *sym = expr->name.symbol;
        if (sym->kind == SYMBOL_GLOBAL) {
            m64_adr_data(ctx, M_V0, m64_find_glob_off(ctx, sym->global));
            return;
        }
        M64Var *v = m64_find_var(ctx, sym);
        if (v != NULL) {
            if (v->is_ref) { m64_ld_fp(ctx, M_V0, v->offset); }
            else { m64_sub_fp(ctx, M_V0, v->offset); }
            return;
        }
        ctx->has_error = true;
        return;
    }
    if (expr->kind == EXPRESSION_DEREF) { m64_emit_expr(ctx, expr->unary.operand); return; }
    if (expr->kind == EXPRESSION_FIELD) {
        if (expr->field.base->type == TYPE_POINTER) { m64_emit_expr(ctx, expr->field.base); }
        else { m64_emit_addr(ctx, expr->field.base); }
        if (expr->field.field != NULL && expr->field.field->offset != 0) {
            m64_li64(ctx, M_T0, (uint64_t)(int64_t)expr->field.field->offset);
            m64_daddu(ctx, M_V0, M_V0, M_T0);
        }
        return;
    }
    if (expr->kind == EXPRESSION_INDEX) {
        const Shape *bs = expr->index.base->shape;
        if (bs != NULL && bs->kind == TYPE_ARRAY && bs->count >= 0) { m64_emit_addr(ctx, expr->index.base); }
        else if (bs != NULL && bs->kind == TYPE_ARRAY) { m64_emit_slice_value(ctx, expr->index.base); }
        else { m64_emit_expr(ctx, expr->index.base); }
        m64_push(ctx, M_V0);
        m64_emit_expr(ctx, expr->index.index);
        int esize = expr->shape != NULL ? shape_size(expr->shape) : type_info(expr->type)->size;
        if (esize > 1) {
            if (ctx->program->optimize && ((uint32_t)esize & ((uint32_t)esize - 1u)) == 0u) {
                uint8_t sh = 0;
                uint32_t t = (uint32_t)esize;
                while (t > 1u) { t >>= 1; sh++; }
                m64_r(ctx, 0, M_V0, M_V0, sh, 0x38u);
            } else {
                m64_li64(ctx, M_T0, (uint64_t)esize);
                m64_r(ctx, M_V0, M_T0, 0, 0, 0x1Cu);
                m64_r(ctx, 0, 0, M_V0, 0, 0x12u);
            }
        }
        m64_pop(ctx, M_T1);
        m64_daddu(ctx, M_V0, M_T1, M_V0);
        return;
    }
    if (expr->kind == EXPRESSION_CALL) {
        if (m64_is_sret(expr->shape)) {
            int32_t tmp = m64_alloc_sret_tmp(ctx, shape_size(expr->shape));
            m64_emit_call_into(ctx, expr, tmp, false);
            m64_sub_fp(ctx, M_V0, tmp);
            return;
        }
        m64_emit_call(ctx, expr);
        return;
    }
    if (expr->kind == EXPRESSION_LIST) { m64_emit_list_expr(ctx, expr); return; }
    if (expr->kind == EXPRESSION_CONDITIONAL) {
        int l_false = m64_new_label(ctx);
        int l_end = m64_new_label(ctx);
        m64_emit_expr(ctx, expr->conditional.condition);
        m64_bcond_zero(ctx, true, l_false);
        m64_emit_addr(ctx, expr->conditional.when_true);
        m64_b(ctx, l_end);
        m64_bind_label(ctx, l_false);
        m64_emit_addr(ctx, expr->conditional.when_false);
        m64_bind_label(ctx, l_end);
        return;
    }
    if (expr->kind == EXPRESSION_STRING) {
        m64_adr_rodata(ctx, M_V0, m64_add_cstr(ctx, expr->string.bytes, expr->string.length));
        return;
    }
    ctx->has_error = true;
}

static void m64_emit_fcmp(M64Ctx *ctx, Operator op) {
    uint8_t fs = MF_TMP, ft = MF_RES, fn = 0x32u;
    bool invert = false;
    switch (op) {
        case OP_EQUAL: fn = 0x32u; break;
        case OP_NOT_EQUAL: fn = 0x32u; invert = true; break;
        case OP_LESS: fn = 0x34u; break;
        case OP_LESS_EQUAL: fn = 0x36u; break;
        case OP_GREATER: fs = MF_RES; ft = MF_TMP; fn = 0x34u; break;
        default: fs = MF_RES; ft = MF_TMP; fn = 0x36u; break;
    }
    m64_fp_op(ctx, 0x11u, ft, fs, 0, fn);
    m64_li64(ctx, M_V0, invert ? 0 : 1);
    m64_b4(&ctx->code, ctx->le, (0x11u << 26) | (0x08u << 21) | (1u << 16) | 2u);
    m64_nop(ctx);
    m64_li64(ctx, M_V0, invert ? 1 : 0);
}

void m64_emit_binary(M64Ctx *ctx, const Expression *expr) {
    Operator op = expr->binary.operator;
    if (op == OP_AND || op == OP_OR) {
        int l_short = m64_new_label(ctx);
        int l_end = m64_new_label(ctx);
        m64_emit_expr(ctx, expr->binary.left);
        m64_bcond_zero(ctx, op == OP_AND, l_short);
        m64_emit_expr(ctx, expr->binary.right);
        m64_r(ctx, M_ZERO, M_V0, M_V0, 0, 0x2Bu);
        m64_b(ctx, l_end);
        m64_bind_label(ctx, l_short);
        m64_li64(ctx, M_V0, op == OP_AND ? 0 : 1);
        m64_bind_label(ctx, l_end);
        return;
    }
    ValueType ot = expr->binary.operation;
    if (is_floating(ot)) {
        m64_emit_expr(ctx, expr->binary.left);
        m64_emit_cast(ctx, expr->binary.left->type, ot);
        m64_push_f0(ctx);
        m64_emit_expr(ctx, expr->binary.right);
        m64_emit_cast(ctx, expr->binary.right->type, ot);
        m64_pop_f2(ctx);
        switch (op) {
            case OP_ADD: m64_fp_op(ctx, 0x11u, MF_RES, MF_TMP, MF_RES, 0x00u); break;
            case OP_SUBTRACT: m64_fp_op(ctx, 0x11u, MF_RES, MF_TMP, MF_RES, 0x01u); break;
            case OP_MULTIPLY: m64_fp_op(ctx, 0x11u, MF_RES, MF_TMP, MF_RES, 0x02u); break;
            case OP_DIVIDE: m64_fp_op(ctx, 0x11u, MF_RES, MF_TMP, MF_RES, 0x03u); break;
            default: m64_emit_fcmp(ctx, op); return;
        }
        if (ot == TYPE_FLOAT) {
            m64_fp_op(ctx, 0x11u, 0, MF_RES, MF_RES, 0x20u);
            m64_fp_op(ctx, 0x10u, 0, MF_RES, MF_RES, 0x21u);
        }
        return;
    }
    m64_emit_expr(ctx, expr->binary.left);
    m64_emit_cast(ctx, expr->binary.left->type, ot);
    m64_push(ctx, M_V0);
    m64_emit_expr(ctx, expr->binary.right);
    m64_emit_cast(ctx, expr->binary.right->type, ot);
    m64_mov(ctx, M_T1, M_V0);
    m64_pop(ctx, M_T0);
    bool uns = ot == TYPE_UINT || ot == TYPE_ULONG || ot == TYPE_BYTE ||
               ot == TYPE_CHAR || ot == TYPE_USHORT || ot == TYPE_POINTER;
    switch (op) {
        case OP_ADD: m64_daddu(ctx, M_V0, M_T0, M_T1); break;
        case OP_SUBTRACT: m64_dsubu(ctx, M_V0, M_T0, M_T1); break;
        case OP_MULTIPLY:
            m64_r(ctx, M_T0, M_T1, 0, 0, 0x1Cu);
            m64_r(ctx, 0, 0, M_V0, 0, 0x12u);
            break;
        case OP_DIVIDE:
            m64_r(ctx, M_T0, M_T1, 0, 0, uns ? 0x1Fu : 0x1Eu);
            m64_r(ctx, 0, 0, M_V0, 0, 0x12u);
            break;
        case OP_REMAINDER:
            m64_r(ctx, M_T0, M_T1, 0, 0, uns ? 0x1Fu : 0x1Eu);
            m64_r(ctx, 0, 0, M_V0, 0, 0x10u);
            break;
        case OP_BIT_AND: m64_r(ctx, M_T0, M_T1, M_V0, 0, 0x24u); break;
        case OP_BIT_OR: m64_r(ctx, M_T0, M_T1, M_V0, 0, 0x25u); break;
        case OP_BIT_XOR: m64_r(ctx, M_T0, M_T1, M_V0, 0, 0x26u); break;
        case OP_SHIFT_LEFT: m64_r(ctx, M_T1, M_T0, M_V0, 0, 0x14u); break;
        case OP_SHIFT_RIGHT: m64_r(ctx, M_T1, M_T0, M_V0, 0, uns ? 0x16u : 0x17u); break;
        case OP_EQUAL:
            m64_r(ctx, M_T0, M_T1, M_V0, 0, 0x26u);
            m64_i(ctx, 0x0Bu, M_V0, M_V0, 1);
            return;
        case OP_NOT_EQUAL:
            m64_r(ctx, M_T0, M_T1, M_V0, 0, 0x26u);
            m64_r(ctx, M_ZERO, M_V0, M_V0, 0, 0x2Bu);
            return;
        case OP_LESS: m64_r(ctx, M_T0, M_T1, M_V0, 0, uns ? 0x2Bu : 0x2Au); return;
        case OP_GREATER: m64_r(ctx, M_T1, M_T0, M_V0, 0, uns ? 0x2Bu : 0x2Au); return;
        case OP_LESS_EQUAL:
            m64_r(ctx, M_T1, M_T0, M_V0, 0, uns ? 0x2Bu : 0x2Au);
            m64_i(ctx, 0x0Eu, M_V0, M_V0, 1);
            return;
        case OP_GREATER_EQUAL:
            m64_r(ctx, M_T0, M_T1, M_V0, 0, uns ? 0x2Bu : 0x2Au);
            m64_i(ctx, 0x0Eu, M_V0, M_V0, 1);
            return;
        default: ctx->has_error = true; return;
    }
    if (is_integer(ot) && type_info(ot)->size < 8) { m64_narrow_v0(ctx, ot); }
}
