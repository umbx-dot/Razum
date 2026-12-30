#include "codegen/uefi/uefi_arm64_enc.h"
#include "codegen/uefi/uefi.h"

#ifdef RAZUM_ARM64_ENCODER
void uefi_arm64_entry(InternalProgram *program, int main_label, bool void_main, bool takes_args) {
    uefi_emit_w(program, a64_stp_pre(29, 30, 31, -16));
    uefi_emit_bss_ptr(program, 0);
    uefi_emit_w(program, a64_str_x(0, 9, 0));
    uefi_emit_w(program, a64_str_x(1, 9, 8));
    if (takes_args) {
        uefi_emit_w(program, a64_movz_x(0, 0, 0));
        uefi_emit_w(program, a64_movz_x(1, 0, 0));
    }
    internal_instruction(program, ENCODER_CALL, main_label, 0);
    if (void_main) {
        internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
    }
    uefi_emit_w(program, a64_ldp_post(29, 30, 31, 16));
    uefi_emit_w(program, A64_RET);
}

void uefi_arm64_emit_exit_call(InternalProgram *program) {
    int l_halt = internal_label(program);
    uefi_emit_w(program, a64_mov_x(1, 0));
    uefi_emit_bss_ptr(program, 0);
    uefi_emit_w(program, a64_ldr_x(0, 9, 0));
    uefi_emit_w(program, a64_ldr_x(9, 9, 8));
    uefi_emit_w(program, a64_cmp_xi(9, 0));
    internal_instruction(program, ENCODER_JUMP_IF, l_halt, ENCODER_EQUAL);
    uefi_emit_w(program, a64_ldr_x(9, 9, 96));
    uefi_emit_w(program, a64_cmp_xi(9, 0));
    internal_instruction(program, ENCODER_JUMP_IF, l_halt, ENCODER_EQUAL);
    uefi_emit_w(program, a64_ldr_x(9, 9, 216));
    uefi_emit_w(program, a64_cmp_xi(9, 0));
    internal_instruction(program, ENCODER_JUMP_IF, l_halt, ENCODER_EQUAL);
    uefi_emit_w(program, a64_movz_x(2, 0, 0));
    uefi_emit_w(program, a64_movz_x(3, 0, 0));
    uefi_emit_w(program, a64_blr(9));
    internal_instruction(program, ENCODER_LABEL, l_halt, 0);
    uefi_emit_w(program, A64_WFI);
    internal_instruction(program, ENCODER_JUMP, l_halt, 0);
}

static void emit_uefi_alloc(InternalProgram *program) {
    int l_fail = internal_label(program);
    int l_zloop = internal_label(program);
    int l_zdone = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, program->allocate_array_label, 0);
    uefi_emit_w(program, a64_stp_pre(29, 30, 31, -32));
    uefi_emit_w(program, a64_str_x(19, 31, 16));
    uefi_emit_w(program, a64_add_xi(19, 0, 16));
    uefi_emit_bss_ptr(program, 8);
    uefi_emit_w(program, a64_ldr_x(9, 9, 0));
    uefi_emit_w(program, a64_cmp_xi(9, 0));
    internal_instruction(program, ENCODER_JUMP_IF, l_fail, ENCODER_EQUAL);
    uefi_emit_w(program, a64_ldr_x(9, 9, 96));
    uefi_emit_w(program, a64_cmp_xi(9, 0));
    internal_instruction(program, ENCODER_JUMP_IF, l_fail, ENCODER_EQUAL);
    uefi_emit_w(program, a64_ldr_x(9, 9, 64));
    uefi_emit_w(program, a64_cmp_xi(9, 0));
    internal_instruction(program, ENCODER_JUMP_IF, l_fail, ENCODER_EQUAL);
    uefi_emit_w(program, a64_str_x(31, 31, 24));
    uefi_emit_w(program, a64_movz_x(0, 2, 0));
    uefi_emit_w(program, a64_mov_x(1, 19));
    uefi_emit_w(program, a64_add_xi(2, 31, 24));
    uefi_emit_w(program, a64_blr(9));
    uefi_emit_w(program, a64_cmp_xi(0, 0));
    internal_instruction(program, ENCODER_JUMP_IF, l_fail, ENCODER_NOT_EQUAL);
    uefi_emit_w(program, a64_ldr_x(0, 31, 24));
    uefi_emit_w(program, a64_cmp_xi(0, 0));
    internal_instruction(program, ENCODER_JUMP_IF, l_fail, ENCODER_EQUAL);
    uefi_emit_w(program, a64_mov_x(10, 0));
    uefi_emit_w(program, a64_mov_x(11, 19));
    internal_instruction(program, ENCODER_LABEL, l_zloop, 0);
    uefi_emit_w(program, a64_cmp_xi(11, 0));
    internal_instruction(program, ENCODER_JUMP_IF, l_zdone, ENCODER_EQUAL);
    uefi_emit_w(program, a64_strb_post(31, 10, 1));
    uefi_emit_w(program, a64_sub_xi(11, 11, 1));
    internal_instruction(program, ENCODER_JUMP, l_zloop, 0);
    internal_instruction(program, ENCODER_LABEL, l_zdone, 0);
    uefi_emit_w(program, a64_str_x(19, 0, 0));
    uefi_emit_w(program, a64_add_xi(0, 0, 16));
    uefi_emit_w(program, a64_ldr_x(19, 31, 16));
    uefi_emit_w(program, a64_ldp_post(29, 30, 31, 32));
    uefi_emit_w(program, A64_RET);
    internal_instruction(program, ENCODER_LABEL, l_fail, 0);
    uefi_emit_w(program, a64_movz_x(0, 0, 0));
    uefi_emit_w(program, a64_ldr_x(19, 31, 16));
    uefi_emit_w(program, a64_ldp_post(29, 30, 31, 32));
    uefi_emit_w(program, A64_RET);
}

static void emit_uefi_release(InternalProgram *program) {
    int l_done = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, program->release_array_label, 0);
    uefi_emit_w(program, a64_cmp_xi(0, 0));
    internal_instruction(program, ENCODER_JUMP_IF, l_done, ENCODER_EQUAL);
    uefi_emit_bss_ptr(program, 8);
    uefi_emit_w(program, a64_ldr_x(9, 9, 0));
    uefi_emit_w(program, a64_cmp_xi(9, 0));
    internal_instruction(program, ENCODER_JUMP_IF, l_done, ENCODER_EQUAL);
    uefi_emit_w(program, a64_ldr_x(9, 9, 96));
    uefi_emit_w(program, a64_cmp_xi(9, 0));
    internal_instruction(program, ENCODER_JUMP_IF, l_done, ENCODER_EQUAL);
    uefi_emit_w(program, a64_ldr_x(9, 9, 72));
    uefi_emit_w(program, a64_cmp_xi(9, 0));
    internal_instruction(program, ENCODER_JUMP_IF, l_done, ENCODER_EQUAL);
    uefi_emit_w(program, a64_sub_xi(0, 0, 16));
    uefi_emit_w(program, a64_br(9));
    internal_instruction(program, ENCODER_LABEL, l_done, 0);
    uefi_emit_w(program, A64_RET);
}

static void emit_uefi_read_byte(InternalProgram *program) {
    int l_fail = internal_label(program);
    int l_ok = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, program->read_input_byte_label, 0);
    uefi_emit_w(program, a64_stp_pre(29, 30, 31, -32));
    uefi_emit_bss_ptr(program, 8);
    uefi_emit_w(program, a64_ldr_x(9, 9, 0));
    uefi_emit_w(program, a64_cmp_xi(9, 0));
    internal_instruction(program, ENCODER_JUMP_IF, l_fail, ENCODER_EQUAL);
    uefi_emit_w(program, a64_ldr_x(0, 9, 48));
    uefi_emit_w(program, a64_cmp_xi(0, 0));
    internal_instruction(program, ENCODER_JUMP_IF, l_fail, ENCODER_EQUAL);
    uefi_emit_w(program, a64_ldr_x(9, 0, 8));
    uefi_emit_w(program, a64_cmp_xi(9, 0));
    internal_instruction(program, ENCODER_JUMP_IF, l_fail, ENCODER_EQUAL);
    uefi_emit_w(program, a64_str_w(31, 31, 16));
    uefi_emit_w(program, a64_add_xi(1, 31, 16));
    uefi_emit_w(program, a64_blr(9));
    uefi_emit_w(program, a64_cmp_xi(0, 0));
    internal_instruction(program, ENCODER_JUMP_IF, l_fail, ENCODER_NOT_EQUAL);
    uefi_emit_w(program, a64_ldrh(0, 31, 18));
    uefi_emit_w(program, a64_cmp_wi(0, 0));
    internal_instruction(program, ENCODER_JUMP_IF, l_fail, ENCODER_EQUAL);
    uefi_emit_w(program, a64_cmp_wi(0, 13));
    internal_instruction(program, ENCODER_JUMP_IF, l_ok, ENCODER_NOT_EQUAL);
    uefi_emit_w(program, a64_movz_w(0, 10));
    internal_instruction(program, ENCODER_LABEL, l_ok, 0);
    uefi_emit_w(program, a64_ldp_post(29, 30, 31, 32));
    uefi_emit_w(program, A64_RET);
    internal_instruction(program, ENCODER_LABEL, l_fail, 0);
    uefi_emit_w(program, a64_movn_x(0, 0));
    uefi_emit_w(program, a64_ldp_post(29, 30, 31, 32));
    uefi_emit_w(program, A64_RET);
}

void uefi_arm64_emit_stdout(InternalProgram *program);

void uefi_arm64_runtime(InternalProgram *program) {
    if (program->writes) {
        uefi_arm64_emit_stdout(program);
    }
    if (program->decimal_label != 0) {
        internal_instruction(program, ENCODER_LABEL, program->decimal_label, 0);
        internal_instruction(program, ENCODER_ARM64_PRINT_DECIMAL, ENCODER_WRITE_LABEL, 0);
    }
    if (program->divide_fault_label != 0) {
        internal_instruction(program, ENCODER_LABEL, program->divide_fault_label, 0);
        uefi_emit_mov64(program, 0, UINT64_C(0x8000000000000002));
        uefi_arm64_emit_exit_call(program);
    }
    if (program->bounds_fault_label != 0) {
        internal_instruction(program, ENCODER_LABEL, program->bounds_fault_label, 0);
        uefi_emit_mov64(program, 0, UINT64_C(0x8000000000000002));
        uefi_arm64_emit_exit_call(program);
    }
    if (program->allocate_array_label != 0) {
        emit_uefi_alloc(program);
    }
    if (program->release_array_label != 0) {
        emit_uefi_release(program);
    }
    if (program->find_byte_label != 0) {
        internal_instruction(program, ENCODER_LABEL, program->find_byte_label, 0);
        internal_instruction(program, ENCODER_ARM64_FIND_BYTE, 0, 0);
    }
    if (program->read_input_byte_label != 0) {
        emit_uefi_read_byte(program);
    }
    if (program->read_input_line_label != 0) {
        internal_instruction(program, ENCODER_LABEL, program->read_input_line_label, 0);
        internal_instruction(program, ENCODER_ARM64_READ_INPUT_LINE, program->read_input_byte_label, 0);
    }
    if (program->read_integer_label != 0) {
        internal_instruction(program, ENCODER_LABEL, program->read_integer_label, 0);
        internal_instruction(program, ENCODER_ARM64_READ_INTEGER, program->read_input_line_label, 0);
    }
}
#endif
