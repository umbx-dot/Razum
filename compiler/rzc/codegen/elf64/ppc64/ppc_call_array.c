#include "codegen/elf64/ppc64/ppc_internal.h"

#include <string.h>

#include "lexing/token.h"

void ppc_emit_map_lookup(PPCCtx *ctx, const Expression *expr) {
    const PointerList *keys = expr->call.map_keys;
    const Expression *val = LIST_AT(expr->call.arguments, Expression, 0);
    if (val->kind == EXPRESSION_STRING) {
        bool found = false;
        int found_idx = -1;
        for (int i = 0; i < keys->count; i++) {
            const Token *k = LIST_AT(*keys, Token, i);
            if (k->string_length == val->string.length &&
                memcmp(k->string_value, val->string.bytes, k->string_length) == 0) {
                found = true;
                found_idx = i;
                break;
            }
        }
        ppc_li64(ctx, PPC_A0, (uint64_t)(expr->call.map_membership ? (found ? 1 : 0) : found_idx));
        return;
    }
    int l_done = ppc_new_label(ctx);
    int l_miss = ppc_new_label(ctx);
    if (ppc_is_slice(val->shape)) {
        ppc_emit_slice_value(ctx, val);
    } else {
        ppc_emit_expr(ctx, val);
        if (val->type == TYPE_STRING) {
            ppc_bcond_zero(ctx, true, l_miss);
            ppc_push_a0(ctx);
            ppc_bl(ctx, ctx->rt_strlen);
            ppc_mr(ctx, PPC_A1, PPC_A0);
            ppc_pop_a0(ctx);
        }
    }
    if (val->type == TYPE_CHAR) {
        for (int i = 0; i < keys->count; i++) {
            const Token *k = LIST_AT(*keys, Token, i);
            if (k->string_length != 1) { continue; }
            int l_next = ppc_new_label(ctx);
            ppc_cmpldi(ctx, PPC_A0, (uint32_t)(unsigned char)k->string_value[0]);
            ppc_bcond(ctx, 2, false, l_next);
            ppc_li64(ctx, PPC_A0, (uint64_t)(expr->call.map_membership ? 1 : i));
            ppc_b(ctx, l_done);
            ppc_bind_label(ctx, l_next);
        }
    } else {
        ppc_push_a0(ctx);
        ppc_push_reg(ctx, PPC_A1);
        for (int i = 0; i < keys->count; i++) {
            const Token *k = LIST_AT(*keys, Token, i);
            int l_next = ppc_new_label(ctx);
            ppc_ld(ctx, PPC_A0, PPC_SP, 8);
            ppc_ld(ctx, PPC_A1, PPC_SP, 0);
            ppc_adr_rodata(ctx, PPC_A2, ppc_add_cstr(ctx, k->string_value, k->string_length));
            ppc_li64(ctx, PPC_A3, (uint64_t)k->string_length);
            ppc_cmpd(ctx, PPC_A1, PPC_A3);
            ppc_bcond(ctx, 2, false, l_next);
            ppc_mr(ctx, PPC_A1, PPC_A2);
            ppc_bl(ctx, ctx->rt_strcmp);
            ppc_bcond_zero(ctx, false, l_next);
            ppc_sp_free(ctx, 16);
            ppc_li64(ctx, PPC_A0, (uint64_t)(expr->call.map_membership ? 1 : i));
            ppc_b(ctx, l_done);
            ppc_bind_label(ctx, l_next);
        }
        ppc_sp_free(ctx, 16);
    }
    ppc_bind_label(ctx, l_miss);
    ppc_li64(ctx, PPC_A0, expr->call.map_membership ? 0ULL : (uint64_t)-1);
    ppc_bind_label(ctx, l_done);
}

void ppc_emit_slice_call(PPCCtx *ctx, const Expression *expr) {
    bool shrink = expr->call.shrinks_array;
    const Expression *base = LIST_AT(expr->call.arguments, Expression, 0);
    const Expression *cnt = LIST_AT(expr->call.arguments, Expression, shrink ? 1 : 2);
    int32_t esize = expr->shape != NULL && expr->shape->element != NULL ? shape_size(expr->shape->element) : 1;
    if (!shrink) {
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        ppc_push_a0(ctx);
    }
    ppc_emit_expr(ctx, cnt);
    ppc_push_a0(ctx);
    ppc_emit_slice_value(ctx, base);
    ppc_pop_a1(ctx);
    if (!shrink) {
        ppc_pop_reg(ctx, PPC_T0);
        if (esize != 1) {
            ppc_li64(ctx, PPC_T1, (uint64_t)esize);
            ppc_mulld(ctx, PPC_T0, PPC_T0, PPC_T1);
        }
        ppc_add(ctx, PPC_A0, PPC_A0, PPC_T0);
    }
}

void ppc_emit_append_call(PPCCtx *ctx, const Expression *expr) {
    const Expression *base = LIST_AT(expr->call.arguments, Expression, 0);
    const Shape *elem = expr->shape->element;
    int32_t esize = shape_size(elem);
    int added = expr->call.arguments.count - 1;
    ppc_emit_slice_value(ctx, base);
    ppc_push_a0(ctx);
    ppc_push_reg(ctx, PPC_A1);
    ppc_li64(ctx, PPC_T1, (uint64_t)added);
    ppc_add(ctx, PPC_A0, PPC_A1, PPC_T1);
    ppc_push_a0(ctx);
    if (esize != 1) {
        ppc_li64(ctx, PPC_T1, (uint64_t)esize);
        ppc_mulld(ctx, PPC_A0, PPC_A0, PPC_T1);
    }
    ppc_bl(ctx, ctx->rt_alloc);
    ppc_push_a0(ctx);
    ppc_ld(ctx, PPC_A1, PPC_SP, 24);
    ppc_ld(ctx, PPC_A2, PPC_SP, 16);
    if (esize != 1) {
        ppc_li64(ctx, PPC_T1, (uint64_t)esize);
        ppc_mulld(ctx, PPC_A2, PPC_A2, PPC_T1);
    }
    ppc_bl(ctx, ctx->rt_memcpy);
    for (int j = 0; j < added; j++) {
        const Expression *item = LIST_AT(expr->call.arguments, Expression, j + 1);
        ppc_ld(ctx, PPC_T0, PPC_SP, 16);
        if (esize != 1) {
            ppc_li64(ctx, PPC_T1, (uint64_t)esize);
            ppc_mulld(ctx, PPC_T0, PPC_T0, PPC_T1);
        }
        ppc_ld(ctx, PPC_T1, PPC_SP, 0);
        ppc_add(ctx, PPC_T0, PPC_T1, PPC_T0);
        if (j != 0) {
            ppc_addi(ctx, PPC_T0, PPC_T0, j * esize);
        }
        ppc_push_reg(ctx, PPC_T0);
        if (is_aggregate(elem->kind)) {
            ppc_emit_expr(ctx, item);
            ppc_pop_a1(ctx);
            ppc_emit_copy_bytes(ctx, PPC_A1, PPC_A0, esize);
        } else {
            ppc_emit_expr(ctx, item);
            ppc_emit_cast(ctx, item->type, elem->kind);
            ppc_pop_a1(ctx);
            ppc_store_a1(ctx, elem->kind);
        }
    }
    ppc_pop_a0(ctx);
    ppc_pop_a1(ctx);
    ppc_sp_free(ctx, 16);
}
