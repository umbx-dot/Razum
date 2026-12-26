#include "codegen/win32/arm64/wa64_internal.h"

void wa64_emit_expr(WA64Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    switch (expr->kind) {
        case EXPRESSION_INT:
            if (is_floating(expr->type)) {
                double d = (double)expr->int_literal.value;
                wa64_adr_rdata(ctx, 0, wa64_add_rdata8(ctx, &d));
                wa64_b4(c, 0xFD400000u);
            } else {
                wa64_mov_imm(c, 0, (uint64_t)expr->int_literal.value);
            }
            return;
        case EXPRESSION_DOUBLE: {
            double d = expr->double_literal;
            wa64_adr_rdata(ctx, 0, wa64_add_rdata8(ctx, &d));
            wa64_b4(c, 0xFD400000u);
            return;
        }
        case EXPRESSION_STRING:
            wa64_adr_rdata(ctx, 0, wa64_add_cstr(ctx, expr->string.bytes, expr->string.length));
            return;
        case EXPRESSION_NAME:
            wa64_emit_addr(ctx, expr);
            wa64_load_x0(c, expr->type);
            return;
        case EXPRESSION_ADDRESS:
            wa64_emit_addr(ctx, expr->unary.operand);
            return;
        case EXPRESSION_DEREF:
            wa64_emit_expr(ctx, expr->unary.operand);
            wa64_load_x0(c, expr->type);
            return;
        case EXPRESSION_FIELD:
            if (expr->field.is_length) {
                const Shape *bs = expr->field.base->shape;
                if (bs != NULL && bs->kind == TYPE_STRING) {
                    wa64_emit_expr(ctx, expr->field.base);
                    wa64_bl(ctx, ctx->rt_strlen);
                    return;
                }
                if (bs != NULL && bs->kind == TYPE_ARRAY && bs->count >= 0) {
                    wa64_mov_imm(c, 0, (uint64_t)bs->count);
                    return;
                }
                wa64_emit_addr(ctx, expr->field.base);
                wa64_b4(c, 0xF9400400u);
                return;
            }
            wa64_emit_addr(ctx, expr);
            wa64_load_x0(c, expr->type);
            return;
        case EXPRESSION_INDEX:
            wa64_emit_addr(ctx, expr);
            wa64_load_x0(c, expr->type);
            return;
        case EXPRESSION_UNARY:
            wa64_emit_expr(ctx, expr->unary.operand);
            if (expr->unary.operator == OP_NOT) {
                wa64_b4(c, 0xF100001Fu);
                wa64_b4(c, 0x9A9F17E0u);
            } else if (expr->unary.operator == OP_NEGATE) {
                if (is_floating(expr->type)) {
                    wa64_b4(c, 0x1E614000u);
                } else {
                    wa64_b4(c, 0xCB0003E0u);
                }
            } else if (expr->unary.operator == OP_BIT_NOT) {
                wa64_b4(c, 0xAA2003E0u);
            }
            return;
        case EXPRESSION_BINARY:
            wa64_emit_binary(ctx, expr);
            return;
        case EXPRESSION_CAST:
            wa64_emit_expr(ctx, expr->cast.operand);
            wa64_emit_cast(ctx, expr->cast.operand->type, expr->type);
            return;
        case EXPRESSION_SIZEOF:
            wa64_mov_imm(c, 0, (uint64_t)shape_size(expr->size_of));
            return;
        case EXPRESSION_FUNCTION: {
            int flbl = wa64_find_fn_label(ctx, expr->function_value);
            if (flbl < 0) {
                ctx->has_error = true;
                return;
            }
            wa64_add_fixup(ctx, (WA64Fixup){WA64_FIX_ADR_CODE, (uint32_t)c->length, (uint32_t)flbl, 0, 0});
            wa64_b4(c, 0x90000000u);
            wa64_b4(c, 0x91000000u);
            return;
        }
        case EXPRESSION_NEW: {
            int esize = shape_size(expr->allocation.element);
            if (expr->allocation.count != NULL) {
                wa64_emit_expr(ctx, expr->allocation.count);
                wa64_mov_imm(c, 9, (uint64_t)esize);
                wa64_b4(c, 0x9B097C00u);
            } else {
                wa64_mov_imm(c, 0, (uint64_t)esize);
            }
            wa64_bl(ctx, ctx->rt_alloc);
            return;
        }
        case EXPRESSION_CONDITIONAL: {
            int l_false = wa64_new_label(ctx);
            int l_end = wa64_new_label(ctx);
            wa64_emit_expr(ctx, expr->conditional.condition);
            wa64_b4(c, 0xF100001Fu);
            wa64_bcond(ctx, 0, l_false);
            wa64_emit_expr(ctx, expr->conditional.when_true);
            wa64_b(ctx, l_end);
            wa64_bind_label(ctx, l_false);
            wa64_emit_expr(ctx, expr->conditional.when_false);
            wa64_bind_label(ctx, l_end);
            return;
        }
        case EXPRESSION_CALL:
            wa64_emit_call(ctx, expr);
            return;
        default:
            ctx->has_error = true;
            return;
    }
}
