#include "codegen/byte_fill_loop.h"

static bool valid_fill_bound(ValueType type) {
    return type == TYPE_SBYTE || type == TYPE_BYTE || type == TYPE_SHORT || type == TYPE_USHORT ||
           type == TYPE_INT || type == TYPE_UINT || type == TYPE_LONG;
}

static const Symbol *fill_sym(const Expression *expr) {
    while (expr != NULL && expr->kind == EXPRESSION_CAST && valid_fill_bound(expr->type)) {
        expr = expr->cast.operand;
    }
    return expr != NULL && expr->kind == EXPRESSION_NAME ? expr->name.symbol : NULL;
}

static bool is_byte_storage(const Expression *expr, const Symbol *index, const Symbol **base_out, bool allow_string) {
    if (expr->kind != EXPRESSION_INDEX || (expr->type != TYPE_BYTE && expr->type != TYPE_CHAR && expr->type != TYPE_SBYTE)) {
        return false;
    }
    if (fill_sym(expr->index.index) != index) {
        return false;
    }
    const Symbol *base = fill_sym(expr->index.base);
    if (base == NULL || base->kind == SYMBOL_GLOBAL) {
        return false;
    }
    if (base->type != TYPE_POINTER && base->type != TYPE_ARRAY && !(allow_string && base->type == TYPE_STRING)) {
        return false;
    }
    *base_out = base;
    return true;
}

static bool match_affine_term(const Expression *expr, const Symbol *index, uint8_t *mul, uint8_t *add) {
    while (expr->kind == EXPRESSION_CAST && is_integer(expr->type)) {
        expr = expr->cast.operand;
    }
    if (expr->kind == EXPRESSION_INT && !expr->int_literal.too_large) {
        *mul = 0;
        *add = (uint8_t)(expr->int_literal.value & 255);
        return true;
    }
    if (fill_sym(expr) == index) {
        *mul = 1;
        *add = 0;
        return true;
    }
    if (expr->kind != EXPRESSION_BINARY) {
        return false;
    }
    Operator op = expr->binary.operator;
    uint8_t lm = 0, la = 0, rm = 0, ra = 0;
    if (!match_affine_term(expr->binary.left, index, &lm, &la) ||
        !match_affine_term(expr->binary.right, index, &rm, &ra)) {
        return false;
    }
    if (op == OP_ADD) {
        *mul = (uint8_t)(lm + rm);
        *add = (uint8_t)(la + ra);
        return true;
    }
    if (op == OP_SUBTRACT) {
        *mul = (uint8_t)(lm - rm);
        *add = (uint8_t)(la - ra);
        return true;
    }
    if (op == OP_MULTIPLY && (lm == 0 || rm == 0)) {
        *mul = (uint8_t)(lm * ra + rm * la);
        *add = (uint8_t)(la * ra);
        return true;
    }
    return false;
}

bool plan_byte_fill(ByteFillLoop *loop, const Statement *statement) {
    const Statement *step = statement->for_statement.step;
    const Expression *condition = statement->for_statement.condition;
    if (step == NULL || step->kind != STATEMENT_INCREMENT || !step->increment.is_increment ||
        condition == NULL || condition->kind != EXPRESSION_BINARY) {
        return false;
    }
    Operator cmp = condition->binary.operator;
    if (cmp != OP_LESS && cmp != OP_LESS_EQUAL) {
        return false;
    }
    const Symbol *index = fill_sym(step->increment.target);
    if (index == NULL || !valid_fill_bound(index->type) ||
        index->register_name == NULL || fill_sym(condition->binary.left) != index) {
        return false;
    }
    Expression *bound = condition->binary.right;
    if (bound->kind == EXPRESSION_INT) {
        if (bound->int_literal.too_large || bound->int_literal.value < INT32_MIN || bound->int_literal.value >= INT32_MAX) {
            return false;
        }
    } else if (bound->kind == EXPRESSION_FIELD && bound->field.is_length && bound->field.base->kind == EXPRESSION_NAME) {
    } else {
        const Symbol *bsym = fill_sym(bound);
        if (bsym == NULL || bsym == index || !valid_fill_bound(bsym->type) ||
            bsym->kind == SYMBOL_GLOBAL || bsym->is_reference) {
            return false;
        }
    }
    const Statement *body = statement->for_statement.body;
    if (body->kind == STATEMENT_BLOCK && body->block.count == 1) {
        body = LIST_AT(body->block, Statement, 0);
    }
    if (body->kind != STATEMENT_ASSIGNMENT || body->assignment.operator != OP_ASSIGN) {
        return false;
    }
    if (!is_byte_storage(body->assignment.target, index, &loop->dst, false)) {
        return false;
    }
    loop->index = index;
    loop->bound = bound;
    loop->inclusive = cmp == OP_LESS_EQUAL;
    loop->mask = 255;

    const Expression *val = body->assignment.value;
    while (val->kind == EXPRESSION_CAST && is_integer(val->type)) {
        val = val->cast.operand;
    }
    if (is_byte_storage(val, index, &loop->src, true)) {
        loop->kind = BYTE_FILL_COPY;
        return true;
    }
    const Symbol *vsym = fill_sym(val);
    if (vsym != NULL && vsym != index && vsym->kind != SYMBOL_GLOBAL && !vsym->is_reference && is_integer(vsym->type)) {
        loop->kind = BYTE_FILL_CONST;
        loop->const_sym = vsym;
        return true;
    }
    if (val->kind == EXPRESSION_BINARY && val->binary.operator == OP_BIT_AND &&
        val->binary.right->kind == EXPRESSION_INT && !val->binary.right->int_literal.too_large) {
        loop->mask = (uint8_t)(val->binary.right->int_literal.value & 255);
        val = val->binary.left;
    }
    if (match_affine_term(val, index, &loop->mul, &loop->add)) {
        if (loop->mul == 0) {
            loop->kind = BYTE_FILL_CONST;
            loop->add = (uint8_t)(loop->add & loop->mask);
        } else {
            loop->kind = BYTE_FILL_AFFINE;
        }
        return true;
    }
    return false;
}
