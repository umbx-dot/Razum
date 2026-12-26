#include "codegen/double_array_loop_internal.h"

static void emit_small_ymm(FunctionContext *context, const DoubleArrayLoop *loop, bool has_scale, int off) {
    for (int k = 0; k < loop->count; k++) {
        const char *dl = loop->ops[k].dst.base->label;
        const char *sl = loop->ops[k].src.base->label;
        Operator op = loop->ops[k].op;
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
}

static void emit_small_xmm(FunctionContext *context, const DoubleArrayLoop *loop, bool has_scale, int off) {
    for (int k = 0; k < loop->count; k++) {
        const char *dl = loop->ops[k].dst.base->label;
        const char *sl = loop->ops[k].src.base->label;
        Operator op = loop->ops[k].op;
        if (loop->avx) {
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
}

static void emit_small_scalar(FunctionContext *context, const DoubleArrayLoop *loop, bool has_scale, int off) {
    for (int k = 0; k < loop->count; k++) {
        const char *dl = loop->ops[k].dst.base->label;
        const char *sl = loop->ops[k].src.base->label;
        Operator op = loop->ops[k].op;
        if (loop->avx) {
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
    if (!double_array_plan_loop(&loop, statement, context->program->zen3)) {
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
            emit_small_ymm(context, &loop, has_scale, off);
            i += 4;
        } else if (use_ymm && rem >= 2) {
            emit_small_xmm(context, &loop, has_scale, off);
            i += 2;
        } else {
            emit_small_scalar(context, &loop, has_scale, off);
            i += 1;
        }
    }
    if (use_ymm) {
        emit(context, "vzeroupper");
    }
    return true;
}
