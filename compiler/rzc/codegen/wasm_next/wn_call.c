#include "codegen/wasm_next/wn_internal.h"

#include <string.h>

#include "lexing/token.h"

void wn_emit_slice_call(WnCtx *ctx, TextBuffer *c, const Expression *expr) {
    bool shrink = expr->call.shrinks_array;
    const Expression *base = LIST_AT(expr->call.arguments, Expression, 0);
    const Expression *cnt = LIST_AT(expr->call.arguments, Expression, shrink ? 1 : 2);
    int32_t esize = expr->shape != NULL && expr->shape->element != NULL ? shape_size(expr->shape->element) : 1;
    uint32_t ptr_l = wn_alloc_local(ctx, wn_ptr_t(ctx)), len_l = wn_alloc_local(ctx, WN_I64);
    uint32_t start_l = wn_alloc_local(ctx, WN_I64);
    wn_emit_slice(ctx, c, base); wn_set(c, len_l); wn_set(c, ptr_l);
    if (!shrink) {
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 1));
        wn_emit_cast(ctx, c, LIST_AT(expr->call.arguments, Expression, 1)->type, TYPE_LONG);
        wn_set(c, start_l);
    }
    wn_emit_expr(ctx, c, cnt);
    wn_emit_cast(ctx, c, cnt->type, TYPE_LONG);
    wn_set(c, len_l);
    wn_get(c, ptr_l);
    if (!shrink) {
        wn_get(c, start_l);
        if (!ctx->is_wasm64) { wn_byte(c, 0xA7); }
        if (esize != 1) { wn_ptr_const(ctx, c, esize); wn_ptr_op(ctx, c, 0x6C, 0x7E); }
        wn_ptr_op(ctx, c, 0x6A, 0x7C);
    }
    wn_get(c, len_l);
}

void wn_emit_append_call(WnCtx *ctx, TextBuffer *c, const Expression *expr) {
    const Expression *base = LIST_AT(expr->call.arguments, Expression, 0);
    const Shape *elem = expr->shape->element;
    int32_t esize = shape_size(elem);
    int added = expr->call.arguments.count - 1;
    uint32_t op_l = wn_alloc_local(ctx, wn_ptr_t(ctx));
    uint32_t ol_l = wn_alloc_local(ctx, WN_I64);
    uint32_t np_l = wn_alloc_local(ctx, wn_ptr_t(ctx));
    uint32_t nl_l = wn_alloc_local(ctx, WN_I64);
    wn_emit_slice(ctx, c, base);
    wn_set(c, ol_l);
    wn_set(c, op_l);
    wn_get(c, ol_l); wn_i64_const(c, added); wn_byte(c, 0x7C); wn_tee(c, nl_l);
    if (!ctx->is_wasm64) { wn_byte(c, 0xA7); }
    if (esize != 1) { wn_ptr_const(ctx, c, esize); wn_ptr_op(ctx, c, 0x6C, 0x7E); }
    wn_call_rt(ctx, c, WN_RT_ALLOC);
    wn_tee(c, np_l);
    wn_get(c, op_l);
    wn_get(c, ol_l);
    if (esize != 1) { wn_i64_const(c, esize); wn_byte(c, 0x7E); }
    wn_call_rt(ctx, c, WN_RT_MEMCPY);
    for (int j = 0; j < added; j++) {
        const Expression *item = LIST_AT(expr->call.arguments, Expression, j + 1);
        wn_get(c, np_l);
        wn_get(c, ol_l);
        if (!ctx->is_wasm64) { wn_byte(c, 0xA7); }
        if (esize != 1) { wn_ptr_const(ctx, c, esize); wn_ptr_op(ctx, c, 0x6C, 0x7E); }
        wn_ptr_op(ctx, c, 0x6A, 0x7C);
        if (j != 0) { wn_ptr_const(ctx, c, (int64_t)j * esize); wn_ptr_op(ctx, c, 0x6A, 0x7C); }
        if (is_aggregate(elem->kind)) {
            uint32_t dl = wn_alloc_local(ctx, wn_ptr_t(ctx));
            uint32_t sl = wn_alloc_local(ctx, wn_ptr_t(ctx));
            wn_set(c, dl);
            wn_emit_expr(ctx, c, item);
            wn_set(c, sl);
            wn_emit_copy_bytes(ctx, c, dl, sl, esize);
        } else {
            wn_emit_expr(ctx, c, item);
            wn_emit_cast(ctx, c, item->type, elem->kind);
            wn_emit_store(ctx, c, elem->kind, 0);
        }
    }
    wn_get(c, np_l);
    wn_get(c, nl_l);
}

void wn_emit_map_lookup(WnCtx *ctx, TextBuffer *c, const Expression *expr) {
    const PointerList *keys = expr->call.map_keys;
    const Expression *val = LIST_AT(expr->call.arguments, Expression, 0);
    if (val->kind == EXPRESSION_STRING) {
        int idx = -1;
        for (int i = 0; i < keys->count; i++) {
            const Token *k = LIST_AT(*keys, Token, i);
            if (k->string_length == val->string.length &&
                memcmp(k->string_value, val->string.bytes, k->string_length) == 0) {
                idx = i;
                break;
            }
        }
        wn_i64_const(c, expr->call.map_membership ? (idx >= 0 ? 1 : 0) : idx);
        wn_emit_cast(ctx, c, TYPE_LONG, expr->type);
        return;
    }
    uint32_t pl = wn_alloc_local(ctx, wn_ptr_t(ctx));
    uint32_t ll = wn_alloc_local(ctx, WN_I64);
    uint32_t rl = wn_alloc_local(ctx, WN_I64);
    wn_i64_const(c, expr->call.map_membership ? 0 : -1); wn_set(c, rl);
    if (wn_is_slice(val->shape)) {
        wn_emit_slice(ctx, c, val); wn_set(c, ll); wn_set(c, pl);
    } else if (val->type == TYPE_CHAR) {
        uint32_t cl = wn_alloc_local(ctx, WN_I32);
        wn_emit_expr(ctx, c, val); wn_set(c, cl);
        for (int i = 0; i < keys->count; i++) {
            const Token *k = LIST_AT(*keys, Token, i);
            if (k->string_length != 1) { continue; }
            wn_get(c, cl); wn_i32_const(c, (unsigned char)k->string_value[0]); wn_byte(c, 0x46);
            wn_byte(c, 0x04); wn_byte(c, WN_VOID);
            wn_i64_const(c, expr->call.map_membership ? 1 : i); wn_set(c, rl);
            wn_byte(c, 0x0B);
        }
        wn_get(c, rl); wn_emit_cast(ctx, c, TYPE_LONG, expr->type);
        return;
    } else {
        wn_emit_expr(ctx, c, val); wn_tee(c, pl);
        wn_get(c, pl); wn_call_rt(ctx, c, WN_RT_STRLEN); wn_set(c, ll);
    }
    for (int i = 0; i < keys->count; i++) {
        const Token *k = LIST_AT(*keys, Token, i);
        uint32_t ka = wn_add_cstr(ctx, k->string_value, k->string_length);
        wn_get(c, pl); wn_ptr_op(ctx, c, 0x45, 0x50); wn_byte(c, 0x45);
        wn_get(c, ll); wn_i64_const(c, (int64_t)k->string_length); wn_byte(c, 0x51);
        wn_byte(c, 0x71);
        wn_byte(c, 0x04); wn_byte(c, WN_VOID);
        wn_get(c, pl); wn_ptr_const(ctx, c, (int64_t)ka); wn_call_rt(ctx, c, WN_RT_STRCMP); wn_byte(c, 0x45);
        wn_byte(c, 0x04); wn_byte(c, WN_VOID);
        wn_i64_const(c, expr->call.map_membership ? 1 : i); wn_set(c, rl);
        wn_byte(c, 0x0B); wn_byte(c, 0x0B);
    }
    wn_get(c, rl);
    wn_emit_cast(ctx, c, TYPE_LONG, expr->type);
}

static void push_call_args(WnCtx *ctx, TextBuffer *c, const Expression *expr, bool indirect,
                           const Function *target, const Shape *ret_shape,
                           int32_t dst_off, bool dst_is_ptr, WnSig *sig) {
    uint8_t P = wn_ptr_t(ctx);
    sig->param_count = 0;
    sig->ret_count = 0;
    bool sret = wn_is_sret(ret_shape);
    if (sret) {
        if (dst_is_ptr) { wn_get(c, ctx->sret_local); }
        else {
            wn_get(c, ctx->frame_base_local);
            if (dst_off != 0) { wn_ptr_const(ctx, c, dst_off); wn_ptr_op(ctx, c, 0x6A, 0x7C); }
        }
        sig->params[sig->param_count++] = P;
    }
    PointerList params = indirect ? expr->call.callee->shape->parameters : target->parameters;
    for (int i = 0; i < expr->call.arguments.count; i++) {
        const Expression *arg = LIST_AT(expr->call.arguments, Expression, i);
        const Shape *ps = indirect ? LIST_AT(params, Shape, i) : LIST_AT(params, Parameter, i)->shape;
        if (wn_is_slice(ps)) {
            wn_emit_slice(ctx, c, arg);
            sig->params[sig->param_count++] = P;
            sig->params[sig->param_count++] = WN_I64;
        } else if ((ps->kind == TYPE_STRUCT && arg->type != TYPE_POINTER) ||
                   (ps->kind == TYPE_ARRAY && ps->count >= 0)) {
            wn_emit_addr(ctx, c, arg);
            sig->params[sig->param_count++] = P;
        } else {
            wn_emit_expr(ctx, c, arg);
            wn_emit_cast(ctx, c, arg->type, ps->kind);
            sig->params[sig->param_count++] = wn_val_t(ctx, ps->kind);
        }
    }
    if (!sret && ret_shape != NULL && ret_shape->kind != TYPE_VOID) {
        if (wn_is_slice(ret_shape)) { sig->rets[sig->ret_count++] = P; sig->rets[sig->ret_count++] = WN_I64; }
        else { sig->rets[sig->ret_count++] = wn_val_t(ctx, ret_shape->kind); }
    }
}

bool wn_emit_call_into(WnCtx *ctx, TextBuffer *c, const Expression *expr, int32_t dst_off, bool dst_is_ptr) {
    WnSig sig = {0};
    if (expr->call.callee != NULL) {
        const Shape *ret = expr->call.callee->shape != NULL ? expr->call.callee->shape->result : NULL;
        push_call_args(ctx, c, expr, true, NULL, ret, dst_off, dst_is_ptr, &sig);
        wn_emit_expr(ctx, c, expr->call.callee);
        if (ctx->is_wasm64) { wn_byte(c, 0xA7); }
        wn_byte(c, 0x11); wn_u32(c, wn_intern_sig(ctx, &sig)); wn_u32(c, 0);
        return true;
    }
    const Function *target = expr->call.target;
    if (target == NULL) { ctx->has_error = true; return false; }
    int fidx = wn_find_func_index(ctx, target);
    if (fidx < 0) { ctx->has_error = true; return false; }
    push_call_args(ctx, c, expr, false, target, target->return_shape, dst_off, dst_is_ptr, &sig);
    wn_byte(c, 0x10); wn_u32(c, (uint32_t)fidx); return true;
}

void wn_emit_call(WnCtx *ctx, TextBuffer *c, const Expression *expr) {
    if (expr->call.is_slice || expr->call.shrinks_array) { wn_emit_slice_call(ctx, c, expr); return; }
    if (expr->call.is_append) { wn_emit_append_call(ctx, c, expr); return; }
    if (expr->call.map_keys != NULL) { wn_emit_map_lookup(ctx, c, expr); return; }
    if (wn_emit_builtin(ctx, c, expr) || wn_emit_builtin_lib(ctx, c, expr)) { return; }
    wn_emit_call_into(ctx, c, expr, 0, false);
}
