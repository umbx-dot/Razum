#include "codegen/elf64/s390x/s390_internal.h"

void s390_emit_expr(S390Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    switch (expr->kind) {
        case EXPRESSION_INT:
            if (is_floating(expr->type)) {
                s390_larl_rodata(ctx, 2, s390_add_rodata8_be(ctx, (double)expr->int_literal.value));
                s390_rxy(c, 0xED, 0x65, 0, 0, 2, 0);
            } else {
                s390_li64(c, 2, (uint64_t)expr->int_literal.value);
            }
            return;
        case EXPRESSION_DOUBLE:
            s390_larl_rodata(ctx, 2, s390_add_rodata8_be(ctx, expr->double_literal));
            s390_rxy(c, 0xED, 0x65, 0, 0, 2, 0);
            return;
        case EXPRESSION_STRING:
            s390_larl_rodata(ctx, 2, s390_add_cstr(ctx, expr->string.bytes, expr->string.length));
            return;
        case EXPRESSION_FUNCTION: {
            int lbl = s390_find_fn_label(ctx, expr->function_value);
            if (lbl < 0) {
                ctx->has_error = true;
                return;
            }
            s390_larl_code(ctx, 2, lbl);
            return;
        }
        case EXPRESSION_NAME:
            s390_emit_addr(ctx, expr);
            s390_load_r2(c, expr->type);
            return;
        case EXPRESSION_ADDRESS:
            s390_emit_addr(ctx, expr->unary.operand);
            return;
        case EXPRESSION_DEREF:
            s390_emit_expr(ctx, expr->unary.operand);
            s390_load_r2(c, expr->type);
            return;
        case EXPRESSION_FIELD:
            if (expr->field.is_length) {
                const Shape *bs = expr->field.base->shape;
                if (bs != NULL && bs->kind == TYPE_STRING) {
                    s390_emit_expr(ctx, expr->field.base);
                    s390_brasl(ctx, ctx->rt_strlen);
                    return;
                }
                if (bs != NULL && bs->kind == TYPE_ARRAY && bs->count >= 0) {
                    s390_li64(c, 2, (uint64_t)bs->count);
                    return;
                }
                s390_emit_addr(ctx, expr->field.base);
                s390_rxy(c, 0xE3, 0x04, 2, 0, 2, 8);
                return;
            }
            s390_emit_addr(ctx, expr);
            s390_load_r2(c, expr->type);
            return;
        case EXPRESSION_INDEX:
            s390_emit_addr(ctx, expr);
            s390_load_r2(c, expr->type);
            return;
        case EXPRESSION_UNARY:
            s390_emit_expr(ctx, expr->unary.operand);
            if (expr->unary.operator == OP_NOT) {
                s390_rre(c, 0xB902u, 2, 2);
                int lt = s390_new_label(ctx);
                int le = s390_new_label(ctx);
                s390_brcl(ctx, 8, lt);
                s390_li64(c, 2, 0);
                s390_brcl(ctx, 15, le);
                s390_bind_label(ctx, lt);
                s390_li64(c, 2, 1);
                s390_bind_label(ctx, le);
            } else if (expr->unary.operator == OP_NEGATE) {
                s390_rre(c, 0xB903u, 2, 2);
            } else if (expr->unary.operator == OP_BIT_NOT) {
                s390_li64(c, 3, (uint64_t)-1);
                s390_rre(c, 0xB982u, 2, 3);
            }
            return;
        case EXPRESSION_BINARY:
            s390_emit_binary(ctx, expr);
            return;
        case EXPRESSION_CAST:
            s390_emit_expr(ctx, expr->cast.operand);
            if (!is_floating(expr->cast.operand->type) && is_floating(expr->type)) {
                s390_rre(c, 0xB3A5u, 0, 2);
            } else if (is_floating(expr->cast.operand->type) && !is_floating(expr->type)) {
                s390_be2(c, 0xB3A9u); s390_b1(c, 0x50); s390_b1(c, 0x20);
            }
            return;
        case EXPRESSION_NEW: {
            int esize = shape_size(expr->allocation.element);
            if (expr->allocation.count != NULL) {
                s390_emit_expr(ctx, expr->allocation.count);
                s390_li64(c, 3, (uint64_t)esize);
                s390_rre(c, 0xB90Cu, 2, 3);
            } else {
                s390_li64(c, 2, (uint64_t)esize);
            }
            s390_brasl(ctx, ctx->rt_alloc);
            return;
        }
        case EXPRESSION_SIZEOF:
            s390_li64(c, 2, (uint64_t)shape_size(expr->size_of));
            return;
        case EXPRESSION_CONDITIONAL: {
            int l_false = s390_new_label(ctx);
            int l_end = s390_new_label(ctx);
            s390_emit_expr(ctx, expr->conditional.condition);
            s390_rre(c, 0xB902u, 2, 2);
            s390_brcl(ctx, 8, l_false);
            s390_emit_expr(ctx, expr->conditional.when_true);
            s390_brcl(ctx, 15, l_end);
            s390_bind_label(ctx, l_false);
            s390_emit_expr(ctx, expr->conditional.when_false);
            s390_bind_label(ctx, l_end);
            return;
        }
        case EXPRESSION_CALL:
            s390_emit_call(ctx, expr);
            return;
        default:
            ctx->has_error = true;
            return;
    }
}
