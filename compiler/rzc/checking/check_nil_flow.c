#include "checking/check_nil_internal.h"

#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"

int check_nil_symbol_slot(const NilContext *ctx, const Symbol *symbol) {
    if (symbol == NULL) {
        return -1;
    }
    for (int i = 0; i < ctx->count; i++) {
        if (ctx->symbols[i] == symbol) {
            return i;
        }
    }
    return -1;
}

NilFlow check_nil_copy_flow(const NilContext *ctx, NilFlow source) {
    NilFlow copy = {.reachable = source.reachable};
    if (ctx->count > 0) {
        copy.states = arena_alloc((size_t)ctx->count * sizeof *copy.states);
        if (source.states != NULL) {
            memcpy(copy.states, source.states, (size_t)ctx->count * sizeof *copy.states);
        }
    }
    return copy;
}

NilFlow check_nil_join_flow(const NilContext *ctx, NilFlow a, NilFlow b) {
    if (!a.reachable) {
        return b;
    }
    if (!b.reachable) {
        return a;
    }
    NilFlow out = check_nil_copy_flow(ctx, a);
    for (int i = 0; i < ctx->count; i++) {
        if (a.states[i] != b.states[i]) {
            out.states[i] = NIL_MAYBE;
        }
    }
    return out;
}

bool check_nil_is_nil_literal(const Expression *expr) {
    return expr != NULL && expr->kind == EXPRESSION_INT && expr->int_literal.literal_type == TYPE_POINTER;
}

bool check_nil_is_non_nil_expr(const NilContext *ctx, NilFlow flow, const Expression *expr) {
    if (expr == NULL) {
        return false;
    }
    if (expr->kind == EXPRESSION_ADDRESS || expr->kind == EXPRESSION_STRING) {
        return true;
    }
    if (expr->kind == EXPRESSION_NAME) {
        int slot = check_nil_symbol_slot(ctx, expr->name.symbol);
        if (slot >= 0) {
            return flow.states[slot] == NIL_NON_NULL;
        }
        return expr->shape != NULL && !expr->shape->nullable;
    }
    if (expr->shape != NULL && expr->shape->kind == TYPE_POINTER && !expr->shape->nullable && !check_nil_is_nil_literal(expr)) {
        return true;
    }
    return false;
}

void check_nil_refine_condition(const NilContext *ctx, const Expression *cond, NilFlow *when_true, NilFlow *when_false) {
    if (cond == NULL) {
        return;
    }
    if (cond->kind == EXPRESSION_UNARY && cond->unary.operator == OP_NOT) {
        check_nil_refine_condition(ctx, cond->unary.operand, when_false, when_true);
        return;
    }
    if (cond->kind == EXPRESSION_BINARY && cond->binary.operator == OP_AND) {
        NilFlow mid_false = check_nil_copy_flow(ctx, *when_false);
        check_nil_refine_condition(ctx, cond->binary.left, when_true, &mid_false);
        check_nil_refine_condition(ctx, cond->binary.right, when_true, &mid_false);
        return;
    }
    if (cond->kind == EXPRESSION_BINARY && cond->binary.operator == OP_OR) {
        NilFlow mid_true = check_nil_copy_flow(ctx, *when_true);
        check_nil_refine_condition(ctx, cond->binary.left, &mid_true, when_false);
        check_nil_refine_condition(ctx, cond->binary.right, &mid_true, when_false);
        return;
    }
    if (cond->kind == EXPRESSION_BINARY &&
        (cond->binary.operator == OP_EQUAL || cond->binary.operator == OP_NOT_EQUAL)) {
        const Expression *left = cond->binary.left;
        const Expression *right = cond->binary.right;
        const Symbol *sym = NULL;
        if (left->kind == EXPRESSION_NAME && check_nil_is_nil_literal(right)) {
            sym = left->name.symbol;
        } else if (right->kind == EXPRESSION_NAME && check_nil_is_nil_literal(left)) {
            sym = right->name.symbol;
        }
        int slot = check_nil_symbol_slot(ctx, sym);
        if (slot >= 0) {
            if (cond->binary.operator == OP_NOT_EQUAL) {
                when_true->states[slot] = NIL_NON_NULL;
                when_false->states[slot] = NIL_NULL;
            } else {
                when_true->states[slot] = NIL_NULL;
                when_false->states[slot] = NIL_NON_NULL;
            }
        }
    }
}

void check_nil_require_non_nil(const NilContext *ctx, NilFlow flow, const Expression *ptr, const char *action) {
    if (!flow.reachable || ptr == NULL || ptr->shape == NULL || !ptr->shape->nullable) {
        return;
    }
    if (ptr->kind == EXPRESSION_NAME) {
        int slot = check_nil_symbol_slot(ctx, ptr->name.symbol);
        if (slot >= 0 && flow.states[slot] == NIL_NON_NULL) {
            return;
        }
        compile_error(ptr->line, ptr->column, "cannot %s nullable pointer '%s' without checking 'if %s != nil'",
                      action, ptr->name.name, ptr->name.name);
    }
    compile_error(ptr->line, ptr->column, "cannot %s nullable pointer without checking '!= nil'", action);
}
