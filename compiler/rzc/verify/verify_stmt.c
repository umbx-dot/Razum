#include "verify/verify_internal.h"

#include "analysis/analysis.h"

static bool is_scalar_int(ValueType t) { return is_integer(t) || t == TYPE_BOOL; }

static bool is_monotonic_inc(const Statement *step, const Symbol *sym) {
    if (step == NULL || sym == NULL) { return false; }
    if (step->kind == STATEMENT_INCREMENT) {
        return step->increment.is_increment && step->increment.target != NULL &&
               step->increment.target->kind == EXPRESSION_NAME && step->increment.target->name.symbol == sym;
    }
    return step->kind == STATEMENT_ASSIGNMENT && step->assignment.operator == OP_ADD &&
           step->assignment.target != NULL && step->assignment.target->kind == EXPRESSION_NAME &&
           step->assignment.target->name.symbol == sym && step->assignment.value != NULL &&
           step->assignment.value->kind == EXPRESSION_INT && !step->assignment.value->int_literal.too_large &&
           step->assignment.value->int_literal.value > 0;
}

static void widen_written(VState *s, const Statement *stmt) {
    for (int i = 0; i < s->count; i++) {
        if (s->vars[i].symbol != NULL && statement_writes_symbol(stmt, s->vars[i].symbol)) { vstate_kill_var(s, i); }
    }
}

static bool vverify_stmt(VContext *ctx, VState *s, const Statement *stmt) {
    if (stmt == NULL || s->unsat) {
        return false;
    }
    switch (stmt->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < stmt->block.count; i++) {
                if (vverify_stmt(ctx, s, LIST_AT(stmt->block, Statement, i))) { return true; }
            }
            return false;
        case STATEMENT_DECLARATION: {
            const Symbol *sym = stmt->declaration.symbol;
            vcheck_expr_safety(ctx, s, stmt->declaration.initial);
            if (sym != NULL && is_scalar_int(sym->type)) {
                int idx = vstate_add_var(s, sym, sym->name, sym->type, false, false);
                if (stmt->declaration.initial != NULL) {
                    if (stmt->declaration.initial->kind == EXPRESSION_CALL) {
                        vcheck_call_contracts(ctx, s, stmt->declaration.initial, idx);
                    } else {
                        vstate_assign_expr(s, idx, stmt->declaration.initial);
                    }
                }
            } else if (sym != NULL && sym->shape != NULL && sym->shape->kind == TYPE_ARRAY) {
                int lidx = vstate_add_var(s, sym, sym->name, TYPE_LONG, false, true);
                if (sym->shape->count > 0) { vstate_set_bounds(s, lidx, sym->shape->count, sym->shape->count); }
            }
            return false;
        }
        case STATEMENT_ASSIGNMENT: {
            vcheck_expr_safety(ctx, s, stmt->assignment.value);
            if (stmt->assignment.target != NULL && stmt->assignment.target->kind == EXPRESSION_NAME) {
                int idx = vstate_find(s, stmt->assignment.target->name.symbol, false);
                if (idx >= 0) {
                    if (stmt->assignment.operator == OP_ASSIGN) {
                        if (stmt->assignment.value != NULL && stmt->assignment.value->kind == EXPRESSION_CALL) {
                            vcheck_call_contracts(ctx, s, stmt->assignment.value, idx);
                        } else {
                            vstate_assign_expr(s, idx, stmt->assignment.value);
                        }
                    } else {
                        Expression bin = {.kind = EXPRESSION_BINARY, .type = stmt->assignment.target->type,
                                          .binary = {.operator = stmt->assignment.operator,
                                                     .left = stmt->assignment.target, .right = stmt->assignment.value}};
                        vcheck_expr_safety(ctx, s, &bin);
                        vstate_assign_expr(s, idx, &bin);
                    }
                }
            } else {
                vcheck_expr_safety(ctx, s, stmt->assignment.target);
            }
            return false;
        }
        case STATEMENT_INCREMENT:
            if (stmt->increment.target != NULL && stmt->increment.target->kind == EXPRESSION_NAME) {
                int idx = vstate_find(s, stmt->increment.target->name.symbol, false);
                if (idx >= 0) {
                    Expression one = {.kind = EXPRESSION_INT, .type = stmt->increment.target->type, .int_literal = {.value = 1}};
                    Expression step = {.kind = EXPRESSION_BINARY, .type = stmt->increment.target->type,
                                       .binary = {.operator = stmt->increment.is_increment ? OP_ADD : OP_SUBTRACT,
                                                  .left = stmt->increment.target, .right = &one}};
                    vstate_assign_expr(s, idx, &step);
                }
            }
            return false;
        case STATEMENT_IF: {
            vcheck_expr_safety(ctx, s, stmt->if_statement.condition);
            if (ctx->paths_used >= V_MAX_PATHS) {
                widen_written(s, stmt);
                return false;
            }
            ctx->paths_used++;
            VState then_s = *s;
            VState else_s = *s;
            vstate_assume_cond(&then_s, stmt->if_statement.condition, true);
            vstate_assume_cond(&else_s, stmt->if_statement.condition, false);
            bool then_ret = !then_s.unsat ? vverify_stmt(ctx, &then_s, stmt->if_statement.then_branch) : true;
            bool else_ret = !else_s.unsat ? vverify_stmt(ctx, &else_s, stmt->if_statement.else_branch) : true;
            if (then_ret && else_ret) { s->unsat = true; return true; }
            if (then_ret) { *s = else_s; return false; }
            if (else_ret) { *s = then_s; return false; }
            vstate_join(s, &then_s, &else_s);
            return false;
        }
        case STATEMENT_FOR: {
            vverify_stmt(ctx, s, stmt->for_statement.initial);
            VState body_s = *s;
            widen_written(&body_s, stmt->for_statement.body);
            widen_written(&body_s, stmt->for_statement.step);
            if (stmt->for_statement.initial != NULL && stmt->for_statement.initial->kind == STATEMENT_DECLARATION) {
                const Symbol *iv = stmt->for_statement.initial->declaration.symbol;
                int idx = vstate_find(&body_s, iv, false);
                int64_t lo = 0, hi = 0;
                bool ov = false;
                if (idx >= 0 && !statement_writes_symbol(stmt->for_statement.body, iv) &&
                    is_monotonic_inc(stmt->for_statement.step, iv) &&
                    stmt->for_statement.initial->declaration.initial != NULL &&
                    veval_interval(s, stmt->for_statement.initial->declaration.initial, &lo, &hi, &ov) && !ov) {
                    vstate_set_bounds(&body_s, idx, lo, body_s.vars[idx].hi);
                }
            }
            vstate_assume_cond(&body_s, stmt->for_statement.condition, true);
            vverify_stmt(ctx, &body_s, stmt->for_statement.body);
            widen_written(s, stmt->for_statement.body);
            widen_written(s, stmt->for_statement.step);
            vstate_assume_cond(s, stmt->for_statement.condition, false);
            return false;
        }
        case STATEMENT_WHILE:
        case STATEMENT_DO: {
            VState body_s = *s;
            widen_written(&body_s, stmt->while_statement.body);
            vstate_assume_cond(&body_s, stmt->while_statement.condition, true);
            vverify_stmt(ctx, &body_s, stmt->while_statement.body);
            widen_written(s, stmt->while_statement.body);
            return false;
        }
        case STATEMENT_CALL:
            vcheck_expr_safety(ctx, s, stmt->call);
            vcheck_call_contracts(ctx, s, stmt->call, -1);
            return false;
        case STATEMENT_RETURN:
            vcheck_expr_safety(ctx, s, stmt->return_value);
            if (stmt->return_value != NULL && stmt->return_value->kind == EXPRESSION_CALL) {
                vcheck_call_contracts(ctx, s, stmt->return_value, -1);
            }
            vcheck_ensures_on_return(ctx, s, stmt->return_value, stmt->line);
            s->unsat = true;
            return true;
        default:
            return false;
    }
}

static void run_requires_and_body(VContext *ctx, VState *s, const Function *fn, int req_idx) {
    if (s->unsat) { return; }
    if (req_idx >= fn->requires_clauses.count) { vverify_stmt(ctx, s, fn->body); return; }
    const Expression *req = LIST_AT(fn->requires_clauses, Expression, req_idx);
    if (req->kind == EXPRESSION_BINARY && req->binary.operator == OP_NOT_EQUAL && ctx->paths_used < V_MAX_PATHS) {
        ctx->paths_used++;
        VState lt_s = *s, gt_s = *s;
        Expression lt = *req, gt = *req;
        lt.binary.operator = OP_LESS; gt.binary.operator = OP_GREATER;
        vstate_assume_cond(&lt_s, &lt, true); run_requires_and_body(ctx, &lt_s, fn, req_idx + 1);
        vstate_assume_cond(&gt_s, &gt, true); run_requires_and_body(ctx, &gt_s, fn, req_idx + 1);
        return;
    }
    if (req->kind == EXPRESSION_BINARY && req->binary.operator == OP_OR && ctx->paths_used < V_MAX_PATHS) {
        ctx->paths_used++;
        VState ls = *s, rs = *s;
        vstate_assume_cond(&ls, req->binary.left, true); run_requires_and_body(ctx, &ls, fn, req_idx + 1);
        vstate_assume_cond(&rs, req->binary.right, true); run_requires_and_body(ctx, &rs, fn, req_idx + 1);
        return;
    }
    vstate_assume_cond(s, req, true);
    run_requires_and_body(ctx, s, fn, req_idx + 1);
}

void vverify_function(VContext *ctx, const Function *fn) {
    ctx->function = fn;
    ctx->paths_used = 0;
    VState init;
    vstate_init(&init);
    for (int i = 0; i < fn->parameters.count; i++) {
        const Parameter *p = LIST_AT(fn->parameters, Parameter, i);
        if (p->symbol == NULL) { continue; }
        if (is_scalar_int(p->type)) { vstate_add_var(&init, p->symbol, p->name, p->type, true, false); }
        else if (p->shape != NULL && p->shape->kind == TYPE_ARRAY) {
            int lidx = vstate_add_var(&init, p->symbol, p->name, TYPE_LONG, false, true);
            if (p->shape->count > 0) { vstate_set_bounds(&init, lidx, p->shape->count, p->shape->count); }
        }
    }
    if (ctx->elide_mode && !ctx->trust_requires) { vverify_stmt(ctx, &init, fn->body); }
    else { run_requires_and_body(ctx, &init, fn, 0); }
}
