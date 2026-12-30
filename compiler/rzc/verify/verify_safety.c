#include "verify/verify_internal.h"

#include <stdio.h>
#include <string.h>
#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"
#endif

static void append_str(char *out, size_t cap, size_t *pos, const char *s) {
    while (*s != '\0' && *pos + 1 < cap) { out[(*pos)++] = *s++; }
    out[*pos] = '\0';
}

static void format_expr_rec(const Expression *e, char *out, size_t cap, size_t *pos) {
    if (e == NULL || *pos + 2 >= cap) { return; }
    char num[40];
    switch (e->kind) {
        case EXPRESSION_INT: snprintf(num, sizeof num, "%lld", (long long)e->int_literal.value); append_str(out, cap, pos, num); return;
        case EXPRESSION_NAME: append_str(out, cap, pos, e->name.name != NULL ? e->name.name : "?"); return;
        case EXPRESSION_UNARY: append_str(out, cap, pos, operator_text(e->unary.operator)); format_expr_rec(e->unary.operand, out, cap, pos); return;
        case EXPRESSION_BINARY:
            format_expr_rec(e->binary.left, out, cap, pos); append_str(out, cap, pos, " ");
            append_str(out, cap, pos, operator_text(e->binary.operator)); append_str(out, cap, pos, " ");
            format_expr_rec(e->binary.right, out, cap, pos); return;
        case EXPRESSION_FIELD:
            format_expr_rec(e->field.base, out, cap, pos); append_str(out, cap, pos, ".");
            append_str(out, cap, pos, e->field.name != NULL ? e->field.name : "length"); return;
        case EXPRESSION_INDEX:
            format_expr_rec(e->index.base, out, cap, pos); append_str(out, cap, pos, "[");
            format_expr_rec(e->index.index, out, cap, pos); append_str(out, cap, pos, "]"); return;
        case EXPRESSION_CAST: format_expr_rec(e->cast.operand, out, cap, pos); return;
        default: append_str(out, cap, pos, "expr"); return;
    }
}

void vexpr_text(const Expression *expr, char *out, size_t cap) {
    size_t pos = 0;
    out[0] = '\0';
    format_expr_rec(expr, out, cap, &pos);
}

void vrecord(VContext *ctx, const char *kind, const char *desc, int line, VStatus status, const char *ce) {
    for (int i = 0; i < ctx->count; i++) {
        VObligation *prev = &ctx->items[i];
        if (prev->func_name == ctx->function->name && prev->line == line &&
            strcmp(prev->kind, kind) == 0 && strcmp(prev->desc, desc) == 0) {
            if (status == V_DISPROVED || (status == V_UNKNOWN && prev->status == V_PROVED)) {
                prev->status = status;
                if (ce != NULL && ce[0] != '\0') { snprintf(prev->counterexample, sizeof prev->counterexample, "%s", ce); }
            }
            return;
        }
    }
    if (ctx->count >= V_MAX_OBLIGATIONS) { return; }
    VObligation *ob = &ctx->items[ctx->count++];
    ob->func_name = ctx->function->name;
    ob->kind = kind;
    ob->line = line;
    ob->status = status;
    snprintf(ob->desc, sizeof ob->desc, "%s", desc);
    snprintf(ob->counterexample, sizeof ob->counterexample, "%s", ce != NULL ? ce : "");
}

VStatus vprove_cond(const VState *s, const Expression *cond, char *ce_buf, size_t ce_cap) {
    if (ce_cap > 0) { ce_buf[0] = '\0'; }
    if (s->unsat || cond == NULL) { return V_PROVED; }
    if (cond->kind == EXPRESSION_BINARY && cond->binary.operator == OP_AND) {
        VStatus l = vprove_cond(s, cond->binary.left, ce_buf, ce_cap);
        if (l == V_DISPROVED) { return V_DISPROVED; }
        VStatus r = vprove_cond(s, cond->binary.right, ce_buf, ce_cap);
        return r == V_DISPROVED ? V_DISPROVED : (l == V_PROVED && r == V_PROVED ? V_PROVED : V_UNKNOWN);
    }
    if (cond->kind == EXPRESSION_BINARY && cond->binary.operator == OP_EQUAL) {
        VState neg_lt = *s;
        Expression lt = *cond;
        lt.binary.operator = OP_LESS;
        vstate_assume_cond(&neg_lt, &lt, true);
        VState neg_gt = *s;
        Expression gt = *cond;
        gt.binary.operator = OP_GREATER;
        vstate_assume_cond(&neg_gt, &gt, true);
        if (neg_lt.unsat && neg_gt.unsat) { return V_PROVED; }
        const VState *sat = !neg_lt.unsat ? &neg_lt : &neg_gt;
        int64_t vals[V_MAX_VARS] = {0};
        int64_t ev = 1;
        bool ov = false;
        if (vstate_solve_model(sat, vals) && veval_concrete(sat, vals, cond, &ev, &ov) && !ov && ev == 0) {
            vformat_model(sat, vals, ce_buf, ce_cap);
            return V_DISPROVED;
        }
        return V_UNKNOWN;
    }
    VState neg = *s;
    vstate_assume_cond(&neg, cond, false);
    if (neg.unsat) { return V_PROVED; }
    int64_t vals[V_MAX_VARS] = {0};
    int64_t ev = 1;
    bool ov = false;
    if (vstate_solve_model(&neg, vals) && veval_concrete(&neg, vals, cond, &ev, &ov) && !ov && ev == 0) {
        vformat_model(&neg, vals, ce_buf, ce_cap);
        return V_DISPROVED;
    }
    return V_UNKNOWN;
}

static void check_overflow_expr(VContext *ctx, const VState *s, const Expression *expr) {
    char ce[256] = {0};
    char desc[160] = {0};
    int64_t lo = 0, hi = 0, tmin = 0, tmax = 0;
    bool ov = false;
    vtype_bounds(expr->type, &tmin, &tmax);
#ifdef RAZUM_NATIVE_FRONTEND
    vexpr_text(expr, desc, sizeof desc);
    if (expr->kind == EXPRESSION_BINARY) {
        int64_t llo = 0, lhi = 0, rlo = 0, rhi = 0;
        bool lov = false, rov = false;
        if (veval_interval(s, expr->binary.left, &llo, &lhi, &lov) &&
            veval_interval(s, expr->binary.right, &rlo, &rhi, &rov) && !lov && !rov) {
            NativeVerifySafetyRequest sreq = {
                .kind = 2, .op = (int32_t)expr->binary.operator, .value_type = (int32_t)expr->type,
                .lhs_lo = llo, .lhs_hi = lhi, .rhs_lo = rlo, .rhs_hi = rhi,
            };
            if (rzc_verify_safety_op(&sreq) == 0) {
                vrecord(ctx, "no-overflow", desc, expr->line, V_PROVED, "");
                return;
            }
        }
    } else if (expr->kind == EXPRESSION_UNARY && expr->unary.operator == OP_NEGATE) {
        int64_t alo = 0, ahi = 0;
        bool aov = false;
        if (veval_interval(s, expr->unary.operand, &alo, &ahi, &aov) && !aov) {
            NativeVerifySafetyRequest sreq = {
                .kind = 2, .op = OP_NEGATE, .value_type = (int32_t)expr->type,
                .lhs_lo = alo, .lhs_hi = ahi,
            };
            if (rzc_verify_safety_op(&sreq) == 0) {
                vrecord(ctx, "no-overflow", desc, expr->line, V_PROVED, "");
                return;
            }
        }
    }
#endif
    if (!veval_interval(s, expr, &lo, &hi, &ov)) { return; }
    vexpr_text(expr, desc, sizeof desc);
    if (!ov && lo >= tmin && hi <= tmax) {
        vrecord(ctx, "no-overflow", desc, expr->line, V_PROVED, "");
        return;
    }
    if (expr->kind == EXPRESSION_UNARY && expr->unary.operator == OP_NEGATE) {
        VState bad = *s;
        Expression min_lit = {.kind = EXPRESSION_INT, .type = expr->type, .int_literal = {.value = tmin}};
        Expression eq = {.kind = EXPRESSION_BINARY, .type = TYPE_BOOL,
                         .binary = {.operator = OP_EQUAL, .left = expr->unary.operand, .right = &min_lit}};
        vstate_assume_cond(&bad, &eq, true);
        int64_t vals[V_MAX_VARS] = {0};
        if (!bad.unsat && vstate_solve_model(&bad, vals)) {
            vformat_model(&bad, vals, ce, sizeof ce);
            vrecord(ctx, "no-overflow", desc, expr->line, V_DISPROVED, ce);
            return;
        }
    }
    int64_t vals[V_MAX_VARS] = {0};
    int64_t ev = 0;
    bool cov = false;
    if (vstate_solve_model(s, vals) && veval_concrete(s, vals, expr, &ev, &cov) && (cov || ev < tmin || ev > tmax)) {
        vformat_model(s, vals, ce, sizeof ce);
        vrecord(ctx, "no-overflow", desc, expr->line, V_DISPROVED, ce);
    } else {
        vrecord(ctx, "no-overflow", desc, expr->line, V_UNKNOWN, "");
    }
}

void vcheck_expr_safety(VContext *ctx, const VState *s, const Expression *expr) {
    if (expr == NULL || s->unsat) { return; }
    char ce[256] = {0};
    char desc[160] = {0};
    if (expr->kind == EXPRESSION_UNARY && expr->unary.operator == OP_NEGATE && is_integer(expr->type)) {
        vcheck_expr_safety(ctx, s, expr->unary.operand);
        if (!ctx->elide_mode) { check_overflow_expr(ctx, s, expr); }
    } else if (expr->kind == EXPRESSION_BINARY) {
        vcheck_expr_safety(ctx, s, expr->binary.left);
        vcheck_expr_safety(ctx, s, expr->binary.right);
        if (ctx->elide_mode) { return; }
        Operator op = expr->binary.operator;
        if ((op == OP_DIVIDE || op == OP_REMAINDER) && is_integer(expr->type)) {
            Expression zero = {.kind = EXPRESSION_INT, .type = expr->binary.right->type, .int_literal = {.value = 0}};
            Expression nz = {.kind = EXPRESSION_BINARY, .type = TYPE_BOOL,
                             .binary = {.operator = OP_NOT_EQUAL, .left = expr->binary.right, .right = &zero}};
            vexpr_text(&nz, desc, sizeof desc);
#ifdef RAZUM_NATIVE_FRONTEND
            int64_t rlo = 0, rhi = 0;
            bool rov = false;
            if (veval_interval(s, expr->binary.right, &rlo, &rhi, &rov) && !rov) {
                NativeVerifySafetyRequest sreq = {
                    .kind = 1, .op = (int32_t)op, .value_type = (int32_t)expr->type,
                    .lhs_lo = 1, .lhs_hi = 1, .rhs_lo = rlo, .rhs_hi = rhi,
                };
                if (rzc_verify_safety_op(&sreq) == 0) {
                    vrecord(ctx, "div-by-zero", desc, expr->line, V_PROVED, "");
                    return;
                }
            }
#endif
            vrecord(ctx, "div-by-zero", desc, expr->line, vprove_cond(s, &nz, ce, sizeof ce), ce);
        } else if ((op == OP_ADD || op == OP_SUBTRACT || op == OP_MULTIPLY) && is_integer(expr->type)) {
            check_overflow_expr(ctx, s, expr);
        }
    } else if (expr->kind == EXPRESSION_INDEX) {
        vcheck_expr_safety(ctx, s, expr->index.base);
        vcheck_expr_safety(ctx, s, expr->index.index);
        if (expr->index.base->shape != NULL && expr->index.base->shape->kind == TYPE_ARRAY) {
            Expression zero = {.kind = EXPRESSION_INT, .type = TYPE_LONG, .int_literal = {.value = 0}};
            Expression ge0 = {.kind = EXPRESSION_BINARY, .type = TYPE_BOOL,
                              .binary = {.operator = OP_GREATER_EQUAL, .left = expr->index.index, .right = &zero}};
            Expression len_e = {.kind = EXPRESSION_FIELD, .type = TYPE_LONG,
                                .field = {.base = expr->index.base, .name = "length", .is_length = true}};
            Expression ltn = {.kind = EXPRESSION_BINARY, .type = TYPE_BOOL,
                              .binary = {.operator = OP_LESS, .left = expr->index.index, .right = &len_e}};
            Expression both = {.kind = EXPRESSION_BINARY, .type = TYPE_BOOL,
                               .binary = {.operator = OP_AND, .left = &ge0, .right = &ltn}};
            if (ctx->elide_mode) {
                if (expr->index.needs_bounds_check) {
#ifdef RAZUM_NATIVE_FRONTEND
                    int64_t ilo = 0, ihi = 0, nlo = 0, nhi = 0;
                    bool iov = false, nov = false;
                    if (veval_interval(s, expr->index.index, &ilo, &ihi, &iov) && !iov &&
                        veval_interval(s, &len_e, &nlo, &nhi, &nov) && !nov) {
                        NativeVerifySafetyRequest breq = {
                            .kind = 3, .value_type = TYPE_LONG,
                            .lhs_lo = ilo, .lhs_hi = ihi, .rhs_lo = nlo, .rhs_hi = nhi,
                        };
                        if (rzc_verify_safety_op(&breq) == 0) {
                            velide_record(ctx, (Expression *)expr, true);
                            return;
                        }
                    }
#endif
                    velide_record(ctx, (Expression *)expr, vprove_fast(s, &both));
                }
            } else {
                vexpr_text(expr, desc, sizeof desc);
                vrecord(ctx, "bounds", desc, expr->line, vprove_cond(s, &both, ce, sizeof ce), ce);
            }
        }
    } else if (expr->kind == EXPRESSION_CAST) {
        vcheck_expr_safety(ctx, s, expr->cast.operand);
    } else if (expr->kind == EXPRESSION_CALL) {
        for (int i = 0; i < expr->call.arguments.count; i++) { vcheck_expr_safety(ctx, s, LIST_AT(expr->call.arguments, Expression, i)); }
    }
}
