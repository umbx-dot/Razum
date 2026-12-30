#include "codegen/win32_full/win32_full.h"

#ifdef RAZUM_LINUX32_ENCODER
static void emit_qpc_remainder(InternalProgram *program) {
    internal_instruction(program, ENCODER_SUB_RSP, 0, 16);
    win32_emit_stdcall_arg(program, 32, 0);
    win32_emit_stdcall_arg(program, 36, 4);
    win32_emit_stdcall_arg(program, 24, 8);
    win32_emit_stdcall_arg(program, 28, 12);
    internal_instruction(program, ENCODER_CALL, program->arm64_output_labels[1], 0);
    internal_instruction(program, ENCODER_ADD_RSP, 0, 16);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 24);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RCX, 28);
    int no_borrow = internal_label(program);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 24);
    internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RDX, 0);
    internal_instruction(program, ENCODER_CMP_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_SUB_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, no_borrow, ENCODER_ABOVE_EQUAL);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RDX, 1);
    internal_instruction(program, ENCODER_LABEL, no_borrow, 0);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 4);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 28);
    internal_instruction(program, ENCODER_SUB_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_SUB_REG32, ENCODER_RAX, ENCODER_RDX);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 4);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 16);
    win32_emit_stdcall_arg(program, 16, 0);
    win32_emit_stdcall_arg(program, 20, 4);
    win32_emit_stdcall_imm(program, 1000000000u, 8);
    win32_emit_stdcall_imm(program, 0u, 12);
    internal_instruction(program, ENCODER_CALL, program->arm64_output_labels[1], 0);
    internal_instruction(program, ENCODER_ADD_RSP, 0, 16);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 16);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RCX, 4);
    win32_emit_stdcall_arg(program, 24, 8);
    win32_emit_stdcall_arg(program, 28, 12);
    internal_instruction(program, ENCODER_CALL, program->arm64_output_labels[0], 0);
    internal_instruction(program, ENCODER_ADD_RSP, 0, 16);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 24);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RCX, 28);
}

void win32_emit_time_monotonic_ns(InternalProgram *program, int label) {
    int qpc = win32_import_label(program, "kernel32", "QueryPerformanceCounter");
    int qpf = win32_import_label(program, "kernel32", "QueryPerformanceFrequency");
    int fail = internal_label(program);
    int no_carry = internal_label(program);
    if (!program->arm64_output_labels[0]) {
        program->arm64_output_labels[0] = internal_label(program);
    }
    if (!program->arm64_output_labels[1]) {
        program->arm64_output_labels[1] = internal_label(program);
    }
    internal_instruction(program, ENCODER_LABEL, label, 0);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 48);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 4);
    win32_emit_stdcall_addr(program, 4, 0);
    internal_instruction(program, ENCODER_CALL, qpc, 0);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, fail, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 4);
    win32_emit_stdcall_addr(program, 12, 0);
    internal_instruction(program, ENCODER_CALL, qpf, 0);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, fail, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 8);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 12);
    internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_OR, 0);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, fail, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 16);
    win32_emit_stdcall_arg(program, 16, 0);
    win32_emit_stdcall_arg(program, 20, 4);
    win32_emit_stdcall_arg(program, 24, 8);
    win32_emit_stdcall_arg(program, 28, 12);
    internal_instruction(program, ENCODER_CALL, program->arm64_output_labels[0], 0);
    internal_instruction(program, ENCODER_ADD_RSP, 0, 16);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 16);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RCX, 20);
    emit_qpc_remainder(program);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 16);
    win32_emit_stdcall_arg(program, 32, 0);
    win32_emit_stdcall_arg(program, 36, 4);
    win32_emit_stdcall_imm(program, 1000000000u, 8);
    win32_emit_stdcall_imm(program, 0u, 12);
    internal_instruction(program, ENCODER_CALL, program->arm64_output_labels[1], 0);
    internal_instruction(program, ENCODER_ADD_RSP, 0, 16);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 24);
    internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RDX, 0);
    internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 32);
    internal_instruction(program, ENCODER_CMP_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_JUMP_IF, no_carry, ENCODER_ABOVE_EQUAL);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RDX, 1);
    internal_instruction(program, ENCODER_LABEL, no_carry, 0);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 36);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 28);
    internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RDX);
    internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 32);
    internal_instruction(program, ENCODER_ADD_RSP, 0, 48);
    internal_instruction(program, ENCODER_RET, 0, 0);
    internal_instruction(program, ENCODER_LABEL, fail, 0);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, UINT32_MAX);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, UINT32_MAX);
    internal_instruction(program, ENCODER_ADD_RSP, 0, 48);
    internal_instruction(program, ENCODER_RET, 0, 0);
}

void win32_emit_time_unix_us(InternalProgram *program, int label) {
    int gst = win32_import_label(program, "kernel32", "GetSystemTimePreciseAsFileTime");
    int no_borrow = internal_label(program);
    if (!program->arm64_output_labels[0]) {
        program->arm64_output_labels[0] = internal_label(program);
    }
    internal_instruction(program, ENCODER_LABEL, label, 0);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 16);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 4);
    win32_emit_stdcall_addr(program, 4, 0);
    internal_instruction(program, ENCODER_CALL, gst, 0);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 0xD53E8000u);
    internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RDX, 0);
    internal_instruction(program, ENCODER_CMP_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_SUB_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, no_borrow, ENCODER_ABOVE_EQUAL);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RDX, 1);
    internal_instruction(program, ENCODER_LABEL, no_borrow, 0);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 4);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 0x019DB1DEu);
    internal_instruction(program, ENCODER_SUB_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_SUB_REG32, ENCODER_RAX, ENCODER_RDX);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 4);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 16);
    win32_emit_stdcall_arg(program, 16, 0);
    win32_emit_stdcall_arg(program, 20, 4);
    win32_emit_stdcall_imm(program, 10u, 8);
    win32_emit_stdcall_imm(program, 0u, 12);
    internal_instruction(program, ENCODER_CALL, program->arm64_output_labels[0], 0);
    internal_instruction(program, ENCODER_ADD_RSP, 0, 32);
    internal_instruction(program, ENCODER_RET, 0, 0);
}
#endif
