#include "codegen/codegen.h"

#include <stdint.h>

enum { MAX_DOUBLE_ARRAY_OPS = 4 };

typedef struct {
    const Symbol *base;
    const Symbol *offset_symbol;
    int64_t offset_const;
} StrideAccess;

typedef struct {
    StrideAccess dst;
    StrideAccess src;
    Operator op;
} DoubleArrayOp;

typedef struct {
    const Symbol *index;
    Expression *bound;
    DoubleArrayOp ops[MAX_DOUBLE_ARRAY_OPS];
    int count;
    Expression *scale;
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
            if (dst->type != TYPE_ARRAY || dst->is_reference) {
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

static void emit_single_vector_op(FunctionContext *context, bool avx, Operator op, bool has_scale) {
    if (avx) {
        if (has_scale && op == OP_ASSIGN) {
            emit(context, "vmulpd ymm1, ymm0, [r9]");
            emit(context, "vmovupd [r8], ymm1");
        } else if (has_scale) {
            emit(context, "vmulpd ymm1, ymm0, [r9]");
            emit(context, "vmovupd ymm2, [r8]");
            emit(context, op == OP_ADD ? "vaddpd ymm2, ymm2, ymm1" : "vsubpd ymm2, ymm2, ymm1");
            emit(context, "vmovupd [r8], ymm2");
        } else if (op == OP_ASSIGN) {
            emit(context, "vmovupd ymm1, [r9]");
            emit(context, "vmovupd [r8], ymm1");
        } else {
            emit(context, "vmovupd ymm1, [r8]");
            emit(context, op == OP_ADD ? "vaddpd ymm1, ymm1, [r9]" : "vsubpd ymm1, ymm1, [r9]");
            emit(context, "vmovupd [r8], ymm1");
        }
    } else {
        if (has_scale && op == OP_ASSIGN) {
            emit(context, "movupd xmm1, [r9]");
            emit(context, "mulpd xmm1, xmm0");
            emit(context, "movupd [r8], xmm1");
        } else if (has_scale) {
            emit(context, "movupd xmm1, [r9]");
            emit(context, "mulpd xmm1, xmm0");
            emit(context, "movupd xmm2, [r8]");
            emit(context, op == OP_ADD ? "addpd xmm2, xmm1" : "subpd xmm2, xmm1");
            emit(context, "movupd [r8], xmm2");
        } else if (op == OP_ASSIGN) {
            emit(context, "movupd xmm1, [r9]");
            emit(context, "movupd [r8], xmm1");
        } else {
            emit(context, "movupd xmm1, [r8]");
            emit(context, "movupd xmm2, [r9]");
            emit(context, op == OP_ADD ? "addpd xmm1, xmm2" : "subpd xmm1, xmm2");
            emit(context, "movupd [r8], xmm1");
        }
    }
}

bool emit_small_double_array_loop(FunctionContext *context, const Statement *statement) {
    const Statement *initial = statement->for_statement.initial;
    if (initial == NULL || initial->kind != STATEMENT_DECLARATION) {
        return false;
    }
    const Expression *init_val = initial->declaration.initial;
    if (init_val == NULL || init_val->kind != EXPRESSION_INT || init_val->int_literal.too_large ||
        init_val->int_literal.value != 0) {
        return false;
    }
    DoubleArrayLoop loop = {0};
    if (!plan_double_array_loop(&loop, statement, context->program->zen3)) {
        return false;
    }
    if (initial->declaration.symbol != loop.index || loop.bound->kind != EXPRESSION_INT) {
        return false;
    }
    int64_t n = loop.bound->int_literal.value;
    if (n < 1 || n > 8) {
        return false;
    }
    for (int k = 0; k < loop.count; k++) {
        const StrideAccess *d = &loop.ops[k].dst;
        const StrideAccess *s = &loop.ops[k].src;
        if (d->base->type != TYPE_ARRAY || d->base->is_reference || d->offset_symbol != NULL || d->offset_const != 0 ||
            d->base->shape == NULL || d->base->shape->count < n ||
            s->base->type != TYPE_ARRAY || s->base->is_reference || s->offset_symbol != NULL || s->offset_const != 0 ||
            s->base->shape == NULL || s->base->shape->count < n) {
            return false;
        }
    }
    Operand scale_op = {0};
    bool has_scale = loop.scale != NULL;
    bool use_ymm = loop.avx && n >= 8;
    if (has_scale) {
        double_operand(context->program, loop.scale, &scale_op);
        if (use_ymm) {
            emit(context, "vbroadcastsd ymm0, %s", scale_op.text);
        } else if (loop.avx) {
            emit(context, scale_op.text[0] == 'x' ? "vmovapd xmm0, %s" : "vmovsd xmm0, %s", scale_op.text);
        } else {
            emit(context, "movsd xmm0, %s", scale_op.text);
        }
    }
    int i = 0;
    while (i < (int)n) {
        int off = i * 8;
        int rem = (int)n - i;
        if (use_ymm && rem >= 4) {
            for (int k = 0; k < loop.count; k++) {
                const char *dl = loop.ops[k].dst.base->label;
                const char *sl = loop.ops[k].src.base->label;
                Operator op = loop.ops[k].op;
                if (has_scale && op == OP_ASSIGN) {
                    emit(context, "vmulpd ymm1, ymm0, [rsp + %s + %d]", sl, off);
                    emit(context, "vmovupd [rsp + %s + %d], ymm1", dl, off);
                } else if (has_scale) {
                    emit(context, "vmulpd ymm1, ymm0, [rsp + %s + %d]", sl, off);
                    emit(context, "vmovupd ymm2, [rsp + %s + %d]", dl, off);
                    emit(context, op == OP_ADD ? "vaddpd ymm2, ymm2, ymm1" : "vsubpd ymm2, ymm2, ymm1");
                    emit(context, "vmovupd [rsp + %s + %d], ymm2", dl, off);
                } else if (op == OP_ASSIGN) {
                    emit(context, "vmovupd ymm1, [rsp + %s + %d]", sl, off);
                    emit(context, "vmovupd [rsp + %s + %d], ymm1", dl, off);
                } else {
                    emit(context, "vmovupd ymm1, [rsp + %s + %d]", dl, off);
                    emit(context, op == OP_ADD ? "vaddpd ymm1, ymm1, [rsp + %s + %d]" : "vsubpd ymm1, ymm1, [rsp + %s + %d]",
                         sl, off);
                    emit(context, "vmovupd [rsp + %s + %d], ymm1", dl, off);
                }
            }
            i += 4;
        } else if (use_ymm && rem >= 2) {
            for (int k = 0; k < loop.count; k++) {
                const char *dl = loop.ops[k].dst.base->label;
                const char *sl = loop.ops[k].src.base->label;
                Operator op = loop.ops[k].op;
                if (loop.avx) {
                    if (has_scale && op == OP_ASSIGN) {
                        emit(context, "vmulpd xmm1, xmm0, [rsp + %s + %d]", sl, off);
                        emit(context, "vmovupd [rsp + %s + %d], xmm1", dl, off);
                    } else if (has_scale) {
                        emit(context, "vmulpd xmm1, xmm0, [rsp + %s + %d]", sl, off);
                        emit(context, "vmovupd xmm2, [rsp + %s + %d]", dl, off);
                        emit(context, op == OP_ADD ? "vaddpd xmm2, xmm2, xmm1" : "vsubpd xmm2, xmm2, xmm1");
                        emit(context, "vmovupd [rsp + %s + %d], xmm2", dl, off);
                    } else if (op == OP_ASSIGN) {
                        emit(context, "vmovupd xmm1, [rsp + %s + %d]", sl, off);
                        emit(context, "vmovupd [rsp + %s + %d], xmm1", dl, off);
                    } else {
                        emit(context, "vmovupd xmm1, [rsp + %s + %d]", dl, off);
                        emit(context, op == OP_ADD ? "vaddpd xmm1, xmm1, [rsp + %s + %d]" : "vsubpd xmm1, xmm1, [rsp + %s + %d]",
                             sl, off);
                        emit(context, "vmovupd [rsp + %s + %d], xmm1", dl, off);
                    }
                } else {
                    if (has_scale && op == OP_ASSIGN) {
                        emit(context, "movupd xmm1, [rsp + %s + %d]", sl, off);
                        emit(context, "mulpd xmm1, xmm0");
                        emit(context, "movupd [rsp + %s + %d], xmm1", dl, off);
                    } else if (has_scale) {
                        emit(context, "movupd xmm1, [rsp + %s + %d]", sl, off);
                        emit(context, "mulpd xmm1, xmm0");
                        emit(context, "movupd xmm2, [rsp + %s + %d]", dl, off);
                        emit(context, op == OP_ADD ? "addpd xmm2, xmm1" : "subpd xmm2, xmm1");
                        emit(context, "movupd [rsp + %s + %d], xmm2", dl, off);
                    } else if (op == OP_ASSIGN) {
                        emit(context, "movupd xmm1, [rsp + %s + %d]", sl, off);
                        emit(context, "movupd [rsp + %s + %d], xmm1", dl, off);
                    } else {
                        emit(context, "movupd xmm1, [rsp + %s + %d]", dl, off);
                        emit(context, "movupd xmm2, [rsp + %s + %d]", sl, off);
                        emit(context, op == OP_ADD ? "addpd xmm1, xmm2" : "subpd xmm1, xmm2");
                        emit(context, "movupd [rsp + %s + %d], xmm1", dl, off);
                    }
                }
            }
            i += 2;
        } else {
            for (int k = 0; k < loop.count; k++) {
                const char *dl = loop.ops[k].dst.base->label;
                const char *sl = loop.ops[k].src.base->label;
                Operator op = loop.ops[k].op;
                if (loop.avx) {
                    if (has_scale && op == OP_ASSIGN) {
                        emit(context, "vmulsd xmm1, xmm0, qword [rsp + %s + %d]", sl, off);
                        emit(context, "vmovsd qword [rsp + %s + %d], xmm1", dl, off);
                    } else if (has_scale) {
                        emit(context, "vmulsd xmm1, xmm0, qword [rsp + %s + %d]", sl, off);
                        if (op == OP_ADD) {
                            emit(context, "vaddsd xmm1, xmm1, qword [rsp + %s + %d]", dl, off);
                        } else {
                            emit(context, "vmovsd xmm2, qword [rsp + %s + %d]", dl, off);
                            emit(context, "vsubsd xmm1, xmm2, xmm1");
                        }
                        emit(context, "vmovsd qword [rsp + %s + %d], xmm1", dl, off);
                    } else if (op == OP_ASSIGN) {
                        emit(context, "vmovsd xmm1, qword [rsp + %s + %d]", sl, off);
                        emit(context, "vmovsd qword [rsp + %s + %d], xmm1", dl, off);
                    } else {
                        emit(context, "vmovsd xmm1, qword [rsp + %s + %d]", dl, off);
                        emit(context, op == OP_ADD ? "vaddsd xmm1, xmm1, qword [rsp + %s + %d]"
                                                   : "vsubsd xmm1, xmm1, qword [rsp + %s + %d]",
                             sl, off);
                        emit(context, "vmovsd qword [rsp + %s + %d], xmm1", dl, off);
                    }
                } else {
                    if (has_scale && op == OP_ASSIGN) {
                        emit(context, "movsd xmm1, qword [rsp + %s + %d]", sl, off);
                        emit(context, "mulsd xmm1, xmm0");
                        emit(context, "movsd qword [rsp + %s + %d], xmm1", dl, off);
                    } else if (has_scale) {
                        emit(context, "movsd xmm1, qword [rsp + %s + %d]", sl, off);
                        emit(context, "mulsd xmm1, xmm0");
                        emit(context, "movsd xmm2, qword [rsp + %s + %d]", dl, off);
                        emit(context, op == OP_ADD ? "addsd xmm2, xmm1" : "subsd xmm2, xmm1");
                        emit(context, "movsd qword [rsp + %s + %d], xmm2", dl, off);
                    } else if (op == OP_ASSIGN) {
                        emit(context, "movsd xmm1, qword [rsp + %s + %d]", sl, off);
                        emit(context, "movsd qword [rsp + %s + %d], xmm1", dl, off);
                    } else {
                        emit(context, "movsd xmm1, qword [rsp + %s + %d]", dl, off);
                        emit(context, op == OP_ADD ? "addsd xmm1, qword [rsp + %s + %d]"
                                                   : "subsd xmm1, qword [rsp + %s + %d]",
                             sl, off);
                        emit(context, "movsd qword [rsp + %s + %d], xmm1", dl, off);
                    }
                }
            }
            i += 1;
        }
    }
    if (use_ymm) {
        emit(context, "vzeroupper");
    }
    return true;
}

bool emit_double_array_loop_prefix(FunctionContext *context, const Statement *statement) {
    DoubleArrayLoop loop = {0};
    if (!plan_double_array_loop(&loop, statement, context->program->zen3)) {
        return false;
    }
    bool compact = loop.count > 1;
    if (!compact && loop.bound->kind == EXPRESSION_INT) {
        int64_t val = loop.bound->int_literal.value;
        if ((loop.avx && val >= 4 && val < 16) || (!loop.avx && val >= 2 && val < 4)) {
            compact = true;
        }
    }
    int step = compact ? (loop.avx ? 4 : 2) : (loop.avx ? 16 : 4);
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

    for (int k = 0; k < loop.count; k++) {
        emit_array_range_guard(context, &loop.ops[k].dst, loop.index, loop.bound, scalar);
        emit_array_range_guard(context, &loop.ops[k].src, loop.index, loop.bound, scalar);
    }

    if (!compact) {
        emit_access_pointer(context, &loop.ops[0].dst, loop.index, "r8");
        emit_access_pointer(context, &loop.ops[0].src, loop.index, "r9");

        bool distinct_locals = loop.ops[0].dst.base->type == TYPE_ARRAY && !loop.ops[0].dst.base->is_reference &&
                               loop.ops[0].src.base->type == TYPE_ARRAY && !loop.ops[0].src.base->is_reference &&
                               loop.ops[0].dst.base != loop.ops[0].src.base;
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
    } else if (loop.count == 1) {
        emit_access_pointer(context, &loop.ops[0].dst, loop.index, "r8");
        emit_access_pointer(context, &loop.ops[0].src, loop.index, "r9");
        bool distinct_locals = loop.ops[0].dst.base->type == TYPE_ARRAY && !loop.ops[0].dst.base->is_reference &&
                               loop.ops[0].src.base->type == TYPE_ARRAY && !loop.ops[0].src.base->is_reference &&
                               loop.ops[0].dst.base != loop.ops[0].src.base;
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
    if (compact) {
        for (int k = 0; k < loop.count; k++) {
            if (loop.count > 1) {
                emit_access_pointer(context, &loop.ops[k].dst, loop.index, "r8");
                emit_access_pointer(context, &loop.ops[k].src, loop.index, "r9");
            }
            emit_single_vector_op(context, loop.avx, loop.ops[k].op, loop.scale != NULL);
        }
        if (loop.count == 1) {
            emit(context, "add r8, %d", step * 8);
            emit(context, "add r9, %d", step * 8);
        }
        emit(context, "add %s, %d", index, step);
        emit(context, "sub r11, %d", step);
        emit(context, "jnz %s", top);
        if (loop.avx) {
            emit(context, "vzeroupper");
        }
        emit_label(context, scalar);
        return true;
    }

    Operator op = loop.ops[0].op;
    if (loop.avx) {
        if (loop.scale != NULL && op == OP_ASSIGN) {
            emit(context, "vmulpd ymm1, ymm0, [r9]");
            emit(context, "vmulpd ymm2, ymm0, [r9 + 32]");
            emit(context, "vmulpd ymm3, ymm0, [r9 + 64]");
            emit(context, "vmulpd ymm4, ymm0, [r9 + 96]");
            emit(context, "vmovupd [r8], ymm1");
            emit(context, "vmovupd [r8 + 32], ymm2");
            emit(context, "vmovupd [r8 + 64], ymm3");
            emit(context, "vmovupd [r8 + 96], ymm4");
        } else if (loop.scale != NULL) {
            const char *fma = op == OP_ADD ? "vfmadd231pd" : "vfnmadd231pd";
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
        } else if (op == OP_ASSIGN) {
            emit(context, "vmovupd ymm1, [r9]");
            emit(context, "vmovupd ymm2, [r9 + 32]");
            emit(context, "vmovupd ymm3, [r9 + 64]");
            emit(context, "vmovupd ymm4, [r9 + 96]");
            emit(context, "vmovupd [r8], ymm1");
            emit(context, "vmovupd [r8 + 32], ymm2");
            emit(context, "vmovupd [r8 + 64], ymm3");
            emit(context, "vmovupd [r8 + 96], ymm4");
        } else {
            const char *alu = op == OP_ADD ? "vaddpd" : "vsubpd";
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
        if (loop.scale != NULL && op == OP_ASSIGN) {
            emit(context, "movupd xmm1, [r9]");
            emit(context, "movupd xmm2, [r9 + 16]");
            emit(context, "mulpd xmm1, xmm0");
            emit(context, "mulpd xmm2, xmm0");
            emit(context, "movupd [r8], xmm1");
            emit(context, "movupd [r8 + 16], xmm2");
        } else if (loop.scale != NULL) {
            const char *alu = op == OP_ADD ? "addpd" : "subpd";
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
        } else if (op == OP_ASSIGN) {
            emit(context, "movupd xmm1, [r9]");
            emit(context, "movupd xmm2, [r9 + 16]");
            emit(context, "movupd [r8], xmm1");
            emit(context, "movupd [r8 + 16], xmm2");
        } else {
            const char *alu = op == OP_ADD ? "addpd" : "subpd";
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
