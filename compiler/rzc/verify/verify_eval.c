#include "verify/verify_internal.h"

#include <string.h>
#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"
#endif

int vexpr_var_index(const VState *s, const Expression *expr) {
    if (expr == NULL) { return -1; }
    if (expr->kind == EXPRESSION_CAST && (is_integer(expr->type) || expr->type == TYPE_BOOL)) {
        return vexpr_var_index(s, expr->cast.operand);
    }
    if (expr->kind == EXPRESSION_NAME) {
        if (expr->name.name != NULL && strcmp(expr->name.name, "result") == 0) {
            int r = vstate_find_result(s);
            if (r >= 0) { return r; }
        }
        return vstate_find(s, expr->name.symbol, false);
    }
    if (expr->kind == EXPRESSION_FIELD && expr->field.is_length &&
        expr->field.base != NULL && expr->field.base->kind == EXPRESSION_NAME) {
        return vstate_find(s, expr->field.base->name.symbol, true);
    }
    return -1;
}

bool vextract_linear(const VState *s, const Expression *expr, int *var, int64_t *offset) {
    if (expr == NULL) { return false; }
    int v = vexpr_var_index(s, expr);
    if (v >= 0) {
        *var = v;
        *offset = 0;
        return true;
    }
    if (expr->kind == EXPRESSION_BINARY && (expr->binary.operator == OP_ADD || expr->binary.operator == OP_SUBTRACT)) {
        int lv = vexpr_var_index(s, expr->binary.left);
        if (lv >= 0 && expr->binary.right->kind == EXPRESSION_INT && !expr->binary.right->int_literal.too_large) {
            int64_t c = expr->binary.right->int_literal.value;
            if (expr->binary.operator == OP_SUBTRACT && c == INT64_MIN) { return false; }
            *var = lv;
            *offset = expr->binary.operator == OP_ADD ? c : -c;
            return true;
        }
        int rv = vexpr_var_index(s, expr->binary.right);
        if (expr->binary.operator == OP_ADD && rv >= 0 &&
            expr->binary.left->kind == EXPRESSION_INT && !expr->binary.left->int_literal.too_large) {
            *var = rv;
            *offset = expr->binary.left->int_literal.value;
            return true;
        }
    }
    return false;
}

bool veval_interval(const VState *s, const Expression *expr, int64_t *lo, int64_t *hi, bool *overflow) {
    if (expr == NULL) { return false; }
    if (expr->kind == EXPRESSION_INT && !expr->int_literal.too_large) {
        *lo = *hi = expr->int_literal.value;
        return true;
    }
    if (expr->kind == EXPRESSION_FIELD && expr->field.is_length && expr->field.base != NULL &&
        expr->field.base->shape != NULL && expr->field.base->shape->count > 0) {
        *lo = *hi = expr->field.base->shape->count;
        return true;
    }
    int idx = vexpr_var_index(s, expr);
    if (idx >= 0) {
        *lo = s->vars[idx].lo;
        *hi = s->vars[idx].hi;
        return true;
    }
    if (expr->kind == EXPRESSION_CAST && is_integer(expr->type)) {
        return veval_interval(s, expr->cast.operand, lo, hi, overflow);
    }
    if (expr->kind == EXPRESSION_UNARY) {
        int64_t alo = 0, ahi = 0;
        if (!veval_interval(s, expr->unary.operand, &alo, &ahi, overflow)) { return false; }
#ifdef RAZUM_NATIVE_FRONTEND
        NativeVerifyUnaryRequest req = {
            .op = (int32_t)expr->unary.operator, .value_type = (int32_t)expr->type,
            .operand_lo = alo, .operand_hi = ahi,
        };
        if (rzc_verify_interval_unary(&req) == 0) { return false; }
        if (req.overflow != 0) { *overflow = true; }
        *lo = req.out_lo;
        *hi = req.out_hi;
        return true;
#else
        if (expr->unary.operator == OP_NEGATE) {
            if (alo == INT64_MIN) { *overflow = true; *lo = INT64_MIN; *hi = INT64_MAX; return true; }
            *lo = -ahi;
            *hi = -alo;
            return true;
        }
        if (expr->unary.operator == OP_NOT) {
            *lo = (ahi == 0) ? 1 : 0;
            *hi = (alo <= 0 && ahi >= 0) ? 1 : 0;
            return true;
        }
        return false;
#endif
    }
    if (expr->kind == EXPRESSION_BINARY) {
        int64_t llo = 0, lhi = 0, rlo = 0, rhi = 0;
        if (!veval_interval(s, expr->binary.left, &llo, &lhi, overflow) ||
            !veval_interval(s, expr->binary.right, &rlo, &rhi, overflow)) {
            return false;
        }
#ifdef RAZUM_NATIVE_FRONTEND
        NativeVerifyBinopRequest req = {
            .op = (int32_t)expr->binary.operator, .value_type = (int32_t)expr->type,
            .lhs_lo = llo, .lhs_hi = lhi, .rhs_lo = rlo, .rhs_hi = rhi,
        };
        if (rzc_verify_interval_binop(&req) == 0) {
            if (req.overflow != 0) { *overflow = true; }
            return false;
        }
        if (req.overflow != 0) { *overflow = true; }
        *lo = req.out_lo;
        *hi = req.out_hi;
        return true;
#else
        switch (expr->binary.operator) {
            case OP_ADD:
                if (!v_add_ok(llo, rlo, lo) || !v_add_ok(lhi, rhi, hi)) { *overflow = true; *lo = INT64_MIN; *hi = INT64_MAX; }
                return true;
            case OP_SUBTRACT:
                if (!v_sub_ok(llo, rhi, lo) || !v_sub_ok(lhi, rlo, hi)) { *overflow = true; *lo = INT64_MIN; *hi = INT64_MAX; }
                return true;
            case OP_MULTIPLY: {
                int64_t p[4];
                if (!v_mul_ok(llo, rlo, &p[0]) || !v_mul_ok(llo, rhi, &p[1]) ||
                    !v_mul_ok(lhi, rlo, &p[2]) || !v_mul_ok(lhi, rhi, &p[3])) {
                    *overflow = true;
                    *lo = INT64_MIN;
                    *hi = INT64_MAX;
                    return true;
                }
                *lo = *hi = p[0];
                for (int i = 1; i < 4; i++) {
                    if (p[i] < *lo) { *lo = p[i]; }
                    if (p[i] > *hi) { *hi = p[i]; }
                }
                return true;
            }
            case OP_DIVIDE:
                if (rlo <= 0 && rhi >= 0) { return false; }
                if (llo == INT64_MIN && rlo <= -1 && rhi >= -1) { *overflow = true; return false; }
                {
                    int64_t q[4] = {llo / rlo, llo / rhi, lhi / rlo, lhi / rhi};
                    *lo = *hi = q[0];
                    for (int i = 1; i < 4; i++) {
                        if (q[i] < *lo) { *lo = q[i]; }
                        if (q[i] > *hi) { *hi = q[i]; }
                    }
                    return true;
                }
            case OP_REMAINDER:
                if (rlo <= 0 && rhi >= 0) { return false; }
                {
                    int64_t mag = rhi >= 0 ? rhi : (rlo == INT64_MIN ? INT64_MAX : -rlo);
                    *lo = llo < 0 ? -(mag - 1) : 0;
                    *hi = lhi > 0 ? (mag - 1) : 0;
                    return true;
                }
            case OP_BIT_AND:
                if (rlo >= 0 && rlo == rhi) { *lo = 0; *hi = rhi; return true; }
                if (llo >= 0 && llo == lhi) { *lo = 0; *hi = lhi; return true; }
                return false;
            default: return false;
        }
#endif
    }
    return false;
}

bool veval_concrete(const VState *s, const int64_t *vals, const Expression *expr, int64_t *out, bool *overflow) {
    if (expr == NULL) { return false; }
    if (expr->kind == EXPRESSION_INT && !expr->int_literal.too_large) {
        *out = expr->int_literal.value;
        return true;
    }
    if (expr->kind == EXPRESSION_FIELD && expr->field.is_length && expr->field.base != NULL &&
        expr->field.base->shape != NULL && expr->field.base->shape->count > 0) {
        *out = expr->field.base->shape->count;
        return true;
    }
    int idx = vexpr_var_index(s, expr);
    if (idx >= 0) { *out = vals[idx]; return true; }
    if (expr->kind == EXPRESSION_CAST) { return veval_concrete(s, vals, expr->cast.operand, out, overflow); }
    if (expr->kind == EXPRESSION_UNARY) {
        int64_t a = 0;
        if (!veval_concrete(s, vals, expr->unary.operand, &a, overflow)) { return false; }
#ifdef RAZUM_NATIVE_FRONTEND
        NativeVerifyConcreteRequest req = {
            .op = (int32_t)expr->unary.operator, .is_unary = 1, .lhs = a,
        };
        if (rzc_verify_concrete_op(&req) == 0) { return false; }
        if (req.overflow != 0) { *overflow = true; return true; }
        *out = req.out_val;
        return true;
#else
        if (expr->unary.operator == OP_NEGATE) {
            if (a == INT64_MIN) { *overflow = true; return true; }
            *out = -a;
            return true;
        }
        if (expr->unary.operator == OP_NOT) { *out = a == 0 ? 1 : 0; return true; }
        if (expr->unary.operator == OP_BIT_NOT) { *out = ~a; return true; }
        return false;
#endif
    }
    if (expr->kind == EXPRESSION_BINARY) {
        int64_t a = 0, b = 0;
        if (!veval_concrete(s, vals, expr->binary.left, &a, overflow) ||
            !veval_concrete(s, vals, expr->binary.right, &b, overflow)) {
            return false;
        }
#ifdef RAZUM_NATIVE_FRONTEND
        NativeVerifyConcreteRequest req = {
            .op = (int32_t)expr->binary.operator, .is_unary = 0, .lhs = a, .rhs = b,
        };
        if (rzc_verify_concrete_op(&req) == 0) {
            if (req.overflow != 0) { *overflow = true; }
            return false;
        }
        if (req.overflow != 0) { *overflow = true; return true; }
        *out = req.out_val;
        return true;
#else
        switch (expr->binary.operator) {
            case OP_ADD: if (!v_add_ok(a, b, out)) { *overflow = true; } return true;
            case OP_SUBTRACT: if (!v_sub_ok(a, b, out)) { *overflow = true; } return true;
            case OP_MULTIPLY: if (!v_mul_ok(a, b, out)) { *overflow = true; } return true;
            case OP_DIVIDE: if (b == 0 || (a == INT64_MIN && b == -1)) { *overflow = true; return false; } *out = a / b; return true;
            case OP_REMAINDER: if (b == 0 || (a == INT64_MIN && b == -1)) { *overflow = true; return false; } *out = a % b; return true;
            case OP_EQUAL: *out = a == b ? 1 : 0; return true;
            case OP_NOT_EQUAL: *out = a != b ? 1 : 0; return true;
            case OP_LESS: *out = a < b ? 1 : 0; return true;
            case OP_LESS_EQUAL: *out = a <= b ? 1 : 0; return true;
            case OP_GREATER: *out = a > b ? 1 : 0; return true;
            case OP_GREATER_EQUAL: *out = a >= b ? 1 : 0; return true;
            case OP_AND: *out = (a != 0 && b != 0) ? 1 : 0; return true;
            case OP_OR: *out = (a != 0 || b != 0) ? 1 : 0; return true;
            default: return false;
        }
#endif
    }
    return false;
}
