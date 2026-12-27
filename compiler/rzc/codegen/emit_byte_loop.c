#include "codegen/codegen.h"

#include <stdint.h>

typedef enum {
    BYTE_LOOP_SUM,
    BYTE_LOOP_COUNT
} ByteLoopKind;

typedef struct {
    ByteLoopKind kind;
    const Symbol *index;
    Expression *bound;
    const Symbol *base;
    const Symbol *acc;
    bool inclusive;
    bool invert_match;
    bool decrement;
    uint8_t match_value;
    bool avx;
} ByteLoop;

static bool valid_byte_bound(ValueType type) {
    return type == TYPE_SBYTE || type == TYPE_BYTE || type == TYPE_SHORT || type == TYPE_USHORT ||
           type == TYPE_INT || type == TYPE_UINT || type == TYPE_LONG;
}

static const Symbol *sym_of(const Expression *expression) {
    while (expression != NULL && expression->kind == EXPRESSION_CAST && valid_byte_bound(expression->type)) {
        expression = expression->cast.operand;
    }
    return expression != NULL && expression->kind == EXPRESSION_NAME ? expression->name.symbol : NULL;
}

static bool is_unsigned_byte_access(const Expression *expr, const Symbol *index, const Symbol **base_out) {
    if (expr->kind != EXPRESSION_INDEX || (expr->type != TYPE_BYTE && expr->type != TYPE_CHAR)) {
        return false;
    }
    if (sym_of(expr->index.index) != index) {
        return false;
    }
    const Symbol *base = sym_of(expr->index.base);
    if (base == NULL || base->kind == SYMBOL_GLOBAL) {
        return false;
    }
    if (base->type != TYPE_POINTER && base->type != TYPE_ARRAY && base->type != TYPE_STRING) {
        return false;
    }
    *base_out = base;
    return true;
}

static bool plan_byte_loop(ByteLoop *loop, const Statement *statement, bool avx) {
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
    const Symbol *index = sym_of(step->increment.target);
    if (index == NULL || !valid_byte_bound(index->type) || index->register_name == NULL ||
        sym_of(condition->binary.left) != index) {
        return false;
    }
    Expression *bound = condition->binary.right;
    if (bound->kind == EXPRESSION_INT) {
        if (bound->int_literal.too_large || bound->int_literal.value < INT32_MIN || bound->int_literal.value >= INT32_MAX) {
            return false;
        }
    } else if (bound->kind == EXPRESSION_FIELD && bound->field.is_length &&
               bound->field.base->kind == EXPRESSION_NAME) {
    } else {
        const Symbol *bsym = sym_of(bound);
        if (bsym == NULL || bsym == index || !valid_byte_bound(bsym->type) ||
            bsym->kind == SYMBOL_GLOBAL || bsym->is_reference) {
            return false;
        }
    }
    const Statement *body = statement->for_statement.body;
    if (body->kind == STATEMENT_BLOCK && body->block.count == 1) {
        body = LIST_AT(body->block, Statement, 0);
    }
    loop->index = index;
    loop->bound = bound;
    loop->inclusive = cmp == OP_LESS_EQUAL;
    loop->avx = avx;

    if (body->kind == STATEMENT_ASSIGNMENT && body->assignment.operator == OP_ADD) {
        const Symbol *acc = sym_of(body->assignment.target);
        if (acc == NULL || acc == index || acc == sym_of(bound) || acc->register_name == NULL ||
            (acc->type != TYPE_LONG && acc->type != TYPE_ULONG)) {
            return false;
        }
        const Expression *val = body->assignment.value;
        while (val->kind == EXPRESSION_CAST &&
               (val->type == TYPE_LONG || val->type == TYPE_ULONG || val->type == TYPE_INT || val->type == TYPE_UINT)) {
            val = val->cast.operand;
        }
        if (!is_unsigned_byte_access(val, index, &loop->base)) {
            return false;
        }
        loop->kind = BYTE_LOOP_SUM;
        loop->acc = acc;
        return true;
    }

    if (avx && body->kind == STATEMENT_IF && body->if_statement.else_branch == NULL) {
        const Statement *then_body = body->if_statement.then_branch;
        if (then_body->kind == STATEMENT_BLOCK && then_body->block.count == 1) {
            then_body = LIST_AT(then_body->block, Statement, 0);
        }
        if (then_body->kind != STATEMENT_INCREMENT) {
            return false;
        }
        const Symbol *acc = sym_of(then_body->increment.target);
        if (acc == NULL || acc == index || acc == sym_of(bound) || acc->register_name == NULL ||
            (acc->type != TYPE_LONG && acc->type != TYPE_ULONG)) {
            return false;
        }
        const Expression *test = body->if_statement.condition;
        if (test->kind != EXPRESSION_BINARY ||
            (test->binary.operator != OP_EQUAL && test->binary.operator != OP_NOT_EQUAL) ||
            test->binary.right->kind != EXPRESSION_INT) {
            return false;
        }
        int64_t val = test->binary.right->int_literal.value;
        if (val < 0 || val > 255) {
            return false;
        }
        if (!is_unsigned_byte_access(test->binary.left, index, &loop->base)) {
            return false;
        }
        loop->kind = BYTE_LOOP_COUNT;
        loop->acc = acc;
        loop->invert_match = test->binary.operator == OP_NOT_EQUAL;
        loop->decrement = !then_body->increment.is_increment;
        loop->match_value = (uint8_t)val;
        return true;
    }
    return false;
}

bool emit_byte_loop_prefix(FunctionContext *context, const Statement *statement) {
    ByteLoop loop = {0};
    if (!plan_byte_loop(&loop, statement, context->program->zen3)) {
        return false;
    }
    int step = loop.avx ? 32 : 16;
    const char *top = new_label(context, "bvec");
    const char *scalar = new_label(context, "bscalar");
    const char *index = loop.index->register_name;

    emit_int(context, loop.bound);
    emit(context, "cmp %s, rax", index);
    emit(context, "%s %s", loop.inclusive ? "jg" : "jge", scalar);
    if (loop.base->type == TYPE_ARRAY) {
        emit(context, "test %s, %s", index, index);
        emit(context, "js %s", scalar);
        if (loop.inclusive) {
            if (loop.base->shape->count >= 0) {
                emit(context, "cmp rax, %d", loop.base->shape->count);
            } else {
                emit(context, "cmp rax, qword [rsp + %s]", loop.base->length_label);
            }
            emit(context, "jae %s", scalar);
        } else {
            if (loop.base->shape->count >= 0) {
                emit(context, "cmp rax, %d", loop.base->shape->count);
            } else {
                emit(context, "cmp rax, qword [rsp + %s]", loop.base->length_label);
            }
            emit(context, "ja %s", scalar);
        }
    }
    emit(context, "sub rax, %s", index);
    if (loop.inclusive) {
        emit(context, "inc rax");
    }
    emit(context, "cmp rax, %d", step);
    emit(context, "jl %s", scalar);
    emit(context, "and rax, -%d", step);
    emit(context, "mov r11, rax");

    if (loop.base->type == TYPE_ARRAY && !loop.base->is_reference && !managed_array(loop.base->shape)) {
        emit(context, "lea r8, [rsp + %s]", loop.base->label);
    } else {
        emit(context, "mov r8, %s", memory_operand(loop.base).text);
    }
    emit(context, "add r8, %s", index);

    if (loop.kind == BYTE_LOOP_SUM) {
        if (loop.avx) {
            emit(context, "vpxor ymm0, ymm0, ymm0");
            emit(context, "vpxor ymm1, ymm1, ymm1");
            emit_label(context, top);
            emit(context, "vmovdqu ymm2, [r8]");
            emit(context, "vpsadbw ymm2, ymm2, ymm1");
            emit(context, "vpaddq ymm0, ymm0, ymm2");
            emit(context, "add r8, 32");
            emit(context, "add %s, 32", index);
            emit(context, "sub r11, 32");
            emit(context, "jnz %s", top);
            emit(context, "vextracti128 xmm2, ymm0, 1");
            emit(context, "vpaddq xmm0, xmm0, xmm2");
            emit(context, "vpshufd xmm2, xmm0, 0x4e");
            emit(context, "vpaddq xmm0, xmm0, xmm2");
            emit(context, "vmovq rax, xmm0");
            emit(context, "vzeroupper");
        } else {
            emit(context, "pxor xmm0, xmm0");
            emit(context, "pxor xmm1, xmm1");
            emit_label(context, top);
            emit(context, "movdqu xmm2, [r8]");
            emit(context, "psadbw xmm2, xmm1");
            emit(context, "paddq xmm0, xmm2");
            emit(context, "add r8, 16");
            emit(context, "add %s, 16", index);
            emit(context, "sub r11, 16");
            emit(context, "jnz %s", top);
            emit(context, "pshufd xmm2, xmm0, 0x4e");
            emit(context, "paddq xmm0, xmm2");
            emit(context, "movq rax, xmm0");
        }
        emit(context, "add %s, rax", loop.acc->register_name);
    } else {
        if (loop.match_value == 0) {
            emit(context, "vpxor ymm1, ymm1, ymm1");
        } else {
            emit(context, "mov eax, %u", (unsigned)loop.match_value);
            emit(context, "vmovd xmm1, eax");
            emit(context, "vpbroadcastb ymm1, xmm1");
        }
        emit_label(context, top);
        emit(context, "vmovdqu ymm2, [r8]");
        emit(context, "vpcmpeqb ymm2, ymm2, ymm1");
        emit(context, "vpmovmskb eax, ymm2");
        if (loop.invert_match) {
            emit(context, "not eax");
        }
        emit(context, "popcnt eax, eax");
        emit(context, "%s %s, rax", loop.decrement ? "sub" : "add", loop.acc->register_name);
        emit(context, "add r8, 32");
        emit(context, "add %s, 32", index);
        emit(context, "sub r11, 32");
        emit(context, "jnz %s", top);
        emit(context, "vzeroupper");
    }
    emit_label(context, scalar);
    return true;
}
