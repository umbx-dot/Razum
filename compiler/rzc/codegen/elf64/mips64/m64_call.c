#include "codegen/elf64/mips64/m64_internal.h"

static bool m64_call_dispatch(M64Ctx *ctx, const Expression *expr, bool indirect,
                              const Function *target, const Shape *ret_shape,
                              int32_t dst_off, bool dst_is_ptr) {
    PointerList params = indirect ? expr->call.callee->shape->parameters : target->parameters;
    int argc = expr->call.arguments.count;
    bool has_sret = m64_is_sret(ret_shape);
    int locs[64];
    int slot_is_fp[64];
    int slots = 0;
    int ireg = has_sret ? M_A1 : M_A0;
    int freg = 0;
    int stacked = 0;
    for (int i = 0; i < argc && slots < 62; i++) {
        const Shape *ps = indirect ? LIST_AT(params, Shape, i) : LIST_AT(params, Parameter, i)->shape;
        int w = m64_is_slice(ps) ? 2 : 1;
        bool fp = !m64_is_slice(ps) && is_floating(ps->kind);
        for (int k = 0; k < w; k++) {
            slot_is_fp[slots] = fp ? 1 : 0;
            if (fp && freg < 8) { locs[slots] = MF_ARG0 + freg++; }
            else if (!fp && ireg <= M_A7) { locs[slots] = ireg++; }
            else { locs[slots] = -1 - stacked++; }
            slots++;
        }
    }
    int32_t out_bytes = m64_align16(stacked * 8);
    if (out_bytes > 0) {
        m64_li64(ctx, M_AT, (uint64_t)out_bytes);
        m64_dsubu(ctx, M_SP, M_SP, M_AT);
    }
    int32_t saved_cursor = ctx->sret_cursor;
    int pushed = 0;
    for (int i = 0; i < argc; i++) {
        const Expression *arg = LIST_AT(expr->call.arguments, Expression, i);
        const Shape *ps = indirect ? LIST_AT(params, Shape, i) : LIST_AT(params, Parameter, i)->shape;
        if (m64_is_slice(ps)) {
            m64_emit_slice_value(ctx, arg);
            m64_push(ctx, M_V0);
            m64_push(ctx, M_V1);
            pushed += 2;
        } else if ((ps->kind == TYPE_STRUCT && arg->type != TYPE_POINTER) ||
                   (ps->kind == TYPE_ARRAY && ps->count >= 0)) {
            m64_emit_addr(ctx, arg);
            m64_push(ctx, M_V0);
            pushed++;
        } else if (is_floating(ps->kind)) {
            m64_emit_expr(ctx, arg);
            m64_emit_cast(ctx, arg->type, ps->kind);
            m64_push_f0(ctx);
            pushed++;
        } else {
            m64_emit_expr(ctx, arg);
            m64_emit_cast(ctx, arg->type, ps->kind);
            m64_push(ctx, M_V0);
            pushed++;
        }
    }
    ctx->sret_cursor = saved_cursor;
    int32_t tmp_bytes = pushed * 16;
    for (int s = 0; s < slots && s < pushed; s++) {
        if (locs[s] < 0) {
            int32_t off = (pushed - 1 - s) * 16;
            int32_t d = tmp_bytes + (-locs[s] - 1) * 8;
            m64_li64(ctx, M_AT, (uint64_t)off);
            m64_daddu(ctx, M_T0, M_SP, M_AT);
            m64_ld(ctx, M_T1, M_T0, 0);
            m64_li64(ctx, M_AT, (uint64_t)d);
            m64_daddu(ctx, M_T0, M_SP, M_AT);
            m64_sd(ctx, M_T1, M_T0, 0);
        }
    }
    if (indirect) {
        m64_emit_expr(ctx, expr->call.callee);
        m64_mov(ctx, M_T9, M_V0);
    }
    for (int s = 0; s < slots && s < pushed; s++) {
        if (locs[s] >= 0) {
            int32_t off = (pushed - 1 - s) * 16;
            m64_li64(ctx, M_AT, (uint64_t)off);
            m64_daddu(ctx, M_T0, M_SP, M_AT);
            if (slot_is_fp[s]) { m64_ldc1(ctx, (uint8_t)locs[s], M_T0, 0); }
            else { m64_ld(ctx, (uint8_t)locs[s], M_T0, 0); }
        }
    }
    if (tmp_bytes > 0) {
        m64_li64(ctx, M_AT, (uint64_t)tmp_bytes);
        m64_daddu(ctx, M_SP, M_SP, M_AT);
    }
    if (has_sret) {
        if (dst_is_ptr) { m64_ld_fp(ctx, M_A0, dst_off); }
        else { m64_sub_fp(ctx, M_A0, dst_off); }
    }
    if (indirect) {
        m64_jalr(ctx, M_T9);
    } else {
        int lbl = m64_find_fn_label(ctx, target);
        if (lbl < 0) { ctx->has_error = true; return false; }
        m64_jal(ctx, lbl);
    }
    if (out_bytes > 0) {
        m64_li64(ctx, M_AT, (uint64_t)out_bytes);
        m64_daddu(ctx, M_SP, M_SP, M_AT);
    }
    return true;
}

bool m64_emit_call_into(M64Ctx *ctx, const Expression *expr, int32_t dst_off, bool dst_is_ptr) {
    if (expr->call.callee != NULL) {
        const Shape *ret = expr->call.callee->shape != NULL ? expr->call.callee->shape->result : NULL;
        return m64_call_dispatch(ctx, expr, true, NULL, ret, dst_off, dst_is_ptr);
    }
    const Function *target = expr->call.target;
    if (target == NULL) { ctx->has_error = true; return false; }
    return m64_call_dispatch(ctx, expr, false, target, target->return_shape, dst_off, dst_is_ptr);
}

void m64_emit_call(M64Ctx *ctx, const Expression *expr) {
    if (expr->call.is_slice || expr->call.shrinks_array) { m64_emit_slice_call(ctx, expr); return; }
    if (expr->call.is_append) { m64_emit_append_call(ctx, expr); return; }
    if (expr->call.map_keys != NULL) { m64_emit_map_lookup(ctx, expr); return; }
    if (m64_emit_call_io(ctx, expr) || m64_emit_call_fs(ctx, expr) ||
        m64_emit_call_atomic(ctx, expr) || m64_emit_call_sys(ctx, expr)) {
        return;
    }
    m64_emit_call_into(ctx, expr, 0, false);
}
