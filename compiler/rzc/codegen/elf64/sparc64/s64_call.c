#include "codegen/elf64/sparc64/s64_internal.h"

static bool s64_call_dispatch(S64Ctx *ctx, const Expression *expr, bool indirect,
                              const Function *target, const Shape *ret_shape,
                              int32_t dst_off, bool dst_is_ptr) {
    PointerList params = indirect ? expr->call.callee->shape->parameters : target->parameters;
    int argc = expr->call.arguments.count;
    bool has_sret = s64_is_sret(ret_shape);
    int locs[64];
    int slot_is_fp[64];
    int slots = 0;
    int ireg = has_sret ? S_O1 : S_O0;
    int freg = 0;
    int stacked = 0;
    for (int i = 0; i < argc && slots < 62; i++) {
        const Shape *ps = indirect ? LIST_AT(params, Shape, i) : LIST_AT(params, Parameter, i)->shape;
        int w = s64_is_slice(ps) ? 2 : 1;
        bool fp = !s64_is_slice(ps) && is_floating(ps->kind);
        for (int k = 0; k < w; k++) {
            slot_is_fp[slots] = fp ? 1 : 0;
            if (fp && freg < 8) { locs[slots] = freg * 2; freg++; }
            else if (!fp && ireg <= S_O5) { locs[slots] = ireg++; }
            else { locs[slots] = -1 - stacked++; }
            slots++;
        }
    }
    int32_t out_bytes = stacked > 0 ? s64_align16(176 + stacked * 8) : 0;
    if (out_bytes > 0) {
        s64_li64(ctx, S_G2, (uint64_t)out_bytes);
        s64_alu_r(ctx, 0x04u, S_SP, S_SP, S_G2);
    }
    int32_t saved_cursor = ctx->sret_cursor;
    int pushed = 0;
    for (int i = 0; i < argc; i++) {
        const Expression *arg = LIST_AT(expr->call.arguments, Expression, i);
        const Shape *ps = indirect ? LIST_AT(params, Shape, i) : LIST_AT(params, Parameter, i)->shape;
        if (s64_is_slice(ps)) {
            s64_emit_slice_value(ctx, arg);
            s64_push(ctx, S_O0);
            s64_push(ctx, S_O1);
            pushed += 2;
        } else if ((ps->kind == TYPE_STRUCT && arg->type != TYPE_POINTER) ||
                   (ps->kind == TYPE_ARRAY && ps->count >= 0)) {
            s64_emit_addr(ctx, arg);
            s64_push(ctx, S_O0);
            pushed++;
        } else if (is_floating(ps->kind)) {
            s64_emit_expr(ctx, arg);
            s64_emit_cast(ctx, arg->type, ps->kind);
            s64_push_f0(ctx);
            pushed++;
        } else {
            s64_emit_expr(ctx, arg);
            s64_emit_cast(ctx, arg->type, ps->kind);
            s64_push(ctx, S_O0);
            pushed++;
        }
    }
    ctx->sret_cursor = saved_cursor;
    int32_t tmp_bytes = pushed * 16;
    for (int s = 0; s < slots && s < pushed; s++) {
        if (locs[s] < 0) {
            int32_t off = (pushed - 1 - s) * 16;
            int32_t d = tmp_bytes + 176 + (-locs[s] - 1) * 8;
            s64_sp_addr(ctx, S_G2, off);
            s64_ldx(ctx, S_G3, S_G2, 0);
            s64_sp_addr(ctx, S_G2, d);
            s64_stx(ctx, S_G3, S_G2, 0);
        }
    }
    if (indirect) {
        s64_emit_expr(ctx, expr->call.callee);
        s64_mov(ctx, S_G1, S_O0);
    }
    for (int s = 0; s < slots && s < pushed; s++) {
        if (locs[s] >= 0) {
            int32_t off = (pushed - 1 - s) * 16;
            s64_sp_addr(ctx, S_G2, off);
            if (slot_is_fp[s]) { s64_ldd(ctx, (uint8_t)locs[s], S_G2, 0); }
            else { s64_ldx(ctx, (uint8_t)locs[s], S_G2, 0); }
        }
    }
    if (tmp_bytes > 0) {
        s64_li64(ctx, S_G2, (uint64_t)tmp_bytes);
        s64_alu_r(ctx, 0x00u, S_SP, S_SP, S_G2);
    }
    if (has_sret) {
        if (dst_is_ptr) { s64_ld_fp(ctx, S_O0, dst_off); }
        else { s64_sub_fp(ctx, S_O0, dst_off); }
    }
    if (indirect) {
        s64_jmpl_reg(ctx, S_G1, S_O7);
    } else {
        int lbl = s64_find_fn_label(ctx, target);
        if (lbl < 0) { ctx->has_error = true; return false; }
        s64_call(ctx, lbl);
    }
    if (out_bytes > 0) {
        s64_li64(ctx, S_G2, (uint64_t)out_bytes);
        s64_alu_r(ctx, 0x00u, S_SP, S_SP, S_G2);
    }
    return true;
}

bool s64_emit_call_into(S64Ctx *ctx, const Expression *expr, int32_t dst_off, bool dst_is_ptr) {
    if (expr->call.callee != NULL) {
        const Shape *ret = expr->call.callee->shape != NULL ? expr->call.callee->shape->result : NULL;
        return s64_call_dispatch(ctx, expr, true, NULL, ret, dst_off, dst_is_ptr);
    }
    const Function *target = expr->call.target;
    if (target == NULL) { ctx->has_error = true; return false; }
    return s64_call_dispatch(ctx, expr, false, target, target->return_shape, dst_off, dst_is_ptr);
}

void s64_emit_call(S64Ctx *ctx, const Expression *expr) {
    if (expr->call.is_slice || expr->call.shrinks_array) { s64_emit_slice_call(ctx, expr); return; }
    if (expr->call.is_append) { s64_emit_append_call(ctx, expr); return; }
    if (expr->call.map_keys != NULL) { s64_emit_map_lookup(ctx, expr); return; }
    if (s64_emit_call_io(ctx, expr) || s64_emit_call_fs(ctx, expr) ||
        s64_emit_call_atomic(ctx, expr) || s64_emit_call_sys(ctx, expr)) {
        return;
    }
    s64_emit_call_into(ctx, expr, 0, false);
}
