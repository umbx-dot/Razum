#include "analysis/inline_internal.h"

#include "checking/checking.h"
#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"
#endif

static OptBinding *find_binding(OptEnv *env, const Symbol *sym) {
    for (int i = 0; i < env->count; i++) {
        if (env->items[i].symbol == sym) {
            return &env->items[i];
        }
    }
    return NULL;
}

void opt_env_kill(OptEnv *env, const Symbol *sym) {
    int out = 0;
    for (int i = 0; i < env->count; i++) {
        if (env->items[i].symbol != sym && env->items[i].copy_of != sym) {
            env->items[out++] = env->items[i];
        }
    }
    env->count = out;
    int cout = 0;
    for (int i = 0; i < env->cse_count; i++) {
        const OptCseEntry *c = &env->cse[i];
        if (c->target != sym && c->left != sym && c->right != sym) {
            env->cse[cout++] = env->cse[i];
        }
    }
    env->cse_count = cout;
}

void opt_env_kill_written(OptEnv *env, const Statement *stmt) {
    int out = 0;
    for (int i = 0; i < env->count; i++) {
        const Symbol *s = env->items[i].symbol;
        const Symbol *c = env->items[i].copy_of;
        if (!statement_writes_symbol(stmt, s) && (c == NULL || !statement_writes_symbol(stmt, c))) {
            env->items[out++] = env->items[i];
        }
    }
    env->count = out;
    int cout = 0;
    for (int i = 0; i < env->cse_count; i++) {
        const OptCseEntry *e = &env->cse[i];
        if (!statement_writes_symbol(stmt, e->target) && !statement_writes_symbol(stmt, e->left) &&
            (e->right == NULL || !statement_writes_symbol(stmt, e->right))) {
            env->cse[cout++] = env->cse[i];
        }
    }
    env->cse_count = cout;
}

void opt_env_set_const(OptEnv *env, const Symbol *sym, int64_t val) {
    if (sym == NULL || sym->kind == SYMBOL_GLOBAL || sym->address_taken || sym->is_reference) {
        return;
    }
    opt_env_kill(env, sym);
    if (env->count < 64) {
        env->items[env->count++] = (OptBinding){.symbol = sym, .has_const = true, .const_val = val};
    }
}

void opt_env_set_copy(OptEnv *env, const Symbol *sym, const Symbol *src) {
    if (sym == NULL || src == NULL || sym == src || sym->kind == SYMBOL_GLOBAL ||
        src->kind == SYMBOL_GLOBAL || sym->address_taken || src->address_taken ||
        sym->is_reference || src->is_reference || sym->type != src->type) {
        return;
    }
    opt_env_kill(env, sym);
    if (env->count < 64) {
        env->items[env->count++] = (OptBinding){.symbol = sym, .copy_of = src};
    }
}

static bool is_const_int(const Expression *e, int64_t *val) {
    if (e != NULL && e->kind == EXPRESSION_INT && !e->int_literal.too_large) {
        *val = e->int_literal.value;
        return true;
    }
    return false;
}

static bool same_local(const Expression *a, const Expression *b) {
    return a != NULL && b != NULL && a->kind == EXPRESSION_NAME && b->kind == EXPRESSION_NAME &&
           a->name.symbol != NULL && a->name.symbol == b->name.symbol &&
           a->name.symbol->kind != SYMBOL_GLOBAL && !a->name.symbol->address_taken;
}

static Expression *make_int_like(const Expression *orig, int64_t val) {
    Expression *lit = new_expression(EXPRESSION_INT, orig->line, orig->column);
    lit->int_literal.value = val;
    lit->type = orig->type;
    lit->shape = orig->shape;
    return lit;
}

Expression *opt_simplify_expr(OptEnv *env, Expression *expr) {
    if (expr == NULL) {
        return NULL;
    }
    switch (expr->kind) {
        case EXPRESSION_NAME: {
            const Symbol *sym = expr->name.symbol;
            if (sym == NULL || sym->kind == SYMBOL_GLOBAL || sym->address_taken || sym->is_reference || expr->name.moves_owner) {
                return expr;
            }
            const OptBinding *b = find_binding(env, sym);
            if (b != NULL && b->has_const && (is_integer(expr->type) || expr->type == TYPE_BOOL)) {
                return make_int_like(expr, b->const_val);
            }
            if (b != NULL && b->copy_of != NULL) {
                expr->name.symbol = (Symbol *)b->copy_of;
                expr->name.name = b->copy_of->name;
            }
            return expr;
        }
        case EXPRESSION_UNARY: {
            expr->unary.operand = opt_simplify_expr(env, expr->unary.operand);
            int64_t v = 0;
            if (is_const_int(expr->unary.operand, &v)) {
                if (expr->unary.operator == OP_NOT) { return make_int_like(expr, v == 0 ? 1 : 0); }
                if (expr->unary.operator == OP_NEGATE && v != INT64_MIN) { return make_int_like(expr, -v); }
                if (expr->unary.operator == OP_BIT_NOT) { return make_int_like(expr, ~v); }
            }
            if (expr->unary.operator == OP_NOT && expr->unary.operand->kind == EXPRESSION_UNARY &&
                expr->unary.operand->unary.operator == OP_NOT && expr->unary.operand->unary.operand->type == TYPE_BOOL) {
                return expr->unary.operand->unary.operand;
            }
            return expr;
        }
        case EXPRESSION_BINARY: {
            expr->binary.left = opt_simplify_expr(env, expr->binary.left);
            expr->binary.right = opt_simplify_expr(env, expr->binary.right);
            int64_t lv = 0;
            int64_t rv = 0;
            bool lc = is_const_int(expr->binary.left, &lv);
            bool rc = is_const_int(expr->binary.right, &rv);
            if (lc && rc && (is_integer(expr->binary.operation) || expr->binary.operation == TYPE_BOOL)) {
                Expression *folded = fold_constant(expr, env->cpu);
                if (folded != NULL && folded->kind == EXPRESSION_INT && !folded->int_literal.too_large) {
                    folded->type = expr->type;
                    folded->shape = expr->shape;
                    return folded;
                }
            }
            Operator op = expr->binary.operator;
            if (is_integer(expr->type)) {
                const Symbol *cse_sym = opt_env_find_cse(env, expr);
                if (cse_sym != NULL) {
                    Expression *ref = new_expression(EXPRESSION_NAME, expr->line, expr->column);
                    ref->name.name = cse_sym->name;
                    ref->name.symbol = (Symbol *)cse_sym;
                    ref->type = expr->type;
                    ref->shape = expr->shape;
                    return ref;
                }
#ifdef RAZUM_NATIVE_FRONTEND
                int32_t op_code = op == OP_ADD ? 1 : op == OP_SUBTRACT ? 2 : op == OP_MULTIPLY ? 3 :
                                  op == OP_DIVIDE ? 4 : op == OP_REMAINDER ? 5 : op == OP_BIT_AND ? 6 :
                                  op == OP_BIT_OR ? 7 : op == OP_BIT_XOR ? 8 : op == OP_SHIFT_LEFT ? 9 :
                                  op == OP_SHIFT_RIGHT ? 10 : 0;
                if (op_code != 0 && (lc || rc)) {
                    NativeFoldRequest req = {
                        .op = op_code, .lhs_const = lc ? 1 : 0, .rhs_const = rc ? 1 : 0,
                        .is_signed = type_info(expr->type)->is_signed ? 1 : 0,
                        .lhs_val = lv, .rhs_val = rv, .out_op = 0, .out_val = 0,
                    };
                    int32_t act = rzc_opt_strength_reduce(&req);
                    if (act == 1) { return expr->binary.left; }
                    if (act == 2) { return expr->binary.right; }
                    if (act == 3) { return make_int_like(expr, req.out_val); }
                    if (act == 4) {
                        expr->binary.operator = req.out_op == 9 ? OP_SHIFT_LEFT : req.out_op == 10 ? OP_SHIFT_RIGHT : OP_BIT_AND;
                        expr->binary.right = make_int_like(expr->binary.right, req.out_val);
                        return expr;
                    }
                }
#endif
                if (rc && rv == 0 && (op == OP_ADD || op == OP_SUBTRACT || op == OP_BIT_OR || op == OP_BIT_XOR || op == OP_SHIFT_LEFT || op == OP_SHIFT_RIGHT)) {
                    return expr->binary.left;
                }
                if (lc && lv == 0 && (op == OP_ADD || op == OP_BIT_OR || op == OP_BIT_XOR)) {
                    return expr->binary.right;
                }
                if (rc && rv == 1 && (op == OP_MULTIPLY || op == OP_DIVIDE)) { return expr->binary.left; }
                if (lc && lv == 1 && op == OP_MULTIPLY) { return expr->binary.right; }
                if ((rc && rv == 0 && (op == OP_MULTIPLY || op == OP_BIT_AND)) ||
                    (lc && lv == 0 && (op == OP_MULTIPLY || op == OP_BIT_AND))) {
                    return make_int_like(expr, 0);
                }
                if ((op == OP_SUBTRACT || op == OP_BIT_XOR) && same_local(expr->binary.left, expr->binary.right)) {
                    return make_int_like(expr, 0);
                }
                if ((op == OP_BIT_AND || op == OP_BIT_OR) && same_local(expr->binary.left, expr->binary.right)) {
                    return expr->binary.left;
                }
                if (rc && (op == OP_ADD || op == OP_SUBTRACT) &&
                    expr->binary.left->kind == EXPRESSION_BINARY &&
                    (expr->binary.left->binary.operator == OP_ADD || expr->binary.left->binary.operator == OP_SUBTRACT) &&
                    expr->binary.left->type == expr->type) {
                    int64_t c1 = 0;
                    if (is_const_int(expr->binary.left->binary.right, &c1)) {
                        int64_t s1 = expr->binary.left->binary.operator == OP_ADD ? c1 : -c1;
                        int64_t s2 = op == OP_ADD ? rv : -rv;
                        if (c1 != INT64_MIN && rv != INT64_MIN &&
                            ((s2 >= 0 && s1 <= INT64_MAX - s2) || (s2 < 0 && s1 >= INT64_MIN - s2))) {
                            int64_t sum = s1 + s2;
                            if (sum == 0) {
                                return expr->binary.left->binary.left;
                            }
                            expr->binary.left = expr->binary.left->binary.left;
                            expr->binary.operator = sum > 0 ? OP_ADD : OP_SUBTRACT;
                            expr->binary.right = make_int_like(expr->binary.right, sum > 0 ? sum : -sum);
                            return expr;
                        }
                    }
                }
            } else if (expr->type == TYPE_BOOL && is_integer(expr->binary.operation) &&
                       same_local(expr->binary.left, expr->binary.right)) {
                if (op == OP_EQUAL || op == OP_LESS_EQUAL || op == OP_GREATER_EQUAL) {
                    return make_int_like(expr, 1);
                }
                if (op == OP_NOT_EQUAL || op == OP_LESS || op == OP_GREATER) {
                    return make_int_like(expr, 0);
                }
            }
            return expr;
        }
        case EXPRESSION_CAST:
            expr->cast.operand = opt_simplify_expr(env, expr->cast.operand);
            return expr;
        case EXPRESSION_INDEX:
            expr->index.base = opt_simplify_expr(env, expr->index.base);
            expr->index.index = opt_simplify_expr(env, expr->index.index);
            return expr;
        case EXPRESSION_FIELD:
            expr->field.base = opt_simplify_expr(env, expr->field.base);
            return expr;
        case EXPRESSION_CONDITIONAL: {
            expr->conditional.condition = opt_simplify_expr(env, expr->conditional.condition);
            int64_t cv = 0;
            if (is_const_int(expr->conditional.condition, &cv)) {
                return opt_simplify_expr(env, cv != 0 ? expr->conditional.when_true : expr->conditional.when_false);
            }
            expr->conditional.when_true = opt_simplify_expr(env, expr->conditional.when_true);
            expr->conditional.when_false = opt_simplify_expr(env, expr->conditional.when_false);
            return expr;
        }
        case EXPRESSION_CALL:
            expr->call.callee = opt_simplify_expr(env, expr->call.callee);
            for (int i = 0; i < expr->call.arguments.count; i++) {
                expr->call.arguments.items[i] = opt_simplify_expr(env, LIST_AT(expr->call.arguments, Expression, i));
            }
            inline_small_call(expr);
            return expr;
        default:
            return expr;
    }
}
