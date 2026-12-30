#include "codegen/elf64/mips64/m64_internal.h"

void m64_emit_expr(M64Ctx *ctx, const Expression *expr) {
    if (expr == NULL) { m64_li64(ctx, M_V0, 0); return; }
    switch (expr->kind) {
        case EXPRESSION_INT:
            if (is_floating(expr->type)) {
                double d = (double)expr->int_literal.value;
                m64_adr_rodata(ctx, M_V0, m64_add_rodata8(ctx, &d));
                m64_ldc1(ctx, MF_RES, M_V0, 0);
            } else {
                m64_li64(ctx, M_V0, (uint64_t)expr->int_literal.value);
            }
            return;
        case EXPRESSION_DOUBLE: {
            double d = expr->double_literal;
            m64_adr_rodata(ctx, M_V0, m64_add_rodata8(ctx, &d));
            m64_ldc1(ctx, MF_RES, M_V0, 0);
            return;
        }
        case EXPRESSION_STRING:
            m64_adr_rodata(ctx, M_V0, m64_add_cstr(ctx, expr->string.bytes, expr->string.length));
            return;
        case EXPRESSION_TYPE_ASSERT:
            return;
        case EXPRESSION_FUNCTION: {
            int lbl = m64_find_fn_label(ctx, expr->function_value);
            if (lbl < 0) { m64_li64(ctx, M_V0, 0); return; }
            m64_adr_code(ctx, M_V0, lbl);
            return;
        }
        case EXPRESSION_NAME:
            if (m64_is_slice(expr->shape)) { m64_emit_slice_value(ctx, expr); return; }
            m64_emit_addr(ctx, expr);
            if (!is_aggregate(expr->type)) { m64_load_v0(ctx, expr->type); }
            return;
        case EXPRESSION_ADDRESS:
            m64_emit_addr(ctx, expr->unary.operand);
            return;
        case EXPRESSION_DEREF:
            m64_emit_expr(ctx, expr->unary.operand);
            if (!is_aggregate(expr->type)) { m64_load_v0(ctx, expr->type); }
            return;
        case EXPRESSION_FIELD:
            if (expr->field.is_length) {
                const Shape *bs = expr->field.base->shape;
                if (bs != NULL && bs->kind == TYPE_STRING) {
                    m64_emit_expr(ctx, expr->field.base);
                    m64_mov(ctx, M_A0, M_V0);
                    m64_jal(ctx, ctx->rt_strlen);
                    return;
                }
                if (bs != NULL && bs->kind == TYPE_ARRAY && bs->count >= 0) {
                    m64_li64(ctx, M_V0, (uint64_t)bs->count);
                    return;
                }
                if (expr->field.base->kind == EXPRESSION_CALL) {
                    m64_emit_slice_value(ctx, expr->field.base);
                    m64_mov(ctx, M_V0, M_V1);
                    return;
                }
                m64_emit_addr(ctx, expr->field.base);
                m64_ld(ctx, M_V0, M_V0, 8);
                return;
            }
            if (m64_is_slice(expr->shape)) { m64_emit_slice_value(ctx, expr); return; }
            m64_emit_addr(ctx, expr);
            if (!is_aggregate(expr->type)) { m64_load_v0(ctx, expr->type); }
            return;
        case EXPRESSION_INDEX:
            m64_emit_addr(ctx, expr);
            if (!is_aggregate(expr->type)) { m64_load_v0(ctx, expr->type); }
            return;
        case EXPRESSION_UNARY:
            m64_emit_expr(ctx, expr->unary.operand);
            if (expr->unary.operator == OP_NOT) {
                m64_i(ctx, 0x0Bu, M_V0, M_V0, 1);
            } else if (expr->unary.operator == OP_NEGATE) {
                if (is_floating(expr->type)) { m64_fp_op(ctx, 0x11u, 0, MF_RES, MF_RES, 0x07u); }
                else { m64_dsubu(ctx, M_V0, M_ZERO, M_V0); }
            } else if (expr->unary.operator == OP_BIT_NOT) {
                m64_r(ctx, M_V0, M_ZERO, M_V0, 0, 0x27u);
            }
            return;
        case EXPRESSION_BINARY:
            m64_emit_binary(ctx, expr);
            return;
        case EXPRESSION_CAST:
            m64_emit_expr(ctx, expr->cast.operand);
            m64_emit_cast(ctx, expr->cast.operand->type, expr->type);
            return;
        case EXPRESSION_SIZEOF:
            m64_li64(ctx, M_V0, (uint64_t)shape_size(expr->size_of));
            return;
        case EXPRESSION_NEW: {
            int esize = shape_size(expr->allocation.element);
            if (esize < 1) { esize = 1; }
            if (expr->allocation.count != NULL) {
                m64_emit_expr(ctx, expr->allocation.count);
                m64_push(ctx, M_V0);
                m64_mov(ctx, M_A0, M_V0);
                if (esize != 1) {
                    m64_li64(ctx, M_T0, (uint64_t)esize);
                    m64_r(ctx, M_A0, M_T0, 0, 0, 0x1Cu);
                    m64_r(ctx, 0, 0, M_A0, 0, 0x12u);
                }
                m64_jal(ctx, ctx->rt_alloc);
                m64_pop(ctx, M_V1);
            } else if (expr->allocation.stack_symbol != NULL) {
                M64Var *sv = m64_find_var(ctx, expr->allocation.stack_symbol);
                if (sv != NULL) {
                    m64_sub_fp(ctx, M_V0, sv->offset);
                    m64_push(ctx, M_V0);
                    m64_emit_zero_bytes(ctx, M_V0, esize);
                    m64_pop(ctx, M_V0);
                } else {
                    m64_li64(ctx, M_A0, (uint64_t)esize);
                    m64_jal(ctx, ctx->rt_alloc);
                }
            } else {
                m64_li64(ctx, M_A0, (uint64_t)esize);
                m64_jal(ctx, ctx->rt_alloc);
            }
            return;
        }
        case EXPRESSION_LIST:
            m64_emit_list_expr(ctx, expr);
            return;
        case EXPRESSION_CONDITIONAL: {
            int l_false = m64_new_label(ctx);
            int l_end = m64_new_label(ctx);
            m64_emit_expr(ctx, expr->conditional.condition);
            m64_bcond_zero(ctx, true, l_false);
            if (m64_is_slice(expr->shape)) {
                m64_emit_slice_value(ctx, expr->conditional.when_true);
                m64_b(ctx, l_end);
                m64_bind_label(ctx, l_false);
                m64_emit_slice_value(ctx, expr->conditional.when_false);
            } else {
                m64_emit_expr(ctx, expr->conditional.when_true);
                m64_b(ctx, l_end);
                m64_bind_label(ctx, l_false);
                m64_emit_expr(ctx, expr->conditional.when_false);
            }
            m64_bind_label(ctx, l_end);
            return;
        }
        case EXPRESSION_CALL:
            if (m64_is_sret(expr->shape)) {
                int32_t tmp = m64_alloc_sret_tmp(ctx, shape_size(expr->shape));
                m64_emit_call_into(ctx, expr, tmp, false);
                m64_sub_fp(ctx, M_V0, tmp);
                return;
            }
            m64_emit_call(ctx, expr);
            return;
    }
}
