#include "codegen/pairwise_double_loop_internal.h"

bool pairwise_expr_uses_symbol(const Expression *expr, const Symbol *sym) {
    if (expr == NULL) {
        return false;
    }
    switch (expr->kind) {
        case EXPRESSION_NAME:
            return expr->name.symbol == sym;
        case EXPRESSION_UNARY:
            return pairwise_expr_uses_symbol(expr->unary.operand, sym);
        case EXPRESSION_BINARY:
            return pairwise_expr_uses_symbol(expr->binary.left, sym) ||
                   pairwise_expr_uses_symbol(expr->binary.right, sym);
        case EXPRESSION_CALL:
            return pairwise_expr_uses_symbol(LIST_AT(expr->call.arguments, Expression, 0), sym);
        default:
            return false;
    }
}

int pairwise_expr_depth(const PairwiseDoubleLoop *loop, const Expression *expr) {
    switch (expr->kind) {
        case EXPRESSION_DOUBLE:
        case EXPRESSION_NAME:
            return 1;
        case EXPRESSION_INDEX:
            return loop->avx ? 2 : 1;
        case EXPRESSION_UNARY:
            return pairwise_expr_depth(loop, expr->unary.operand) + 1;
        case EXPRESSION_CALL:
            return pairwise_expr_depth(loop, LIST_AT(expr->call.arguments, Expression, 0));
        case EXPRESSION_BINARY: {
            int l = pairwise_expr_depth(loop, expr->binary.left);
            int r = pairwise_expr_depth(loop, expr->binary.right);
            int need = l > r + 1 ? l : r + 1;
            return need < 2 ? 2 : need;
        }
        default:
            return 1;
    }
}

int pairwise_array_write_regs_needed(const PairwiseDoubleLoop *loop, const Symbol *array) {
    int inv = 0;
    for (int i = 0; i < loop->invariant_count; i++) {
        for (int w = 0; w < loop->write_count; w++) {
            if (loop->writes[w].array == array &&
                pairwise_expr_uses_symbol(loop->writes[w].value, loop->invariants[i])) {
                inv++;
                break;
            }
        }
    }
    int temps = 0;
    for (int t = 0; t < loop->temp_count; t++) {
        for (int w = 0; w < loop->write_count; w++) {
            if (loop->writes[w].array == array &&
                pairwise_expr_uses_symbol(loop->writes[w].value, loop->temps[t])) {
                temps++;
                break;
            }
        }
    }
    int max_depth = 2;
    for (int w = 0; w < loop->write_count; w++) {
        if (loop->writes[w].array == array) {
            int d = pairwise_expr_depth(loop, loop->writes[w].value);
            if (d > max_depth) {
                max_depth = d;
            }
        }
    }
    int scratch = max_depth > 3 ? max_depth : 3;
    return loop->n + inv + temps + scratch;
}

bool pairwise_can_cache_write_arrays(const PairwiseDoubleLoop *loop) {
    if (!loop->avx || loop->n > 6 || loop->temp_count == 0) {
        return false;
    }
    for (int a = 0; a < loop->write_array_count; a++) {
        if (pairwise_array_write_regs_needed(loop, loop->write_arrays[a]) > PAIRWISE_REGISTERS) {
            return false;
        }
    }
    return true;
}
