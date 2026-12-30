#include "codegen/uefi/uefi_arm64_enc.h"
#include "codegen/uefi/uefi.h"

#ifdef RAZUM_ARM64_ENCODER
void uefi_arm64_emit_reset(InternalProgram *p, int label, uint16_t kind) {
    int l_halt = internal_label(p);
    internal_instruction(p, ENCODER_LABEL, label, 0);
    uefi_emit_bss_ptr(p, 8);
    uefi_emit_w(p, a64_ldr_x(9, 9, 0));
    uefi_emit_w(p, a64_cmp_xi(9, 0));
    internal_instruction(p, ENCODER_JUMP_IF, l_halt, ENCODER_EQUAL);
    uefi_emit_w(p, a64_ldr_x(9, 9, 88));
    uefi_emit_w(p, a64_cmp_xi(9, 0));
    internal_instruction(p, ENCODER_JUMP_IF, l_halt, ENCODER_EQUAL);
    uefi_emit_w(p, a64_ldr_x(9, 9, 104));
    uefi_emit_w(p, a64_cmp_xi(9, 0));
    internal_instruction(p, ENCODER_JUMP_IF, l_halt, ENCODER_EQUAL);
    uefi_emit_w(p, a64_movz_x(0, kind, 0));
    uefi_emit_w(p, a64_movz_x(1, 0, 0));
    uefi_emit_w(p, a64_movz_x(2, 0, 0));
    uefi_emit_w(p, a64_movz_x(3, 0, 0));
    uefi_emit_w(p, a64_blr(9));
    internal_instruction(p, ENCODER_LABEL, l_halt, 0);
    uefi_emit_w(p, A64_WFI);
    internal_instruction(p, ENCODER_JUMP, l_halt, 0);
}

void uefi_arm64_emit_alloc_pool(InternalProgram *p, int label) {
    int l_fail = internal_label(p);
    internal_instruction(p, ENCODER_LABEL, label, 0);
    uefi_emit_w(p, a64_stp_pre(29, 30, 31, -32));
    uefi_emit_w(p, a64_mov_x(1, 0));
    uefi_emit_bss_ptr(p, 8);
    uefi_emit_w(p, a64_ldr_x(9, 9, 0));
    uefi_emit_w(p, a64_cmp_xi(9, 0));
    internal_instruction(p, ENCODER_JUMP_IF, l_fail, ENCODER_EQUAL);
    uefi_emit_w(p, a64_ldr_x(9, 9, 96));
    uefi_emit_w(p, a64_cmp_xi(9, 0));
    internal_instruction(p, ENCODER_JUMP_IF, l_fail, ENCODER_EQUAL);
    uefi_emit_w(p, a64_ldr_x(9, 9, 64));
    uefi_emit_w(p, a64_cmp_xi(9, 0));
    internal_instruction(p, ENCODER_JUMP_IF, l_fail, ENCODER_EQUAL);
    uefi_emit_w(p, a64_str_x(31, 31, 16));
    uefi_emit_w(p, a64_movz_x(0, 2, 0));
    uefi_emit_w(p, a64_add_xi(2, 31, 16));
    uefi_emit_w(p, a64_blr(9));
    uefi_emit_w(p, a64_cmp_xi(0, 0));
    internal_instruction(p, ENCODER_JUMP_IF, l_fail, ENCODER_NOT_EQUAL);
    uefi_emit_w(p, a64_ldr_x(0, 31, 16));
    uefi_emit_w(p, a64_ldp_post(29, 30, 31, 32));
    uefi_emit_w(p, A64_RET);
    internal_instruction(p, ENCODER_LABEL, l_fail, 0);
    uefi_emit_w(p, a64_movz_x(0, 0, 0));
    uefi_emit_w(p, a64_ldp_post(29, 30, 31, 32));
    uefi_emit_w(p, A64_RET);
}

void uefi_arm64_emit_free_pool(InternalProgram *p, int label) {
    int l_done = internal_label(p);
    internal_instruction(p, ENCODER_LABEL, label, 0);
    uefi_emit_w(p, a64_cmp_xi(0, 0));
    internal_instruction(p, ENCODER_JUMP_IF, l_done, ENCODER_EQUAL);
    uefi_emit_bss_ptr(p, 8);
    uefi_emit_w(p, a64_ldr_x(9, 9, 0));
    uefi_emit_w(p, a64_cmp_xi(9, 0));
    internal_instruction(p, ENCODER_JUMP_IF, l_done, ENCODER_EQUAL);
    uefi_emit_w(p, a64_ldr_x(9, 9, 96));
    uefi_emit_w(p, a64_cmp_xi(9, 0));
    internal_instruction(p, ENCODER_JUMP_IF, l_done, ENCODER_EQUAL);
    uefi_emit_w(p, a64_ldr_x(9, 9, 72));
    uefi_emit_w(p, a64_cmp_xi(9, 0));
    internal_instruction(p, ENCODER_JUMP_IF, l_done, ENCODER_EQUAL);
    uefi_emit_w(p, a64_br(9));
    internal_instruction(p, ENCODER_LABEL, l_done, 0);
    uefi_emit_w(p, A64_RET);
}
#endif
