#include "verify/verify_internal.h"
#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"
#endif

static Operator negate_cmp(Operator op) {
    switch (op) {
        case OP_EQUAL: return OP_NOT_EQUAL;
        case OP_NOT_EQUAL: return OP_EQUAL;
        case OP_LESS: return OP_GREATER_EQUAL;
        case OP_LESS_EQUAL: return OP_GREATER;
        case OP_GREATER: return OP_LESS_EQUAL;
        case OP_GREATER_EQUAL: return OP_LESS;
        default: return op;
    }
}

void vstate_assume_cond(VState *s, const Expression *expr, bool truth) {
    if (expr == NULL || s->unsat) {
        return;
    }
    if (expr->kind == EXPRESSION_UNARY && expr->unary.operator == OP_NOT) {
        vstate_assume_cond(s, expr->unary.operand, !truth);
        return;
    }
    if (expr->kind == EXPRESSION_INT && !expr->int_literal.too_large) {
        if ((expr->int_literal.value != 0) != truth) { s->unsat = true; }
        return;
    }
    if (expr->kind != EXPRESSION_BINARY) {
        return;
    }
    Operator op = expr->binary.operator;
    if (truth && op == OP_AND) {
        vstate_assume_cond(s, expr->binary.left, true);
        vstate_assume_cond(s, expr->binary.right, true);
        return;
    }
    if (!truth && op == OP_OR) {
        vstate_assume_cond(s, expr->binary.left, false);
        vstate_assume_cond(s, expr->binary.right, false);
        return;
    }
    if (!truth && (op == OP_EQUAL || op == OP_NOT_EQUAL || op == OP_LESS ||
                   op == OP_LESS_EQUAL || op == OP_GREATER || op == OP_GREATER_EQUAL)) {
        op = negate_cmp(op);
    }
    int lv = -1, rv = -1;
    int64_t loff = 0, roff = 0;
    bool llin = vextract_linear(s, expr->binary.left, &lv, &loff);
    bool rlin = vextract_linear(s, expr->binary.right, &rv, &roff);
    int64_t llo = 0, lhi = 0, rlo = 0, rhi = 0;
    bool ov1 = false, ov2 = false;
    bool li = veval_interval(s, expr->binary.left, &llo, &lhi, &ov1) && !ov1;
    bool ri = veval_interval(s, expr->binary.right, &rlo, &rhi, &ov2) && !ov2;
    if (llin && rlin) {
#ifdef RAZUM_NATIVE_FRONTEND
        int64_t lo[V_MAX_VARS];
        int64_t hi[V_MAX_VARS];
        for (int i = 0; i < s->count; i++) {
            lo[i] = s->vars[i].lo;
            hi[i] = s->vars[i].hi;
        }
        NativeVerifyRelAssumeRequest rreq = {
            .op = (int32_t)op,
            .truth = 1,
            .lv = (int32_t)lv,
            .rv = (int32_t)rv,
            .loff = loff,
            .roff = roff,
            .count = (int32_t)s->count,
            .stride = V_MAX_VARS,
            .inf = V_INF,
            .diff = &s->diff[0][0],
            .lo = lo,
            .hi = hi,
            .unsat = s->unsat ? 1 : 0,
        };
        int32_t rstatus = rzc_verify_assume_rel(&rreq);
        if (rstatus == 1 || rreq.unsat != 0) {
            s->unsat = true;
        } else if (rstatus == 0) {
            for (int i = 0; i < s->count; i++) {
                s->vars[i].lo = lo[i];
                s->vars[i].hi = hi[i];
            }
        }
#else
        vstate_close(s);
        int64_t d = 0, nd = 0, dm1 = 0, ndm1 = 0;
        if (v_sub_ok(roff, loff, &d) && v_sub_ok(0, d, &nd)) {
            if (op == OP_LESS && v_sub_ok(d, 1, &dm1)) { vstate_add_diff(s, lv, rv, dm1); }
            else if (op == OP_LESS_EQUAL) { vstate_add_diff(s, lv, rv, d); }
            else if (op == OP_GREATER && v_sub_ok(nd, 1, &ndm1)) { vstate_add_diff(s, rv, lv, ndm1); }
            else if (op == OP_GREATER_EQUAL) { vstate_add_diff(s, rv, lv, nd); }
            else if (op == OP_EQUAL) { vstate_add_diff(s, lv, rv, d); vstate_add_diff(s, rv, lv, nd); }
            else if (op == OP_NOT_EQUAL && s->diff[lv][rv] <= d && s->diff[rv][lv] <= nd) { s->unsat = true; }
        }
#endif
    } else if (llin && ri && rlo == rhi) {
        int64_t c = 0;
        if (v_sub_ok(rlo, loff, &c)) {
#ifdef RAZUM_NATIVE_FRONTEND
            NativeVerifyRefineRequest rreq = {
                .op = (int32_t)op, .truth = 1,
                .lhs_lo = s->vars[lv].lo, .lhs_hi = s->vars[lv].hi,
                .rhs_lo = c, .rhs_hi = c,
            };
            int32_t status = rzc_verify_refine_cmp(&rreq);
            if (status == 1 || rreq.unsat != 0) {
                s->unsat = true;
            } else if (status == 0) {
                vstate_set_bounds(s, lv, rreq.out_lhs_lo, rreq.out_lhs_hi);
            }
#else
            int64_t cm1 = 0, cp1 = 0;
            if (op == OP_LESS) {
                if (v_sub_ok(c, 1, &cm1)) { vstate_set_bounds(s, lv, s->vars[lv].lo, cm1); }
                else { s->unsat = true; }
            } else if (op == OP_LESS_EQUAL) {
                vstate_set_bounds(s, lv, s->vars[lv].lo, c);
            } else if (op == OP_GREATER) {
                if (v_add_ok(c, 1, &cp1)) { vstate_set_bounds(s, lv, cp1, s->vars[lv].hi); }
                else { s->unsat = true; }
            } else if (op == OP_GREATER_EQUAL) {
                vstate_set_bounds(s, lv, c, s->vars[lv].hi);
            } else if (op == OP_EQUAL) {
                vstate_set_bounds(s, lv, c, c);
            } else if (op == OP_NOT_EQUAL) {
                if (s->vars[lv].lo == c && s->vars[lv].hi == c) { s->unsat = true; }
                else if (s->vars[lv].lo == c && v_add_ok(c, 1, &cp1)) { vstate_set_bounds(s, lv, cp1, s->vars[lv].hi); }
                else if (s->vars[lv].hi == c && v_sub_ok(c, 1, &cm1)) { vstate_set_bounds(s, lv, s->vars[lv].lo, cm1); }
            }
#endif
        }
    } else if (rlin && li && llo == lhi) {
        int64_t c = 0;
        if (v_sub_ok(llo, roff, &c)) {
#ifdef RAZUM_NATIVE_FRONTEND
            NativeVerifyRefineRequest rreq = {
                .op = (int32_t)op, .truth = 1,
                .lhs_lo = c, .lhs_hi = c,
                .rhs_lo = s->vars[rv].lo, .rhs_hi = s->vars[rv].hi,
            };
            int32_t status = rzc_verify_refine_cmp(&rreq);
            if (status == 1 || rreq.unsat != 0) {
                s->unsat = true;
            } else if (status == 0) {
                vstate_set_bounds(s, rv, rreq.out_rhs_lo, rreq.out_rhs_hi);
            }
#else
            int64_t cm1 = 0, cp1 = 0;
            if (op == OP_LESS && v_add_ok(c, 1, &cp1)) { vstate_set_bounds(s, rv, cp1, s->vars[rv].hi); }
            else if (op == OP_LESS_EQUAL) { vstate_set_bounds(s, rv, c, s->vars[rv].hi); }
            else if (op == OP_GREATER && v_sub_ok(c, 1, &cm1)) { vstate_set_bounds(s, rv, s->vars[rv].lo, cm1); }
            else if (op == OP_GREATER_EQUAL) { vstate_set_bounds(s, rv, s->vars[rv].lo, c); }
            else if (op == OP_EQUAL) { vstate_set_bounds(s, rv, c, c); }
#endif
        }
    }
    vstate_close(s);
}

void vstate_assign_expr(VState *s, int dst, const Expression *rhs) {
    if (dst < 0 || dst >= s->count) {
        return;
    }
    int src = -1;
    int64_t off = 0;
    bool lin = vextract_linear(s, rhs, &src, &off);
    int64_t lo = 0, hi = 0;
    bool ov = false;
    bool has_iv = veval_interval(s, rhs, &lo, &hi, &ov) && !ov;
    if (lin && src == dst) {
        int64_t nlo = 0, nhi = 0;
        if (v_add_ok(s->vars[dst].lo, off, &nlo) && v_add_ok(s->vars[dst].hi, off, &nhi)) {
            s->vars[dst].lo = nlo;
            s->vars[dst].hi = nhi;
            for (int j = 0; j < s->count; j++) {
                if (j == dst) { continue; }
                int64_t tmp = 0;
                if (s->diff[dst][j] < V_INF) { s->diff[dst][j] = v_add_ok(s->diff[dst][j], off, &tmp) ? tmp : V_INF; }
                if (s->diff[j][dst] < V_INF) { s->diff[j][dst] = v_sub_ok(s->diff[j][dst], off, &tmp) ? tmp : V_INF; }
            }
            vstate_close(s);
            return;
        }
    }
    vstate_kill_var(s, dst);
    if (lin && src != dst) {
        int64_t noff = 0;
        vstate_add_diff(s, dst, src, off);
        if (v_sub_ok(0, off, &noff)) { vstate_add_diff(s, src, dst, noff); }
    }
    if (has_iv) {
        vstate_set_bounds(s, dst, lo, hi);
    }
    vstate_close(s);
}
