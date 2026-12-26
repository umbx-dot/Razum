#include "codegen/elf64/loong64/la64_internal.h"

void la64_emit_addr(LA64Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    if (expr->kind == EXPRESSION_NAME) {
        const Symbol *sym = expr->name.symbol;
        if (sym->kind == SYMBOL_GLOBAL) {
            la64_adr_data(ctx, 4, la64_find_glob_off(ctx, sym->global));
            return;
        }
        LA64Var *v = la64_find_var(ctx, sym);
        if (v != NULL) {
            la64_sub_fp(c, 4, v->offset);
            return;
        }
        ctx->has_error = true;
        return;
    }
    if (expr->kind == EXPRESSION_DEREF) {
        la64_emit_expr(ctx, expr->unary.operand);
        return;
    }
    if (expr->kind == EXPRESSION_FIELD) {
        if (expr->field.base->type == TYPE_POINTER) {
            la64_emit_expr(ctx, expr->field.base);
        } else {
            la64_emit_addr(ctx, expr->field.base);
        }
        if (expr->field.field != NULL && expr->field.field->offset != 0) {
            la64_li64(c, 12, (uint64_t)expr->field.field->offset);
            la64_b4(c, 0x0010B084u);
        }
        return;
    }
    if (expr->kind == EXPRESSION_INDEX) {
        const Shape *bs = expr->index.base->shape;
        if (bs != NULL && bs->kind == TYPE_ARRAY && bs->count >= 0) {
            la64_emit_addr(ctx, expr->index.base);
        } else if (bs != NULL && bs->kind == TYPE_ARRAY) {
            la64_emit_addr(ctx, expr->index.base);
            la64_b4(c, 0x28C00084u);
        } else {
            la64_emit_expr(ctx, expr->index.base);
        }
        la64_push_a0(c);
        la64_emit_expr(ctx, expr->index.index);
        int esize = expr->shape != NULL ? shape_size(expr->shape) : type_info(expr->type)->size;
        if (esize != 1) {
            la64_li64(c, 12, (uint64_t)esize);
            la64_b4(c, 0x001DB084u);
        }
        la64_pop_a1(c);
        la64_b4(c, 0x00109484u);
        return;
    }
    ctx->has_error = true;
}

void la64_emit_binary(LA64Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    Operator op = expr->binary.operator;
    if (op == OP_AND || op == OP_OR) {
        int l_short = la64_new_label(ctx);
        int l_end = la64_new_label(ctx);
        la64_emit_expr(ctx, expr->binary.left);
        la64_bcond_zero(ctx, op == OP_AND, l_short);
        la64_emit_expr(ctx, expr->binary.right);
        la64_b4(c, 0x00129004u);
        la64_b(ctx, l_end);
        la64_bind_label(ctx, l_short);
        la64_li64(c, 4, op == OP_AND ? 0 : 1);
        la64_bind_label(ctx, l_end);
        return;
    }
    ValueType ot = expr->binary.operation;
    if (is_floating(ot)) {
        la64_emit_expr(ctx, expr->binary.left);
        la64_emit_cast(ctx, expr->binary.left->type, ot);
        la64_push_f0(c);
        la64_emit_expr(ctx, expr->binary.right);
        la64_emit_cast(ctx, expr->binary.right->type, ot);
        la64_b4(c, 0x01142802u);
        la64_pop_f1(c);
        la64_b4(c, 0x01142820u);
        la64_b4(c, 0x01142841u);
        switch (op) {
            case OP_ADD: la64_b4(c, 0x01010400u); return;
            case OP_SUBTRACT: la64_b4(c, 0x01030400u); return;
            case OP_MULTIPLY: la64_b4(c, 0x01050400u); return;
            case OP_DIVIDE: la64_b4(c, 0x01070400u); return;
            default:
                la64_b4(c, 0x0C200400u | ((uint32_t)(op == OP_EQUAL ? 4 : op == OP_NOT_EQUAL ? 20 : op == OP_LESS ? 2 :
                                                op == OP_LESS_EQUAL ? 6 : op == OP_GREATER ? 10 : 14) << 15));
                la64_b4(c, 0x0114D004u);
                return;
        }
    }
    la64_emit_expr(ctx, expr->binary.left);
    la64_emit_cast(ctx, expr->binary.left->type, ot);
    la64_push_a0(c);
    la64_emit_expr(ctx, expr->binary.right);
    la64_emit_cast(ctx, expr->binary.right->type, ot);
    la64_b4(c, 0x0015008Cu);
    la64_pop_a0(c);
    la64_b4(c, 0x00150185u);
    bool uns = ot == TYPE_UINT || ot == TYPE_ULONG || ot == TYPE_BYTE || ot == TYPE_USHORT || ot == TYPE_POINTER;
    switch (op) {
        case OP_ADD: la64_b4(c, 0x00109484u); break;
        case OP_SUBTRACT: la64_b4(c, 0x00119484u); break;
        case OP_MULTIPLY: la64_b4(c, 0x001D9484u); break;
        case OP_DIVIDE: la64_b4(c, uns ? 0x00231484u : 0x00221484u); break;
        case OP_REMAINDER: la64_b4(c, uns ? 0x00239484u : 0x00229484u); break;
        case OP_BIT_AND: la64_b4(c, 0x00149484u); break;
        case OP_BIT_OR: la64_b4(c, 0x00151484u); break;
        case OP_BIT_XOR: la64_b4(c, 0x00159484u); break;
        case OP_SHIFT_LEFT: la64_b4(c, 0x00189484u); break;
        case OP_SHIFT_RIGHT: la64_b4(c, uns ? 0x00191484u : 0x00199484u); break;
        case OP_EQUAL:
            la64_b4(c, 0x00159484u);
            la64_b4(c, 0x02400484u);
            break;
        case OP_NOT_EQUAL:
            la64_b4(c, 0x00159484u);
            la64_b4(c, 0x00129004u);
            break;
        case OP_LESS:
            la64_b4(c, uns ? 0x00129484u : 0x00121484u);
            break;
        case OP_GREATER:
            la64_b4(c, uns ? 0x001290A4u : 0x001210A4u);
            break;
        case OP_LESS_EQUAL:
            la64_b4(c, uns ? 0x001290A4u : 0x001210A4u);
            la64_b4(c, 0x03C00484u);
            break;
        case OP_GREATER_EQUAL:
            la64_b4(c, uns ? 0x00129484u : 0x00121484u);
            la64_b4(c, 0x03C00484u);
            break;
        default: ctx->has_error = true; break;
    }
}
