#include "codegen/elf64/ppc64/ppc_internal.h"

void ppc_emit_expr(PPCCtx *ctx, const Expression *expr) {
    if (expr == NULL) {
        ppc_li64(ctx, PPC_A0, 0);
        return;
    }
    switch (expr->kind) {
        case EXPRESSION_INT:
            if (is_floating(expr->type)) {
                double d = (double)expr->int_literal.value;
                ppc_adr_rodata(ctx, PPC_A0, ppc_add_rodata8(ctx, &d));
                ppc_lfd(ctx, 1, PPC_A0, 0);
            } else {
                ppc_li64(ctx, PPC_A0, (uint64_t)expr->int_literal.value);
            }
            return;
        case EXPRESSION_DOUBLE: {
            double d = expr->double_literal;
            ppc_adr_rodata(ctx, PPC_A0, ppc_add_rodata8(ctx, &d));
            ppc_lfd(ctx, 1, PPC_A0, 0);
            return;
        }
        case EXPRESSION_STRING:
            ppc_adr_rodata(ctx, PPC_A0, ppc_add_cstr(ctx, expr->string.bytes, expr->string.length));
            return;
        case EXPRESSION_TYPE_ASSERT:
            return;
        case EXPRESSION_FUNCTION: {
            int lbl = ppc_find_fn_label(ctx, expr->function_value);
            if (lbl < 0) {
                ppc_li64(ctx, PPC_A0, 0);
                return;
            }
            ppc_adr_code(ctx, PPC_A0, lbl);
            return;
        }
        case EXPRESSION_NAME:
            if (ppc_is_slice(expr->shape)) {
                ppc_emit_slice_value(ctx, expr);
                return;
            }
            if (is_aggregate(expr->type)) {
                ppc_emit_addr(ctx, expr);
                return;
            }
            ppc_emit_addr(ctx, expr);
            ppc_load_a0(ctx, expr->type);
            return;
        case EXPRESSION_ADDRESS:
            ppc_emit_addr(ctx, expr->unary.operand);
            return;
        case EXPRESSION_DEREF:
            ppc_emit_expr(ctx, expr->unary.operand);
            if (!is_aggregate(expr->type)) {
                ppc_load_a0(ctx, expr->type);
            }
            return;
        case EXPRESSION_FIELD:
            if (expr->field.is_length) {
                const Shape *bs = expr->field.base->shape;
                if (bs != NULL && bs->kind == TYPE_STRING) {
                    ppc_emit_expr(ctx, expr->field.base);
                    ppc_bl(ctx, ctx->rt_strlen);
                    return;
                }
                if (bs != NULL && bs->kind == TYPE_ARRAY && bs->count >= 0) {
                    ppc_li64(ctx, PPC_A0, (uint64_t)bs->count);
                    return;
                }
                if (expr->field.base->kind == EXPRESSION_CALL) {
                    ppc_emit_slice_value(ctx, expr->field.base);
                    ppc_mr(ctx, PPC_A0, PPC_A1);
                    return;
                }
                ppc_emit_addr(ctx, expr->field.base);
                ppc_ld(ctx, PPC_A0, PPC_A0, 8);
                return;
            }
            if (ppc_is_slice(expr->shape)) {
                ppc_emit_slice_value(ctx, expr);
                return;
            }
            if (is_aggregate(expr->type)) {
                ppc_emit_addr(ctx, expr);
                return;
            }
            ppc_emit_addr(ctx, expr);
            ppc_load_a0(ctx, expr->type);
            return;
        case EXPRESSION_INDEX:
            if (is_aggregate(expr->type)) {
                ppc_emit_addr(ctx, expr);
                return;
            }
            ppc_emit_addr(ctx, expr);
            ppc_load_a0(ctx, expr->type);
            return;
        case EXPRESSION_UNARY:
            ppc_emit_expr(ctx, expr->unary.operand);
            if (expr->unary.operator == OP_NOT) {
                ppc_emit(ctx, (31u << 26) | (PPC_A0 << 21) | (PPC_A0 << 16) | (58u << 1));
                ppc_emit(ctx, (30u << 26) | (PPC_A0 << 21) | (PPC_A0 << 16) | (58u << 11) | (6u << 6) | 2u);
            } else if (expr->unary.operator == OP_NEGATE) {
                if (is_floating(expr->type)) {
                    ppc_emit(ctx, (63u << 26) | (1u << 21) | (1u << 11) | (40u << 1));
                } else {
                    ppc_neg(ctx, PPC_A0, PPC_A0);
                }
            } else if (expr->unary.operator == OP_BIT_NOT) {
                ppc_emit(ctx, (31u << 26) | (PPC_A0 << 21) | (PPC_A0 << 16) | (PPC_A0 << 11) | (124u << 1));
            }
            return;
        case EXPRESSION_BINARY:
            ppc_emit_binary(ctx, expr);
            return;
        case EXPRESSION_CAST:
            ppc_emit_expr(ctx, expr->cast.operand);
            ppc_emit_cast(ctx, expr->cast.operand->type, expr->type);
            return;
        case EXPRESSION_SIZEOF:
            ppc_li64(ctx, PPC_A0, (uint64_t)shape_size(expr->size_of));
            return;
        case EXPRESSION_NEW: {
            int esize = shape_size(expr->allocation.element);
            if (esize < 1) { esize = 1; }
            if (expr->allocation.count != NULL) {
                ppc_emit_expr(ctx, expr->allocation.count);
                ppc_push_a0(ctx);
                if (esize != 1) {
                    ppc_li64(ctx, PPC_T1, (uint64_t)esize);
                    ppc_mulld(ctx, PPC_A0, PPC_A0, PPC_T1);
                }
                ppc_bl(ctx, ctx->rt_alloc);
                ppc_pop_a1(ctx);
            } else if (expr->allocation.stack_symbol != NULL) {
                PPCVar *sv = ppc_find_var(ctx, expr->allocation.stack_symbol);
                if (sv != NULL) {
                    ppc_sub_fp(ctx, PPC_A0, sv->offset);
                    ppc_emit_zero_bytes(ctx, PPC_A0, esize);
                } else {
                    ppc_li64(ctx, PPC_A0, (uint64_t)esize);
                    ppc_bl(ctx, ctx->rt_alloc);
                }
            } else {
                ppc_li64(ctx, PPC_A0, (uint64_t)esize);
                ppc_bl(ctx, ctx->rt_alloc);
            }
            return;
        }
        case EXPRESSION_LIST:
            ppc_emit_list_expr(ctx, expr);
            return;
        case EXPRESSION_CONDITIONAL: {
            int l_false = ppc_new_label(ctx);
            int l_end = ppc_new_label(ctx);
            ppc_emit_expr(ctx, expr->conditional.condition);
            ppc_bcond_zero(ctx, true, l_false);
            if (ppc_is_slice(expr->shape)) {
                ppc_emit_slice_value(ctx, expr->conditional.when_true);
                ppc_b(ctx, l_end);
                ppc_bind_label(ctx, l_false);
                ppc_emit_slice_value(ctx, expr->conditional.when_false);
            } else {
                ppc_emit_expr(ctx, expr->conditional.when_true);
                ppc_b(ctx, l_end);
                ppc_bind_label(ctx, l_false);
                ppc_emit_expr(ctx, expr->conditional.when_false);
            }
            ppc_bind_label(ctx, l_end);
            return;
        }
        case EXPRESSION_CALL:
            if (ppc_is_sret(expr->shape)) {
                int32_t tmp = ppc_alloc_sret_tmp(ctx, shape_size(expr->shape));
                ppc_emit_call_into(ctx, expr, tmp, false);
                ppc_sub_fp(ctx, PPC_A0, tmp);
                return;
            }
            ppc_emit_call(ctx, expr);
            return;
    }
}
