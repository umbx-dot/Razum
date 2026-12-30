#include "codegen/elf64/sparc64/s64_internal.h"

#include <string.h>

#include "lexing/token.h"

void s64_emit_map_lookup(S64Ctx *ctx, const Expression *expr) {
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
        s64_li64(ctx, S_O0, (uint64_t)(expr->call.map_membership ? (found ? 1 : 0) : found_idx));
        return;
    }
    int l_done = s64_new_label(ctx), l_miss = s64_new_label(ctx);
    if (s64_is_slice(val->shape)) {
        s64_emit_slice_value(ctx, val);
    } else {
        s64_emit_expr(ctx, val);
        if (val->type == TYPE_STRING) {
            s64_bcond_zero(ctx, true, l_miss);
            s64_push(ctx, S_O0);
            s64_call(ctx, ctx->rt_strlen);
            s64_mov(ctx, S_O1, S_O0);
            s64_pop(ctx, S_O0);
        }
    }
    if (val->type == TYPE_CHAR) {
        for (int i = 0; i < keys->count; i++) {
            const Token *k = LIST_AT(*keys, Token, i);
            if (k->string_length != 1) { continue; }
            int l_next = s64_new_label(ctx);
            s64_li64(ctx, S_G2, (uint64_t)(unsigned char)k->string_value[0]);
            s64_bcmp(ctx, 0x09u, S_O0, S_G2, l_next);
            s64_li64(ctx, S_O0, (uint64_t)(expr->call.map_membership ? 1 : i));
            s64_b(ctx, l_done);
            s64_bind_label(ctx, l_next);
        }
    } else {
        s64_push(ctx, S_O0);
        s64_push(ctx, S_O1);
        for (int i = 0; i < keys->count; i++) {
            const Token *k = LIST_AT(*keys, Token, i);
            int l_next = s64_new_label(ctx);
            s64_ldx(ctx, S_G2, S_SP, S64_BIAS);
            s64_li64(ctx, S_G3, (uint64_t)k->string_length);
            s64_bcmp(ctx, 0x09u, S_G2, S_G3, l_next);
            s64_ldx(ctx, S_O0, S_SP, S64_BIAS + 16);
            s64_adr_rodata(ctx, S_O1, s64_add_cstr(ctx, k->string_value, k->string_length));
            s64_call(ctx, ctx->rt_strcmp);
            s64_bcond_zero(ctx, false, l_next);
            s64_alu_i(ctx, 0x00u, S_SP, S_SP, 32);
            s64_li64(ctx, S_O0, (uint64_t)(expr->call.map_membership ? 1 : i));
            s64_b(ctx, l_done);
            s64_bind_label(ctx, l_next);
        }
        s64_alu_i(ctx, 0x00u, S_SP, S_SP, 32);
    }
    s64_bind_label(ctx, l_miss);
    s64_li64(ctx, S_O0, expr->call.map_membership ? 0ULL : (uint64_t)-1);
    s64_bind_label(ctx, l_done);
}

void s64_emit_slice_call(S64Ctx *ctx, const Expression *expr) {
    bool shrink = expr->call.shrinks_array;
    const Expression *base = LIST_AT(expr->call.arguments, Expression, 0);
    const Expression *cnt = LIST_AT(expr->call.arguments, Expression, shrink ? 1 : 2);
    int32_t esize = expr->shape != NULL && expr->shape->element != NULL ? shape_size(expr->shape->element) : 1;
    if (!shrink) {
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        s64_push(ctx, S_O0);
    }
    s64_emit_expr(ctx, cnt);
    s64_push(ctx, S_O0);
    s64_emit_slice_value(ctx, base);
    s64_pop(ctx, S_O1);
    if (!shrink) {
        s64_pop(ctx, S_G2);
        if (esize != 1) {
            s64_li64(ctx, S_G3, (uint64_t)esize);
            s64_alu_r(ctx, 0x09u, S_G2, S_G2, S_G3);
        }
        s64_alu_r(ctx, 0x00u, S_O0, S_O0, S_G2);
    }
}

void s64_emit_append_call(S64Ctx *ctx, const Expression *expr) {
    const Expression *base = LIST_AT(expr->call.arguments, Expression, 0);
    const Shape *elem = expr->shape->element;
    int32_t esize = shape_size(elem);
    int added = expr->call.arguments.count - 1;
    s64_emit_slice_value(ctx, base);
    s64_push(ctx, S_O0);
    s64_push(ctx, S_O1);
    s64_alu_i(ctx, 0x00u, S_O0, S_O1, (int16_t)added);
    s64_push(ctx, S_O0);
    if (esize != 1) {
        s64_li64(ctx, S_G2, (uint64_t)esize);
        s64_alu_r(ctx, 0x09u, S_O0, S_O0, S_G2);
    }
    s64_call(ctx, ctx->rt_alloc);
    s64_push(ctx, S_O0);
    s64_ldx(ctx, S_O1, S_SP, S64_BIAS + 48);
    s64_ldx(ctx, S_O2, S_SP, S64_BIAS + 32);
    if (esize != 1) {
        s64_li64(ctx, S_G2, (uint64_t)esize);
        s64_alu_r(ctx, 0x09u, S_O2, S_O2, S_G2);
    }
    s64_call(ctx, ctx->rt_memcpy);
    for (int j = 0; j < added; j++) {
        const Expression *item = LIST_AT(expr->call.arguments, Expression, j + 1);
        s64_ldx(ctx, S_G3, S_SP, S64_BIAS + 32);
        if (esize != 1) {
            s64_li64(ctx, S_G2, (uint64_t)esize);
            s64_alu_r(ctx, 0x09u, S_G3, S_G3, S_G2);
        }
        s64_ldx(ctx, S_G4, S_SP, S64_BIAS);
        s64_alu_r(ctx, 0x00u, S_G3, S_G4, S_G3);
        if (j != 0) {
            s64_li64(ctx, S_G2, (uint64_t)(j * esize));
            s64_alu_r(ctx, 0x00u, S_G3, S_G3, S_G2);
        }
        s64_push(ctx, S_G3);
        if (is_aggregate(elem->kind)) {
            s64_emit_expr(ctx, item);
            s64_pop(ctx, S_O1);
            s64_emit_copy_bytes(ctx, S_O1, S_O0, esize);
        } else {
            s64_emit_expr(ctx, item);
            s64_emit_cast(ctx, item->type, elem->kind);
            s64_pop(ctx, S_O1);
            s64_store_o1(ctx, elem->kind);
        }
    }
    s64_pop(ctx, S_O0);
    s64_pop(ctx, S_O1);
    s64_alu_i(ctx, 0x00u, S_SP, S_SP, 32);
}
