#include "codegen/uefi/uefi_arm64_enc.h"
#include "codegen/uefi/uefi.h"

#ifdef RAZUM_ARM64_ENCODER
#include <string.h>

void uefi_arm64_emit_exit_call(InternalProgram *program);
void uefi_arm64_emit_reset(InternalProgram *p, int label, uint16_t kind);
void uefi_arm64_emit_alloc_pool(InternalProgram *p, int label);
void uefi_arm64_emit_free_pool(InternalProgram *p, int label);

static void emit_bss_load(InternalProgram *p, int label, uint32_t off) {
    internal_instruction(p, ENCODER_LABEL, label, 0);
    uefi_emit_bss_ptr(p, off);
    uefi_emit_w(p, a64_ldr_x(0, 9, 0));
    uefi_emit_w(p, A64_RET);
}

static void emit_clear_screen(InternalProgram *p, int label) {
    int l_done = internal_label(p);
    internal_instruction(p, ENCODER_LABEL, label, 0);
    uefi_emit_bss_ptr(p, 8);
    uefi_emit_w(p, a64_ldr_x(9, 9, 0));
    uefi_emit_w(p, a64_cmp_xi(9, 0));
    internal_instruction(p, ENCODER_JUMP_IF, l_done, ENCODER_EQUAL);
    uefi_emit_w(p, a64_ldr_x(0, 9, 64));
    uefi_emit_w(p, a64_cmp_xi(0, 0));
    internal_instruction(p, ENCODER_JUMP_IF, l_done, ENCODER_EQUAL);
    uefi_emit_w(p, a64_ldr_x(9, 0, 48));
    uefi_emit_w(p, a64_cmp_xi(9, 0));
    internal_instruction(p, ENCODER_JUMP_IF, l_done, ENCODER_EQUAL);
    uefi_emit_w(p, a64_br(9));
    internal_instruction(p, ENCODER_LABEL, l_done, 0);
    uefi_emit_w(p, A64_RET);
}

static void emit_output_u16(InternalProgram *p, int label) {
    int l_done = internal_label(p);
    internal_instruction(p, ENCODER_LABEL, label, 0);
    uefi_emit_w(p, a64_mov_x(1, 0));
    uefi_emit_bss_ptr(p, 8);
    uefi_emit_w(p, a64_ldr_x(9, 9, 0));
    uefi_emit_w(p, a64_cmp_xi(9, 0));
    internal_instruction(p, ENCODER_JUMP_IF, l_done, ENCODER_EQUAL);
    uefi_emit_w(p, a64_ldr_x(0, 9, 64));
    uefi_emit_w(p, a64_cmp_xi(0, 0));
    internal_instruction(p, ENCODER_JUMP_IF, l_done, ENCODER_EQUAL);
    uefi_emit_w(p, a64_ldr_x(9, 0, 8));
    uefi_emit_w(p, a64_cmp_xi(9, 0));
    internal_instruction(p, ENCODER_JUMP_IF, l_done, ENCODER_EQUAL);
    uefi_emit_w(p, a64_br(9));
    internal_instruction(p, ENCODER_LABEL, l_done, 0);
    uefi_emit_w(p, A64_RET);
}

static void emit_print_str(InternalProgram *p, int label, bool newline) {
    int l_loop = internal_label(p);
    int l_len_done = internal_label(p);
    int l_ret = internal_label(p);
    p->writes = true;
    internal_instruction(p, ENCODER_LABEL, label, 0);
    uefi_emit_w(p, a64_stp_pre(29, 30, 31, -32));
    uefi_emit_w(p, a64_cmp_xi(0, 0));
    internal_instruction(p, ENCODER_JUMP_IF, l_ret, ENCODER_EQUAL);
    uefi_emit_w(p, a64_mov_x(1, 0));
    uefi_emit_w(p, a64_movz_x(2, 0, 0));
    internal_instruction(p, ENCODER_LABEL, l_loop, 0);
    uefi_emit_w(p, a64_ldrb(10, 1, 0));
    uefi_emit_w(p, a64_cmp_wi(10, 0));
    internal_instruction(p, ENCODER_JUMP_IF, l_len_done, ENCODER_EQUAL);
    uefi_emit_w(p, a64_add_xi(1, 1, 1));
    uefi_emit_w(p, a64_add_xi(2, 2, 1));
    internal_instruction(p, ENCODER_JUMP, l_loop, 0);
    internal_instruction(p, ENCODER_LABEL, l_len_done, 0);
    uefi_emit_w(p, a64_mov_x(1, 0));
    internal_instruction(p, ENCODER_CALL, ENCODER_WRITE_LABEL, 0);
    internal_instruction(p, ENCODER_LABEL, l_ret, 0);
    if (newline) {
        uefi_emit_w(p, a64_movz_w(10, 10));
        uefi_emit_w(p, a64_strb(10, 31, 16));
        uefi_emit_w(p, a64_add_xi(1, 31, 16));
        uefi_emit_w(p, a64_movz_x(2, 1, 0));
        internal_instruction(p, ENCODER_CALL, ENCODER_WRITE_LABEL, 0);
    }
    uefi_emit_w(p, a64_ldp_post(29, 30, 31, 32));
    uefi_emit_w(p, A64_RET);
}

static void emit_stall_ms(InternalProgram *p, int label) {
    int l_done = internal_label(p);
    internal_instruction(p, ENCODER_LABEL, label, 0);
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
    uefi_emit_w(p, a64_movz_x(10, 1000, 0));
    uefi_emit_w(p, a64_mul_x(0, 0, 10));
    uefi_emit_w(p, a64_br(9));
    internal_instruction(p, ENCODER_LABEL, l_done, 0);
    uefi_emit_w(p, A64_RET);
}

bool uefi_arm64_leaf(InternalProgram *program, const InternalFunction *entry) {
    static const char UEFI_PREFIX[] = "<rzc>/libraries/uefi/";
    const Function *fn = entry->function;
    if (!fn->is_library) {
        return false;
    }
    if (strncmp(fn->source_path, UEFI_PREFIX, sizeof UEFI_PREFIX - 1) == 0) {
        const char *name = fn->name;
        if (strcmp(name, "uefi__ImageHandle") == 0 || strcmp(name, "uefi_image_handle") == 0) {
            emit_bss_load(program, entry->label, 0);
            return true;
        }
        if (strcmp(name, "uefi__SystemTable") == 0 || strcmp(name, "uefi_system_table") == 0) {
            emit_bss_load(program, entry->label, 8);
            return true;
        }
        if (strcmp(name, "uefi__ClearScreen") == 0 || strcmp(name, "uefi_clear_screen") == 0) {
            emit_clear_screen(program, entry->label);
            return true;
        }
        if (strcmp(name, "uefi_output_u16") == 0) {
            emit_output_u16(program, entry->label);
            return true;
        }
        if (strcmp(name, "uefi__Print") == 0 || strcmp(name, "uefi_print") == 0) {
            emit_print_str(program, entry->label, false);
            return true;
        }
        if (strcmp(name, "uefi__Println") == 0 || strcmp(name, "uefi_println") == 0) {
            emit_print_str(program, entry->label, true);
            return true;
        }
        if (strcmp(name, "uefi__StallMs") == 0 || strcmp(name, "uefi_stall") == 0) {
            emit_stall_ms(program, entry->label);
            return true;
        }
        if (strcmp(name, "uefi__Exit") == 0 || strcmp(name, "uefi_exit") == 0) {
            internal_instruction(program, ENCODER_LABEL, entry->label, 0);
            uefi_arm64_emit_exit_call(program);
            return true;
        }
        if (strcmp(name, "uefi__ResetCold") == 0 || strcmp(name, "uefi_reset_system") == 0) {
            uefi_arm64_emit_reset(program, entry->label, 0);
            return true;
        }
        if (strcmp(name, "uefi__ResetShutdown") == 0) {
            uefi_arm64_emit_reset(program, entry->label, 2);
            return true;
        }
        if (strcmp(name, "uefi_alloc_pool") == 0) {
            uefi_arm64_emit_alloc_pool(program, entry->label);
            return true;
        }
        if (strcmp(name, "uefi_free_pool") == 0) {
            uefi_arm64_emit_free_pool(program, entry->label);
            return true;
        }
        if (strcmp(name, "uefi_get_time_ms") == 0) {
            internal_instruction(program, ENCODER_LABEL, entry->label, 0);
            uefi_emit_w(program, a64_mrs_cntvct(0));
            uefi_emit_w(program, a64_mrs_cntfrq(9));
            uefi_emit_w(program, a64_movz_x(10, 1000, 0));
            uefi_emit_w(program, a64_mul_x(0, 0, 10));
            uefi_emit_w(program, a64_udiv_x(0, 0, 9));
            uefi_emit_w(program, A64_RET);
            return true;
        }
    }
    return uefi_darwin_leaf(program, entry);
}
#endif
