#include "codegen/elf64/loong64/la64_internal.h"

#include <string.h>

#include "lexing/token.h"

void la64_emit_map_lookup(LA64Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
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
        la64_li64(c, 4, (uint64_t)(expr->call.map_membership ? (found ? 1 : 0) : found_idx));
        return;
    }
    int l_done = la64_new_label(ctx);
    int l_miss = la64_new_label(ctx);
    if (la64_is_slice(val->shape)) {
        la64_emit_slice_value(ctx, val);
    } else {
        la64_emit_expr(ctx, val);
        if (val->type == TYPE_STRING) {
            la64_b4(c, 0x5C000880u);
            la64_b(ctx, l_miss);
            la64_push_a0(c);
            la64_bl(ctx, ctx->rt_strlen);
            la64_b4(c, 0x00150085u);
            la64_pop_a0(c);
        }
    }
    if (val->type == TYPE_CHAR) {
        for (int i = 0; i < keys->count; i++) {
            const Token *k = LIST_AT(*keys, Token, i);
            if (k->string_length != 1) { continue; }
            int l_next = la64_new_label(ctx);
            la64_li64(c, 12, (uint64_t)(unsigned char)k->string_value[0]);
            la64_b4(c, 0x5800088Cu);
            la64_b(ctx, l_next);
            la64_li64(c, 4, (uint64_t)(expr->call.map_membership ? 1 : i));
            la64_b(ctx, l_done);
            la64_bind_label(ctx, l_next);
        }
    } else {
        la64_push_a0(c);
        la64_push_reg(c, 5);
        for (int i = 0; i < keys->count; i++) {
            const Token *k = LIST_AT(*keys, Token, i);
            int l_next = la64_new_label(ctx);
            la64_b4(c, 0x28C02064u);
            la64_b4(c, 0x28C00065u);
            la64_adr_rodata(ctx, 6, la64_add_cstr(ctx, k->string_value, k->string_length));
            la64_li64(c, 7, (uint64_t)k->string_length);
            la64_b4(c, 0x580008A7u);
            la64_b(ctx, l_next);
            la64_push_reg(c, 5);
            la64_b4(c, 0x001500C5u);
            la64_bl(ctx, ctx->rt_strcmp);
            la64_b4(c, 0x02C04063u);
            la64_b4(c, 0x58000880u);
            la64_b(ctx, l_next);
            la64_b4(c, 0x02C04063u);
            la64_li64(c, 4, (uint64_t)(expr->call.map_membership ? 1 : i));
            la64_b(ctx, l_done);
            la64_bind_label(ctx, l_next);
        }
        la64_b4(c, 0x02C04063u);
    }
    la64_bind_label(ctx, l_miss);
    la64_li64(c, 4, expr->call.map_membership ? 0ULL : (uint64_t)-1);
    la64_bind_label(ctx, l_done);
}

void la64_emit_slice_call(LA64Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    bool shrink = expr->call.shrinks_array;
    const Expression *base = LIST_AT(expr->call.arguments, Expression, 0);
    const Expression *cnt = LIST_AT(expr->call.arguments, Expression, shrink ? 1 : 2);
    int32_t esize = expr->shape != NULL && expr->shape->element != NULL ? shape_size(expr->shape->element) : 1;
    if (!shrink) {
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        la64_push_a0(c);
    }
    la64_emit_expr(ctx, cnt);
    la64_push_a0(c);
    la64_emit_slice_value(ctx, base);
    la64_pop_a1(c);
    if (!shrink) {
        la64_pop_reg(c, 12);
        if (esize != 1) {
            la64_li64(c, 13, (uint64_t)esize);
            la64_b4(c, 0x001DB58Cu);
        }
        la64_b4(c, 0x0010B084u);
    }
}

void la64_emit_append_call(LA64Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    const Expression *base = LIST_AT(expr->call.arguments, Expression, 0);
    const Shape *elem = expr->shape->element;
    int32_t esize = shape_size(elem);
    int added = expr->call.arguments.count - 1;
    la64_emit_slice_value(ctx, base);
    la64_push_a0(c);
    la64_push_reg(c, 5);
    la64_li64(c, 12, (uint64_t)added);
    la64_b4(c, 0x0010B0A4u);
    la64_push_a0(c);
    if (esize != 1) {
        la64_li64(c, 12, (uint64_t)esize);
        la64_b4(c, 0x001DB084u);
    }
    la64_bl(ctx, ctx->rt_alloc);
    la64_push_a0(c);
    la64_b4(c, 0x28C06065u);
    la64_b4(c, 0x28C04066u);
    if (esize != 1) {
        la64_li64(c, 12, (uint64_t)esize);
        la64_b4(c, 0x001DB0C6u);
    }
    la64_bl(ctx, ctx->rt_memcpy);
    for (int j = 0; j < added; j++) {
        const Expression *item = LIST_AT(expr->call.arguments, Expression, j + 1);
        la64_b4(c, 0x28C0406Du);
        if (esize != 1) {
            la64_li64(c, 12, (uint64_t)esize);
            la64_b4(c, 0x001DB5ADu);
        }
        la64_b4(c, 0x28C0006Cu);
        la64_b4(c, 0x0010B18Du);
        if (j != 0) {
            la64_li64(c, 12, (uint64_t)(j * esize));
            la64_b4(c, 0x0010B1ADu);
        }
        la64_push_reg(c, 13);
        if (is_aggregate(elem->kind)) {
            la64_emit_expr(ctx, item);
            la64_pop_a1(c);
            la64_emit_copy_bytes(ctx, 5, 4, esize);
        } else {
            la64_emit_expr(ctx, item);
            la64_emit_cast(ctx, item->type, elem->kind);
            la64_pop_a1(c);
            la64_store_a1(c, elem->kind);
        }
    }
    la64_pop_a0(c);
    la64_pop_a1(c);
    la64_b4(c, 0x02C08063u);
}
