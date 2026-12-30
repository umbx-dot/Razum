#include "codegen/winarm64/winarm64_full.h"

#ifdef RAZUM_ARM64_ENCODER
#include <string.h>

#include "common/arena.h"

static void emit_w(InternalProgram *p, uint32_t w) {
    internal_instruction(p, ENCODER_ARM64_ASM_WORD, 0, w);
}

int winarm64_import_label(InternalProgram *program, const char *dll, const char *symbol) {
    const char *norm = winarm64_normalize_dll(dll);
    for (int i = 0; i < program->darwin_imports.count; i++) {
        const WinArm64Import *imp = LIST_AT(program->darwin_imports, WinArm64Import, i);
        if (strcmp(imp->dll, norm) == 0 && strcmp(imp->symbol, symbol) == 0) {
            return imp->label;
        }
    }
    WinArm64Import *imp = arena_alloc(sizeof *imp);
    imp->dll = norm;
    imp->symbol = symbol;
    imp->label = internal_label(program);
    list_push(&program->darwin_imports, imp);
    return imp->label;
}

void winarm64_emit_stubs(InternalProgram *program) {
    for (int i = 0; i < program->darwin_imports.count; i++) {
        const WinArm64Import *imp = LIST_AT(program->darwin_imports, WinArm64Import, i);
        internal_instruction(program, ENCODER_LABEL, imp->label, 0);
        emit_w(program, 0xd503201fu);
        emit_w(program, 0xd503201fu);
        emit_w(program, 0xd61f0200u);
    }
}

static void emit_win_stdout(InternalProgram *program) {
    int get_std = winarm64_import_label(program, "kernel32", "GetStdHandle");
    int write_file = winarm64_import_label(program, "kernel32", "WriteFile");
    int loop = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, ENCODER_WRITE_LABEL, 0);
    emit_w(program, 0x52800023u);
    internal_instruction(program, ENCODER_LABEL, ENCODER_WRITE_AGAIN, 0);
    emit_w(program, 0xa9bc7bfdu);
    emit_w(program, 0xa90153f3u);
    emit_w(program, 0xa9025bf5u);
    emit_w(program, 0xaa0103f4u);
    emit_w(program, 0xaa0203f5u);
    emit_w(program, 0x12800141u);
    emit_w(program, 0x12800160u);
    emit_w(program, 0x7100087fu);
    emit_w(program, 0x1a810000u);
    internal_instruction(program, ENCODER_CALL, get_std, 0);
    internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, ENCODER_WRITE_DONE, ENCODER_EQUAL);
    emit_w(program, 0xb100041fu);
    internal_instruction(program, ENCODER_JUMP_IF, ENCODER_WRITE_DONE, ENCODER_EQUAL);
    emit_w(program, 0xaa0003f3u);
    internal_instruction(program, ENCODER_LABEL, loop, 0);
    emit_w(program, 0xf10002bfu);
    internal_instruction(program, ENCODER_JUMP_IF, ENCODER_WRITE_DONE, ENCODER_EQUAL);
    emit_w(program, 0xb2407bf6u);
    emit_w(program, 0xeb1602bfu);
    emit_w(program, 0x9a9632a2u);
    emit_w(program, 0xb90033ffu);
    emit_w(program, 0xaa1303e0u);
    emit_w(program, 0xaa1403e1u);
    emit_w(program, 0x9100c3e3u);
    emit_w(program, 0xaa1f03e4u);
    internal_instruction(program, ENCODER_CALL, write_file, 0);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, ENCODER_WRITE_DONE, ENCODER_EQUAL);
    emit_w(program, 0xb94033e0u);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, ENCODER_WRITE_DONE, ENCODER_EQUAL);
    emit_w(program, 0x8b000294u);
    emit_w(program, 0xcb0002b5u);
    internal_instruction(program, ENCODER_JUMP, loop, 0);
    internal_instruction(program, ENCODER_LABEL, ENCODER_WRITE_DONE, 0);
    emit_w(program, 0xa9425bf5u);
    emit_w(program, 0xa94153f3u);
    emit_w(program, 0xa8c47bfdu);
    emit_w(program, 0xd65f03c0u);
}

static void emit_win_read_byte(InternalProgram *program) {
    int get_std = winarm64_import_label(program, "kernel32", "GetStdHandle");
    int read_file = winarm64_import_label(program, "kernel32", "ReadFile");
    int fail = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, program->read_input_byte_label, 0);
    emit_w(program, 0xa9bd7bfdu);
    emit_w(program, 0xf9000bf3u);
    emit_w(program, 0x12800120u);
    internal_instruction(program, ENCODER_CALL, get_std, 0);
    internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, fail, ENCODER_EQUAL);
    emit_w(program, 0xb100041fu);
    internal_instruction(program, ENCODER_JUMP_IF, fail, ENCODER_EQUAL);
    emit_w(program, 0x390083ffu);
    emit_w(program, 0xb90027ffu);
    emit_w(program, 0x910083e1u);
    emit_w(program, 0x52800022u);
    emit_w(program, 0x910093e3u);
    emit_w(program, 0xaa1f03e4u);
    internal_instruction(program, ENCODER_CALL, read_file, 0);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, fail, ENCODER_EQUAL);
    emit_w(program, 0xb94027e0u);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, fail, ENCODER_EQUAL);
    emit_w(program, 0x394083e0u);
    emit_w(program, 0xf9400bf3u);
    emit_w(program, 0xa8c37bfdu);
    emit_w(program, 0xd65f03c0u);
    internal_instruction(program, ENCODER_LABEL, fail, 0);
    emit_w(program, 0x92800000u);
    emit_w(program, 0xf9400bf3u);
    emit_w(program, 0xa8c37bfdu);
    emit_w(program, 0xd65f03c0u);
}

void winarm64_runtime(InternalProgram *program) {
    if (program->writes) {
        emit_win_stdout(program);
    }
    if (program->decimal_label != 0) {
        internal_instruction(program, ENCODER_LABEL, program->decimal_label, 0);
        internal_instruction(program, ENCODER_ARM64_PRINT_DECIMAL, ENCODER_WRITE_LABEL, 0);
    }
    if (program->divide_fault_label != 0) {
        int exit_stub = winarm64_import_label(program, "kernel32", "ExitProcess");
        internal_instruction(program, ENCODER_LABEL, program->divide_fault_label, 0);
        emit_w(program, 0x52801280u);
        emit_w(program, 0x72b80000u);
        internal_instruction(program, ENCODER_JUMP, exit_stub, 0);
    }
    if (program->bounds_fault_label != 0) {
        int exit_stub = winarm64_import_label(program, "kernel32", "ExitProcess");
        internal_instruction(program, ENCODER_LABEL, program->bounds_fault_label, 0);
        emit_w(program, 0x52801180u);
        emit_w(program, 0x72b80000u);
        internal_instruction(program, ENCODER_JUMP, exit_stub, 0);
    }
    if (program->allocate_array_label != 0) {
        winarm64_emit_alloc(program);
    }
    if (program->release_array_label != 0) {
        winarm64_emit_release(program);
    }
    if (program->find_byte_label != 0) {
        internal_instruction(program, ENCODER_LABEL, program->find_byte_label, 0);
        internal_instruction(program, ENCODER_ARM64_FIND_BYTE, 0, 0);
    }
    if (program->read_input_byte_label != 0) {
        emit_win_read_byte(program);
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
