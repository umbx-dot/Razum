#include "codegen/elf64/sparc64/s64_internal.h"

void s64_emit_expr(S64Ctx *ctx, const Expression *expr) {
    if (expr == NULL) { s64_li64(ctx, S_O0, 0); return; }
    switch (expr->kind) {
        case EXPRESSION_INT:
            if (is_floating(expr->type)) {
                double d = (double)expr->int_literal.value;
                s64_adr_rodata(ctx, S_O0, s64_add_rodata8(ctx, &d));
                s64_ldd(ctx, SF_RES, S_O0, 0);
            } else {
                s64_li64(ctx, S_O0, (uint64_t)expr->int_literal.value);
            }
            return;
        case EXPRESSION_DOUBLE: {
            double d = expr->double_literal;
            s64_adr_rodata(ctx, S_O0, s64_add_rodata8(ctx, &d));
            s64_ldd(ctx, SF_RES, S_O0, 0);
            return;
        }
        case EXPRESSION_STRING:
            s64_adr_rodata(ctx, S_O0, s64_add_cstr(ctx, expr->string.bytes, expr->string.length));
            return;
        case EXPRESSION_TYPE_ASSERT:
            return;
        case EXPRESSION_FUNCTION: {
            int lbl = s64_find_fn_label(ctx, expr->function_value);
            if (lbl < 0) { s64_li64(ctx, S_O0, 0); return; }
            s64_adr_code(ctx, S_O0, lbl);
            return;
        }
        case EXPRESSION_NAME:
            if (s64_is_slice(expr->shape)) { s64_emit_slice_value(ctx, expr); return; }
            s64_emit_addr(ctx, expr);
            if (!is_aggregate(expr->type)) { s64_load_o0(ctx, expr->type); }
            return;
        case EXPRESSION_ADDRESS:
            s64_emit_addr(ctx, expr->unary.operand);
            return;
        case EXPRESSION_DEREF:
            s64_emit_expr(ctx, expr->unary.operand);
            if (!is_aggregate(expr->type)) { s64_load_o0(ctx, expr->type); }
            return;
        case EXPRESSION_FIELD:
            if (expr->field.is_length) {
                const Shape *bs = expr->field.base->shape;
                if (bs != NULL && bs->kind == TYPE_STRING) {
                    s64_emit_expr(ctx, expr->field.base);
                    s64_call(ctx, ctx->rt_strlen);
                    return;
                }
                if (bs != NULL && bs->kind == TYPE_ARRAY && bs->count >= 0) {
                    s64_li64(ctx, S_O0, (uint64_t)bs->count);
                    return;
                }
                if (expr->field.base->kind == EXPRESSION_CALL) {
                    s64_emit_slice_value(ctx, expr->field.base);
                    s64_mov(ctx, S_O0, S_O1);
                    return;
                }
                s64_emit_addr(ctx, expr->field.base);
                s64_ldx(ctx, S_O0, S_O0, 8);
                return;
            }
            if (s64_is_slice(expr->shape)) { s64_emit_slice_value(ctx, expr); return; }
            s64_emit_addr(ctx, expr);
            if (!is_aggregate(expr->type)) { s64_load_o0(ctx, expr->type); }
            return;
        case EXPRESSION_INDEX:
            s64_emit_addr(ctx, expr);
            if (!is_aggregate(expr->type)) { s64_load_o0(ctx, expr->type); }
            return;
        case EXPRESSION_UNARY:
            s64_emit_expr(ctx, expr->unary.operand);
            if (expr->unary.operator == OP_NOT) {
                s64_alu_r(ctx, 0x14u, S_G0, S_O0, S_G0);
                s64_li64(ctx, S_O0, 1);
                s64_bpcc(ctx, 0x01u, 3);
                s64_nop(ctx);
                s64_li64(ctx, S_O0, 0);
            } else if (expr->unary.operator == OP_NEGATE) {
                if (is_floating(expr->type)) { s64_fp1(ctx, SF_RES, 0, 0x06u, SF_RES); }
                else { s64_alu_r(ctx, 0x04u, S_O0, S_G0, S_O0); }
            } else if (expr->unary.operator == OP_BIT_NOT) {
                s64_alu_r(ctx, 0x07u, S_O0, S_O0, S_G0);
            }
            return;
        case EXPRESSION_BINARY:
            s64_emit_binary(ctx, expr);
            return;
        case EXPRESSION_CAST:
            s64_emit_expr(ctx, expr->cast.operand);
            s64_emit_cast(ctx, expr->cast.operand->type, expr->type);
            return;
        case EXPRESSION_SIZEOF:
            s64_li64(ctx, S_O0, (uint64_t)shape_size(expr->size_of));
            return;
        case EXPRESSION_NEW: {
            int esize = shape_size(expr->allocation.element);
            if (esize < 1) { esize = 1; }
            if (expr->allocation.count != NULL) {
                s64_emit_expr(ctx, expr->allocation.count);
                s64_push(ctx, S_O0);
                if (esize != 1) {
                    s64_li64(ctx, S_G2, (uint64_t)esize);
                    s64_alu_r(ctx, 0x09u, S_O0, S_O0, S_G2);
                }
                s64_call(ctx, ctx->rt_alloc);
                s64_pop(ctx, S_O1);
            } else if (expr->allocation.stack_symbol != NULL) {
                S64Var *sv = s64_find_var(ctx, expr->allocation.stack_symbol);
                if (sv != NULL) {
                    s64_sub_fp(ctx, S_O0, sv->offset);
                    s64_push(ctx, S_O0);
                    s64_emit_zero_bytes(ctx, S_O0, esize);
                    s64_pop(ctx, S_O0);
                } else {
                    s64_li64(ctx, S_O0, (uint64_t)esize);
                    s64_call(ctx, ctx->rt_alloc);
                }
            } else {
                s64_li64(ctx, S_O0, (uint64_t)esize);
                s64_call(ctx, ctx->rt_alloc);
            }
            return;
        }
        case EXPRESSION_LIST:
            s64_emit_list_expr(ctx, expr);
            return;
        case EXPRESSION_CONDITIONAL: {
            int l_false = s64_new_label(ctx), l_end = s64_new_label(ctx);
            s64_emit_expr(ctx, expr->conditional.condition);
            s64_bcond_zero(ctx, true, l_false);
            if (s64_is_slice(expr->shape)) {
                s64_emit_slice_value(ctx, expr->conditional.when_true);
                s64_b(ctx, l_end);
                s64_bind_label(ctx, l_false);
                s64_emit_slice_value(ctx, expr->conditional.when_false);
            } else {
                s64_emit_expr(ctx, expr->conditional.when_true);
                s64_b(ctx, l_end);
                s64_bind_label(ctx, l_false);
                s64_emit_expr(ctx, expr->conditional.when_false);
            }
            s64_bind_label(ctx, l_end);
            return;
        }
        case EXPRESSION_CALL:
            if (s64_is_sret(expr->shape)) {
                int32_t tmp = s64_alloc_sret_tmp(ctx, shape_size(expr->shape));
                s64_emit_call_into(ctx, expr, tmp, false);
                s64_sub_fp(ctx, S_O0, tmp);
                return;
            }
            s64_emit_call(ctx, expr);
            return;
    }
}
