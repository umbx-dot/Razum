#include "codegen/winarm64/winarm64_full.h"

#ifdef RAZUM_ARM64_ENCODER
#include <string.h>

static void emit_w(InternalProgram *p, uint32_t w) {
    internal_instruction(p, ENCODER_ARM64_ASM_WORD, 0, w);
}

static void emit_read_console_unit(InternalProgram *program, int label) {
    int read_con = winarm64_import_label(program, "kernel32", "ReadConsoleW");
    int eof = internal_label(program);
    int err = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, label, 0);
    emit_w(program, 0xa9be7bfdu);
    emit_w(program, 0x790023ffu);
    emit_w(program, 0xb90017ffu);
    emit_w(program, 0x910043e1u);
    emit_w(program, 0x52800022u);
    emit_w(program, 0x910053e3u);
    emit_w(program, 0xaa1f03e4u);
    internal_instruction(program, ENCODER_CALL, read_con, 0);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, err, ENCODER_EQUAL);
    emit_w(program, 0xb94017e9u);
    emit_w(program, 0x7100013fu);
    internal_instruction(program, ENCODER_JUMP_IF, eof, ENCODER_EQUAL);
    emit_w(program, 0x794023e0u);
    emit_w(program, 0x7100681fu);
    internal_instruction(program, ENCODER_JUMP_IF, eof, ENCODER_EQUAL);
    emit_w(program, 0xa8c27bfdu);
    emit_w(program, 0xd65f03c0u);
    internal_instruction(program, ENCODER_LABEL, eof, 0);
    emit_w(program, 0x92800000u);
    emit_w(program, 0xa8c27bfdu);
    emit_w(program, 0xd65f03c0u);
    internal_instruction(program, ENCODER_LABEL, err, 0);
    emit_w(program, 0x92800020u);
    emit_w(program, 0xa8c27bfdu);
    emit_w(program, 0xd65f03c0u);
}

static void emit_read_redirected_byte(InternalProgram *program, int label) {
    int read_file = winarm64_import_label(program, "kernel32", "ReadFile");
    int get_err = winarm64_import_label(program, "kernel32", "GetLastError");
    int ok = internal_label(program);
    int chk = internal_label(program);
    int fail = internal_label(program);
    int eof = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, label, 0);
    emit_w(program, 0xa9be7bfdu);
    emit_w(program, 0x390043ffu);
    emit_w(program, 0xb90017ffu);
    emit_w(program, 0x910043e1u);
    emit_w(program, 0x52800022u);
    emit_w(program, 0x910053e3u);
    emit_w(program, 0xaa1f03e4u);
    internal_instruction(program, ENCODER_CALL, read_file, 0);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, ok, ENCODER_NOT_EQUAL);
    internal_instruction(program, ENCODER_CALL, get_err, 0);
    emit_w(program, 0x2a0003e9u);
    internal_instruction(program, ENCODER_JUMP, chk, 0);
    internal_instruction(program, ENCODER_LABEL, ok, 0);
    emit_w(program, 0x2a1f03e9u);
    internal_instruction(program, ENCODER_LABEL, chk, 0);
    emit_w(program, 0xb94017eau);
    emit_w(program, 0x7100055fu);
    internal_instruction(program, ENCODER_JUMP_IF, fail, ENCODER_NOT_EQUAL);
    emit_w(program, 0x394043e0u);
    emit_w(program, 0xa8c27bfdu);
    emit_w(program, 0xd65f03c0u);
    internal_instruction(program, ENCODER_LABEL, fail, 0);
    emit_w(program, 0x7100013fu);
    internal_instruction(program, ENCODER_JUMP_IF, eof, ENCODER_EQUAL);
    emit_w(program, 0x7100993fu);
    internal_instruction(program, ENCODER_JUMP_IF, eof, ENCODER_EQUAL);
    emit_w(program, 0x7101b53fu);
    internal_instruction(program, ENCODER_JUMP_IF, eof, ENCODER_EQUAL);
    emit_w(program, 0x92800020u);
    emit_w(program, 0xa8c27bfdu);
    emit_w(program, 0xd65f03c0u);
    internal_instruction(program, ENCODER_LABEL, eof, 0);
    emit_w(program, 0x92800000u);
    emit_w(program, 0xa8c27bfdu);
    emit_w(program, 0xd65f03c0u);
}

static void emit_start_input_reader(InternalProgram *program, int label) {
    int get_std = winarm64_import_label(program, "kernel32", "GetStdHandle");
    int get_mode = winarm64_import_label(program, "kernel32", "GetConsoleMode");
    internal_instruction(program, ENCODER_LABEL, label, 0);
    emit_w(program, 0xa9bd7bfdu);
    emit_w(program, 0xf9000bf3u);
    emit_w(program, 0xaa0003f3u);
    emit_w(program, 0xb90023ffu);
    emit_w(program, 0x12800120u);
    internal_instruction(program, ENCODER_CALL, get_std, 0);
    emit_w(program, 0xf9000260u);
    emit_w(program, 0x910083e1u);
    internal_instruction(program, ENCODER_CALL, get_mode, 0);
    emit_w(program, 0x7100001fu);
    emit_w(program, 0x1a9f07e9u);
    emit_w(program, 0x39002269u);
    emit_w(program, 0x1280000au);
    emit_w(program, 0xb9000e6au);
    emit_w(program, 0xf9400bf3u);
    emit_w(program, 0xa8c37bfdu);
    emit_w(program, 0xd65f03c0u);
}

bool winarm64_input_leaf(InternalProgram *program, const InternalFunction *entry) {
    const char *path = entry->function->source_path;
    if (strcmp(path, "<rzc>/libraries/stdio/input/windows/read_console_unit.rz") == 0) {
        emit_read_console_unit(program, entry->label);
        return true;
    }
    if (strcmp(path, "<rzc>/libraries/stdio/input/windows/read_redirected_byte.rz") == 0) {
        emit_read_redirected_byte(program, entry->label);
        return true;
    }
    if (strcmp(path, "<rzc>/libraries/stdio/input/windows/start_input_reader.rz") == 0) {
        emit_start_input_reader(program, entry->label);
        return true;
    }
    return false;
}
#endif
