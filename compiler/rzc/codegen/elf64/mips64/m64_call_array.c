#include "codegen/elf64/mips64/m64_internal.h"

#include <string.h>

#include "lexing/token.h"

void m64_emit_map_lookup(M64Ctx *ctx, const Expression *expr) {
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
        m64_li64(ctx, M_V0, (uint64_t)(expr->call.map_membership ? (found ? 1 : 0) : found_idx));
        return;
    }
    int l_done = m64_new_label(ctx);
    int l_miss = m64_new_label(ctx);
    if (m64_is_slice(val->shape)) {
        m64_emit_slice_value(ctx, val);
    } else {
        m64_emit_expr(ctx, val);
        if (val->type == TYPE_STRING) {
            m64_bcond_zero(ctx, true, l_miss);
            m64_push(ctx, M_V0);
            m64_mov(ctx, M_A0, M_V0);
            m64_jal(ctx, ctx->rt_strlen);
            m64_mov(ctx, M_V1, M_V0);
            m64_pop(ctx, M_V0);
        }
    }
    if (val->type == TYPE_CHAR) {
        for (int i = 0; i < keys->count; i++) {
            const Token *k = LIST_AT(*keys, Token, i);
            if (k->string_length != 1) { continue; }
            int l_next = m64_new_label(ctx);
            m64_li64(ctx, M_T0, (uint64_t)(unsigned char)k->string_value[0]);
            m64_bcmp(ctx, 0x05u, M_V0, M_T0, l_next);
            m64_li64(ctx, M_V0, (uint64_t)(expr->call.map_membership ? 1 : i));
            m64_b(ctx, l_done);
            m64_bind_label(ctx, l_next);
        }
    } else {
        m64_push(ctx, M_V0);
        m64_push(ctx, M_V1);
        for (int i = 0; i < keys->count; i++) {
            const Token *k = LIST_AT(*keys, Token, i);
            int l_next = m64_new_label(ctx);
            m64_ld(ctx, M_T0, M_SP, 0);
            m64_li64(ctx, M_T1, (uint64_t)k->string_length);
            m64_bcmp(ctx, 0x05u, M_T0, M_T1, l_next);
            m64_ld(ctx, M_A0, M_SP, 16);
            m64_adr_rodata(ctx, M_A1, m64_add_cstr(ctx, k->string_value, k->string_length));
            m64_jal(ctx, ctx->rt_strcmp);
            m64_bcond_zero(ctx, false, l_next);
            m64_daddiu(ctx, M_SP, M_SP, 32);
            m64_li64(ctx, M_V0, (uint64_t)(expr->call.map_membership ? 1 : i));
            m64_b(ctx, l_done);
            m64_bind_label(ctx, l_next);
        }
        m64_daddiu(ctx, M_SP, M_SP, 32);
    }
    m64_bind_label(ctx, l_miss);
    m64_li64(ctx, M_V0, expr->call.map_membership ? 0ULL : (uint64_t)-1);
    m64_bind_label(ctx, l_done);
}

void m64_emit_slice_call(M64Ctx *ctx, const Expression *expr) {
    bool shrink = expr->call.shrinks_array;
    const Expression *base = LIST_AT(expr->call.arguments, Expression, 0);
    const Expression *cnt = LIST_AT(expr->call.arguments, Expression, shrink ? 1 : 2);
    int32_t esize = expr->shape != NULL && expr->shape->element != NULL ? shape_size(expr->shape->element) : 1;
    if (!shrink) {
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        m64_push(ctx, M_V0);
    }
    m64_emit_expr(ctx, cnt);
    m64_push(ctx, M_V0);
    m64_emit_slice_value(ctx, base);
    m64_pop(ctx, M_V1);
    if (!shrink) {
        m64_pop(ctx, M_T0);
        if (esize != 1) {
            m64_li64(ctx, M_T1, (uint64_t)esize);
            m64_r(ctx, M_T0, M_T1, 0, 0, 0x1Cu);
            m64_r(ctx, 0, 0, M_T0, 0, 0x12u);
        }
        m64_daddu(ctx, M_V0, M_V0, M_T0);
    }
}

void m64_emit_append_call(M64Ctx *ctx, const Expression *expr) {
    const Expression *base = LIST_AT(expr->call.arguments, Expression, 0);
    const Shape *elem = expr->shape->element;
    int32_t esize = shape_size(elem);
    int added = expr->call.arguments.count - 1;
    m64_emit_slice_value(ctx, base);
    m64_push(ctx, M_V0);
    m64_push(ctx, M_V1);
    m64_daddiu(ctx, M_A0, M_V1, (int16_t)added);
    m64_push(ctx, M_A0);
    if (esize != 1) {
        m64_li64(ctx, M_T0, (uint64_t)esize);
        m64_r(ctx, M_A0, M_T0, 0, 0, 0x1Cu);
        m64_r(ctx, 0, 0, M_A0, 0, 0x12u);
    }
    m64_jal(ctx, ctx->rt_alloc);
    m64_push(ctx, M_V0);
    m64_mov(ctx, M_A0, M_V0);
    m64_ld(ctx, M_A1, M_SP, 48);
    m64_ld(ctx, M_A2, M_SP, 32);
    if (esize != 1) {
        m64_li64(ctx, M_T0, (uint64_t)esize);
        m64_r(ctx, M_A2, M_T0, 0, 0, 0x1Cu);
        m64_r(ctx, 0, 0, M_A2, 0, 0x12u);
    }
    m64_jal(ctx, ctx->rt_memcpy);
    for (int j = 0; j < added; j++) {
        const Expression *item = LIST_AT(expr->call.arguments, Expression, j + 1);
        m64_ld(ctx, M_T1, M_SP, 32);
        if (esize != 1) {
            m64_li64(ctx, M_T0, (uint64_t)esize);
            m64_r(ctx, M_T1, M_T0, 0, 0, 0x1Cu);
            m64_r(ctx, 0, 0, M_T1, 0, 0x12u);
        }
        m64_ld(ctx, M_T2, M_SP, 0);
        m64_daddu(ctx, M_T1, M_T2, M_T1);
        if (j != 0) {
            m64_li64(ctx, M_T0, (uint64_t)(j * esize));
            m64_daddu(ctx, M_T1, M_T1, M_T0);
        }
        m64_push(ctx, M_T1);
        if (is_aggregate(elem->kind)) {
            m64_emit_expr(ctx, item);
            m64_pop(ctx, M_A1);
            m64_emit_copy_bytes(ctx, M_A1, M_V0, esize);
        } else {
            m64_emit_expr(ctx, item);
            m64_emit_cast(ctx, item->type, elem->kind);
            m64_pop(ctx, M_A1);
            m64_store_a1(ctx, elem->kind);
        }
    }
    m64_pop(ctx, M_V0);
    m64_pop(ctx, M_V1);
    m64_daddiu(ctx, M_SP, M_SP, 32);
}
