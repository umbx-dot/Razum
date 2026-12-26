#include "codegen/win32/x86/w32_internal.h"

void w32_emit_expr(W32Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    switch (expr->kind) {
        case EXPRESSION_INT:
            if (is_floating(expr->type)) {
                double d = (double)expr->int_literal.value;
                uint32_t off = w32_add_rdata(ctx, &d, 8);
                w32_mov_eax_rdata(ctx, off);
                w32_b1(c, 0xF2); w32_b1(c, 0x0F); w32_b1(c, 0x10); w32_b1(c, 0x00);
            } else {
                w32_mov_reg_imm32(c, 0, (uint32_t)expr->int_literal.value);
            }
            return;
        case EXPRESSION_DOUBLE: {
            double d = expr->double_literal;
            uint32_t off = w32_add_rdata(ctx, &d, 8);
            w32_mov_eax_rdata(ctx, off);
            w32_b1(c, 0xF2); w32_b1(c, 0x0F); w32_b1(c, 0x10); w32_b1(c, 0x00);
            return;
        }
        case EXPRESSION_STRING:
            w32_mov_eax_rdata(ctx, w32_add_cstr(ctx, expr->string.bytes, expr->string.length));
            return;
        case EXPRESSION_NAME:
            w32_emit_addr(ctx, expr);
            w32_load_from_eax(c, expr->type);
            return;
        case EXPRESSION_ADDRESS:
            w32_emit_addr(ctx, expr->unary.operand);
            return;
        case EXPRESSION_DEREF:
            w32_emit_expr(ctx, expr->unary.operand);
            w32_load_from_eax(c, expr->type);
            return;
        case EXPRESSION_FIELD:
            if (expr->field.is_length) {
                const Shape *bs = expr->field.base->shape;
                if (bs != NULL && bs->kind == TYPE_STRING) {
                    w32_emit_expr(ctx, expr->field.base);
                    w32_b1(c, 0x50);
                    w32_call_label(ctx, ctx->rt_strlen);
                    w32_add_esp(c, 4);
                    return;
                }
                if (bs != NULL && bs->kind == TYPE_ARRAY && bs->count >= 0) {
                    w32_mov_reg_imm32(c, 0, (uint32_t)bs->count);
                    return;
                }
                w32_emit_addr(ctx, expr->field.base);
                w32_b1(c, 0x8B); w32_b1(c, 0x40); w32_b1(c, 0x08);
                return;
            }
            w32_emit_addr(ctx, expr);
            w32_load_from_eax(c, expr->type);
            return;
        case EXPRESSION_INDEX:
            w32_emit_addr(ctx, expr);
            w32_load_from_eax(c, expr->type);
            return;
        case EXPRESSION_UNARY:
            w32_emit_expr(ctx, expr->unary.operand);
            if (expr->unary.operator == OP_NOT) {
                w32_b1(c, 0x85); w32_b1(c, 0xC0);
                w32_b1(c, 0x0F); w32_b1(c, 0x94); w32_b1(c, 0xC0);
                w32_b1(c, 0x0F); w32_b1(c, 0xB6); w32_b1(c, 0xC0);
            } else if (expr->unary.operator == OP_NEGATE) {
                if (is_floating(expr->type)) {
                    uint32_t sign_off = w32_add_rdata(ctx, &(uint64_t){0x8000000000000000ULL}, 8);
                    w32_mov_eax_rdata(ctx, sign_off);
                    w32_b1(c, 0x66); w32_b1(c, 0x0F); w32_b1(c, 0x57); w32_b1(c, 0x00);
                } else {
                    w32_b1(c, 0xF7); w32_b1(c, 0xD8);
                }
            } else if (expr->unary.operator == OP_BIT_NOT) {
                w32_b1(c, 0xF7); w32_b1(c, 0xD0);
            }
            return;
        case EXPRESSION_BINARY:
            w32_emit_binary(ctx, expr);
            return;
        case EXPRESSION_CAST:
            w32_emit_expr(ctx, expr->cast.operand);
            w32_emit_cast(ctx, expr->cast.operand->type, expr->type);
            return;
        case EXPRESSION_SIZEOF:
            w32_mov_reg_imm32(c, 0, (uint32_t)shape_size(expr->size_of));
            return;
        case EXPRESSION_FUNCTION: {
            int flbl = w32_find_func_label(ctx, expr->function_value);
            if (flbl < 0) {
                ctx->has_error = true;
                return;
            }
            w32_b1(c, 0xB8);
            w32_add_fixup(ctx, W32_FIX_CODE_VA32, (uint32_t)c->length, (uint32_t)flbl);
            w32_b4(c, 0);
            return;
        }
        case EXPRESSION_NEW: {
            int esize = shape_size(expr->allocation.element);
            if (expr->allocation.count != NULL) {
                w32_emit_expr(ctx, expr->allocation.count);
                w32_b1(c, 0x69); w32_b1(c, 0xC0); w32_b4(c, (uint32_t)esize);
            } else {
                w32_mov_reg_imm32(c, 0, (uint32_t)esize);
            }
            w32_b1(c, 0x50);
            w32_call_label(ctx, ctx->rt_alloc);
            w32_add_esp(c, 4);
            return;
        }
        case EXPRESSION_CONDITIONAL: {
            int l_false = w32_new_label(ctx);
            int l_end = w32_new_label(ctx);
            w32_emit_expr(ctx, expr->conditional.condition);
            w32_b1(c, 0x85); w32_b1(c, 0xC0);
            w32_jcc(ctx, 4, l_false);
            w32_emit_expr(ctx, expr->conditional.when_true);
            w32_jmp(ctx, l_end);
            w32_bind_label(ctx, l_false);
            w32_emit_expr(ctx, expr->conditional.when_false);
            w32_bind_label(ctx, l_end);
            return;
        }
        case EXPRESSION_CALL:
            w32_emit_call(ctx, expr);
            return;
        default:
            ctx->has_error = true;
            return;
    }
}
