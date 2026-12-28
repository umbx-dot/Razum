#include "verify/verify_internal.h"

#include <string.h>

static bool is_scalar_int(ValueType t) {
    return is_integer(t) || t == TYPE_BOOL;
}

void vcheck_ensures_on_return(VContext *ctx, const VState *s, const Expression *ret_val, int line) {
    const Function *fn = ctx->function;
    if (ctx->elide_mode || fn->ensures_clauses.count == 0 || s->unsat) {
        return;
    }
    VState post = *s;
    if (fn->return_type != TYPE_VOID && ret_val != NULL) {
        int ridx = vstate_find_result(&post);
        if (ridx < 0) {
            ridx = vstate_add_var(&post, NULL, "result", fn->return_type, false, false);
            if (ridx >= 0) { post.vars[ridx].is_result = true; }
        }
        vstate_assign_expr(&post, ridx, ret_val);
    }
    int lin_v = -1;
    int64_t lin_off = 0;
    bool linear_ret = ret_val != NULL && vextract_linear(&post, ret_val, &lin_v, &lin_off);
    for (int i = 0; i < fn->ensures_clauses.count; i++) {
        const Expression *ens = LIST_AT(fn->ensures_clauses, Expression, i);
        char desc[160] = {0};
        char ce[256] = {0};
        vexpr_text(ens, desc, sizeof desc);
        VStatus st = vprove_cond(&post, ens, ce, sizeof ce);
        if (st == V_DISPROVED && ret_val != NULL && !linear_ret) {
            VState neg = post;
            vstate_assume_cond(&neg, ens, false);
            int64_t vals[V_MAX_VARS] = {0};
            int64_t rv = 0, ev = 1;
            bool ov1 = false, ov2 = false;
            int ridx = vstate_find_result(&neg);
            if (ridx >= 0 && vstate_solve_model(&neg, vals) &&
                veval_concrete(&neg, vals, ret_val, &rv, &ov1)) {
                vals[ridx] = ov1 ? INT64_MIN : rv;
                if (!veval_concrete(&neg, vals, ens, &ev, &ov2) || ov2 || ev != 0) {
                    st = V_UNKNOWN;
                    ce[0] = '\0';
                }
            }
        }
        vrecord(ctx, "ensures", desc, line > 0 ? line : ens->line, st, ce);
    }
}

void vcheck_call_contracts(VContext *ctx, VState *s, const Expression *call, int dst_idx) {
    if (call == NULL || call->kind != EXPRESSION_CALL) {
        return;
    }
    if (call->call.name != NULL && strcmp(call->call.name, "assert") == 0 && call->call.arguments.count == 1) {
        const Expression *arg = LIST_AT(call->call.arguments, Expression, 0);
        if (!ctx->elide_mode) {
            char desc[160] = {0};
            char ce[256] = {0};
            vexpr_text(arg, desc, sizeof desc);
            vrecord(ctx, "assert", desc, call->line, vprove_cond(s, arg, ce, sizeof ce), ce);
        }
        vstate_assume_cond(s, arg, true);
        return;
    }
    const Function *callee = call->call.target;
    if (callee == NULL || (callee->requires_clauses.count == 0 && callee->ensures_clauses.count == 0)) {
        return;
    }
    VState call_state = *s;
    for (int i = 0; i < callee->parameters.count && i < call->call.arguments.count; i++) {
        const Parameter *p = LIST_AT(callee->parameters, Parameter, i);
        if (p->symbol != NULL && is_scalar_int(p->type)) {
            int pidx = vstate_add_var(&call_state, p->symbol, p->name, p->type, false, false);
            vstate_assign_expr(&call_state, pidx, LIST_AT(call->call.arguments, Expression, i));
        }
    }
    bool reqs_ok = true;
    for (int i = 0; i < callee->requires_clauses.count; i++) {
        const Expression *req = LIST_AT(callee->requires_clauses, Expression, i);
        if (ctx->elide_mode) {
            if (!vprove_fast(&call_state, req)) { reqs_ok = false; break; }
        } else {
            char desc[160] = {0};
            char ce[256] = {0};
            vexpr_text(req, desc, sizeof desc);
            vrecord(ctx, "requires", desc, call->line, vprove_cond(&call_state, req, ce, sizeof ce), ce);
        }
    }
    if (dst_idx >= 0 && callee->ensures_clauses.count > 0 &&
        (!ctx->elide_mode || (reqs_ok && vcallee_is_proved(ctx, callee)))) {
        int ridx = vstate_add_var(&call_state, NULL, "result", callee->return_type, false, false);
        if (ridx >= 0) {
            call_state.vars[ridx].is_result = true;
            for (int i = 0; i < callee->ensures_clauses.count; i++) {
                vstate_assume_cond(&call_state, LIST_AT(callee->ensures_clauses, Expression, i), true);
            }
            vstate_kill_var(s, dst_idx);
            vstate_set_bounds(s, dst_idx, call_state.vars[ridx].lo, call_state.vars[ridx].hi);
            for (int j = 0; j < s->count; j++) {
                if (call_state.diff[ridx][j] < V_INF) { vstate_add_diff(s, dst_idx, j, call_state.diff[ridx][j]); }
                if (call_state.diff[j][ridx] < V_INF) { vstate_add_diff(s, j, dst_idx, call_state.diff[j][ridx]); }
            }
            vstate_close(s);
        }
    }
}
