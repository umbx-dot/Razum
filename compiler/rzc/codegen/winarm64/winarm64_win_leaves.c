#include "codegen/winarm64/winarm64_full.h"

#ifdef RAZUM_ARM64_ENCODER
#include <string.h>

static void emit_w(InternalProgram *p, uint32_t w) {
    internal_instruction(p, ENCODER_ARM64_ASM_WORD, 0, w);
}

static void emit_time_monotonic_ns(InternalProgram *program, int label) {
    int qpc = winarm64_import_label(program, "kernel32", "QueryPerformanceCounter");
    int qpf = winarm64_import_label(program, "kernel32", "QueryPerformanceFrequency");
    int fail = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, label, 0);
    emit_w(program, 0xa9be7bfdu);
    emit_w(program, 0x910043e0u);
    internal_instruction(program, ENCODER_CALL, qpc, 0);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, fail, ENCODER_EQUAL);
    emit_w(program, 0x910063e0u);
    internal_instruction(program, ENCODER_CALL, qpf, 0);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, fail, ENCODER_EQUAL);
    emit_w(program, 0xf9400be9u);
    emit_w(program, 0xf9400feau);
    emit_w(program, 0xf100015fu);
    internal_instruction(program, ENCODER_JUMP_IF, fail, ENCODER_EQUAL);
    emit_w(program, 0xd299400bu);
    emit_w(program, 0xf2a7734bu);
    emit_w(program, 0x9bcb7d2cu);
    emit_w(program, 0xeb0a019fu);
    internal_instruction(program, ENCODER_JUMP_IF, fail, ENCODER_ABOVE_EQUAL);
    emit_w(program, 0x9b0b7d29u);
    emit_w(program, 0x9aca0920u);
    internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, fail, ENCODER_LESS);
    emit_w(program, 0xa8c27bfdu);
    emit_w(program, 0xd65f03c0u);
    internal_instruction(program, ENCODER_LABEL, fail, 0);
    emit_w(program, 0x92800000u);
    emit_w(program, 0xa8c27bfdu);
    emit_w(program, 0xd65f03c0u);
}

static void emit_time_unix_us(InternalProgram *program, int label) {
    int gst = winarm64_import_label(program, "kernel32", "GetSystemTimePreciseAsFileTime");
    internal_instruction(program, ENCODER_LABEL, label, 0);
    emit_w(program, 0xa9be7bfdu);
    emit_w(program, 0x910043e0u);
    internal_instruction(program, ENCODER_CALL, gst, 0);
    emit_w(program, 0xf9400be9u);
    emit_w(program, 0xd290000au);
    emit_w(program, 0xf2baa7cau);
    emit_w(program, 0xf2d63bcau);
    emit_w(program, 0xf2e033aau);
    emit_w(program, 0xcb0a0129u);
    emit_w(program, 0xd280014au);
    emit_w(program, 0x9aca0d20u);
    emit_w(program, 0xa8c27bfdu);
    emit_w(program, 0xd65f03c0u);
}

static void emit_set_color(InternalProgram *program, int label) {
    int get_std = winarm64_import_label(program, "kernel32", "GetStdHandle");
    int set_attr = winarm64_import_label(program, "kernel32", "SetConsoleTextAttribute");
    internal_instruction(program, ENCODER_LABEL, label, 0);
    emit_w(program, 0xa9be7bfdu);
    emit_w(program, 0xb90013e0u);
    internal_arm64_output_lock(program, true, false);
    emit_w(program, 0x12800140u);
    internal_instruction(program, ENCODER_CALL, get_std, 0);
    emit_w(program, 0x794023e1u);
    internal_instruction(program, ENCODER_CALL, set_attr, 0);
    internal_arm64_output_lock(program, false, false);
    emit_w(program, 0xa8c27bfdu);
    emit_w(program, 0xd65f03c0u);
}

bool winarm64_special_leaf(InternalProgram *program, const InternalFunction *entry) {
    const char *path = entry->function->source_path;
    if (strcmp(path, "<rzc>/libraries/time/windows/time_monotonic_ns.rz") == 0) {
        emit_time_monotonic_ns(program, entry->label);
        return true;
    }
    if (strcmp(path, "<rzc>/libraries/time/windows/time_unix_us.rz") == 0) {
        emit_time_unix_us(program, entry->label);
        return true;
    }
    if (strcmp(path, "<rzc>/libraries/stdio/console/windows/set_color.rz") == 0) {
        emit_set_color(program, entry->label);
        return true;
    }
    return winarm64_input_leaf(program, entry);
}
#endif
