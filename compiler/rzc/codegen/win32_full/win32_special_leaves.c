#include "codegen/win32_full/win32_full.h"

#ifdef RAZUM_LINUX32_ENCODER
#include <string.h>

void win32_emit_time_monotonic_ns(InternalProgram *program, int label);
void win32_emit_time_unix_us(InternalProgram *program, int label);

static void emit_set_color(InternalProgram *program, int label) {
    int get_std = win32_import_label(program, "kernel32", "GetStdHandle");
    int set_attr = win32_import_label(program, "kernel32", "SetConsoleTextAttribute");
    internal_instruction(program, ENCODER_LABEL, label, 0);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 4);
    win32_emit_stdcall_imm(program, (uint32_t)-11, 0);
    internal_instruction(program, ENCODER_CALL, get_std, 0);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 8);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 12);
    internal_instruction(program, ENCODER_LINUX_NARROW, 0, 2);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 4);
    internal_instruction(program, ENCODER_CALL, set_attr, 0);
    internal_instruction(program, ENCODER_RET, 0, 0);
}

static void emit_read_console_unit(InternalProgram *program, int label) {
    int read_con = win32_import_label(program, "kernel32", "ReadConsoleW");
    int eof = internal_label(program);
    int err = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, label, 0);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 16);
    internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 4);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 20);
    win32_emit_stdcall_arg(program, 40, 0);
    win32_emit_stdcall_addr(program, 20, 4);
    win32_emit_stdcall_imm(program, 1, 8);
    win32_emit_stdcall_addr(program, 24, 12);
    win32_emit_stdcall_imm(program, 0, 16);
    internal_instruction(program, ENCODER_CALL, read_con, 0);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, err, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 4);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, eof, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_LINUX_NARROW, 0, 2);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 26);
    internal_instruction(program, ENCODER_CMP_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_JUMP_IF, eof, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_ADD_RSP, 0, 16);
    internal_instruction(program, ENCODER_RET, 0, 0);
    internal_instruction(program, ENCODER_LABEL, eof, 0);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, UINT32_MAX);
    internal_instruction(program, ENCODER_ADD_RSP, 0, 16);
    internal_instruction(program, ENCODER_RET, 0, 0);
    internal_instruction(program, ENCODER_LABEL, err, 0);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, UINT32_MAX - 1u);
    internal_instruction(program, ENCODER_ADD_RSP, 0, 16);
    internal_instruction(program, ENCODER_RET, 0, 0);
}

static void emit_read_redirected_byte(InternalProgram *program, int label) {
    int read_file = win32_import_label(program, "kernel32", "ReadFile");
    int get_err = win32_import_label(program, "kernel32", "GetLastError");
    int ok = internal_label(program), fail = internal_label(program), eof = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, label, 0);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 16);
    internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 4);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 8);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 20);
    win32_emit_stdcall_arg(program, 40, 0);
    win32_emit_stdcall_addr(program, 20, 4);
    win32_emit_stdcall_imm(program, 1, 8);
    win32_emit_stdcall_addr(program, 24, 12);
    win32_emit_stdcall_imm(program, 0, 16);
    internal_instruction(program, ENCODER_CALL, read_file, 0);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, ok, ENCODER_NOT_EQUAL);
    internal_instruction(program, ENCODER_CALL, get_err, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 8);
    internal_instruction(program, ENCODER_LABEL, ok, 0);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 4);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 1);
    internal_instruction(program, ENCODER_CMP_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_JUMP_IF, fail, ENCODER_NOT_EQUAL);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_LINUX_NARROW, 0, 1);
    internal_instruction(program, ENCODER_ADD_RSP, 0, 16);
    internal_instruction(program, ENCODER_RET, 0, 0);
    internal_instruction(program, ENCODER_LABEL, fail, 0);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 8);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, eof, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 38);
    internal_instruction(program, ENCODER_CMP_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_JUMP_IF, eof, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 109);
    internal_instruction(program, ENCODER_CMP_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_JUMP_IF, eof, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, UINT32_MAX - 1u);
    internal_instruction(program, ENCODER_ADD_RSP, 0, 16);
    internal_instruction(program, ENCODER_RET, 0, 0);
    internal_instruction(program, ENCODER_LABEL, eof, 0);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, UINT32_MAX);
    internal_instruction(program, ENCODER_ADD_RSP, 0, 16);
    internal_instruction(program, ENCODER_RET, 0, 0);
}

static int find_field_off(const StructType *st, const char *name, int fallback) {
    if (st == NULL) { return fallback; }
    for (int i = 0; i < st->fields.count; i++) {
        const Field *f = LIST_AT(st->fields, Field, i);
        if (strcmp(f->name, name) == 0) { return internal_linux32_field_offset(st, f); }
    }
    return fallback;
}

static void emit_start_input_reader(InternalProgram *program, const InternalFunction *entry) {
    int get_std = win32_import_label(program, "kernel32", "GetStdHandle");
    int get_mode = win32_import_label(program, "kernel32", "GetConsoleMode");
    const StructType *st = entry->function->parameters.count > 0 &&
                           LIST_AT(entry->function->parameters, Parameter, 0)->shape != NULL
        ? LIST_AT(entry->function->parameters, Parameter, 0)->shape->structure : NULL;
    int off_handle = find_field_off(st, "handle", 0);
    int off_console = find_field_off(st, "console", 4);
    int off_pending = find_field_off(st, "pending", 8);
    int not_con = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, entry->label, 0);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 16);
    internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 4);
    win32_emit_stdcall_imm(program, (uint32_t)-10, 0);
    internal_instruction(program, ENCODER_CALL, get_std, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 4);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 8);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 0);
    win32_emit_stdcall_addr(program, 8, 4);
    internal_instruction(program, ENCODER_CALL, get_mode, 0);
    internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RCX, 0);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, not_con, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 1);
    internal_instruction(program, ENCODER_LABEL, not_con, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RCX, 8);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 20);
    if (off_handle != 0) {
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, (uint32_t)off_handle);
        internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
    }
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 4);
    internal_instruction(program, ENCODER_LINUX_STORE, 0, 4);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 20);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, (uint32_t)off_console);
    internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 8);
    internal_instruction(program, ENCODER_LINUX_STORE, 0, 1);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 20);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, (uint32_t)off_pending);
    internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, UINT32_MAX);
    internal_instruction(program, ENCODER_LINUX_STORE, 0, 4);
    internal_instruction(program, ENCODER_ADD_RSP, 0, 16);
    internal_instruction(program, ENCODER_RET, 0, 0);
}

bool win32_special_leaf(InternalProgram *program, const InternalFunction *entry) {
    const char *path = entry->function->source_path;
    if (strcmp(path, "<rzc>/libraries/time/windows/time_monotonic_ns.rz") == 0) {
        win32_emit_time_monotonic_ns(program, entry->label);
        return true;
    }
    if (strcmp(path, "<rzc>/libraries/time/windows/time_unix_us.rz") == 0) {
        win32_emit_time_unix_us(program, entry->label);
        return true;
    }
    if (strcmp(path, "<rzc>/libraries/stdio/console/windows/set_color.rz") == 0) {
        emit_set_color(program, entry->label);
        return true;
    }
    if (strcmp(path, "<rzc>/libraries/stdio/input/windows/read_console_unit.rz") == 0) {
        emit_read_console_unit(program, entry->label);
        return true;
    }
    if (strcmp(path, "<rzc>/libraries/stdio/input/windows/read_redirected_byte.rz") == 0) {
        emit_read_redirected_byte(program, entry->label);
        return true;
    }
    if (strcmp(path, "<rzc>/libraries/stdio/input/windows/start_input_reader.rz") == 0) {
        emit_start_input_reader(program, entry);
        return true;
    }
    return false;
}
#endif
