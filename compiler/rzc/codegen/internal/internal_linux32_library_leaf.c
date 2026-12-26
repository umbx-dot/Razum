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

static void emit_syscall_return(InternalProgram *program) {
    int is_err = internal_label(program);
    int done = internal_label(program);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, UINT32_C(0xfffff001));
    internal_instruction_extra(program, ENCODER_CMP_REG32, ENCODER_RCX, ENCODER_RAX, 1);
    internal_instruction(program, ENCODER_JUMP_IF, is_err, ENCODER_BELOW_EQUAL);
    internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RCX, 0);
    internal_instruction(program, ENCODER_JUMP, done, 0);
    internal_instruction(program, ENCODER_LABEL, is_err, 0);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, UINT32_MAX);
    internal_instruction(program, ENCODER_LABEL, done, 0);
    internal_instruction(program, ENCODER_POP, ENCODER_LINK_REGISTER, 0);
    internal_instruction(program, ENCODER_RET, 0, 0);
}

static void emit_linux32_syscall(InternalProgram *program, int label, int count) {
    int saved = internal_linux32_call_saved(program->cpu);
    int lo = internal_linux32_lo(program->cpu);
    internal_instruction(program, ENCODER_LABEL, label, 0);
    internal_instruction(program, ENCODER_PUSH, ENCODER_LINK_REGISTER, 0);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 32);
    for (int index = 0; index < count; index++) {
        int source = saved + 32 + 8 * (count - 1 - index) + lo;
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, (uint32_t)source);
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, (uint32_t)(index * 4));
    }
    if (count < 7) {
        internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
        for (int index = count; index < 7; index++) {
            internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, (uint32_t)(index * 4));
        }
    }
    internal_instruction(program, ENCODER_SYSCALL, 0, 0);
    program->extra_code_padding += 64;
    internal_instruction(program, ENCODER_ADD_RSP, 0, 32);
    emit_syscall_return(program);
}

static void emit_linux32_read_clock(InternalProgram *program, int label) {
    int saved = internal_linux32_call_saved(program->cpu);
    int lo = internal_linux32_lo(program->cpu);
    bool mips = program->cpu == TARGET_CPU_MIPS || program->cpu == TARGET_CPU_MIPSEL;
    uint32_t number = mips ? 4403U : 403U;
    internal_instruction(program, ENCODER_LABEL, label, 0);
    internal_instruction(program, ENCODER_PUSH, ENCODER_LINK_REGISTER, 0);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 32);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, number);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, (uint32_t)(saved + 32 + 8 + lo));
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 4);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, (uint32_t)(saved + 32));
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 8);
    internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
    for (int index = 3; index < 7; index++) {
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, (uint32_t)(index * 4));
    }
    internal_instruction(program, ENCODER_SYSCALL, 0, 0);
    program->extra_code_padding += 64;
    internal_instruction(program, ENCODER_ADD_RSP, 0, 32);
    emit_syscall_return(program);
}

static void emit_linux32_thread_clone(InternalProgram *program, int label) {
    int saved = internal_linux32_call_saved(program->cpu);
    int lo = internal_linux32_lo(program->cpu);
    bool big = internal_linux32_big_endian(program->cpu);
    uint32_t number = program->cpu == TARGET_CPU_MIPS || program->cpu == TARGET_CPU_MIPSEL ? 4120U :
                      program->cpu == TARGET_CPU_SPARC ? 217U :
                      program->cpu == TARGET_CPU_ARC700 || program->cpu == TARGET_CPU_RISCV32 ||
                      program->cpu == TARGET_CPU_LOONG32 ? 220U : 120U;
    int child = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, label, 0);
    internal_instruction(program, ENCODER_PUSH, ENCODER_LINK_REGISTER, 0);
    internal_instruction(program, ENCODER_SUB_RSP, 0, 32);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, (uint32_t)(saved + 32 + 16 + lo));
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 128);
    internal_instruction(program, ENCODER_SUB_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, UINT32_C(0xfffffff0));
    internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_AND, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 8);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, (uint32_t)(saved + 32));
    internal_instruction(program, ENCODER_LINUX_STORE, 0, 4);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 8);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 4);
    internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, (uint32_t)(saved + 32 + 8));
    internal_instruction(program, ENCODER_LINUX_STORE, 0, 4);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, number);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, UINT32_C(0x00350f00));
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 4);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, (uint32_t)(saved + 32 + 8));
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 12);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 16);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 20);
    internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 24);
    internal_instruction(program, ENCODER_SYSCALL, 12, 0);
    program->extra_code_padding += 80;
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, child, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_ADD_RSP, 0, 32);
    emit_syscall_return(program);
    internal_instruction(program, ENCODER_LABEL, child, 0);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 4);
    internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RCX, 0);
    internal_instruction(program, ENCODER_PUSH, big ? ENCODER_RCX : ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, big ? ENCODER_RAX : ENCODER_RCX, 4);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 8);
    internal_instruction(program, ENCODER_CALL_REG, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_LINUX_EXIT, 0, 0);
}

static void emit_linux32_signal_action(InternalProgram *program, int label) {
    int saved = internal_linux32_call_saved(program->cpu);
    bool mips = program->cpu == TARGET_CPU_MIPS || program->cpu == TARGET_CPU_MIPSEL;
    uint32_t restart = program->cpu == TARGET_CPU_SPARC ? 2U : UINT32_C(0x10000000);
    internal_instruction(program, ENCODER_LABEL, label, 0);
    internal_instruction(program, ENCODER_PUSH, ENCODER_LINK_REGISTER, 0);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, (uint32_t)(saved + 8));
    if (mips) {
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, restart);
    } else {
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, (uint32_t)saved);
    }
    internal_instruction(program, ENCODER_LINUX_STORE, 0, 4);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, (uint32_t)(saved + 8));
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 4);
    internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
    if (mips) {
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, (uint32_t)saved);
    } else {
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, restart);
    }
    internal_instruction(program, ENCODER_LINUX_STORE, 0, 4);
    internal_instruction(program, ENCODER_POP, ENCODER_LINK_REGISTER, 0);
    internal_instruction(program, ENCODER_RET, 0, 0);
}

static bool forward_thread_leaf(InternalProgram *program, int label, const char *path) {
    static const char root[] = "<rzc>/libraries/threads/";
    if (strncmp(path, root, sizeof root - 1) != 0) {
        return false;
    }
    static const struct {
        const char *suffix;
        const char *target;
    } table[] = {
        {"atomic/atomic_load.rz", "linux32_atomic_load"},
        {"atomic/atomic_store.rz", "linux32_atomic_store"},
        {"atomic/atomic_add.rz", "linux32_atomic_add"},
        {"atomic/atomic_exchange.rz", "linux32_atomic_exchange"},
        {"atomic/atomic_compare_exchange.rz", "linux32_atomic_compare_exchange"},
        {"system/linux/futex_load.rz", "linux32_futex_load"},
        {"system/linux/futex_exchange.rz", "linux32_futex_exchange"},
        {"system/linux/futex_compare_exchange.rz", "linux32_futex_compare_exchange"},
        {"system/linux/futex_begin_wait.rz", "linux32_futex_begin_wait"},
        {"system/linux/futex_end_wait.rz", "linux32_futex_end_wait"},
        {"system/linux/futex_advance_if_waiting.rz", "linux32_futex_advance_if_waiting"},
    };
    const char *rest = path + sizeof root - 1;
    if (strcmp(rest, "atomic/atomic_pause.rz") == 0) {
        internal_instruction(program, ENCODER_LABEL, label, 0);
        internal_instruction(program, ENCODER_RET, 0, 0);
        return true;
    }
    for (size_t index = 0; index < sizeof table / sizeof table[0]; index++) {
        if (strcmp(rest, table[index].suffix) == 0) {
            return forward_runtime(program, label, table[index].target);
        }
    }
    return false;
}

bool internal_linux32_library_leaf(InternalProgram *program, const InternalFunction *entry) {
    const Function *function = entry->function;
    if (!function->is_library) {
        return false;
    }
    const char *path = function->source_path;
    if (strcmp(path, "<rzc>/libraries/stdio/internal/linux32/atomic.rz") == 0 &&
        (strcmp(function->name, "linux32_raw_try_lock") == 0 ||
         strcmp(function->name, "linux32_raw_unlock") == 0)) {
        int saved = internal_linux32_call_saved(program->cpu);
        int op = strcmp(function->name, "linux32_raw_try_lock") == 0 ? 10 : 11;
        internal_instruction(program, ENCODER_LABEL, entry->label, 0);
        internal_instruction(program, ENCODER_PUSH, ENCODER_LINK_REGISTER, 0);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, (uint32_t)saved);
        internal_instruction(program, ENCODER_SYSCALL, op, 0);
        program->extra_code_padding += 48;
        internal_instruction(program, ENCODER_POP, ENCODER_LINK_REGISTER, 0);
        internal_instruction(program, ENCODER_RET, 0, 0);
        return true;
    }
    if (strcmp(path, "<rzc>/libraries/threads/thread/linux/thread_clone.rz") == 0) {
        emit_linux32_thread_clone(program, entry->label);
        return true;
    }
    if (strcmp(path, "<rzc>/libraries/http/server/linux/http_signal_action.rz") == 0) {
        emit_linux32_signal_action(program, entry->label);
        return true;
    }
    if (forward_thread_leaf(program, entry->label, path)) {
        return true;
    }
    if (strcmp(path, "<rzc>/libraries/os/linux/system_call.rz") == 0 ||
        strcmp(path, "<rzc>/libraries/os/linux/system_call6.rz") == 0) {
        emit_linux32_syscall(program, entry->label, function->parameters.count);
        return true;
    }
    if (strcmp(path, "<rzc>/libraries/os/linux/read_clock.rz") == 0) {
        emit_linux32_read_clock(program, entry->label);
        return true;
    }
    if (strcmp(path, "<rzc>/libraries/os/linux/environment_entries.rz") == 0 && program->linux32_entry_sp) {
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
        internal_instruction(program, ENCODER_POP, ENCODER_LINK_REGISTER, 0);
        internal_instruction(program, ENCODER_RET, 0, 0);
        return true;
    }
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
    if (strcmp(path, "<rzc>/libraries/os/filesystem/file/file_copy_bytes.rz") == 0 ||
        strcmp(path, "<rzc>/libraries/http/memory/http_copy.rz") == 0) {
        return forward_runtime(program, entry->label, "linux32_copy_bytes");
    }
    if (strcmp(path, "<rzc>/libraries/json/strings/json_ascii_end.rz") == 0) {
        return forward_runtime(program, entry->label, "linux32_json_ascii_end");
    }
    if (strcmp(path, "<rzc>/libraries/crypt/cipher/linux/aes_cpu_features.rz") == 0 ||
        strcmp(path, "<rzc>/libraries/crypt/hash/linux/sha256_cpu_features.rz") == 0) {
        internal_instruction(program, ENCODER_LABEL, entry->label, 0);
        internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_RET, 0, 0);
        return true;
    }
    if (strcmp(path, "<rzc>/libraries/crypt/cipher/linux/aes_encrypt_hardware.rz") == 0 ||
        strcmp(path, "<rzc>/libraries/crypt/cipher/linux/gcm_multiply_hardware.rz") == 0 ||
        strcmp(path, "<rzc>/libraries/crypt/cipher/linux/gcm_ctr_hardware.rz") == 0 ||
        strcmp(path, "<rzc>/libraries/crypt/cipher/linux/gcm_ghash_hardware.rz") == 0 ||
        strcmp(path, "<rzc>/libraries/crypt/cipher/linux/gcm_table_hardware.rz") == 0 ||
        strcmp(path, "<rzc>/libraries/crypt/cipher/linux/gcm_seal_hardware.rz") == 0 ||
        strcmp(path, "<rzc>/libraries/crypt/cipher/linux/gcm_seal_vaes_hardware.rz") == 0 ||
        strcmp(path, "<rzc>/libraries/crypt/hash/linux/sha256_blocks_hardware.rz") == 0) {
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
    if (strcmp(path, "<rzc>/libraries/os/linux/environment_value.rz") == 0 && program->linux32_entry_sp) {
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
