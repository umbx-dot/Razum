#include "codegen/codegen.h"

#include <stdint.h>

typedef struct {
    const Symbol *base;
    const Symbol *offset_symbol;
    int64_t offset_const;
} StrideAccess;

typedef struct {
    const Symbol *index;
    Expression *bound;
    StrideAccess dst;
    StrideAccess src;
    Expression *scale;
    Operator op;
    bool avx;
} DoubleArrayLoop;

static const Symbol *symbol_of(const Expression *expression) {
    return expression != NULL && expression->kind == EXPRESSION_NAME ? expression->name.symbol : NULL;
}

static bool valid_index_type(ValueType type) {
    return type == TYPE_INT || type == TYPE_LONG;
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
    if (base == NULL || base->kind == SYMBOL_GLOBAL || managed_array(base->shape)) {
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

static bool plan_double_array_loop(DoubleArrayLoop *loop, const Statement *statement, bool avx) {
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
    } else {
        const Symbol *bsym = symbol_of(bound);
        if (bsym == NULL || bsym == index || bsym->type != index->type || bsym->kind == SYMBOL_GLOBAL || bsym->is_reference) {
            return false;
        }
    }
    const Statement *body = statement->for_statement.body;
    if (body->kind == STATEMENT_BLOCK && body->block.count == 1) {
        body = LIST_AT(body->block, Statement, 0);
    }
    if (body->kind != STATEMENT_ASSIGNMENT) {
        return false;
    }
    Operator op = body->assignment.operator;
    if (op != OP_ADD && op != OP_SUBTRACT && op != OP_ASSIGN) {
        return false;
    }
    if (!parse_double_access(body->assignment.target, index, &loop->dst)) {
        return false;
    }
    Expression *value = body->assignment.value;
    loop->scale = NULL;
    if (value->kind == EXPRESSION_BINARY && value->binary.operator == OP_MULTIPLY && value->type == TYPE_DOUBLE) {
        if (invariant_double(value->binary.left) && parse_double_access(value->binary.right, index, &loop->src)) {
            loop->scale = value->binary.left;
        } else if (invariant_double(value->binary.right) && parse_double_access(value->binary.left, index, &loop->src)) {
            loop->scale = value->binary.right;
        } else {
            return false;
        }
    } else if (!parse_double_access(value, index, &loop->src)) {
        return false;
    }
    loop->index = index;
    loop->bound = bound;
    loop->op = op;
    loop->avx = avx;
    return true;
}

static void emit_array_range_guard(FunctionContext *context, const StrideAccess *access, const Symbol *index,
                                   const Expression *bound, const char *scalar) {
    if (access->base->type != TYPE_ARRAY) {
        return;
    }
    emit(context, "mov rax, %s", index->register_name);
    if (access->offset_symbol != NULL) {
        emit(context, "add rax, %s", memory_operand(access->offset_symbol).text);
    } else if (access->offset_const != 0) {
        emit(context, "add rax, %lld", (long long)access->offset_const);
    }
    emit(context, "test rax, rax");
    emit(context, "js %s", scalar);
    emit_int(context, (Expression *)bound);
    if (access->offset_symbol != NULL) {
        emit(context, "add rax, %s", memory_operand(access->offset_symbol).text);
    } else if (access->offset_const != 0) {
        emit(context, "add rax, %lld", (long long)access->offset_const);
    }
    if (access->base->shape->count >= 0) {
        emit(context, "cmp rax, %d", access->base->shape->count);
    } else {
        emit(context, "cmp rax, qword [rsp + %s]", access->base->length_label);
    }
    emit(context, "ja %s", scalar);
}

static void emit_access_pointer(FunctionContext *context, const StrideAccess *access, const Symbol *index, const char *dest) {
    if (access->base->type == TYPE_ARRAY && !access->base->is_reference) {
        emit(context, "lea %s, [rsp + %s]", dest, access->base->label);
    } else {
        emit(context, "mov %s, %s", dest, memory_operand(access->base).text);
    }
    emit(context, "mov rax, %s", index->register_name);
    if (access->offset_symbol != NULL) {
        emit(context, "add rax, %s", memory_operand(access->offset_symbol).text);
    } else if (access->offset_const != 0) {
        emit(context, "add rax, %lld", (long long)access->offset_const);
    }
    emit(context, "lea %s, [%s + rax*8]", dest, dest);
}

bool emit_double_array_loop_prefix(FunctionContext *context, const Statement *statement) {
    DoubleArrayLoop loop = {0};
    if (!plan_double_array_loop(&loop, statement, context->program->zen3)) {
        return false;
    }
    int step = loop.avx ? 16 : 4;
    const char *top = new_label(context, "dvec");
    const char *no_alias = new_label(context, "dvecok");
    const char *scalar = new_label(context, "dscalar");
    const char *index = loop.index->register_name;

    emit_int(context, loop.bound);
    emit(context, "sub rax, %s", index);
    emit(context, "cmp rax, %d", step);
    emit(context, "jl %s", scalar);
    emit(context, "and rax, -%d", step);
    emit(context, "mov r11, rax");

    emit_array_range_guard(context, &loop.dst, loop.index, loop.bound, scalar);
    emit_array_range_guard(context, &loop.src, loop.index, loop.bound, scalar);

    emit_access_pointer(context, &loop.dst, loop.index, "r8");
    emit_access_pointer(context, &loop.src, loop.index, "r9");

    bool distinct_locals = loop.dst.base->type == TYPE_ARRAY && !loop.dst.base->is_reference &&
                           loop.src.base->type == TYPE_ARRAY && !loop.src.base->is_reference &&
                           loop.dst.base != loop.src.base;
    if (!distinct_locals) {
        emit(context, "mov rax, r8");
        emit(context, "sub rax, r9");
        emit(context, "jz %s", no_alias);
        emit(context, "mov rcx, rax");
        emit(context, "sar rcx, 63");
        emit(context, "xor rax, rcx");
        emit(context, "sub rax, rcx");
        emit(context, "mov rcx, r11");
        emit(context, "shl rcx, 3");
        emit(context, "cmp rax, rcx");
        emit(context, "jb %s", scalar);
        emit_label(context, no_alias);
    }

    if (loop.scale != NULL) {
        Operand scale_op = {0};
        double_operand(context->program, loop.scale, &scale_op);
        if (loop.avx) {
            emit(context, "vbroadcastsd ymm0, %s", scale_op.text);
        } else {
            emit(context, "movsd xmm0, %s", scale_op.text);
            emit(context, "unpcklpd xmm0, xmm0");
        }
    }

    emit_label(context, top);
    if (loop.avx) {
        if (loop.scale != NULL && loop.op == OP_ASSIGN) {
            emit(context, "vmulpd ymm1, ymm0, [r9]");
            emit(context, "vmulpd ymm2, ymm0, [r9 + 32]");
            emit(context, "vmulpd ymm3, ymm0, [r9 + 64]");
            emit(context, "vmulpd ymm4, ymm0, [r9 + 96]");
            emit(context, "vmovupd [r8], ymm1");
            emit(context, "vmovupd [r8 + 32], ymm2");
            emit(context, "vmovupd [r8 + 64], ymm3");
            emit(context, "vmovupd [r8 + 96], ymm4");
        } else if (loop.scale != NULL) {
            const char *fma = loop.op == OP_ADD ? "vfmadd231pd" : "vfnmadd231pd";
            emit(context, "vmovupd ymm1, [r8]");
            emit(context, "vmovupd ymm2, [r8 + 32]");
            emit(context, "vmovupd ymm3, [r8 + 64]");
            emit(context, "vmovupd ymm4, [r8 + 96]");
            emit(context, "%s ymm1, ymm0, [r9]", fma);
            emit(context, "%s ymm2, ymm0, [r9 + 32]", fma);
            emit(context, "%s ymm3, ymm0, [r9 + 64]", fma);
            emit(context, "%s ymm4, ymm0, [r9 + 96]", fma);
            emit(context, "vmovupd [r8], ymm1");
            emit(context, "vmovupd [r8 + 32], ymm2");
            emit(context, "vmovupd [r8 + 64], ymm3");
            emit(context, "vmovupd [r8 + 96], ymm4");
        } else if (loop.op == OP_ASSIGN) {
            emit(context, "vmovupd ymm1, [r9]");
            emit(context, "vmovupd ymm2, [r9 + 32]");
            emit(context, "vmovupd ymm3, [r9 + 64]");
            emit(context, "vmovupd ymm4, [r9 + 96]");
            emit(context, "vmovupd [r8], ymm1");
            emit(context, "vmovupd [r8 + 32], ymm2");
            emit(context, "vmovupd [r8 + 64], ymm3");
            emit(context, "vmovupd [r8 + 96], ymm4");
        } else {
            const char *alu = loop.op == OP_ADD ? "vaddpd" : "vsubpd";
            emit(context, "vmovupd ymm1, [r8]");
            emit(context, "vmovupd ymm2, [r8 + 32]");
            emit(context, "vmovupd ymm3, [r8 + 64]");
            emit(context, "vmovupd ymm4, [r8 + 96]");
            emit(context, "%s ymm1, ymm1, [r9]", alu);
            emit(context, "%s ymm2, ymm2, [r9 + 32]", alu);
            emit(context, "%s ymm3, ymm3, [r9 + 64]", alu);
            emit(context, "%s ymm4, ymm4, [r9 + 96]", alu);
            emit(context, "vmovupd [r8], ymm1");
            emit(context, "vmovupd [r8 + 32], ymm2");
            emit(context, "vmovupd [r8 + 64], ymm3");
            emit(context, "vmovupd [r8 + 96], ymm4");
        }
        emit(context, "add r8, 128");
        emit(context, "add r9, 128");
        emit(context, "add %s, 16", index);
        emit(context, "sub r11, 16");
        emit(context, "jnz %s", top);
        emit(context, "vzeroupper");
    } else {
        if (loop.scale != NULL && loop.op == OP_ASSIGN) {
            emit(context, "movupd xmm1, [r9]");
            emit(context, "movupd xmm2, [r9 + 16]");
            emit(context, "mulpd xmm1, xmm0");
            emit(context, "mulpd xmm2, xmm0");
            emit(context, "movupd [r8], xmm1");
            emit(context, "movupd [r8 + 16], xmm2");
        } else if (loop.scale != NULL) {
            const char *alu = loop.op == OP_ADD ? "addpd" : "subpd";
            emit(context, "movupd xmm1, [r9]");
            emit(context, "movupd xmm2, [r9 + 16]");
            emit(context, "mulpd xmm1, xmm0");
            emit(context, "mulpd xmm2, xmm0");
            emit(context, "movupd xmm3, [r8]");
            emit(context, "movupd xmm4, [r8 + 16]");
            emit(context, "%s xmm3, xmm1", alu);
            emit(context, "%s xmm4, xmm2", alu);
            emit(context, "movupd [r8], xmm3");
            emit(context, "movupd [r8 + 16], xmm4");
        } else if (loop.op == OP_ASSIGN) {
            emit(context, "movupd xmm1, [r9]");
            emit(context, "movupd xmm2, [r9 + 16]");
            emit(context, "movupd [r8], xmm1");
            emit(context, "movupd [r8 + 16], xmm2");
        } else {
            const char *alu = loop.op == OP_ADD ? "addpd" : "subpd";
            emit(context, "movupd xmm1, [r8]");
            emit(context, "movupd xmm2, [r8 + 16]");
            emit(context, "movupd xmm3, [r9]");
            emit(context, "movupd xmm4, [r9 + 16]");
            emit(context, "%s xmm1, xmm3", alu);
            emit(context, "%s xmm2, xmm4", alu);
            emit(context, "movupd [r8], xmm1");
            emit(context, "movupd [r8 + 16], xmm2");
        }
        emit(context, "add r8, 32");
        emit(context, "add r9, 32");
        emit(context, "add %s, 4", index);
        emit(context, "sub r11, 4");
        emit(context, "jnz %s", top);
    }
    emit_label(context, scalar);
    return true;
}
