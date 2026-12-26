#include "codegen/pairwise_double_loop.h"

#include <string.h>

static const Symbol *symbol_of(const Expression *expression) {
    return expression != NULL && expression->kind == EXPRESSION_NAME ? expression->name.symbol : NULL;
}

static bool valid_index(const Symbol *symbol) {
    return symbol != NULL && is_integer(symbol->type) && !symbol->is_reference;
}

static bool is_sqrt_call(const Expression *expression) {
    return expression->kind == EXPRESSION_CALL && expression->call.target != NULL &&
           expression->call.target->source_path != NULL &&
           strcmp(expression->call.target->source_path, "<rzc>/libraries/math/real/sqrt.rz") == 0 &&
           expression->call.arguments.count == 1;
}

static bool add_unique(const Symbol **list, int *count, int limit, const Symbol *symbol) {
    for (int i = 0; i < *count; i++) {
        if (list[i] == symbol) {
            return true;
        }
    }
    if (*count >= limit) {
        return false;
    }
    list[(*count)++] = symbol;
    return true;
}

static bool valid_local_double_array(const Symbol *base, int n) {
    return base != NULL && base->type == TYPE_ARRAY && !base->is_reference && base->kind != SYMBOL_GLOBAL &&
           !managed_array(base->shape) && base->shape != NULL && base->shape->count >= n;
}

static bool parse_pair_index(const Expression *expr, const PairwiseDoubleLoop *loop, bool *use_j) {
    const Symbol *sym = symbol_of(expr);
    if (sym == loop->outer_index) {
        *use_j = false;
        return true;
    }
    if (sym == loop->inner_index) {
        *use_j = true;
        return true;
    }
    return false;
}

static bool is_temp_symbol(const PairwiseDoubleLoop *loop, const Symbol *symbol) {
    for (int i = 0; i < loop->temp_count; i++) {
        if (loop->temps[i] == symbol) {
            return true;
        }
    }
    return false;
}

static bool validate_expr(PairwiseDoubleLoop *loop, const Expression *expr) {
    if (expr == NULL || expr->type != TYPE_DOUBLE) {
        return false;
    }
    switch (expr->kind) {
        case EXPRESSION_DOUBLE:
            return true;
        case EXPRESSION_NAME: {
            const Symbol *sym = expr->name.symbol;
            if (is_temp_symbol(loop, sym)) {
                return true;
            }
            if (sym->type != TYPE_DOUBLE || sym->is_reference || sym->kind == SYMBOL_GLOBAL) {
                return false;
            }
            return add_unique(loop->invariants, &loop->invariant_count, PAIRWISE_MAX_INVARIANTS, sym);
        }
        case EXPRESSION_INDEX: {
            const Symbol *base = symbol_of(expr->index.base);
            bool use_j = false;
            if (!valid_local_double_array(base, loop->n) || !parse_pair_index(expr->index.index, loop, &use_j)) {
                return false;
            }
            return add_unique(loop->read_arrays, &loop->read_array_count, PAIRWISE_MAX_ARRAYS, base);
        }
        case EXPRESSION_UNARY:
            return expr->unary.operator == OP_NEGATE && validate_expr(loop, expr->unary.operand);
        case EXPRESSION_BINARY: {
            Operator op = expr->binary.operator;
            if (op != OP_ADD && op != OP_SUBTRACT && op != OP_MULTIPLY && op != OP_DIVIDE) {
                return false;
            }
            return validate_expr(loop, expr->binary.left) && validate_expr(loop, expr->binary.right);
        }
        case EXPRESSION_CALL:
            return is_sqrt_call(expr) && validate_expr(loop, LIST_AT(expr->call.arguments, Expression, 0));
        default:
            return false;
    }
}

static const Expression *unwrap_int_cast(const Expression *expr) {
    while (expr != NULL && expr->kind == EXPRESSION_CAST && is_integer(expr->type)) {
        expr = expr->cast.operand;
    }
    return expr;
}

static bool match_init_zero(const Statement *initial, const Symbol **out) {
    if (initial == NULL || initial->kind != STATEMENT_DECLARATION) {
        return false;
    }
    const Symbol *sym = initial->declaration.symbol;
    const Expression *val = unwrap_int_cast(initial->declaration.initial);
    if (!valid_index(sym) || val == NULL || val->kind != EXPRESSION_INT || val->int_literal.too_large ||
        val->int_literal.value != 0) {
        return false;
    }
    *out = sym;
    return true;
}

static bool match_init_plus_one(const Statement *initial, const Symbol *outer, const Symbol **out) {
    if (initial == NULL || initial->kind != STATEMENT_DECLARATION) {
        return false;
    }
    const Symbol *sym = initial->declaration.symbol;
    const Expression *val = unwrap_int_cast(initial->declaration.initial);
    if (!valid_index(sym) || sym == outer || val == NULL || val->kind != EXPRESSION_BINARY ||
        val->binary.operator != OP_ADD) {
        return false;
    }
    const Expression *left = val->binary.left;
    const Expression *right = val->binary.right;
    bool ok = (symbol_of(left) == outer && right->kind == EXPRESSION_INT && !right->int_literal.too_large &&
               right->int_literal.value == 1) ||
              (symbol_of(right) == outer && left->kind == EXPRESSION_INT && !left->int_literal.too_large &&
               left->int_literal.value == 1);
    if (!ok) {
        return false;
    }
    *out = sym;
    return true;
}

static bool match_less_const(const Expression *condition, const Symbol *index, int *bound) {
    if (condition == NULL || condition->kind != EXPRESSION_BINARY || condition->binary.operator != OP_LESS ||
        symbol_of(condition->binary.left) != index) {
        return false;
    }
    const Expression *right = condition->binary.right;
    if (right->kind != EXPRESSION_INT || right->int_literal.too_large ||
        right->int_literal.value < PAIRWISE_MIN_N || right->int_literal.value > PAIRWISE_MAX_N) {
        return false;
    }
    *bound = (int)right->int_literal.value;
    return true;
}

static bool match_increment(const Statement *step, const Symbol *index) {
    return step != NULL && step->kind == STATEMENT_INCREMENT && step->increment.is_increment &&
           symbol_of(step->increment.target) == index;
}

bool plan_pairwise_double_loop(PairwiseDoubleLoop *loop, const Statement *statement) {
    int outer_n = 0;
    if (!match_init_zero(statement->for_statement.initial, &loop->outer_index) ||
        !match_less_const(statement->for_statement.condition, loop->outer_index, &outer_n) ||
        !match_increment(statement->for_statement.step, loop->outer_index)) {
        return false;
    }
    const Statement *inner = statement->for_statement.body;
    if (inner != NULL && inner->kind == STATEMENT_BLOCK) {
        if (inner->block.count != 1 || inner->owner_drops != NULL) {
            return false;
        }
        inner = LIST_AT(inner->block, Statement, 0);
    }
    if (inner == NULL || inner->kind != STATEMENT_FOR) {
        return false;
    }
    int inner_n = 0;
    if (!match_init_plus_one(inner->for_statement.initial, loop->outer_index, &loop->inner_index) ||
        !match_less_const(inner->for_statement.condition, loop->inner_index, &inner_n) ||
        inner_n != outer_n || !match_increment(inner->for_statement.step, loop->inner_index)) {
        return false;
    }
    const Statement *body = inner->for_statement.body;
    if (body == NULL || body->kind != STATEMENT_BLOCK || body->block.count == 0 || body->owner_drops != NULL) {
        return false;
    }
    loop->n = outer_n;
    bool seen_write = false;
    for (int idx = 0; idx < body->block.count; idx++) {
        const Statement *stmt = LIST_AT(body->block, Statement, idx);
        if (stmt->kind == STATEMENT_DECLARATION) {
            if (seen_write || loop->temp_count >= PAIRWISE_MAX_TEMPS) {
                return false;
            }
            const Symbol *sym = stmt->declaration.symbol;
            if (sym->type != TYPE_DOUBLE || sym->is_reference || sym->kind == SYMBOL_GLOBAL ||
                !validate_expr(loop, stmt->declaration.initial)) {
                return false;
            }
            loop->temps[loop->temp_count] = sym;
            loop->temp_inits[loop->temp_count] = stmt->declaration.initial;
            loop->temp_count++;
        } else if (stmt->kind == STATEMENT_ASSIGNMENT) {
            seen_write = true;
            if (loop->write_count >= PAIRWISE_MAX_WRITES) {
                return false;
            }
            Operator op = stmt->assignment.operator;
            if (op != OP_ADD && op != OP_SUBTRACT) {
                return false;
            }
            const Expression *target = stmt->assignment.target;
            if (target->kind != EXPRESSION_INDEX || target->type != TYPE_DOUBLE) {
                return false;
            }
            const Symbol *base = symbol_of(target->index.base);
            bool use_j = false;
            if (!valid_local_double_array(base, loop->n) || !parse_pair_index(target->index.index, loop, &use_j)) {
                return false;
            }
            if (!add_unique(loop->write_arrays, &loop->write_array_count, PAIRWISE_MAX_ARRAYS, base) ||
                !validate_expr(loop, stmt->assignment.value)) {
                return false;
            }
            loop->writes[loop->write_count++] = (PairwiseWrite){base, use_j, op, stmt->assignment.value};
        } else {
            return false;
        }
    }
    if (loop->write_count == 0) {
        return false;
    }
    for (int r = 0; r < loop->read_array_count; r++) {
        for (int w = 0; w < loop->write_array_count; w++) {
            if (loop->read_arrays[r] == loop->write_arrays[w]) {
                return false;
            }
        }
    }
    return true;
}
