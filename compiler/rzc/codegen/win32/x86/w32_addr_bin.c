#include "codegen/win32/x86/w32_internal.h"

void w32_emit_addr(W32Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    if (expr->kind == EXPRESSION_NAME) {
        const Symbol *sym = expr->name.symbol;
        if (sym->kind == SYMBOL_GLOBAL) {
            w32_mov_eax_data(ctx, w32_find_global_offset(ctx, sym->global));
            return;
        }
        W32Var *v = w32_find_var(ctx, sym);
        if (v != NULL) {
            w32_lea_ebp(c, 0, v->offset);
            return;
        }
        ctx->has_error = true;
        return;
    }
    if (expr->kind == EXPRESSION_DEREF) {
        w32_emit_expr(ctx, expr->unary.operand);
        return;
    }
    if (expr->kind == EXPRESSION_FIELD) {
        if (expr->field.base->type == TYPE_POINTER) {
            w32_emit_expr(ctx, expr->field.base);
        } else {
            w32_emit_addr(ctx, expr->field.base);
        }
        if (expr->field.field != NULL && expr->field.field->offset != 0) {
            w32_b1(c, 0x05);
            w32_b4(c, (uint32_t)expr->field.field->offset);
        }
        return;
    }
    if (expr->kind == EXPRESSION_INDEX) {
        const Shape *bs = expr->index.base->shape;
        if (bs != NULL && bs->kind == TYPE_ARRAY && bs->count >= 0) {
            w32_emit_addr(ctx, expr->index.base);
        } else if (bs != NULL && bs->kind == TYPE_ARRAY) {
            w32_emit_addr(ctx, expr->index.base);
            w32_b1(c, 0x8B); w32_b1(c, 0x00);
        } else {
            w32_emit_expr(ctx, expr->index.base);
        }
        w32_b1(c, 0x50);
        w32_emit_expr(ctx, expr->index.index);
        int esize = expr->shape != NULL ? shape_size(expr->shape) : type_info(expr->type)->size;
        if (esize != 1) {
            w32_b1(c, 0x69); w32_b1(c, 0xC0); w32_b4(c, (uint32_t)esize);
        }
        w32_b1(c, 0x59);
        w32_b1(c, 0x01); w32_b1(c, 0xC8);
        return;
    }
    ctx->has_error = true;
}

void w32_emit_binary(W32Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    Operator op = expr->binary.operator;
    if (op == OP_AND || op == OP_OR) {
        int l_short = w32_new_label(ctx);
        int l_end = w32_new_label(ctx);
        w32_emit_expr(ctx, expr->binary.left);
        w32_b1(c, 0x85); w32_b1(c, 0xC0);
        w32_jcc(ctx, op == OP_AND ? 4 : 5, l_short);
        w32_emit_expr(ctx, expr->binary.right);
        w32_b1(c, 0x85); w32_b1(c, 0xC0);
        w32_b1(c, 0x0F); w32_b1(c, 0x95); w32_b1(c, 0xC0);
        w32_b1(c, 0x0F); w32_b1(c, 0xB6); w32_b1(c, 0xC0);
        w32_jmp(ctx, l_end);
        w32_bind_label(ctx, l_short);
        w32_mov_reg_imm32(c, 0, op == OP_AND ? 0u : 1u);
        w32_bind_label(ctx, l_end);
        return;
    }
    ValueType ot = expr->binary.operation;
    if (is_floating(ot)) {
        w32_emit_expr(ctx, expr->binary.left);
        w32_emit_cast(ctx, expr->binary.left->type, ot);
        w32_sub_esp(c, 8);
        w32_b1(c, 0xF2); w32_b1(c, 0x0F); w32_b1(c, 0x11); w32_b1(c, 0x04); w32_b1(c, 0x24);
        w32_emit_expr(ctx, expr->binary.right);
        w32_emit_cast(ctx, expr->binary.right->type, ot);
        w32_b1(c, 0xF2); w32_b1(c, 0x0F); w32_b1(c, 0x10); w32_b1(c, 0x0C); w32_b1(c, 0x24);
        w32_add_esp(c, 8);
        w32_b1(c, 0x66); w32_b1(c, 0x0F); w32_b1(c, 0x28); w32_b1(c, 0xD0);
        w32_b1(c, 0x66); w32_b1(c, 0x0F); w32_b1(c, 0x28); w32_b1(c, 0xC1);
        w32_b1(c, 0x66); w32_b1(c, 0x0F); w32_b1(c, 0x28); w32_b1(c, 0xCA);
        switch (op) {
            case OP_ADD: w32_b1(c, 0xF2); w32_b1(c, 0x0F); w32_b1(c, 0x58); w32_b1(c, 0xC1); return;
            case OP_SUBTRACT: w32_b1(c, 0xF2); w32_b1(c, 0x0F); w32_b1(c, 0x5C); w32_b1(c, 0xC1); return;
            case OP_MULTIPLY: w32_b1(c, 0xF2); w32_b1(c, 0x0F); w32_b1(c, 0x59); w32_b1(c, 0xC1); return;
            case OP_DIVIDE: w32_b1(c, 0xF2); w32_b1(c, 0x0F); w32_b1(c, 0x5E); w32_b1(c, 0xC1); return;
            default: {
                w32_b1(c, 0x66); w32_b1(c, 0x0F); w32_b1(c, 0x2E); w32_b1(c, 0xC1);
                uint8_t cc = op == OP_EQUAL ? 4 : op == OP_NOT_EQUAL ? 5 : op == OP_LESS ? 2 :
                             op == OP_LESS_EQUAL ? 6 : op == OP_GREATER ? 7 : 3;
                w32_b1(c, 0x0F); w32_b1(c, (uint8_t)(0x90u | cc)); w32_b1(c, 0xC0);
                w32_b1(c, 0x0F); w32_b1(c, 0xB6); w32_b1(c, 0xC0);
                return;
            }
        }
    }
    bool uns = w32_is_unsigned(ot);
    w32_emit_expr(ctx, expr->binary.left);
    w32_emit_cast(ctx, expr->binary.left->type, ot);
    w32_b1(c, 0x50);
    w32_emit_expr(ctx, expr->binary.right);
    w32_emit_cast(ctx, expr->binary.right->type, ot);
    w32_b1(c, 0x89); w32_b1(c, 0xC1);
    w32_b1(c, 0x58);
    switch (op) {
        case OP_ADD: w32_b1(c, 0x01); w32_b1(c, 0xC8); break;
        case OP_SUBTRACT: w32_b1(c, 0x29); w32_b1(c, 0xC8); break;
        case OP_MULTIPLY: w32_b1(c, 0x0F); w32_b1(c, 0xAF); w32_b1(c, 0xC1); break;
        case OP_DIVIDE:
        case OP_REMAINDER:
            if (uns) {
                w32_b1(c, 0x31); w32_b1(c, 0xD2);
                w32_b1(c, 0xF7); w32_b1(c, 0xF1);
            } else {
                w32_b1(c, 0x99);
                w32_b1(c, 0xF7); w32_b1(c, 0xF9);
            }
            if (op == OP_REMAINDER) {
                w32_b1(c, 0x89); w32_b1(c, 0xD0);
            }
            break;
        case OP_BIT_AND: w32_b1(c, 0x21); w32_b1(c, 0xC8); break;
        case OP_BIT_OR: w32_b1(c, 0x09); w32_b1(c, 0xC8); break;
        case OP_BIT_XOR: w32_b1(c, 0x31); w32_b1(c, 0xC8); break;
        case OP_SHIFT_LEFT: w32_b1(c, 0xD3); w32_b1(c, 0xE0); break;
        case OP_SHIFT_RIGHT: w32_b1(c, 0xD3); w32_b1(c, uns ? 0xE8 : 0xF8); break;
        default: {
            w32_b1(c, 0x39); w32_b1(c, 0xC8);
            uint8_t cc = op == OP_EQUAL ? 4 : op == OP_NOT_EQUAL ? 5 :
                         op == OP_LESS ? (uns ? 2 : 12) : op == OP_LESS_EQUAL ? (uns ? 6 : 14) :
                         op == OP_GREATER ? (uns ? 7 : 15) : (uns ? 3 : 13);
            w32_b1(c, 0x0F); w32_b1(c, (uint8_t)(0x90u | cc)); w32_b1(c, 0xC0);
            w32_b1(c, 0x0F); w32_b1(c, 0xB6); w32_b1(c, 0xC0);
            break;
        }
    }
}
