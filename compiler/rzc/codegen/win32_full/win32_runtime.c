#include "codegen/win32_full/win32_full.h"

#ifdef RAZUM_LINUX32_ENCODER
static void emit_write_fd(InternalProgram *program, int label, uint32_t std_handle) {
    int get_std = win32_import_label(program, "kernel32", "GetStdHandle");
    int write_file = win32_import_label(program, "kernel32", "WriteFile");
    int loop = internal_label(program);
    int done = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, label, 0);
    internal_instruction(program, ENCODER_LINUX32_THUNK, 0, 16);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RCX, 4);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RCX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, done, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 4);
    win32_emit_stdcall_imm(program, std_handle, 0);
    internal_instruction(program, ENCODER_CALL, get_std, 0);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, done, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, UINT32_MAX);
    internal_instruction(program, ENCODER_CMP_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_JUMP_IF, done, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 12);
    internal_instruction(program, ENCODER_LABEL, loop, 0);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 4);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RCX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, done, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 8);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 20);
    win32_emit_stdcall_arg(program, 32, 0);
    win32_emit_stdcall_arg(program, 20, 4);
    win32_emit_stdcall_arg(program, 24, 8);
    win32_emit_stdcall_addr(program, 28, 12);
    win32_emit_stdcall_imm(program, 0, 16);
    internal_instruction(program, ENCODER_CALL, write_file, 0);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, done, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 8);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RCX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, done, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 4);
    internal_instruction(program, ENCODER_SUB_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 4);
    internal_instruction(program, ENCODER_JUMP, loop, 0);
    internal_instruction(program, ENCODER_LABEL, done, 0);
    internal_instruction(program, ENCODER_LINUX32_THUNK, 1, 16);
}

static void emit_read_stdin(InternalProgram *program, int label) {
    int get_std = win32_import_label(program, "kernel32", "GetStdHandle");
    int read_file = win32_import_label(program, "kernel32", "ReadFile");
    int fail = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, label, 0);
    internal_instruction(program, ENCODER_LINUX32_THUNK, 0, 16);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RCX, 4);
    internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 8);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 4);
    win32_emit_stdcall_imm(program, (uint32_t)-10, 0);
    internal_instruction(program, ENCODER_CALL, get_std, 0);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, fail, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, UINT32_MAX);
    internal_instruction(program, ENCODER_CMP_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_JUMP_IF, fail, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 20);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 0);
    win32_emit_stdcall_arg(program, 20, 4);
    win32_emit_stdcall_arg(program, 24, 8);
    win32_emit_stdcall_addr(program, 28, 12);
    win32_emit_stdcall_imm(program, 0, 16);
    internal_instruction(program, ENCODER_CALL, read_file, 0);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, fail, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 8);
    internal_instruction(program, ENCODER_LINUX32_THUNK, 1, 16);
    internal_instruction(program, ENCODER_LABEL, fail, 0);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, UINT32_MAX);
    internal_instruction(program, ENCODER_LINUX32_THUNK, 1, 16);
}

static void emit_alloc(InternalProgram *program, int label) {
    int get_heap = win32_import_label(program, "kernel32", "GetProcessHeap");
    int heap_alloc = win32_import_label(program, "kernel32", "HeapAlloc");
    int fail = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, label, 0);
    internal_instruction(program, ENCODER_LINUX32_THUNK, 0, 16);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 16);
    internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_CALL, get_heap, 0);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, fail, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 12);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 0);
    win32_emit_stdcall_imm(program, 8, 4);
    win32_emit_stdcall_arg(program, 12, 8);
    internal_instruction(program, ENCODER_CALL, heap_alloc, 0);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, fail, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 0);
    internal_instruction(program, ENCODER_LINUX_STORE, 0, 4);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 16);
    internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_LINUX32_THUNK, 1, 16);
    internal_instruction(program, ENCODER_LABEL, fail, 0);
    internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_LINUX32_THUNK, 1, 16);
}

static void emit_release(InternalProgram *program, int label) {
    int get_heap = win32_import_label(program, "kernel32", "GetProcessHeap");
    int heap_free = win32_import_label(program, "kernel32", "HeapFree");
    int done = internal_label(program);
    int out = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, label, 0);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, done, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_LINUX32_THUNK, 0, 16);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 16);
    internal_instruction(program, ENCODER_SUB_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_CALL, get_heap, 0);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, out, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 12);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 0);
    win32_emit_stdcall_imm(program, 0, 4);
    win32_emit_stdcall_arg(program, 12, 8);
    internal_instruction(program, ENCODER_CALL, heap_free, 0);
    internal_instruction(program, ENCODER_LABEL, out, 0);
    internal_instruction(program, ENCODER_LINUX32_THUNK, 1, 16);
    internal_instruction(program, ENCODER_LABEL, done, 0);
    internal_instruction(program, ENCODER_RET, 0, 0);
}

static void emit_spinlock_stubs(InternalProgram *program, const Win32RuntimeLabels *rt) {
    if (rt->try_lock > 0) {
        internal_instruction(program, ENCODER_LABEL, rt->try_lock, 0);
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RAX, ENCODER_RAX);
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RAX, ENCODER_RAX);
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RAX, ENCODER_RAX);
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RAX, ENCODER_RAX);
        internal_instruction(program, ENCODER_RET, 0, 0);
    }
    if (rt->unlock > 0) {
        internal_instruction(program, ENCODER_LABEL, rt->unlock, 0);
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RAX, ENCODER_RAX);
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RCX);
        internal_instruction(program, ENCODER_RET, 0, 0);
    }
}

void win32_runtime(InternalProgram *program, const Win32RuntimeLabels *rt) {
    int exit_stub = win32_import_label(program, "kernel32", "ExitProcess");
    if (program->allocate_array_label != 0) { emit_alloc(program, program->allocate_array_label); }
    if (program->release_array_label != 0) { emit_release(program, program->release_array_label); }
    if (program->bounds_fault_label != 0) {
        internal_instruction(program, ENCODER_LABEL, program->bounds_fault_label, 0);
        internal_instruction(program, ENCODER_SUB_RSP, 0, 4);
        win32_emit_stdcall_imm(program, 0xC000008Cu, 0);
        internal_instruction(program, ENCODER_CALL, exit_stub, 0);
    }
    if (rt->exit_fn > 0) {
        internal_instruction(program, ENCODER_LABEL, rt->exit_fn, 0);
        internal_instruction(program, ENCODER_SUB_RSP, 0, 4);
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_CALL, exit_stub, 0);
    }
    if (rt->write_stdout > 0) { emit_write_fd(program, rt->write_stdout, (uint32_t)-11); }
    if (rt->write_stderr > 0) { emit_write_fd(program, rt->write_stderr, (uint32_t)-12); }
    if (rt->read_stdin > 0) { emit_read_stdin(program, rt->read_stdin); }
    if (rt->mmap_fn > 0) { emit_alloc(program, rt->mmap_fn); }
    if (rt->munmap_fn > 0) { emit_release(program, rt->munmap_fn); }
    emit_spinlock_stubs(program, rt);
    if (program->arm64_output_labels[0] != 0) { win32_emit_udiv64(program, program->arm64_output_labels[0]); }
    if (program->arm64_output_labels[1] != 0) { win32_emit_mul64(program, program->arm64_output_labels[1]); }
}
#endif
