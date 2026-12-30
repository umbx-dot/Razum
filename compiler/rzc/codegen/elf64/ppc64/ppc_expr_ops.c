#include "codegen/elf64/ppc64/ppc_internal.h"

void ppc_emit_addr(PPCCtx *ctx, const Expression *expr) {
    if (expr->kind == EXPRESSION_NAME) {
        const Symbol *sym = expr->name.symbol;
        if (sym->kind == SYMBOL_GLOBAL) {
            ppc_adr_data(ctx, PPC_A0, ppc_find_glob_off(ctx, sym->global));
            return;
        }
        PPCVar *v = ppc_find_var(ctx, sym);
        if (v != NULL) {
            if (v->is_ref) {
                ppc_ld_fp(ctx, PPC_A0, v->offset);
            } else {
                ppc_sub_fp(ctx, PPC_A0, v->offset);
            }
            return;
        }
        ctx->has_error = true;
        return;
    }
    if (expr->kind == EXPRESSION_DEREF) {
        ppc_emit_expr(ctx, expr->unary.operand);
        return;
    }
    if (expr->kind == EXPRESSION_FIELD) {
        if (expr->field.base->type == TYPE_POINTER) {
            ppc_emit_expr(ctx, expr->field.base);
        } else {
            ppc_emit_addr(ctx, expr->field.base);
        }
        if (expr->field.field != NULL && expr->field.field->offset != 0) {
            ppc_addi(ctx, PPC_A0, PPC_A0, expr->field.field->offset);
        }
        return;
    }
    if (expr->kind == EXPRESSION_INDEX) {
        const Shape *bs = expr->index.base->shape;
        if (bs != NULL && bs->kind == TYPE_ARRAY && bs->count >= 0) {
            ppc_emit_addr(ctx, expr->index.base);
        } else if (bs != NULL && bs->kind == TYPE_ARRAY) {
            ppc_emit_slice_value(ctx, expr->index.base);
        } else {
            ppc_emit_expr(ctx, expr->index.base);
        }
        ppc_push_a0(ctx);
        ppc_emit_expr(ctx, expr->index.index);
        int esize = expr->shape != NULL ? shape_size(expr->shape) : type_info(expr->type)->size;
        if (esize > 1) {
            if (ctx->program->optimize && ((uint32_t)esize & ((uint32_t)esize - 1u)) == 0u) {
                uint32_t sh = 0, t = (uint32_t)esize;
                while (t > 1u) { t >>= 1; sh++; }
                uint32_t mb = 63u - sh;
                uint32_t w = (30u << 26) | ((uint32_t)PPC_A0 << 21) | ((uint32_t)PPC_A0 << 16) |
                             ((sh & 31u) << 11) | ((mb & 31u) << 6) | ((mb >> 5) << 5) |
                             (1u << 2) | ((sh >> 5) << 1);
                ppc_b4(&ctx->code, ctx->little_endian, w);
            } else {
                ppc_li64(ctx, PPC_T1, (uint64_t)esize);
                ppc_mulld(ctx, PPC_A0, PPC_A0, PPC_T1);
            }
        }
        ppc_pop_a1(ctx);
        ppc_add(ctx, PPC_A0, PPC_A1, PPC_A0);
        return;
    }
    if (expr->kind == EXPRESSION_CALL) {
        if (ppc_is_sret(expr->shape)) {
            int32_t tmp = ppc_alloc_sret_tmp(ctx, shape_size(expr->shape));
            ppc_emit_call_into(ctx, expr, tmp, false);
            ppc_sub_fp(ctx, PPC_A0, tmp);
            return;
        }
        ppc_emit_call(ctx, expr);
        return;
    }
    if (expr->kind == EXPRESSION_LIST) {
        ppc_emit_list_expr(ctx, expr);
        return;
    }
    if (expr->kind == EXPRESSION_CONDITIONAL) {
        int l_false = ppc_new_label(ctx);
        int l_end = ppc_new_label(ctx);
        ppc_emit_expr(ctx, expr->conditional.condition);
        ppc_bcond_zero(ctx, true, l_false);
        ppc_emit_addr(ctx, expr->conditional.when_true);
        ppc_b(ctx, l_end);
        ppc_bind_label(ctx, l_false);
        ppc_emit_addr(ctx, expr->conditional.when_false);
        ppc_bind_label(ctx, l_end);
        return;
    }
    if (expr->kind == EXPRESSION_STRING) {
        ppc_adr_rodata(ctx, PPC_A0, ppc_add_cstr(ctx, expr->string.bytes, expr->string.length));
        return;
    }
    ctx->has_error = true;
}

void ppc_emit_binary(PPCCtx *ctx, const Expression *expr) {
    Operator op = expr->binary.operator;
    if (op == OP_AND || op == OP_OR) {
        int l_short = ppc_new_label(ctx);
        int l_end = ppc_new_label(ctx);
        ppc_emit_expr(ctx, expr->binary.left);
        ppc_bcond_zero(ctx, op == OP_AND, l_short);
        ppc_emit_expr(ctx, expr->binary.right);
        ppc_narrow_a0(ctx, TYPE_BOOL);
        ppc_b(ctx, l_end);
        ppc_bind_label(ctx, l_short);
        ppc_li64(ctx, PPC_A0, op == OP_AND ? 0 : 1);
        ppc_bind_label(ctx, l_end);
        return;
    }
    ValueType ot = expr->binary.operation;
    if (is_floating(ot)) {
        ppc_emit_expr(ctx, expr->binary.left);
        ppc_emit_cast(ctx, expr->binary.left->type, ot);
        ppc_push_f1(ctx);
        ppc_emit_expr(ctx, expr->binary.right);
        ppc_emit_cast(ctx, expr->binary.right->type, ot);
        ppc_emit(ctx, (63u << 26) | (2u << 21) | (1u << 11) | (72u << 1));
        ppc_lfd(ctx, 1, PPC_SP, 0);
        ppc_addi(ctx, PPC_SP, PPC_SP, 8);
        ppc_emit_fp_binop(ctx, op, ot);
        return;
    }
    ppc_emit_expr(ctx, expr->binary.left);
    ppc_emit_cast(ctx, expr->binary.left->type, ot);
    ppc_push_a0(ctx);
    ppc_emit_expr(ctx, expr->binary.right);
    ppc_emit_cast(ctx, expr->binary.right->type, ot);
    ppc_mr(ctx, PPC_A1, PPC_A0);
    ppc_pop_a0(ctx);
    bool uns = ot == TYPE_UINT || ot == TYPE_ULONG || ot == TYPE_BYTE ||
               ot == TYPE_CHAR || ot == TYPE_USHORT || ot == TYPE_POINTER;
    switch (op) {
        case OP_ADD: ppc_add(ctx, PPC_A0, PPC_A0, PPC_A1); break;
        case OP_SUBTRACT: ppc_sub(ctx, PPC_A0, PPC_A0, PPC_A1); break;
        case OP_MULTIPLY: ppc_mulld(ctx, PPC_A0, PPC_A0, PPC_A1); break;
        case OP_DIVIDE:
            if (uns) { ppc_divdu(ctx, PPC_A0, PPC_A0, PPC_A1); }
            else { ppc_divd(ctx, PPC_A0, PPC_A0, PPC_A1); }
            break;
        case OP_REMAINDER:
            if (uns) { ppc_divdu(ctx, PPC_T1, PPC_A0, PPC_A1); }
            else { ppc_divd(ctx, PPC_T1, PPC_A0, PPC_A1); }
            ppc_mulld(ctx, PPC_T1, PPC_T1, PPC_A1);
            ppc_sub(ctx, PPC_A0, PPC_A0, PPC_T1);
            break;
        case OP_BIT_AND: ppc_emit(ctx, (31u << 26) | (PPC_A0 << 21) | (PPC_A0 << 16) | (PPC_A1 << 11) | (28u << 1)); break;
        case OP_BIT_OR: ppc_emit(ctx, (31u << 26) | (PPC_A0 << 21) | (PPC_A0 << 16) | (PPC_A1 << 11) | (444u << 1)); break;
        case OP_BIT_XOR: ppc_emit(ctx, (31u << 26) | (PPC_A0 << 21) | (PPC_A0 << 16) | (PPC_A1 << 11) | (316u << 1)); break;
        case OP_SHIFT_LEFT: ppc_emit(ctx, (31u << 26) | (PPC_A0 << 21) | (PPC_A0 << 16) | (PPC_A1 << 11) | (27u << 1)); break;
        case OP_SHIFT_RIGHT:
            ppc_emit(ctx, (31u << 26) | (PPC_A0 << 21) | (PPC_A0 << 16) | (PPC_A1 << 11) | ((uns ? 539u : 794u) << 1));
            break;
        case OP_EQUAL:
        case OP_NOT_EQUAL:
        case OP_LESS:
        case OP_GREATER:
        case OP_LESS_EQUAL:
        case OP_GREATER_EQUAL:
            ppc_emit_int_cmp(ctx, op, uns);
            return;
        default:
            ctx->has_error = true;
            return;
    }
    if (is_integer(ot) && type_info(ot)->size < 8) {
        ppc_narrow_a0(ctx, ot);
    }
}
