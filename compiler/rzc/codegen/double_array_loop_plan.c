#include "codegen/double_array_loop_internal.h"

static bool valid_bound_type(ValueType type) {
    return type == TYPE_SBYTE || type == TYPE_BYTE || type == TYPE_SHORT || type == TYPE_USHORT ||
           type == TYPE_INT || type == TYPE_UINT || type == TYPE_LONG;
}

static const Symbol *symbol_of(const Expression *expression) {
    while (expression != NULL && expression->kind == EXPRESSION_CAST && valid_bound_type(expression->type)) {
        expression = expression->cast.operand;
    }
    return expression != NULL && expression->kind == EXPRESSION_NAME ? expression->name.symbol : NULL;
}

static bool valid_index_type(ValueType type) {
    return valid_bound_type(type);
}

static bool parse_stride_index(const Expression *expr, const Symbol *index, const Symbol **offset_symbol, int64_t *offset_const) {
    *offset_symbol = NULL;
    *offset_const = 0;
    if (symbol_of(expr) == index) {
        return true;
    }
    if (expr->kind != EXPRESSION_BINARY || expr->binary.operator != OP_ADD || !valid_index_type(expr->binary.operation)) {
        return false;
    }
    const Expression *left = expr->binary.left;
    const Expression *right = expr->binary.right;
    const Expression *other = NULL;
    if (symbol_of(left) == index) {
        other = right;
    } else if (symbol_of(right) == index) {
        other = left;
    } else {
        return false;
    }
    if (other->kind == EXPRESSION_INT && !other->int_literal.too_large &&
        other->int_literal.value >= INT32_MIN && other->int_literal.value <= INT32_MAX) {
        *offset_const = other->int_literal.value;
        return true;
    }
    const Symbol *sym = symbol_of(other);
    if (sym != NULL && valid_index_type(sym->type) && sym != index && sym->kind != SYMBOL_GLOBAL && !sym->is_reference) {
        *offset_symbol = sym;
        return true;
    }
    return false;
}

static bool parse_double_access(const Expression *expr, const Symbol *index, StrideAccess *access) {
    if (expr->kind != EXPRESSION_INDEX || expr->type != TYPE_DOUBLE) {
        return false;
    }
    const Symbol *base = symbol_of(expr->index.base);
    if (base == NULL || base->kind == SYMBOL_GLOBAL) {
        return false;
    }
    if (base->type != TYPE_POINTER && base->type != TYPE_ARRAY) {
        return false;
    }
    if (!parse_stride_index(expr->index.index, index, &access->offset_symbol, &access->offset_const)) {
        return false;
    }
    access->base = base;
    return true;
}

static bool invariant_double(const Expression *expr) {
    if (expr->kind == EXPRESSION_DOUBLE) {
        return true;
    }
    const Symbol *sym = symbol_of(expr);
    return sym != NULL && sym->type == TYPE_DOUBLE && !sym->is_reference;
}

static bool same_scale(const Expression *a, const Expression *b) {
    if (a == NULL || b == NULL) {
        return a == b;
    }
    if (a->kind != b->kind) {
        return false;
    }
    if (a->kind == EXPRESSION_DOUBLE) {
        return double_bits(a->double_literal) == double_bits(b->double_literal);
    }
    return symbol_of(a) != NULL && symbol_of(a) == symbol_of(b);
}

static bool same_stride_access(const StrideAccess *a, const StrideAccess *b) {
    return a->base == b->base && a->offset_symbol == b->offset_symbol && a->offset_const == b->offset_const;
}

static bool parse_double_op(const Statement *stmt, const Symbol *index, DoubleArrayOp *out, Expression **scale) {
    if (stmt->kind != STATEMENT_ASSIGNMENT) {
        return false;
    }
    Operator op = stmt->assignment.operator;
    if (op != OP_ADD && op != OP_SUBTRACT && op != OP_ASSIGN) {
        return false;
    }
    if (!parse_double_access(stmt->assignment.target, index, &out->dst)) {
        return false;
    }
    Expression *value = stmt->assignment.value;
    if (op == OP_ASSIGN && value->kind == EXPRESSION_BINARY && value->type == TYPE_DOUBLE &&
        (value->binary.operator == OP_ADD || value->binary.operator == OP_SUBTRACT)) {
        StrideAccess left_acc = {0};
        StrideAccess right_acc = {0};
        if (parse_double_access(value->binary.left, index, &left_acc) && same_stride_access(&left_acc, &out->dst)) {
            op = value->binary.operator;
            value = value->binary.right;
        } else if (value->binary.operator == OP_ADD &&
                   parse_double_access(value->binary.right, index, &right_acc) && same_stride_access(&right_acc, &out->dst)) {
            op = OP_ADD;
            value = value->binary.left;
        }
    }
    *scale = NULL;
    if (value->kind == EXPRESSION_BINARY && value->binary.operator == OP_MULTIPLY && value->type == TYPE_DOUBLE) {
        if (invariant_double(value->binary.left) && parse_double_access(value->binary.right, index, &out->src)) {
            *scale = value->binary.left;
        } else if (invariant_double(value->binary.right) && parse_double_access(value->binary.left, index, &out->src)) {
            *scale = value->binary.right;
        } else {
            return false;
        }
    } else if (!parse_double_access(value, index, &out->src)) {
        return false;
    }
    out->op = op;
    return true;
}

bool double_array_plan_loop(DoubleArrayLoop *loop, const Statement *statement, bool avx) {
    const Statement *step = statement->for_statement.step;
    const Expression *condition = statement->for_statement.condition;
    if (step == NULL || step->kind != STATEMENT_INCREMENT || !step->increment.is_increment ||
        condition == NULL || condition->kind != EXPRESSION_BINARY || condition->binary.operator != OP_LESS) {
        return false;
    }
    const Symbol *index = symbol_of(step->increment.target);
    if (index == NULL || !valid_index_type(index->type) || index->register_name == NULL ||
        symbol_of(condition->binary.left) != index) {
        return false;
    }
    Expression *bound = condition->binary.right;
    if (bound->kind == EXPRESSION_INT) {
        if (bound->int_literal.too_large || bound->int_literal.value < INT32_MIN || bound->int_literal.value > INT32_MAX) {
            return false;
        }
    } else if (bound->kind == EXPRESSION_FIELD && bound->field.is_length &&
               bound->field.base->kind == EXPRESSION_NAME) {
    } else {
        const Symbol *bsym = symbol_of(bound);
        if (bsym == NULL || bsym == index || !valid_bound_type(bsym->type) || bsym->kind == SYMBOL_GLOBAL || bsym->is_reference) {
            return false;
        }
    }
    const Statement *body = statement->for_statement.body;
    int count = 1;
    if (body->kind == STATEMENT_BLOCK) {
        if (body->block.count < 1 || body->block.count > MAX_DOUBLE_ARRAY_OPS || body->owner_drops != NULL) {
            return false;
        }
        count = body->block.count;
    }
    for (int k = 0; k < count; k++) {
        const Statement *stmt = body->kind == STATEMENT_BLOCK ? LIST_AT(body->block, Statement, k) : body;
        Expression *scale = NULL;
        if (!parse_double_op(stmt, index, &loop->ops[k], &scale)) {
            return false;
        }
        if (k == 0) {
            loop->scale = scale;
        } else if (!same_scale(loop->scale, scale)) {
            return false;
        }
    }
    if (count > 1) {
        for (int a = 0; a < count; a++) {
            const Symbol *dst = loop->ops[a].dst.base;
            if (dst->type != TYPE_ARRAY || dst->is_reference || managed_array(dst->shape)) {
                return false;
            }
            for (int b = 0; b < count; b++) {
                if (a != b && dst == loop->ops[b].dst.base) {
                    return false;
                }
                if (dst == loop->ops[b].src.base) {
                    return false;
                }
            }
        }
    }
    loop->index = index;
    loop->bound = bound;
    loop->count = count;
    loop->avx = avx;
    return true;
}
