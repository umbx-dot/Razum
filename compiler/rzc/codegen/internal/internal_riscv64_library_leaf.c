#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
#include <string.h>

#include "checking/checking.h"

static bool stdio_input(InternalProgram *program, const InternalFunction *entry) {
    const char *path = entry->function->source_path;
    static const char root[] = "<rzc>/libraries/stdio/input/";
    if (strncmp(path, root, sizeof root - 1) != 0) {
        return false;
    }
    const char *name = path + sizeof root - 1;
    const char *target;
    const Program *owner = program->source_program;
    if (strcmp(name, "read_input.rz") == 0) {
        target = "riscv64_read_input";
    } else if (strcmp(name, "read_int.rz") == 0) {
        target = "riscv64_read_int";
    } else if (strcmp(name, "read_long.rz") == 0) {
        target = "riscv64_read_long";
    } else if (strcmp(name, "read_double.rz") == 0) {
        target = "arm64_read_real";
        owner = program->runtime_libraries;
    } else {
        return false;
    }
    const Function *reader = owner == NULL ? NULL : find_function(owner, target);
    if (reader == NULL || !reader->is_library) {
        return false;
    }
    internal_instruction(program, ENCODER_LABEL, entry->label, 0);
    internal_instruction(program, ENCODER_JUMP, internal_function_label(program, reader), 0);
    return true;
}

bool internal_riscv64_library_leaf(InternalProgram *program, const InternalFunction *entry) {
    const Function *function = entry->function;
    if (!function->is_library) {
        return false;
    }
    if (internal_linux_syscall_leaf(program, entry) || stdio_input(program, entry)) {
        return true;
    }
    if (strcmp(function->source_path, "<rzc>/libraries/text/checked/text_find_byte.rz") == 0) {
        internal_riscv64_find_byte(program, entry->label);
        return true;
    }
    if (strcmp(function->source_path, "<rzc>/libraries/text/length.rz") == 0) {
        if (program->riscv64_text_length_label == 0) {
            program->riscv64_text_length_label = internal_label(program);
        }
        internal_instruction(program, ENCODER_LABEL, entry->label, 0);
        internal_instruction(program, ENCODER_JUMP, program->riscv64_text_length_label, 0);
        return true;
    }
    if (strcmp(function->source_path, "<rzc>/libraries/linux/environment_entries.rz") != 0) {
        return false;
    }
    internal_instruction(program, ENCODER_LABEL, entry->label, 0);
    internal_riscv64_memory(program, true, ENCODER_RAX, ENCODER_RISCV64_ENTRY, TYPE_LONG);
    internal_riscv64_scale(program, ENCODER_RAX, 8);
    internal_instruction(program, ENCODER_ADD_REG64, ENCODER_RAX, ENCODER_RISCV64_ENTRY);
    internal_instruction(program, ENCODER_RISCV64_ADD_IMM, ENCODER_RAX, 16);
    internal_instruction(program, ENCODER_RET, 0, 0);
    return true;
}
#endif
