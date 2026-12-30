#include "codegen/elf64/loong64/la64_internal.h"

static bool la64_call_dispatch(LA64Ctx *ctx, const Expression *expr, bool indirect,
                               const Function *target, const Shape *ret_shape,
                               int32_t dst_off, bool dst_is_ptr) {
    TextBuffer *c = &ctx->code;
    PointerList params = indirect ? expr->call.callee->shape->parameters : target->parameters;
    int argc = expr->call.arguments.count;
    bool has_sret = la64_is_sret(ret_shape);
    int locs[64];
    int slot_is_fp[64];
    int slots = 0;
    int ireg = has_sret ? 5 : 4;
    int freg = 0;
    int stacked = 0;
    for (int i = 0; i < argc && slots < 62; i++) {
        const Shape *ps = indirect ? LIST_AT(params, Shape, i) : LIST_AT(params, Parameter, i)->shape;
        int w = la64_is_slice(ps) ? 2 : 1;
        bool fp = !la64_is_slice(ps) && is_floating(ps->kind);
        for (int k = 0; k < w; k++) {
            slot_is_fp[slots] = fp ? 1 : 0;
            if (fp && freg < 8) { locs[slots] = freg++; }
            else if (!fp && ireg <= 11) { locs[slots] = ireg++; }
            else { locs[slots] = -1 - stacked++; }
            slots++;
        }
    }
    int32_t out_bytes = la64_align16(stacked * 8);
    if (out_bytes > 0) {
        la64_li64(c, 12, (uint64_t)out_bytes);
        la64_b4(c, 0x0011B063u);
    }
    int32_t saved_cursor = ctx->sret_cursor;
    int pushed = 0;
    for (int i = 0; i < argc; i++) {
        const Expression *arg = LIST_AT(expr->call.arguments, Expression, i);
        const Shape *ps = indirect ? LIST_AT(params, Shape, i) : LIST_AT(params, Parameter, i)->shape;
        if (la64_is_slice(ps)) {
            la64_emit_slice_value(ctx, arg);
            la64_push_a0(c);
            la64_push_reg(c, 5);
            pushed += 2;
        } else if ((ps->kind == TYPE_STRUCT && arg->type != TYPE_POINTER) ||
                   (ps->kind == TYPE_ARRAY && ps->count >= 0)) {
            la64_emit_addr(ctx, arg);
            la64_push_a0(c);
            pushed++;
        } else if (is_floating(ps->kind)) {
            la64_emit_expr(ctx, arg);
            la64_emit_cast(ctx, arg->type, ps->kind);
            la64_push_f0(c);
            pushed++;
        } else {
            la64_emit_expr(ctx, arg);
            la64_emit_cast(ctx, arg->type, ps->kind);
            la64_push_a0(c);
            pushed++;
        }
    }
    ctx->sret_cursor = saved_cursor;
    int32_t tmp_bytes = pushed * 8;
    for (int s = 0; s < slots && s < pushed; s++) {
        int32_t off = (pushed - 1 - s) * 8;
        if (locs[s] < 0) {
            int32_t d = tmp_bytes + (-locs[s] - 1) * 8;
            la64_li64(c, 12, (uint64_t)off);
            la64_b4(c, 0x0010B06Du);
            la64_b4(c, 0x28C001AEu);
            la64_li64(c, 12, (uint64_t)d);
            la64_b4(c, 0x0010B06Du);
            la64_b4(c, 0x29C001AEu);
        }
    }
    if (indirect) {
        la64_emit_expr(ctx, expr->call.callee);
        la64_b4(c, 0x00150091u);
    }
    for (int s = 0; s < slots && s < pushed; s++) {
        if (locs[s] >= 0) {
            int32_t off = (pushed - 1 - s) * 8;
            la64_li64(c, 12, (uint64_t)off);
            la64_b4(c, 0x0010B06Du);
            if (slot_is_fp[s]) { la64_b4(c, 0x2B8001A0u | (uint32_t)locs[s]); }
            else { la64_b4(c, 0x28C001A0u | (uint32_t)locs[s]); }
        }
    }
    if (tmp_bytes > 0) {
        la64_li64(c, 12, (uint64_t)tmp_bytes);
        la64_b4(c, 0x0010B063u);
    }
    if (has_sret) {
        if (dst_is_ptr) { la64_ld_fp(c, 4, dst_off); }
        else { la64_sub_fp(c, 4, dst_off); }
    }
    if (indirect) {
        la64_b4(c, 0x4C000221u);
    } else {
        int lbl = la64_find_fn_label(ctx, target);
        if (lbl < 0) {
            ctx->has_error = true;
            return false;
        }
        la64_bl(ctx, lbl);
    }
    if (out_bytes > 0) {
        la64_li64(c, 12, (uint64_t)out_bytes);
        la64_b4(c, 0x0010B063u);
    }
    return true;
}

bool la64_emit_call_into(LA64Ctx *ctx, const Expression *expr, int32_t dst_off, bool dst_is_ptr) {
    if (expr->call.callee != NULL) {
        const Shape *ret = expr->call.callee->shape != NULL ? expr->call.callee->shape->result : NULL;
        return la64_call_dispatch(ctx, expr, true, NULL, ret, dst_off, dst_is_ptr);
    }
    const Function *target = expr->call.target;
    if (target == NULL) {
        ctx->has_error = true;
        return false;
    }
    return la64_call_dispatch(ctx, expr, false, target, target->return_shape, dst_off, dst_is_ptr);
}

void la64_emit_call(LA64Ctx *ctx, const Expression *expr) {
    if (expr->call.is_slice || expr->call.shrinks_array) { la64_emit_slice_call(ctx, expr); return; }
    if (expr->call.is_append) { la64_emit_append_call(ctx, expr); return; }
    if (expr->call.map_keys != NULL) { la64_emit_map_lookup(ctx, expr); return; }
    if (la64_emit_call_io(ctx, expr) || la64_emit_call_fs(ctx, expr) ||
        la64_emit_call_atomic(ctx, expr) || la64_emit_call_sys(ctx, expr)) {
        return;
    }
    la64_emit_call_into(ctx, expr, 0, false);
}
