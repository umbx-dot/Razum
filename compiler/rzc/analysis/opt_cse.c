#include "analysis/inline_internal.h"

#include "checking/checking.h"
#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"
#endif

static bool cse_extract(const Expression *expr, Operator *op, const Symbol **left, const Symbol **right, bool *rc, int64_t *rv) {
    if (expr == NULL || expr->kind != EXPRESSION_BINARY || !is_integer(expr->type)) { return false; }
    Operator k = expr->binary.operator;
    if (k != OP_ADD && k != OP_SUBTRACT && k != OP_MULTIPLY && k != OP_BIT_AND && k != OP_BIT_OR &&
        k != OP_BIT_XOR && k != OP_SHIFT_LEFT && k != OP_SHIFT_RIGHT) { return false; }
    if (expr->binary.left == NULL || expr->binary.left->kind != EXPRESSION_NAME) { return false; }
    const Symbol *ls = expr->binary.left->name.symbol;
    if (ls == NULL || ls->kind == SYMBOL_GLOBAL || ls->address_taken || ls->is_reference) { return false; }
    *op = k;
    *left = ls;
    if (expr->binary.right != NULL && expr->binary.right->kind == EXPRESSION_NAME) {
        const Symbol *rs = expr->binary.right->name.symbol;
        if (rs == NULL || rs->kind == SYMBOL_GLOBAL || rs->address_taken || rs->is_reference) { return false; }
        *right = rs;
        *rc = false;
        *rv = 0;
        return true;
    }
    if (expr->binary.right != NULL && expr->binary.right->kind == EXPRESSION_INT && !expr->binary.right->int_literal.too_large) {
        *right = NULL;
        *rc = true;
        *rv = expr->binary.right->int_literal.value;
        return true;
    }
    return false;
}

void opt_env_record_cse(OptEnv *env, const Symbol *target, const Expression *expr) {
    if (target == NULL || target->kind == SYMBOL_GLOBAL || target->address_taken || target->is_reference) { return; }
    Operator op;
    const Symbol *left = NULL;
    const Symbol *right = NULL;
    bool rc = false;
    int64_t rv = 0;
    if (!cse_extract(expr, &op, &left, &right, &rc, &rv) || left == target || right == target) { return; }
    if (env->cse_count < 32) {
        env->cse[env->cse_count++] = (OptCseEntry){.target = target, .op = op, .left = left, .right = right, .right_const = rc, .right_val = rv};
    }
}

const Symbol *opt_env_find_cse(const OptEnv *env, const Expression *expr) {
#ifdef RAZUM_NATIVE_FRONTEND
    if (env == NULL || env->cse_count <= 0 || expr == NULL || expr->kind != EXPRESSION_BINARY) {
        return NULL;
    }
    if (expr->binary.left == NULL || expr->binary.left->kind != EXPRESSION_NAME || expr->binary.right == NULL) {
        return NULL;
    }
    const Symbol *ls = expr->binary.left->name.symbol;
    if (ls == NULL) {
        return NULL;
    }
    uint32_t qflags = is_integer(expr->type) ? 1u : 0u;
    if (ls->kind == SYMBOL_GLOBAL || ls->address_taken || ls->is_reference) {
        qflags |= 2u;
    }
    const Symbol *rs = NULL;
    int32_t rc = 0;
    int64_t rv = 0;
    if (expr->binary.right->kind == EXPRESSION_NAME) {
        rs = expr->binary.right->name.symbol;
        if (rs == NULL) {
            return NULL;
        }
        if (rs->kind == SYMBOL_GLOBAL || rs->address_taken || rs->is_reference) {
            qflags |= 4u;
        }
    } else if (expr->binary.right->kind == EXPRESSION_INT && !expr->binary.right->int_literal.too_large) {
        rc = 1;
        rv = expr->binary.right->int_literal.value;
    } else {
        return NULL;
    }
    int32_t ops[32];
    int32_t types[32];
    uint64_t lefts[32];
    uint64_t rights[32];
    int32_t right_const[32];
    int64_t right_vals[32];
    int32_t n = env->cse_count < 32 ? (int32_t)env->cse_count : 32;
    for (int32_t i = 0; i < n; i++) {
        const OptCseEntry *e = &env->cse[i];
        ops[i] = (int32_t)e->op;
        types[i] = (int32_t)e->target->type;
        lefts[i] = (uint64_t)(uintptr_t)e->left;
        rights[i] = (uint64_t)(uintptr_t)e->right;
        right_const[i] = e->right_const ? 1 : 0;
        right_vals[i] = e->right_val;
    }
    NativeCseFindRequest req = {
        .count = n,
        .query_op = (int32_t)expr->binary.operator,
        .query_type = (int32_t)expr->type,
        .query_right_const = rc,
        .query_flags = qflags,
        .query_left = (uint64_t)(uintptr_t)ls,
        .query_right = (uint64_t)(uintptr_t)rs,
        .query_right_val = rv,
        .ops = ops,
        .types = types,
        .lefts = lefts,
        .rights = rights,
        .right_const = right_const,
        .right_vals = right_vals,
    };
    int32_t hit = rzc_analysis_cse_find(&req);
    return hit >= 0 && hit < n ? env->cse[hit].target : NULL;
#else
    Operator op;
    const Symbol *left = NULL;
    const Symbol *right = NULL;
    bool rc = false;
    int64_t rv = 0;
    if (!cse_extract(expr, &op, &left, &right, &rc, &rv)) { return NULL; }
    bool comm = op == OP_ADD || op == OP_MULTIPLY || op == OP_BIT_AND || op == OP_BIT_OR || op == OP_BIT_XOR;
    for (int i = 0; i < env->cse_count; i++) {
        const OptCseEntry *e = &env->cse[i];
        if (e->op != op || e->target->type != expr->type) { continue; }
        if (rc && e->right_const && e->left == left && e->right_val == rv) { return e->target; }
        if (!rc && !e->right_const && ((e->left == left && e->right == right) || (comm && e->left == right && e->right == left))) {
            return e->target;
        }
    }
    return NULL;
#endif
}
