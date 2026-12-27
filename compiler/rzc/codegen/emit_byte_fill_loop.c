#include "codegen/byte_fill_loop.h"

static void emit_array_bound_guard(FunctionContext *context, const Symbol *arr, bool inclusive, const char *scalar) {
    if (arr->type != TYPE_ARRAY) {
        return;
    }
    if (arr->shape->count >= 0) {
        emit(context, "cmp rax, %d", arr->shape->count);
    } else {
        emit(context, "cmp rax, qword [rsp + %s]", arr->length_label);
    }
    emit(context, "%s %s", inclusive ? "jae" : "ja", scalar);
}

static void emit_base_ptr(FunctionContext *context, const Symbol *sym, const char *reg) {
    if (sym->type == TYPE_ARRAY && !sym->is_reference && !managed_array(sym->shape)) {
        emit(context, "lea %s, [rsp + %s]", reg, sym->label);
    } else {
        emit(context, "mov %s, %s", reg, memory_operand(sym).text);
    }
}

static void emit_copy_loop(FunctionContext *context, const ByteFillLoop *loop, const char *top, const char *scalar) {
    const char *ok = new_label(context, "bfok");
    const char *index = loop->index->register_name;
    emit_base_ptr(context, loop->src, "r9");
    emit(context, "add r9, %s", index);
    emit(context, "mov rax, r8");
    emit(context, "sub rax, r9");
    emit(context, "jz %s", ok);
    emit(context, "mov rcx, rax");
    emit(context, "sar rcx, 63");
    emit(context, "xor rax, rcx");
    emit(context, "sub rax, rcx");
    emit(context, "cmp rax, r11");
    emit(context, "jb %s", scalar);
    emit_label(context, ok);
    emit_label(context, top);
    emit(context, "vmovdqu ymm0, [r9]");
    emit(context, "vmovdqu [r8], ymm0");
    emit(context, "add r8, 32");
    emit(context, "add r9, 32");
    emit(context, "add %s, 32", index);
    emit(context, "sub r11, 32");
    emit(context, "jnz %s", top);
    emit(context, "vzeroupper");
    emit_label(context, scalar);
}

static void emit_const_loop(FunctionContext *context, const ByteFillLoop *loop, const char *top, const char *scalar) {
    const char *index = loop->index->register_name;
    if (loop->const_sym != NULL) {
        emit(context, "mov rax, %s", memory_operand(loop->const_sym).text);
        emit(context, "vmovd xmm0, eax");
        emit(context, "vpbroadcastb ymm0, xmm0");
    } else if (loop->add == 0) {
        emit(context, "vpxor ymm0, ymm0, ymm0");
    } else {
        emit(context, "mov eax, %u", (unsigned)loop->add);
        emit(context, "vmovd xmm0, eax");
        emit(context, "vpbroadcastb ymm0, xmm0");
    }
    emit_label(context, top);
    emit(context, "vmovdqu [r8], ymm0");
    emit(context, "vmovdqu [r8 + 32], ymm0");
    emit(context, "vmovdqu [r8 + 64], ymm0");
    emit(context, "vmovdqu [r8 + 96], ymm0");
    emit(context, "add r8, 128");
    emit(context, "add %s, 128", index);
    emit(context, "sub r11, 128");
    emit(context, "jnz %s", top);
    emit(context, "vzeroupper");
    emit_label(context, scalar);
}

static void emit_affine_loop(FunctionContext *context, const ByteFillLoop *loop, const char *top, const char *scalar) {
    const char *ramp = new_label(context, "bframp");
    const char *index = loop->index->register_name;
    uint8_t stride = (uint8_t)((loop->mul * 32u) & 255u);
    emit(context, "mov rax, %s", index);
    if (loop->mul != 1) {
        emit(context, "imul eax, eax, %u", (unsigned)loop->mul);
    }
    if (loop->add != 0) {
        emit(context, "add eax, %u", (unsigned)loop->add);
    }
    emit(context, "vmovd xmm0, eax");
    emit(context, "vpbroadcastb ymm0, xmm0");
    emit(context, "vpaddb ymm0, ymm0, [rel %s]", ramp);
    if (stride != 0) {
        emit(context, "mov eax, %u", (unsigned)stride);
        emit(context, "vmovd xmm1, eax");
        emit(context, "vpbroadcastb ymm1, xmm1");
    }
    if (loop->mask != 255) {
        emit(context, "mov eax, %u", (unsigned)loop->mask);
        emit(context, "vmovd xmm2, eax");
        emit(context, "vpbroadcastb ymm2, xmm2");
    }
    emit_label(context, top);
    if (loop->mask != 255) {
        emit(context, "vpand ymm3, ymm0, ymm2");
        emit(context, "vmovdqu [r8], ymm3");
    } else {
        emit(context, "vmovdqu [r8], ymm0");
    }
    if (stride != 0) {
        emit(context, "vpaddb ymm0, ymm0, ymm1");
    }
    emit(context, "add r8, 32");
    emit(context, "add %s, 32", index);
    emit(context, "sub r11, 32");
    emit(context, "jnz %s", top);
    emit(context, "vzeroupper");
    emit(context, "jmp %s", scalar);
    emit(context, "align 32, db 0");
    emit_label(context, ramp);
    for (int lane = 0; lane < 32; lane++) {
        emit(context, "db %u", (unsigned)(((unsigned)lane * (unsigned)loop->mul) & 255u));
    }
    emit_label(context, scalar);
}

bool emit_byte_fill_loop_prefix(FunctionContext *context, const Statement *statement) {
    if (!context->program->zen3) {
        return false;
    }
    ByteFillLoop loop = {0};
    if (!plan_byte_fill(&loop, statement)) {
        return false;
    }
    int step = loop.kind == BYTE_FILL_CONST ? 128 : 32;
    const char *top = new_label(context, "bfill");
    const char *scalar = new_label(context, "bfscalar");
    const char *index = loop.index->register_name;

    emit_int(context, loop.bound);
    emit(context, "cmp %s, rax", index);
    emit(context, "%s %s", loop.inclusive ? "jg" : "jge", scalar);
    if (loop.dst->type == TYPE_ARRAY || (loop.src != NULL && loop.src->type == TYPE_ARRAY)) {
        emit(context, "test %s, %s", index, index);
        emit(context, "js %s", scalar);
        emit_array_bound_guard(context, loop.dst, loop.inclusive, scalar);
        if (loop.src != NULL) {
            emit_array_bound_guard(context, loop.src, loop.inclusive, scalar);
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

    emit_base_ptr(context, loop.dst, "r8");
    emit(context, "add r8, %s", index);

    if (loop.kind == BYTE_FILL_COPY) {
        emit_copy_loop(context, &loop, top, scalar);
    } else if (loop.kind == BYTE_FILL_CONST) {
        emit_const_loop(context, &loop, top, scalar);
    } else {
        emit_affine_loop(context, &loop, top, scalar);
    }
    return true;
}
