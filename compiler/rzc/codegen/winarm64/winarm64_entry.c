#include "codegen/winarm64/winarm64_full.h"

#ifdef RAZUM_ARM64_ENCODER
static void emit_w(InternalProgram *p, uint32_t w) {
    internal_instruction(p, ENCODER_ARM64_ASM_WORD, 0, w);
}

void winarm64_emit_dllmain(InternalProgram *program) {
    emit_w(program, 0x52800020u);
    emit_w(program, 0xd65f03c0u);
}

static void emit_cmdline_split(InternalProgram *program) {
    int get_cmd = winarm64_import_label(program, "kernel32", "GetCommandLineA");
    int get_heap = winarm64_import_label(program, "kernel32", "GetProcessHeap");
    int heap_alloc = winarm64_import_label(program, "kernel32", "HeapAlloc");
    int l_len = internal_label(program);
    int l_len_done = internal_label(program);
    int l_skip = internal_label(program);
    int l_adv = internal_label(program);
    int l_tok = internal_label(program);
    int l_char = internal_label(program);
    int l_store = internal_label(program);
    int l_quote = internal_label(program);
    int l_end_tok = internal_label(program);
    int l_done = internal_label(program);
    int l_empty = internal_label(program);
    int l_ret = internal_label(program);
    emit_w(program, 0xa9bc7bfdu);
    emit_w(program, 0xa90153f3u);
    emit_w(program, 0xa9025bf5u);
    emit_w(program, 0xa90363f7u);
    internal_instruction(program, ENCODER_CALL, get_cmd, 0);
    internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, l_empty, ENCODER_EQUAL);
    emit_w(program, 0xaa0003f3u);
    emit_w(program, 0xaa1f03f4u);
    internal_instruction(program, ENCODER_LABEL, l_len, 0);
    emit_w(program, 0x38746a69u);
    emit_w(program, 0x7100013fu);
    internal_instruction(program, ENCODER_JUMP_IF, l_len_done, ENCODER_EQUAL);
    emit_w(program, 0x91000694u);
    internal_instruction(program, ENCODER_JUMP, l_len, 0);
    internal_instruction(program, ENCODER_LABEL, l_len_done, 0);
    emit_w(program, 0x91004296u);
    emit_w(program, 0x927df2d6u);
    emit_w(program, 0x91001297u);
    emit_w(program, 0xd37df2f7u);
    emit_w(program, 0x8b1702d8u);
    internal_instruction(program, ENCODER_CALL, get_heap, 0);
    internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, l_empty, ENCODER_EQUAL);
    emit_w(program, 0x52800101u);
    emit_w(program, 0xaa1803e2u);
    internal_instruction(program, ENCODER_CALL, heap_alloc, 0);
    internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, l_empty, ENCODER_EQUAL);
    emit_w(program, 0xaa0003f5u);
    emit_w(program, 0x8b160016u);
    emit_w(program, 0xaa1f03f7u);
    internal_instruction(program, ENCODER_LABEL, l_skip, 0);
    emit_w(program, 0x39400269u);
    emit_w(program, 0x7100013fu);
    internal_instruction(program, ENCODER_JUMP_IF, l_done, ENCODER_EQUAL);
    emit_w(program, 0x7100813fu);
    internal_instruction(program, ENCODER_JUMP_IF, l_adv, ENCODER_EQUAL);
    emit_w(program, 0x7100253fu);
    internal_instruction(program, ENCODER_JUMP_IF, l_adv, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_JUMP, l_tok, 0);
    internal_instruction(program, ENCODER_LABEL, l_adv, 0);
    emit_w(program, 0x91000673u);
    internal_instruction(program, ENCODER_JUMP, l_skip, 0);
    internal_instruction(program, ENCODER_LABEL, l_tok, 0);
    emit_w(program, 0xf8377ad5u);
    emit_w(program, 0x910006f7u);
    emit_w(program, 0x2a1f03f8u);
    internal_instruction(program, ENCODER_LABEL, l_char, 0);
    emit_w(program, 0x39400269u);
    emit_w(program, 0x7100013fu);
    internal_instruction(program, ENCODER_JUMP_IF, l_end_tok, ENCODER_EQUAL);
    emit_w(program, 0x7100893fu);
    internal_instruction(program, ENCODER_JUMP_IF, l_quote, ENCODER_EQUAL);
    emit_w(program, 0x7100031fu);
    internal_instruction(program, ENCODER_JUMP_IF, l_store, ENCODER_NOT_EQUAL);
    emit_w(program, 0x7100813fu);
    internal_instruction(program, ENCODER_JUMP_IF, l_end_tok, ENCODER_EQUAL);
    emit_w(program, 0x7100253fu);
    internal_instruction(program, ENCODER_JUMP_IF, l_end_tok, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_LABEL, l_store, 0);
    emit_w(program, 0x380016a9u);
    emit_w(program, 0x91000673u);
    internal_instruction(program, ENCODER_JUMP, l_char, 0);
    internal_instruction(program, ENCODER_LABEL, l_quote, 0);
    emit_w(program, 0x52000318u);
    emit_w(program, 0x91000673u);
    internal_instruction(program, ENCODER_JUMP, l_char, 0);
    internal_instruction(program, ENCODER_LABEL, l_end_tok, 0);
    emit_w(program, 0x380016bfu);
    internal_instruction(program, ENCODER_JUMP, l_skip, 0);
    internal_instruction(program, ENCODER_LABEL, l_done, 0);
    emit_w(program, 0xaa1603e0u);
    emit_w(program, 0xaa1703e1u);
    internal_instruction(program, ENCODER_JUMP, l_ret, 0);
    internal_instruction(program, ENCODER_LABEL, l_empty, 0);
    emit_w(program, 0xaa1f03e0u);
    emit_w(program, 0xaa1f03e1u);
    internal_instruction(program, ENCODER_LABEL, l_ret, 0);
    emit_w(program, 0xa94363f7u);
    emit_w(program, 0xa9425bf5u);
    emit_w(program, 0xa94153f3u);
    emit_w(program, 0xa8c47bfdu);
}

void winarm64_entry(InternalProgram *program, int main_label, bool void_main, bool takes_args) {
    int exit_stub = winarm64_import_label(program, "kernel32", "ExitProcess");
    emit_w(program, 0xa9bf7bfdu);
    if (takes_args) {
        emit_cmdline_split(program);
        internal_instruction_extra(program, ENCODER_ARM64_GLOBAL_ADDRESS, ENCODER_ARM64_SCRATCH, 0, 1);
        emit_w(program, 0xf9000121u);
        emit_w(program, 0xf9000520u);
    }
    internal_instruction(program, ENCODER_CALL, main_label, 0);
    if (void_main) {
        internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
    }
    internal_instruction(program, ENCODER_CALL, exit_stub, 0);
}
#endif
