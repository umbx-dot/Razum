#include "codegen/elf64/ppc64/ppc_internal.h"

static bool ppc_call_dispatch(PPCCtx *ctx, const Expression *expr, bool indirect,
                              const Function *target, const Shape *ret_shape,
                              int32_t dst_off, bool dst_is_ptr) {
    PointerList params = indirect ? expr->call.callee->shape->parameters : target->parameters;
    int argc = expr->call.arguments.count;
    bool has_sret = ppc_is_sret(ret_shape);
    int locs[64];
    int slot_is_fp[64];
    int slots = 0;
    int ireg = has_sret ? 4 : 3;
    int freg = 1;
    int stacked = 0;
    for (int i = 0; i < argc && slots < 62; i++) {
        const Shape *ps = indirect ? LIST_AT(params, Shape, i) : LIST_AT(params, Parameter, i)->shape;
        int w = ppc_is_slice(ps) ? 2 : 1;
        bool fp = !ppc_is_slice(ps) && is_floating(ps->kind);
        for (int k = 0; k < w; k++) {
            slot_is_fp[slots] = fp ? 1 : 0;
            if (fp && freg <= 8) { locs[slots] = freg++; }
            else if (!fp && ireg <= 10) { locs[slots] = ireg++; }
            else { locs[slots] = -1 - stacked++; }
            slots++;
        }
    }
    int32_t out_bytes = stacked > 0 ? ppc_align16(96 + stacked * 8) : 0;
    ppc_sp_alloc(ctx, out_bytes);
    int32_t saved_cursor = ctx->sret_cursor;
    int pushed = 0;
    for (int i = 0; i < argc; i++) {
        const Expression *arg = LIST_AT(expr->call.arguments, Expression, i);
        const Shape *ps = indirect ? LIST_AT(params, Shape, i) : LIST_AT(params, Parameter, i)->shape;
        if (ppc_is_slice(ps)) {
            ppc_emit_slice_value(ctx, arg);
            ppc_push_a0(ctx);
            ppc_push_reg(ctx, PPC_A1);
            pushed += 2;
        } else if ((ps->kind == TYPE_STRUCT && arg->type != TYPE_POINTER) ||
                   (ps->kind == TYPE_ARRAY && ps->count >= 0)) {
            ppc_emit_addr(ctx, arg);
            ppc_push_a0(ctx);
            pushed++;
        } else if (is_floating(ps->kind)) {
            ppc_emit_expr(ctx, arg);
            ppc_emit_cast(ctx, arg->type, ps->kind);
            ppc_push_f1(ctx);
            pushed++;
        } else {
            ppc_emit_expr(ctx, arg);
            ppc_emit_cast(ctx, arg->type, ps->kind);
            ppc_push_a0(ctx);
            pushed++;
        }
    }
    ctx->sret_cursor = saved_cursor;
    int32_t tmp_bytes = pushed * 8;
    for (int s = 0; s < slots && s < pushed; s++) {
        int32_t off = (pushed - 1 - s) * 8;
        if (locs[s] < 0) {
            int32_t d = tmp_bytes + 96 + (-locs[s] - 1) * 8;
            ppc_ld(ctx, PPC_T0, PPC_SP, off);
            ppc_std(ctx, PPC_T0, PPC_SP, d);
        }
    }
    if (indirect) {
        ppc_emit_expr(ctx, expr->call.callee);
        ppc_mr(ctx, PPC_T1, PPC_A0);
        ppc_emit(ctx, (31u << 26) | (PPC_T1 << 21) | 0x000903A6u);
    }
    for (int s = 0; s < slots && s < pushed; s++) {
        if (locs[s] >= 0) {
            int32_t off = (pushed - 1 - s) * 8;
            if (slot_is_fp[s]) { ppc_lfd(ctx, (uint8_t)locs[s], PPC_SP, off); }
            else { ppc_ld(ctx, (uint8_t)locs[s], PPC_SP, off); }
        }
    }
    ppc_sp_free(ctx, tmp_bytes);
    if (has_sret) {
        if (dst_is_ptr) { ppc_ld_fp(ctx, PPC_A0, dst_off); }
        else { ppc_sub_fp(ctx, PPC_A0, dst_off); }
    }
    if (indirect) {
        ppc_emit(ctx, 0x4E800421u);
    } else {
        int lbl = ppc_find_fn_label(ctx, target);
        if (lbl < 0) {
            ctx->has_error = true;
            return false;
        }
        ppc_bl(ctx, lbl);
    }
    ppc_sp_free(ctx, out_bytes);
    return true;
}

bool ppc_emit_call_into(PPCCtx *ctx, const Expression *expr, int32_t dst_off, bool dst_is_ptr) {
    if (expr->call.callee != NULL) {
        const Shape *ret = expr->call.callee->shape != NULL ? expr->call.callee->shape->result : NULL;
        return ppc_call_dispatch(ctx, expr, true, NULL, ret, dst_off, dst_is_ptr);
    }
    const Function *target = expr->call.target;
    if (target == NULL) {
        ctx->has_error = true;
        return false;
    }
    return ppc_call_dispatch(ctx, expr, false, target, target->return_shape, dst_off, dst_is_ptr);
}

void ppc_emit_call(PPCCtx *ctx, const Expression *expr) {
    if (expr->call.is_slice || expr->call.shrinks_array) { ppc_emit_slice_call(ctx, expr); return; }
    if (expr->call.is_append) { ppc_emit_append_call(ctx, expr); return; }
    if (expr->call.map_keys != NULL) { ppc_emit_map_lookup(ctx, expr); return; }
    if (ppc_emit_call_io(ctx, expr) || ppc_emit_call_fs(ctx, expr) ||
        ppc_emit_call_atomic(ctx, expr) || ppc_emit_call_sys(ctx, expr)) {
        return;
    }
    ppc_emit_call_into(ctx, expr, 0, false);
}
