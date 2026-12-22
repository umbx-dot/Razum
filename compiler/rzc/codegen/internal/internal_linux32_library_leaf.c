#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
#include <string.h>

#include "checking/checking.h"

static bool forward_runtime(InternalProgram *program, int label, const char *name) {
    const Function *target = program->runtime_libraries == NULL ? NULL : find_function(program->runtime_libraries, name);
    if (target == NULL) {
        return false;
    }
    internal_instruction(program, ENCODER_LABEL, label, 0);
    internal_instruction(program, ENCODER_JUMP, internal_function_label(program, target), 0);
    return true;
}

static void emit_stdin_byte(InternalProgram *program, int label) {
    int again = internal_label(program);
    int not_one = internal_label(program);
    int failed = internal_label(program);
    int done = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, label, 0);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 16);
    internal_instruction(program, ENCODER_LABEL, again, 0);
    internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 1);
    internal_instruction(program, ENCODER_SYSCALL, 3, 0);
    program->extra_code_padding += 48;
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, UINT32_MAX - 3);
    internal_instruction(program, ENCODER_CMP_REG32, ENCODER_RCX, ENCODER_RAX);
    internal_instruction(program, ENCODER_JUMP_IF, again, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 1);
    internal_instruction(program, ENCODER_CMP_REG32, ENCODER_RCX, ENCODER_RAX);
    internal_instruction(program, ENCODER_JUMP_IF, not_one, ENCODER_NOT_EQUAL);
    internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_LINUX_LOAD, 0, 1);
    internal_instruction(program, ENCODER_JUMP, done, 0);
    internal_instruction(program, ENCODER_LABEL, not_one, 0);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, failed, ENCODER_NOT_EQUAL);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, UINT32_MAX);
    internal_instruction(program, ENCODER_JUMP, done, 0);
    internal_instruction(program, ENCODER_LABEL, failed, 0);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, UINT32_MAX - 1);
    internal_instruction(program, ENCODER_LABEL, done, 0);
    internal_instruction(program, ENCODER_ADD_RSP, 0, 16);
    internal_instruction(program, ENCODER_RET, 0, 0);
}

bool internal_linux32_library_leaf(InternalProgram *program, const InternalFunction *entry) {
    const Function *function = entry->function;
    if (!function->is_library) {
        return false;
    }
    const char *path = function->source_path;
    if (strcmp(path, "<rzc>/libraries/stdio/input/linux/read_input_byte.rz") == 0 ||
        (strcmp(path, "<rzc>/libraries/stdio/internal/linux32/input.rz") == 0 &&
         strcmp(function->name, "linux32_stdin_byte") == 0)) {
        emit_stdin_byte(program, entry->label);
        return true;
    }
    if (strcmp(path, "<rzc>/libraries/stdio/input/read_input.rz") == 0) {
        return forward_runtime(program, entry->label, "linux32_read_input");
    }
    if (strcmp(path, "<rzc>/libraries/stdio/input/read_int.rz") == 0) {
        return forward_runtime(program, entry->label, "linux32_read_int");
    }
    if (strcmp(path, "<rzc>/libraries/stdio/input/read_long.rz") == 0) {
        return forward_runtime(program, entry->label, "linux32_read_long");
    }
    if (strcmp(path, "<rzc>/libraries/stdio/input/read_double.rz") == 0) {
        return forward_runtime(program, entry->label, "arm64_read_real");
    }
    if (strcmp(path, "<rzc>/libraries/text/checked/text_find_byte.rz") == 0) {
        return forward_runtime(program, entry->label, "linux32_text_find_byte");
    }
    if (strcmp(path, "<rzc>/libraries/http/memory/http_find.rz") == 0) {
        return forward_runtime(program, entry->label, "linux32_http_find");
    }
    if (strcmp(path, "<rzc>/libraries/filesystem/file/file_copy_bytes.rz") == 0 ||
        strcmp(path, "<rzc>/libraries/http/memory/http_copy.rz") == 0) {
        return forward_runtime(program, entry->label, "linux32_copy_bytes");
    }
    if (strcmp(path, "<rzc>/libraries/json/strings/json_ascii_end.rz") == 0) {
        return forward_runtime(program, entry->label, "linux32_json_ascii_end");
    }
    if (strcmp(path, "<rzc>/libraries/crypt/cipher/linux/aes_cpu_features.rz") == 0) {
        internal_instruction(program, ENCODER_LABEL, entry->label, 0);
        internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_RET, 0, 0);
        return true;
    }
    if (strcmp(path, "<rzc>/libraries/crypt/cipher/linux/aes_encrypt_hardware.rz") == 0 ||
        strcmp(path, "<rzc>/libraries/crypt/cipher/linux/gcm_multiply_hardware.rz") == 0) {
        if (!program->bounds_fault_label) {
            program->bounds_fault_label = internal_label(program);
        }
        internal_instruction(program, ENCODER_LABEL, entry->label, 0);
        internal_instruction(program, ENCODER_JUMP, program->bounds_fault_label, 0);
        return true;
    }
    if (strcmp(path, "<rzc>/libraries/stdio/errors/write_error.rz") == 0) {
        int saved = internal_linux32_call_saved(program->cpu);
        int done = internal_label(program);
        if (!program->linux32_strlen_label) {
            program->linux32_strlen_label = internal_label(program);
        }
        internal_instruction(program, ENCODER_LABEL, entry->label, 0);
        internal_instruction(program, ENCODER_PUSH, ENCODER_LINK_REGISTER, 0);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, (uint32_t)saved);
        internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_JUMP_IF, done, ENCODER_EQUAL);
        internal_call(program, program->linux32_strlen_label);
        internal_instruction_extra(program, ENCODER_SYSCALL, 4, 0, 1);
        program->extra_code_padding += 32;
        internal_instruction(program, ENCODER_LABEL, done, 0);
        internal_instruction(program, ENCODER_POP, ENCODER_LINK_REGISTER, 0);
        internal_instruction(program, ENCODER_RET, 0, 0);
        return true;
    }
    if (strcmp(path, "<rzc>/libraries/text/length.rz") == 0) {
        int saved = internal_linux32_call_saved(program->cpu);
        int empty = internal_label(program);
        if (!program->linux32_strlen_label) {
            program->linux32_strlen_label = internal_label(program);
        }
        internal_instruction(program, ENCODER_LABEL, entry->label, 0);
        internal_instruction(program, ENCODER_PUSH, ENCODER_LINK_REGISTER, 0);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, (uint32_t)saved);
        internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_JUMP_IF, empty, ENCODER_EQUAL);
        internal_call(program, program->linux32_strlen_label);
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RAX, ENCODER_RCX);
        internal_instruction(program, ENCODER_LABEL, empty, 0);
        internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RCX, 0);
        internal_instruction(program, ENCODER_POP, ENCODER_LINK_REGISTER, 0);
        internal_instruction(program, ENCODER_RET, 0, 0);
        return true;
    }
    if (strcmp(path, "<rzc>/libraries/linux/environment_value.rz") == 0 && program->linux32_entry_sp) {
        const Function *helper = program->runtime_libraries == NULL ? NULL :
                                 find_function(program->runtime_libraries, "linux32_environment_value");
        if (helper == NULL) {
            return false;
        }
        int saved = internal_linux32_call_saved(program->cpu);
        internal_instruction(program, ENCODER_LABEL, entry->label, 0);
        internal_instruction(program, ENCODER_PUSH, ENCODER_LINK_REGISTER, 0);
        internal_instruction_extra(program, ENCODER_DATA_ADDRESS, ENCODER_RAX, 0, 2U);
        internal_instruction(program, ENCODER_LINUX_LOAD, 0, 4);
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_LINUX_LOAD, 0, 4);
        internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RAX);
        internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RAX);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 8);
        internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
        internal_instruction(program, ENCODER_POP, ENCODER_RCX, 0);
        internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, (uint32_t)(saved + 16));
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, (uint32_t)(saved + 16));
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, (uint32_t)(saved + 20));
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RCX, 4);
        internal_call(program, internal_function_label(program, helper));
        internal_instruction(program, ENCODER_ADD_RSP, 0, 24);
        internal_instruction(program, ENCODER_POP, ENCODER_LINK_REGISTER, 0);
        internal_instruction(program, ENCODER_RET, 0, 0);
        return true;
    }
    return false;
}
#endif
