#include "codegen/double_array_loop_internal.h"

static void emit_unrolled_avx(FunctionContext *context, const DoubleArrayLoop *loop, const char *index, const char *top) {
    Operator op = loop->ops[0].op;
    if (loop->scale != NULL && op == OP_ASSIGN) {
        emit(context, "vmulpd ymm1, ymm0, [r9]");
        emit(context, "vmulpd ymm2, ymm0, [r9 + 32]");
        emit(context, "vmulpd ymm3, ymm0, [r9 + 64]");
        emit(context, "vmulpd ymm4, ymm0, [r9 + 96]");
        emit(context, "vmovupd [r8], ymm1");
        emit(context, "vmovupd [r8 + 32], ymm2");
        emit(context, "vmovupd [r8 + 64], ymm3");
        emit(context, "vmovupd [r8 + 96], ymm4");
    } else if (loop->scale != NULL) {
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
}

static void emit_unrolled_sse(FunctionContext *context, const DoubleArrayLoop *loop, const char *index, const char *top) {
    Operator op = loop->ops[0].op;
    if (loop->scale != NULL && op == OP_ASSIGN) {
        emit(context, "movupd xmm1, [r9]");
        emit(context, "movupd xmm2, [r9 + 16]");
        emit(context, "mulpd xmm1, xmm0");
        emit(context, "mulpd xmm2, xmm0");
        emit(context, "movupd [r8], xmm1");
        emit(context, "movupd [r8 + 16], xmm2");
    } else if (loop->scale != NULL) {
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

bool emit_double_array_loop_prefix(FunctionContext *context, const Statement *statement) {
    DoubleArrayLoop loop = {0};
    if (!double_array_plan_loop(&loop, statement, context->program->zen3)) {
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
        double_array_emit_range_guard(context, &loop.ops[k].dst, loop.index, loop.bound, scalar);
        double_array_emit_range_guard(context, &loop.ops[k].src, loop.index, loop.bound, scalar);
    }

    if (!compact || loop.count == 1) {
        double_array_emit_alias_check(context, &loop, no_alias, scalar);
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
                double_array_emit_access_pointer(context, &loop.ops[k].dst, loop.index, "r8");
                double_array_emit_access_pointer(context, &loop.ops[k].src, loop.index, "r9");
            }
            double_array_emit_single_vector_op(context, loop.avx, loop.ops[k].op, loop.scale != NULL);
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

    if (loop.avx) {
        emit_unrolled_avx(context, &loop, index, top);
    } else {
        emit_unrolled_sse(context, &loop, index, top);
    }
    emit_label(context, scalar);
    return true;
}
