#include "codegen/winarm64/winarm64_full.h"

#ifdef RAZUM_ARM64_ENCODER
static void emit_w(InternalProgram *p, uint32_t w) {
    internal_instruction(p, ENCODER_ARM64_ASM_WORD, 0, w);
}

void winarm64_emit_alloc(InternalProgram *program) {
    int get_heap = winarm64_import_label(program, "kernel32", "GetProcessHeap");
    int heap_alloc = winarm64_import_label(program, "kernel32", "HeapAlloc");
    int fail = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, program->allocate_array_label, 0);
    emit_w(program, 0xa9be7bfdu);
    emit_w(program, 0xf9000bf3u);
    emit_w(program, 0x91004013u);
    internal_instruction(program, ENCODER_CALL, get_heap, 0);
    internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, fail, ENCODER_EQUAL);
    emit_w(program, 0x52800101u);
    emit_w(program, 0xaa1303e2u);
    internal_instruction(program, ENCODER_CALL, heap_alloc, 0);
    internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, fail, ENCODER_EQUAL);
    emit_w(program, 0xf9000013u);
    emit_w(program, 0x91004000u);
    emit_w(program, 0xf9400bf3u);
    emit_w(program, 0xa8c27bfdu);
    emit_w(program, 0xd65f03c0u);
    internal_instruction(program, ENCODER_LABEL, fail, 0);
    emit_w(program, 0xaa1f03e0u);
    emit_w(program, 0xf9400bf3u);
    emit_w(program, 0xa8c27bfdu);
    emit_w(program, 0xd65f03c0u);
}

void winarm64_emit_release(InternalProgram *program) {
    int get_heap = winarm64_import_label(program, "kernel32", "GetProcessHeap");
    int heap_free = winarm64_import_label(program, "kernel32", "HeapFree");
    int done = internal_label(program);
    int out = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, program->release_array_label, 0);
    internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, done, ENCODER_EQUAL);
    emit_w(program, 0xa9be7bfdu);
    emit_w(program, 0xf9000bf3u);
    emit_w(program, 0xd1004013u);
    internal_instruction(program, ENCODER_CALL, get_heap, 0);
    internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, out, ENCODER_EQUAL);
    emit_w(program, 0xaa1f03e1u);
    emit_w(program, 0xaa1303e2u);
    internal_instruction(program, ENCODER_CALL, heap_free, 0);
    internal_instruction(program, ENCODER_LABEL, out, 0);
    emit_w(program, 0xf9400bf3u);
    emit_w(program, 0xa8c27bfdu);
    internal_instruction(program, ENCODER_LABEL, done, 0);
    emit_w(program, 0xd65f03c0u);
}
#endif
