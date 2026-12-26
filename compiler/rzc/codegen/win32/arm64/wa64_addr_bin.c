#include "codegen/win32/arm64/wa64_internal.h"

void wa64_emit_cast(WA64Ctx *ctx, ValueType from, ValueType to) {
    if (from == to) {
        return;
    }
    TextBuffer *c = &ctx->code;
    if (!is_floating(from) && is_floating(to)) {
        wa64_b4(c, 0x9E620000u);
    } else if (is_floating(from) && !is_floating(to)) {
        wa64_b4(c, 0x9E780000u);
    }
}

void wa64_emit_addr(WA64Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    if (expr->kind == EXPRESSION_NAME) {
        const Symbol *sym = expr->name.symbol;
        if (sym->kind == SYMBOL_GLOBAL) {
            wa64_adr_data(ctx, 0, wa64_find_glob_off(ctx, sym->global));
            return;
        }
        WA64Var *v = wa64_find_var(ctx, sym);
        if (v != NULL) {
            wa64_sub_fp(c, 0, v->offset);
            return;
        }
        ctx->has_error = true;
        return;
    }
    if (expr->kind == EXPRESSION_DEREF) {
        wa64_emit_expr(ctx, expr->unary.operand);
        return;
    }
    if (expr->kind == EXPRESSION_FIELD) {
        if (expr->field.base->type == TYPE_POINTER) {
            wa64_emit_expr(ctx, expr->field.base);
        } else {
            wa64_emit_addr(ctx, expr->field.base);
        }
        if (expr->field.field != NULL && expr->field.field->offset != 0) {
            wa64_mov_imm(c, 9, (uint64_t)expr->field.field->offset);
            wa64_b4(c, 0x8B090000u);
        }
        return;
    }
    if (expr->kind == EXPRESSION_INDEX) {
        const Shape *bs = expr->index.base->shape;
        if (bs != NULL && bs->kind == TYPE_ARRAY && bs->count >= 0) {
            wa64_emit_addr(ctx, expr->index.base);
        } else if (bs != NULL && bs->kind == TYPE_ARRAY) {
            wa64_emit_addr(ctx, expr->index.base);
            wa64_b4(c, 0xF9400000u);
        } else {
            wa64_emit_expr(ctx, expr->index.base);
        }
        wa64_push_x0(c);
        wa64_emit_expr(ctx, expr->index.index);
        int esize = expr->shape != NULL ? shape_size(expr->shape) : type_info(expr->type)->size;
        if (esize != 1) {
            wa64_mov_imm(c, 9, (uint64_t)esize);
            wa64_b4(c, 0x9B097C00u);
        }
        wa64_pop_x1(c);
        wa64_b4(c, 0x8B010000u);
        return;
    }
    ctx->has_error = true;
}

void wa64_emit_binary(WA64Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    Operator op = expr->binary.operator;
    if (op == OP_AND || op == OP_OR) {
        int l_short = wa64_new_label(ctx);
        int l_end = wa64_new_label(ctx);
        wa64_emit_expr(ctx, expr->binary.left);
        wa64_b4(c, 0xF100001Fu);
        wa64_bcond(ctx, op == OP_AND ? 0 : 1, l_short);
        wa64_emit_expr(ctx, expr->binary.right);
        wa64_b4(c, 0xF100001Fu);
        wa64_b4(c, 0x9A9F07E0u);
        wa64_b(ctx, l_end);
        wa64_bind_label(ctx, l_short);
        wa64_mov_imm(c, 0, op == OP_AND ? 0 : 1);
        wa64_bind_label(ctx, l_end);
        return;
    }
    ValueType ot = expr->binary.operation;
    if (is_floating(ot)) {
        wa64_emit_expr(ctx, expr->binary.left);
        wa64_emit_cast(ctx, expr->binary.left->type, ot);
        wa64_push_d0(c);
        wa64_emit_expr(ctx, expr->binary.right);
        wa64_emit_cast(ctx, expr->binary.right->type, ot);
        wa64_b4(c, 0x1E604002u);
        wa64_pop_d1(c);
        wa64_b4(c, 0x1E604020u);
        wa64_b4(c, 0x1E604041u);
        switch (op) {
            case OP_ADD: wa64_b4(c, 0x1E612800u); return;
            case OP_SUBTRACT: wa64_b4(c, 0x1E613800u); return;
            case OP_MULTIPLY: wa64_b4(c, 0x1E610800u); return;
            case OP_DIVIDE: wa64_b4(c, 0x1E611800u); return;
            default: {
                wa64_b4(c, 0x1E612000u);
                uint8_t inv = op == OP_EQUAL ? 1 : op == OP_NOT_EQUAL ? 0 : op == OP_LESS ? 10 :
                              op == OP_LESS_EQUAL ? 12 : op == OP_GREATER ? 13 : 11;
                wa64_b4(c, 0x9A9F07E0u | ((uint32_t)inv << 12));
                return;
            }
        }
    }
    wa64_emit_expr(ctx, expr->binary.left);
    wa64_emit_cast(ctx, expr->binary.left->type, ot);
    wa64_push_x0(c);
    wa64_emit_expr(ctx, expr->binary.right);
    wa64_emit_cast(ctx, expr->binary.right->type, ot);
    wa64_b4(c, 0xAA0003E2u);
    wa64_pop_x0(c);
    wa64_b4(c, 0xAA0203E1u);
    bool uns = ot == TYPE_UINT || ot == TYPE_ULONG || ot == TYPE_BYTE || ot == TYPE_USHORT || ot == TYPE_POINTER;
    switch (op) {
        case OP_ADD: wa64_b4(c, 0x8B010000u); break;
        case OP_SUBTRACT: wa64_b4(c, 0xCB010000u); break;
        case OP_MULTIPLY: wa64_b4(c, 0x9B017C00u); break;
        case OP_DIVIDE: wa64_b4(c, uns ? 0x9AC10800u : 0x9AC10C00u); break;
        case OP_REMAINDER:
            wa64_b4(c, uns ? 0x9AC10802u : 0x9AC10C02u);
            wa64_b4(c, 0x9B018040u);
            break;
        case OP_BIT_AND: wa64_b4(c, 0x8A010000u); break;
        case OP_BIT_OR: wa64_b4(c, 0xAA010000u); break;
        case OP_BIT_XOR: wa64_b4(c, 0xCA010000u); break;
        case OP_SHIFT_LEFT: wa64_b4(c, 0x9AC12000u); break;
        case OP_SHIFT_RIGHT: wa64_b4(c, uns ? 0x9AC12400u : 0x9AC12800u); break;
        default: {
            wa64_b4(c, 0xEB01001Fu);
            uint8_t inv = op == OP_EQUAL ? 1 : op == OP_NOT_EQUAL ? 0 :
                          op == OP_LESS ? (uns ? 2 : 10) : op == OP_LESS_EQUAL ? (uns ? 8 : 12) :
                          op == OP_GREATER ? (uns ? 9 : 13) : (uns ? 3 : 11);
            wa64_b4(c, 0x9A9F07E0u | ((uint32_t)inv << 12));
            break;
        }
    }
}
