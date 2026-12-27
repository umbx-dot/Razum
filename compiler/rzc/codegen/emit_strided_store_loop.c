#include "codegen/codegen.h"

#include <inttypes.h>
#include <stdint.h>

typedef struct {
    const Symbol *index;
    Expression *bound;
    Expression *step_expr;
    const Symbol *dst;
    ValueType elem_type;
    int64_t const_val;
    bool inclusive;
} StridedStoreLoop;

static bool valid_stride_int(ValueType type) {
    return type == TYPE_SBYTE || type == TYPE_BYTE || type == TYPE_SHORT || type == TYPE_USHORT ||
           type == TYPE_INT || type == TYPE_UINT || type == TYPE_LONG;
}

static const Symbol *stride_sym(const Expression *expr) {
    while (expr != NULL && expr->kind == EXPRESSION_CAST && valid_stride_int(expr->type)) {
        expr = expr->cast.operand;
    }
    return expr != NULL && expr->kind == EXPRESSION_NAME ? expr->name.symbol : NULL;
}

static bool plan_strided_store(StridedStoreLoop *loop, const Statement *statement) {
    const Statement *step = statement->for_statement.step;
    const Expression *condition = statement->for_statement.condition;
    if (step == NULL || step->kind != STATEMENT_ASSIGNMENT || step->assignment.operator != OP_ADD ||
        condition == NULL || condition->kind != EXPRESSION_BINARY) {
        return false;
    }
    Operator cmp = condition->binary.operator;
    if (cmp != OP_LESS && cmp != OP_LESS_EQUAL) {
        return false;
    }
    const Symbol *index = stride_sym(step->assignment.target);
    if (index == NULL || !valid_stride_int(index->type) ||
        index->register_name == NULL || stride_sym(condition->binary.left) != index) {
        return false;
    }
    Expression *step_expr = step->assignment.value;
    if (step_expr->kind == EXPRESSION_INT) {
        if (step_expr->int_literal.too_large || step_expr->int_literal.value <= 0 ||
            step_expr->int_literal.value > INT32_MAX) {
            return false;
        }
    } else {
        const Symbol *ssym = stride_sym(step_expr);
        if (ssym == NULL || ssym == index || !valid_stride_int(ssym->type) ||
            ssym->kind == SYMBOL_GLOBAL || ssym->is_reference) {
            return false;
        }
    }
    Expression *bound = condition->binary.right;
    if (bound->kind == EXPRESSION_INT) {
        if (bound->int_literal.too_large || bound->int_literal.value < INT32_MIN || bound->int_literal.value >= INT32_MAX) {
            return false;
        }
    } else if (bound->kind == EXPRESSION_FIELD && bound->field.is_length && bound->field.base->kind == EXPRESSION_NAME) {
    } else {
        const Symbol *bsym = stride_sym(bound);
        if (bsym == NULL || bsym == index || !valid_stride_int(bsym->type) ||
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
    const Expression *target = body->assignment.target;
    if (target->kind != EXPRESSION_INDEX || stride_sym(target->index.index) != index) {
        return false;
    }
    int elem_size = type_info(target->type)->size;
    if (!is_integer(target->type) && target->type != TYPE_BOOL) {
        return false;
    }
    if (elem_size != 1 && elem_size != 2 && elem_size != 4 && elem_size != 8) {
        return false;
    }
    const Symbol *dst = stride_sym(target->index.base);
    if (dst == NULL || dst->kind == SYMBOL_GLOBAL || (dst->type != TYPE_ARRAY && dst->type != TYPE_POINTER)) {
        return false;
    }
    const Expression *val = body->assignment.value;
    while (val->kind == EXPRESSION_CAST && (is_integer(val->type) || val->type == TYPE_BOOL)) {
        val = val->cast.operand;
    }
    if (val->kind != EXPRESSION_INT || val->int_literal.too_large ||
        val->int_literal.value < INT32_MIN || val->int_literal.value > INT32_MAX) {
        return false;
    }
    loop->index = index;
    loop->bound = bound;
    loop->step_expr = step_expr;
    loop->dst = dst;
    loop->elem_type = target->type;
    loop->const_val = val->int_literal.value;
    loop->inclusive = cmp == OP_LESS_EQUAL;
    return true;
}

bool emit_strided_store_loop_prefix(FunctionContext *context, const Statement *statement) {
    StridedStoreLoop loop = {0};
    if (!plan_strided_store(&loop, statement)) {
        return false;
    }
    const char *top = new_label(context, "sfast");
    const char *scalar = new_label(context, "sscalar");
    const char *index = loop.index->register_name;
    int scale = type_info(loop.elem_type)->size;

    emit_int(context, loop.bound);
    emit(context, "mov r10, rax");
    emit(context, "cmp %s, r10", index);
    emit(context, "%s %s", loop.inclusive ? "jg" : "jge", scalar);

    emit_int(context, loop.step_expr);
    emit(context, "mov r9, rax");
    emit(context, "test r9, r9");
    emit(context, "jle %s", scalar);
    emit(context, "cmp r9, 2147483647");
    emit(context, "ja %s", scalar);

    if (loop.dst->type == TYPE_ARRAY) {
        emit(context, "test %s, %s", index, index);
        emit(context, "js %s", scalar);
        if (loop.dst->shape->count >= 0) {
            emit(context, "cmp r10, %d", loop.dst->shape->count);
        } else {
            emit(context, "cmp r10, qword [rsp + %s]", loop.dst->length_label);
        }
        emit(context, "%s %s", loop.inclusive ? "jae" : "ja", scalar);
    }

    if (loop.dst->type == TYPE_ARRAY && !loop.dst->is_reference && !managed_array(loop.dst->shape)) {
        emit(context, "lea r8, [rsp + %s]", loop.dst->label);
    } else {
        emit(context, "mov r8, %s", memory_operand(loop.dst).text);
    }

    emit_label(context, top);
    if (scale == 1) {
        emit(context, "mov %s [r8 + %s], %" PRId64, size_word(loop.elem_type), index, loop.const_val);
    } else {
        emit(context, "mov %s [r8 + %s*%d], %" PRId64, size_word(loop.elem_type), index, scale, loop.const_val);
    }
    emit(context, "add %s, r9", index);
    emit(context, "cmp %s, r10", index);
    emit(context, "%s %s", loop.inclusive ? "jle" : "jl", top);
    emit_label(context, scalar);
    return true;
}
