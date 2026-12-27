#include "codegen/double_array_loop_internal.h"

void double_array_emit_range_guard(FunctionContext *context, const StrideAccess *access, const Symbol *index,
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
    if (access->base->shape->count >= 0 && bound->kind == EXPRESSION_INT &&
        access->offset_symbol == NULL &&
        bound->int_literal.value >= 0 &&
        bound->int_literal.value + access->offset_const <= access->base->shape->count) {
        return;
    }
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

void double_array_emit_access_pointer(FunctionContext *context, const StrideAccess *access, const Symbol *index,
                                      const char *dest) {
    if (access->base->type == TYPE_ARRAY && !access->base->is_reference && !managed_array(access->base->shape)) {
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

void double_array_emit_single_vector_op(FunctionContext *context, bool avx, Operator op, bool has_scale) {
    if (avx) {
        if (has_scale && op == OP_ASSIGN) {
            emit(context, "vmulpd ymm1, ymm0, [r9]");
            emit(context, "vmovupd [r8], ymm1");
        } else if (has_scale) {
            emit(context, "vmovupd ymm2, [r8]");
            emit(context, "%s ymm2, ymm0, [r9]", op == OP_ADD ? "vfmadd231pd" : "vfnmadd231pd");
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

void double_array_emit_alias_check(FunctionContext *context, const DoubleArrayLoop *loop, const char *no_alias,
                                   const char *scalar) {
    double_array_emit_access_pointer(context, &loop->ops[0].dst, loop->index, "r8");
    double_array_emit_access_pointer(context, &loop->ops[0].src, loop->index, "r9");
    bool distinct_locals = loop->ops[0].dst.base->type == TYPE_ARRAY && !loop->ops[0].dst.base->is_reference &&
                           !managed_array(loop->ops[0].dst.base->shape) &&
                           loop->ops[0].src.base->type == TYPE_ARRAY && !loop->ops[0].src.base->is_reference &&
                           !managed_array(loop->ops[0].src.base->shape) &&
                           loop->ops[0].dst.base != loop->ops[0].src.base;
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
