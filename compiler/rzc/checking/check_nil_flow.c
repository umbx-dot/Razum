#include "checking/check_nil_internal.h"

#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"

#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"
#endif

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
#ifdef RAZUM_NATIVE_FRONTEND
    if (ctx->count > 0) {
        int32_t *va = arena_alloc((size_t)ctx->count * sizeof *va);
        int32_t *vb = arena_alloc((size_t)ctx->count * sizeof *vb);
        int32_t *vo = arena_alloc((size_t)ctx->count * sizeof *vo);
        for (int i = 0; i < ctx->count; i++) {
            va[i] = (int32_t)a.states[i];
            vb[i] = (int32_t)b.states[i];
        }
        NativeSafetyNilMergeRequest req = {
            .count = ctx->count,
            .a_reachable = a.reachable ? 1 : 0,
            .b_reachable = b.reachable ? 1 : 0,
            .a_states = va,
            .b_states = vb,
            .out_states = vo,
        };
        rzc_safety_nil_merge_states(&req);
        for (int i = 0; i < ctx->count; i++) {
            out.states[i] = (NilState)vo[i];
        }
    }
#else
    for (int i = 0; i < ctx->count; i++) {
        if (a.states[i] != b.states[i]) {
            out.states[i] = NIL_MAYBE;
        }
    }
#endif
    return out;
}

bool check_nil_is_nil_literal(const Expression *expr) {
    return expr != NULL && expr->kind == EXPRESSION_INT && expr->int_literal.literal_type == TYPE_POINTER;
}

bool check_nil_is_non_nil_expr(const NilContext *ctx, NilFlow flow, const Expression *expr) {
    if (expr == NULL) {
        return false;
    }
#ifdef RAZUM_NATIVE_FRONTEND
    int slot = expr->kind == EXPRESSION_NAME ? check_nil_symbol_slot(ctx, expr->name.symbol) : -1;
    NativeSafetyNilRefineRequest req = {
        .mode = 2,
        .is_nil_lit = check_nil_is_nil_literal(expr) ? 1 : 0,
        .is_addr_or_str = (expr->kind == EXPRESSION_ADDRESS || expr->kind == EXPRESSION_STRING) ? 1 : 0,
        .is_name = expr->kind == EXPRESSION_NAME ? 1 : 0,
        .has_slot = slot >= 0 ? 1 : 0,
        .state = slot >= 0 ? (int32_t)flow.states[slot] : 0,
        .has_non_null_shape = (expr->shape != NULL && !expr->shape->nullable) ? 1 : 0,
        .is_ptr_non_null = (expr->shape != NULL && expr->shape->kind == TYPE_POINTER && !expr->shape->nullable) ? 1 : 0,
    };
    return rzc_safety_nil_refine(&req) == NIL_NON_NULL;
#else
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
#endif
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
#ifdef RAZUM_NATIVE_FRONTEND
            int32_t t_val = (int32_t)when_true->states[slot];
            int32_t f_val = (int32_t)when_false->states[slot];
            NativeSafetyNilRefineRequest req = {
                .mode = 0,
                .slot = 0,
                .count = 1,
                .is_not_equal = cond->binary.operator == OP_NOT_EQUAL ? 1 : 0,
                .true_states = &t_val,
                .false_states = &f_val,
            };
            rzc_safety_nil_refine(&req);
            when_true->states[slot] = (NilState)t_val;
            when_false->states[slot] = (NilState)f_val;
#else
            if (cond->binary.operator == OP_NOT_EQUAL) {
                when_true->states[slot] = NIL_NON_NULL;
                when_false->states[slot] = NIL_NULL;
            } else {
                when_true->states[slot] = NIL_NULL;
                when_false->states[slot] = NIL_NON_NULL;
            }
#endif
        }
    }
}

void check_nil_require_non_nil(const NilContext *ctx, NilFlow flow, const Expression *ptr, const char *action) {
    if (!flow.reachable || ptr == NULL || ptr->shape == NULL || !ptr->shape->nullable) {
        return;
    }
    if (ptr->kind == EXPRESSION_NAME) {
        int slot = check_nil_symbol_slot(ctx, ptr->name.symbol);
#ifdef RAZUM_NATIVE_FRONTEND
        NativeSafetyNilRefineRequest req = {
            .mode = 1,
            .reachable = flow.reachable ? 1 : 0,
            .nullable = ptr->shape->nullable ? 1 : 0,
            .has_slot = slot >= 0 ? 1 : 0,
            .state = slot >= 0 ? (int32_t)flow.states[slot] : 0,
        };
        if (rzc_safety_nil_refine(&req) != 0) {
            return;
        }
#else
        if (slot >= 0 && flow.states[slot] == NIL_NON_NULL) {
            return;
        }
#endif
        compile_error(ptr->line, ptr->column, "cannot %s nullable pointer '%s' without checking 'if %s != nil'",
                      action, ptr->name.name, ptr->name.name);
    }
    compile_error(ptr->line, ptr->column, "cannot %s nullable pointer without checking '!= nil'", action);
}
