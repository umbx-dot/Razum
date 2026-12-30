#include "analysis/inline_internal.h"

#include "checking/checking.h"
#include "common/arena.h"

bool opt_expr_is_pure(const Expression *e, const IpaTable *ipa) {
    if (e == NULL) { return true; }
    switch (e->kind) {
        case EXPRESSION_INT:
        case EXPRESSION_DOUBLE:
        case EXPRESSION_STRING:
        case EXPRESSION_NAME:
        case EXPRESSION_FUNCTION: return true;
        case EXPRESSION_UNARY:
        case EXPRESSION_CAST: return opt_expr_is_pure(e->unary.operand, ipa);
        case EXPRESSION_BINARY:
            if (e->binary.operator == OP_DIVIDE || e->binary.operator == OP_REMAINDER) { return false; }
            return opt_expr_is_pure(e->binary.left, ipa) && opt_expr_is_pure(e->binary.right, ipa);
        case EXPRESSION_CONDITIONAL:
            return opt_expr_is_pure(e->conditional.condition, ipa) &&
                   opt_expr_is_pure(e->conditional.when_true, ipa) &&
                   opt_expr_is_pure(e->conditional.when_false, ipa);
        case EXPRESSION_CALL:
            if (e->call.callee != NULL || !ipa_is_pure(ipa, e->call.target)) { return false; }
            for (int i = 0; i < e->call.arguments.count; i++) {
                if (!opt_expr_is_pure(LIST_AT(e->call.arguments, Expression, i), ipa)) { return false; }
            }
            return true;
        default: return false;
    }
}

static bool expr_loop_invariant(const Expression *e, const Statement *init, const Statement *body, const Statement *step, const IpaTable *ipa) {
    if (e == NULL) { return true; }
    switch (e->kind) {
        case EXPRESSION_INT:
        case EXPRESSION_DOUBLE:
        case EXPRESSION_STRING: return true;
        case EXPRESSION_NAME:
            if (e->name.symbol == NULL || e->name.symbol->kind == SYMBOL_GLOBAL || e->name.symbol->address_taken) { return false; }
            return !statement_writes_symbol(init, e->name.symbol) &&
                   !statement_writes_symbol(body, e->name.symbol) &&
                   !statement_writes_symbol(step, e->name.symbol);
        case EXPRESSION_UNARY:
        case EXPRESSION_CAST: return expr_loop_invariant(e->unary.operand, init, body, step, ipa);
        case EXPRESSION_BINARY:
            if (e->binary.operator == OP_DIVIDE || e->binary.operator == OP_REMAINDER) { return false; }
            return expr_loop_invariant(e->binary.left, init, body, step, ipa) &&
                   expr_loop_invariant(e->binary.right, init, body, step, ipa);
        case EXPRESSION_CALL:
            if (e->call.callee != NULL || !ipa_is_pure(ipa, e->call.target)) { return false; }
            for (int i = 0; i < e->call.arguments.count; i++) {
                if (!expr_loop_invariant(LIST_AT(e->call.arguments, Expression, i), init, body, step, ipa)) { return false; }
            }
            return true;
        default: return false;
    }
}

static bool other_stmt_writes(const Statement *block, int skip_idx, const Symbol *sym) {
    for (int i = 0; i < block->block.count; i++) {
        if (i != skip_idx && statement_writes_symbol(LIST_AT(block->block, Statement, i), sym)) { return true; }
    }
    return false;
}

void opt_hoist_for_invariants(Statement *cur, PointerList *next_block, const IpaTable *ipa) {
    Statement *lb = cur->for_statement.body;
    if (lb == NULL || lb->kind != STATEMENT_BLOCK || lb->block.count <= 1) { return; }
    int kept = 0;
    for (int k = 0; k < lb->block.count; k++) {
        Statement *ls = LIST_AT(lb->block, Statement, k);
        if (ls != NULL && ls->owner_drops == NULL && ls->kind == STATEMENT_DECLARATION &&
            ls->declaration.symbol != NULL && !ls->declaration.symbol->address_taken &&
            !owns_storage(ls->declaration.symbol->shape) && ls->declaration.initial != NULL &&
            (ls->declaration.initial->kind == EXPRESSION_BINARY || ls->declaration.initial->kind == EXPRESSION_CALL) &&
            !other_stmt_writes(lb, k, ls->declaration.symbol) &&
            !statement_writes_symbol(cur->for_statement.step, ls->declaration.symbol) &&
            !statement_writes_symbol(cur->for_statement.initial, ls->declaration.symbol) &&
            expr_loop_invariant(ls->declaration.initial, cur->for_statement.initial, lb, cur->for_statement.step, ipa)) {
            arena_list_push(next_block, ls);
            continue;
        }
        lb->block.items[kept++] = ls;
    }
    lb->block.count = kept;
}
