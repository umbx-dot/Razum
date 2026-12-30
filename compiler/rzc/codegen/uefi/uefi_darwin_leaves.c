#include "codegen/uefi/uefi_arm64_enc.h"
#include "codegen/uefi/uefi.h"

#ifdef RAZUM_ARM64_ENCODER
#include <string.h>

void uefi_arm64_emit_exit_call(InternalProgram *program);

static void emit_ret_const(InternalProgram *p, int label, int64_t val) {
    internal_instruction(p, ENCODER_LABEL, label, 0);
    if (val == 0) {
        uefi_emit_w(p, a64_movz_x(0, 0, 0));
    } else if (val == -1) {
        uefi_emit_w(p, a64_movn_x(0, 0));
    } else {
        uefi_emit_w(p, a64_movz_x(0, (uint16_t)val, 0));
    }
    uefi_emit_w(p, A64_RET);
}

static void emit_clock_gettime(InternalProgram *p, int label) {
    int l_bad = internal_label(p);
    int l_zero = internal_label(p);
    internal_instruction(p, ENCODER_LABEL, label, 0);
    uefi_emit_w(p, a64_cmp_xi(1, 0));
    internal_instruction(p, ENCODER_JUMP_IF, l_bad, ENCODER_EQUAL);
    uefi_emit_w(p, a64_mrs_cntvct(9));
    uefi_emit_w(p, a64_mrs_cntfrq(10));
    uefi_emit_w(p, a64_cmp_xi(10, 0));
    internal_instruction(p, ENCODER_JUMP_IF, l_zero, ENCODER_EQUAL);
    uefi_emit_w(p, a64_udiv_x(11, 9, 10));
    uefi_emit_w(p, a64_mul_x(12, 11, 10));
    uefi_emit_w(p, a64_sub_x(12, 9, 12));
    uefi_emit_mov64(p, 13, UINT64_C(1000000000));
    uefi_emit_w(p, a64_mul_x(12, 12, 13));
    uefi_emit_w(p, a64_udiv_x(12, 12, 10));
    uefi_emit_w(p, a64_str_x(11, 1, 0));
    uefi_emit_w(p, a64_str_x(12, 1, 8));
    uefi_emit_w(p, a64_movz_x(0, 0, 0));
    uefi_emit_w(p, A64_RET);
    internal_instruction(p, ENCODER_LABEL, l_zero, 0);
    uefi_emit_w(p, a64_str_x(31, 1, 0));
    uefi_emit_w(p, a64_str_x(31, 1, 8));
    uefi_emit_w(p, a64_movz_x(0, 0, 0));
    uefi_emit_w(p, A64_RET);
    internal_instruction(p, ENCODER_LABEL, l_bad, 0);
    uefi_emit_w(p, a64_movn_x(0, 0));
    uefi_emit_w(p, A64_RET);
}

static void emit_nanosleep(InternalProgram *p, int label) {
    int l_done = internal_label(p);
    internal_instruction(p, ENCODER_LABEL, label, 0);
    uefi_emit_w(p, a64_stp_pre(29, 30, 31, -16));
    uefi_emit_w(p, a64_cmp_xi(0, 0));
    internal_instruction(p, ENCODER_JUMP_IF, l_done, ENCODER_EQUAL);
    uefi_emit_w(p, a64_ldr_x(10, 0, 0));
    uefi_emit_w(p, a64_ldr_x(11, 0, 8));
    uefi_emit_mov64(p, 12, UINT64_C(1000000));
    uefi_emit_w(p, a64_mul_x(10, 10, 12));
    uefi_emit_w(p, a64_movz_x(12, 1000, 0));
    uefi_emit_w(p, a64_udiv_x(11, 11, 12));
    uefi_emit_w(p, a64_add_x(0, 10, 11));
    uefi_emit_bss_ptr(p, 8);
    uefi_emit_w(p, a64_ldr_x(9, 9, 0));
    uefi_emit_w(p, a64_cmp_xi(9, 0));
    internal_instruction(p, ENCODER_JUMP_IF, l_done, ENCODER_EQUAL);
    uefi_emit_w(p, a64_ldr_x(9, 9, 96));
    uefi_emit_w(p, a64_cmp_xi(9, 0));
    internal_instruction(p, ENCODER_JUMP_IF, l_done, ENCODER_EQUAL);
    uefi_emit_w(p, a64_ldr_x(9, 9, 248));
    uefi_emit_w(p, a64_cmp_xi(9, 0));
    internal_instruction(p, ENCODER_JUMP_IF, l_done, ENCODER_EQUAL);
    uefi_emit_w(p, a64_blr(9));
    internal_instruction(p, ENCODER_LABEL, l_done, 0);
    uefi_emit_w(p, a64_movz_x(0, 0, 0));
    uefi_emit_w(p, a64_ldp_post(29, 30, 31, 16));
    uefi_emit_w(p, A64_RET);
}

static void emit_getentropy(InternalProgram *p, int label) {
    int l_have = internal_label(p);
    int l_loop = internal_label(p);
    int l_done = internal_label(p);
    int l_ret = internal_label(p);
    internal_instruction(p, ENCODER_LABEL, label, 0);
    uefi_emit_w(p, a64_cmp_xi(0, 0));
    internal_instruction(p, ENCODER_JUMP_IF, l_ret, ENCODER_EQUAL);
    uefi_emit_bss_ptr(p, 24);
    uefi_emit_w(p, a64_ldr_x(10, 9, 0));
    uefi_emit_w(p, a64_cmp_xi(10, 0));
    internal_instruction(p, ENCODER_JUMP_IF, l_have, ENCODER_NOT_EQUAL);
    uefi_emit_w(p, a64_mrs_cntvct(10));
    uefi_emit_mov64(p, 11, UINT64_C(0x9e3779b97f4a7c15));
    uefi_emit_w(p, a64_eor_x(10, 10, 11));
    uefi_emit_w(p, a64_cmp_xi(10, 0));
    internal_instruction(p, ENCODER_JUMP_IF, l_have, ENCODER_NOT_EQUAL);
    uefi_emit_w(p, a64_mov_x(10, 11));
    internal_instruction(p, ENCODER_LABEL, l_have, 0);
    uefi_emit_mov64(p, 12, UINT64_C(0x2545f4914f6cdd1d));
    internal_instruction(p, ENCODER_LABEL, l_loop, 0);
    uefi_emit_w(p, a64_cmp_xi(1, 0));
    internal_instruction(p, ENCODER_JUMP_IF, l_done, ENCODER_EQUAL);
    uefi_emit_w(p, a64_lsr_x(11, 10, 12));
    uefi_emit_w(p, a64_eor_x(10, 10, 11));
    uefi_emit_w(p, a64_lsl_x(11, 10, 25));
    uefi_emit_w(p, a64_eor_x(10, 10, 11));
    uefi_emit_w(p, a64_lsr_x(11, 10, 27));
    uefi_emit_w(p, a64_eor_x(10, 10, 11));
    uefi_emit_w(p, a64_mul_x(11, 10, 12));
    uefi_emit_w(p, a64_lsr_x(11, 11, 56));
    uefi_emit_w(p, a64_strb_post(11, 0, 1));
    uefi_emit_w(p, a64_sub_xi(1, 1, 1));
    internal_instruction(p, ENCODER_JUMP, l_loop, 0);
    internal_instruction(p, ENCODER_LABEL, l_done, 0);
    uefi_emit_w(p, a64_str_x(10, 9, 0));
    internal_instruction(p, ENCODER_LABEL, l_ret, 0);
    uefi_emit_w(p, a64_movz_x(0, 0, 0));
    uefi_emit_w(p, A64_RET);
}

static void emit_write(InternalProgram *p, int label) {
    int l_skip = internal_label(p);
    p->writes = true;
    internal_instruction(p, ENCODER_LABEL, label, 0);
    uefi_emit_w(p, a64_stp_pre(29, 30, 31, -32));
    uefi_emit_w(p, a64_str_x(2, 31, 16));
    uefi_emit_w(p, a64_cmp_wi(0, 1));
    internal_instruction(p, ENCODER_JUMP_IF, l_skip, ENCODER_BELOW);
    uefi_emit_w(p, a64_cmp_wi(0, 2));
    internal_instruction(p, ENCODER_JUMP_IF, l_skip, ENCODER_ABOVE);
    uefi_emit_w(p, a64_mov_x(3, 0));
    internal_instruction(p, ENCODER_CALL, ENCODER_WRITE_AGAIN, 0);
    uefi_emit_w(p, a64_ldr_x(0, 31, 16));
    uefi_emit_w(p, a64_ldp_post(29, 30, 31, 32));
    uefi_emit_w(p, A64_RET);
    internal_instruction(p, ENCODER_LABEL, l_skip, 0);
    uefi_emit_w(p, a64_movn_x(0, 0));
    uefi_emit_w(p, a64_ldp_post(29, 30, 31, 32));
    uefi_emit_w(p, A64_RET);
}

bool uefi_darwin_leaf(InternalProgram *program, const InternalFunction *entry) {
    static const char PREFIX[] = "<rzc>/libraries/os/darwin/sys/";
    const Function *fn = entry->function;
    if (!fn->is_library || strncmp(fn->source_path, PREFIX, sizeof PREFIX - 1) != 0) {
        return false;
    }
    const char *name = fn->name;
    if (strcmp(name, "darwin_exit") == 0) {
        internal_instruction(program, ENCODER_LABEL, entry->label, 0);
        uefi_arm64_emit_exit_call(program);
        return true;
    }
    if (strcmp(name, "darwin_clock_gettime") == 0) {
        emit_clock_gettime(program, entry->label);
        return true;
    }
    if (strcmp(name, "darwin_nanosleep") == 0) {
        emit_nanosleep(program, entry->label);
        return true;
    }
    if (strcmp(name, "darwin_getentropy") == 0) {
        emit_getentropy(program, entry->label);
        return true;
    }
    if (strcmp(name, "darwin_write") == 0) {
        emit_write(program, entry->label);
        return true;
    }
    if (strcmp(name, "darwin_getpid") == 0 || strcmp(name, "darwin_sysconf") == 0 ||
        strcmp(name, "darwin_isatty") == 0) {
        emit_ret_const(program, entry->label, 1);
        return true;
    }
    if (strcmp(name, "darwin_sched_yield") == 0 || strcmp(name, "darwin_errno") == 0 ||
        strcmp(name, "darwin_argc") == 0 || strcmp(name, "darwin_argv") == 0 ||
        strcmp(name, "darwin_envp") == 0 || strcmp(name, "darwin_getenv") == 0 ||
        strcmp(name, "darwin_thread_trampoline_addr") == 0 || strcmp(name, "darwin_read") == 0 ||
        strcmp(name, "darwin_munmap") == 0 || strcmp(name, "darwin_freeaddrinfo") == 0) {
        emit_ret_const(program, entry->label, 0);
        return true;
    }
    emit_ret_const(program, entry->label, -1);
    return true;
}
#endif
