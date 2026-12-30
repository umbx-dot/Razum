#include "codegen/elf64/loong64/la64_internal.h"

void la64_emit_expr(LA64Ctx *ctx, const Expression *expr) {
    if (expr == NULL) {
        la64_li64(&ctx->code, 4, 0);
        return;
    }
    TextBuffer *c = &ctx->code;
    switch (expr->kind) {
        case EXPRESSION_INT:
            if (is_floating(expr->type)) {
                double d = (double)expr->int_literal.value;
                la64_adr_rodata(ctx, 4, la64_add_rodata8(ctx, &d));
                la64_b4(c, 0x2B800080u);
            } else {
                la64_li64(c, 4, (uint64_t)expr->int_literal.value);
            }
            return;
        case EXPRESSION_DOUBLE: {
            double d = expr->double_literal;
            la64_adr_rodata(ctx, 4, la64_add_rodata8(ctx, &d));
            la64_b4(c, 0x2B800080u);
            return;
        }
        case EXPRESSION_STRING:
            la64_adr_rodata(ctx, 4, la64_add_cstr(ctx, expr->string.bytes, expr->string.length));
            return;
        case EXPRESSION_TYPE_ASSERT:
            return;
        case EXPRESSION_FUNCTION: {
            int lbl = la64_find_fn_label(ctx, expr->function_value);
            if (lbl < 0) {
                la64_li64(c, 4, 0);
                return;
            }
            la64_adr_code(ctx, 4, lbl);
            return;
        }
        case EXPRESSION_NAME:
            if (la64_is_slice(expr->shape)) {
                la64_emit_slice_value(ctx, expr);
                return;
            }
            if (is_aggregate(expr->type)) {
                la64_emit_addr(ctx, expr);
                return;
            }
            la64_emit_addr(ctx, expr);
            la64_load_a0(c, expr->type);
            return;
        case EXPRESSION_ADDRESS:
            la64_emit_addr(ctx, expr->unary.operand);
            return;
        case EXPRESSION_DEREF:
            la64_emit_expr(ctx, expr->unary.operand);
            if (!is_aggregate(expr->type)) {
                la64_load_a0(c, expr->type);
            }
            return;
        case EXPRESSION_FIELD:
            if (expr->field.is_length) {
                const Shape *bs = expr->field.base->shape;
                if (bs != NULL && bs->kind == TYPE_STRING) {
                    la64_emit_expr(ctx, expr->field.base);
                    la64_bl(ctx, ctx->rt_strlen);
                    return;
                }
                if (bs != NULL && bs->kind == TYPE_ARRAY && bs->count >= 0) {
                    la64_li64(c, 4, (uint64_t)bs->count);
                    return;
                }
                if (expr->field.base->kind == EXPRESSION_CALL) {
                    la64_emit_slice_value(ctx, expr->field.base);
                    la64_b4(c, 0x001500A4u);
                    return;
                }
                la64_emit_addr(ctx, expr->field.base);
                la64_b4(c, 0x28C02084u);
                return;
            }
            if (la64_is_slice(expr->shape)) {
                la64_emit_slice_value(ctx, expr);
                return;
            }
            if (is_aggregate(expr->type)) {
                la64_emit_addr(ctx, expr);
                return;
            }
            la64_emit_addr(ctx, expr);
            la64_load_a0(c, expr->type);
            return;
        case EXPRESSION_INDEX:
            if (is_aggregate(expr->type)) {
                la64_emit_addr(ctx, expr);
                return;
            }
            la64_emit_addr(ctx, expr);
            la64_load_a0(c, expr->type);
            return;
        case EXPRESSION_UNARY:
            la64_emit_expr(ctx, expr->unary.operand);
            if (expr->unary.operator == OP_NOT) {
                la64_b4(c, 0x02400484u);
            } else if (expr->unary.operator == OP_NEGATE) {
                if (is_floating(expr->type)) {
                    la64_b4(c, 0x01141800u);
                } else {
                    la64_b4(c, 0x00119004u);
                }
            } else if (expr->unary.operator == OP_BIT_NOT) {
                la64_b4(c, 0x00141004u);
            }
            return;
        case EXPRESSION_BINARY:
            la64_emit_binary(ctx, expr);
            return;
        case EXPRESSION_CAST:
            la64_emit_expr(ctx, expr->cast.operand);
            la64_emit_cast(ctx, expr->cast.operand->type, expr->type);
            return;
        case EXPRESSION_SIZEOF:
            la64_li64(c, 4, (uint64_t)shape_size(expr->size_of));
            return;
        case EXPRESSION_NEW: {
            int esize = shape_size(expr->allocation.element);
            if (esize < 1) { esize = 1; }
            if (expr->allocation.count != NULL) {
                la64_emit_expr(ctx, expr->allocation.count);
                la64_push_a0(c);
                if (esize != 1) {
                    la64_li64(c, 12, (uint64_t)esize);
                    la64_b4(c, 0x001DB084u);
                }
                la64_bl(ctx, ctx->rt_alloc);
                la64_pop_a1(c);
            } else if (expr->allocation.stack_symbol != NULL) {
                LA64Var *sv = la64_find_var(ctx, expr->allocation.stack_symbol);
                if (sv != NULL) {
                    la64_sub_fp(c, 4, sv->offset);
                    la64_emit_zero_bytes(ctx, 4, esize);
                } else {
                    la64_li64(c, 4, (uint64_t)esize);
                    la64_bl(ctx, ctx->rt_alloc);
                }
            } else {
                la64_li64(c, 4, (uint64_t)esize);
                la64_bl(ctx, ctx->rt_alloc);
            }
            return;
        }
        case EXPRESSION_LIST:
            la64_emit_list_expr(ctx, expr);
            return;
        case EXPRESSION_CONDITIONAL: {
            int l_false = la64_new_label(ctx);
            int l_end = la64_new_label(ctx);
            la64_emit_expr(ctx, expr->conditional.condition);
            la64_bcond_zero(ctx, true, l_false);
            if (la64_is_slice(expr->shape)) {
                la64_emit_slice_value(ctx, expr->conditional.when_true);
                la64_b(ctx, l_end);
                la64_bind_label(ctx, l_false);
                la64_emit_slice_value(ctx, expr->conditional.when_false);
            } else {
                la64_emit_expr(ctx, expr->conditional.when_true);
                la64_b(ctx, l_end);
                la64_bind_label(ctx, l_false);
                la64_emit_expr(ctx, expr->conditional.when_false);
            }
            la64_bind_label(ctx, l_end);
            return;
        }
        case EXPRESSION_CALL:
            if (la64_is_sret(expr->shape)) {
                int32_t tmp = la64_alloc_sret_tmp(ctx, shape_size(expr->shape));
                la64_emit_call_into(ctx, expr, tmp, false);
                la64_sub_fp(c, 4, tmp);
                return;
            }
            la64_emit_call(ctx, expr);
            return;
    }
}
