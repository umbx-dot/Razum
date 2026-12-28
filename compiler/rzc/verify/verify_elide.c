#include "verify/verify_internal.h"

#include <stdlib.h>
#include <string.h>

static bool expr_has_checked_index(const Expression *e) {
    if (e == NULL) { return false; }
    switch (e->kind) {
        case EXPRESSION_INDEX:
            return e->index.needs_bounds_check ||
                   expr_has_checked_index(e->index.base) || expr_has_checked_index(e->index.index);
        case EXPRESSION_UNARY:
            return expr_has_checked_index(e->unary.operand);
        case EXPRESSION_BINARY:
            return expr_has_checked_index(e->binary.left) || expr_has_checked_index(e->binary.right);
        case EXPRESSION_CAST:
            return expr_has_checked_index(e->cast.operand);
        case EXPRESSION_FIELD:
            return expr_has_checked_index(e->field.base);
        case EXPRESSION_CALL:
            for (int i = 0; i < e->call.arguments.count; i++) {
                if (expr_has_checked_index(LIST_AT(e->call.arguments, Expression, i))) { return true; }
            }
            return false;
        default:
            return false;
    }
}

static bool stmt_has_checked_index(const Statement *s) {
    if (s == NULL) { return false; }
    switch (s->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < s->block.count; i++) {
                if (stmt_has_checked_index(LIST_AT(s->block, Statement, i))) { return true; }
            }
            return false;
        case STATEMENT_DECLARATION:
            return expr_has_checked_index(s->declaration.initial);
        case STATEMENT_ASSIGNMENT:
            return expr_has_checked_index(s->assignment.target) || expr_has_checked_index(s->assignment.value);
        case STATEMENT_IF:
            return expr_has_checked_index(s->if_statement.condition) ||
                   stmt_has_checked_index(s->if_statement.then_branch) ||
                   stmt_has_checked_index(s->if_statement.else_branch);
        case STATEMENT_FOR:
            return stmt_has_checked_index(s->for_statement.initial) ||
                   expr_has_checked_index(s->for_statement.condition) ||
                   stmt_has_checked_index(s->for_statement.step) ||
                   stmt_has_checked_index(s->for_statement.body);
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            return expr_has_checked_index(s->while_statement.condition) ||
                   stmt_has_checked_index(s->while_statement.body);
        case STATEMENT_CALL:
            return expr_has_checked_index(s->call);
        case STATEMENT_RETURN:
            return expr_has_checked_index(s->return_value);
        default:
            return false;
    }
}

bool vprove_fast(const VState *s, const Expression *cond) {
    if (s->unsat || cond == NULL) { return true; }
    if (cond->kind == EXPRESSION_BINARY && cond->binary.operator == OP_AND) {
        return vprove_fast(s, cond->binary.left) && vprove_fast(s, cond->binary.right);
    }
    if (cond->kind == EXPRESSION_BINARY && cond->binary.operator == OP_EQUAL) {
        VState neg_lt = *s;
        Expression lt = *cond;
        lt.binary.operator = OP_LESS;
        vstate_assume_cond(&neg_lt, &lt, true);
        if (!neg_lt.unsat) { return false; }
        VState neg_gt = *s;
        Expression gt = *cond;
        gt.binary.operator = OP_GREATER;
        vstate_assume_cond(&neg_gt, &gt, true);
        return neg_gt.unsat;
    }
    VState neg = *s;
    vstate_assume_cond(&neg, cond, false);
    return neg.unsat;
}

void velide_record(VContext *ctx, Expression *expr, bool proved) {
    for (int i = 0; i < ctx->elide_count; i++) {
        if (ctx->elide[i].expr == expr) {
            if (!proved) { ctx->elide[i].failed = true; }
            return;
        }
    }
    if (ctx->elide_count < 256) {
        ctx->elide[ctx->elide_count++] = (VElideEntry){expr, !proved};
    }
}

bool vcallee_is_proved(const VContext *ctx, const Function *fn) {
    for (int i = 0; i < ctx->proved_callee_count; i++) {
        if (ctx->proved_callees[i] == fn) { return true; }
    }
    return false;
}

void verify_elide_bounds(Program *program, bool contracts_verified) {
    VContext *ctx = calloc(1, sizeof *ctx);
    ctx->program = program;
    for (int i = 0; i < program->functions.count; i++) {
        const Function *fn = LIST_AT(program->functions, Function, i);
        if (fn->is_library || !fn->body_checked || fn->body == NULL || fn->extern_dll != NULL ||
            fn->ensures_clauses.count == 0) {
            continue;
        }
        int start = ctx->count;
        vverify_function(ctx, fn);
        bool ok = false;
        for (int j = start; j < ctx->count; j++) {
            if (strcmp(ctx->items[j].kind, "ensures") == 0) {
                if (ctx->items[j].status != V_PROVED) { ok = false; break; }
                ok = true;
            }
        }
        if (ok && ctx->proved_callee_count < 64) {
            ctx->proved_callees[ctx->proved_callee_count++] = fn;
        }
    }
    ctx->elide_mode = true;
    ctx->trust_requires = contracts_verified;
    for (int i = 0; i < program->functions.count; i++) {
        const Function *fn = LIST_AT(program->functions, Function, i);
        if (fn->is_library || !fn->body_checked || fn->body == NULL || fn->extern_dll != NULL) {
            continue;
        }
        if (!stmt_has_checked_index(fn->body)) { continue; }
        vverify_function(ctx, fn);
    }
    for (int i = 0; i < ctx->elide_count; i++) {
        if (!ctx->elide[i].failed) {
            ctx->elide[i].expr->index.needs_bounds_check = false;
        }
    }
    free(ctx);
}
