#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
#include <string.h>

static void emit_word(InternalProgram *p, uint32_t w) {
    internal_instruction(p, ENCODER_ARM64_ASM_WORD, 0, w);
}

static void emit_variadic2(InternalProgram *program, int label, const char *sym) {
    int stub = darwin_arm64_import_label(program, sym);
    internal_instruction(program, ENCODER_LABEL, label, 0);
    emit_word(program, 0xa9bf7bfdu);
    emit_word(program, 0xd10043ffu);
    emit_word(program, 0xf90003e2u);
    internal_instruction(program, ENCODER_CALL, stub, 0);
    emit_word(program, 0x93407c00u);
    emit_word(program, 0x910043ffu);
    emit_word(program, 0xa8c17bfdu);
    emit_word(program, 0xd65f03c0u);
}

bool darwin_arm64_leaf(InternalProgram *program, const InternalFunction *entry) {
    static const char PREFIX[] = "<rzc>/libraries/os/darwin/sys/";
    const Function *fn = entry->function;
    if (!fn->is_library || strncmp(fn->source_path, PREFIX, sizeof PREFIX - 1) != 0) {
        return false;
    }
    if (darwin_arm64_dl_leaf(program, entry)) {
        return true;
    }
    const char *name = fn->name;
    if (strcmp(name, "darwin_argc") == 0 || strcmp(name, "darwin_argv") == 0 || strcmp(name, "darwin_envp") == 0) {
        uint32_t ldr = strcmp(name, "darwin_argc") == 0 ? 0xf9400120u
                     : strcmp(name, "darwin_argv") == 0 ? 0xf9400520u : 0xf9400920u;
        internal_instruction(program, ENCODER_LABEL, entry->label, 0);
        internal_instruction_extra(program, ENCODER_ARM64_GLOBAL_ADDRESS, ENCODER_ARM64_SCRATCH, 0, 1);
        emit_word(program, ldr);
        emit_word(program, 0xd65f03c0u);
        return true;
    }
    if (strcmp(name, "darwin_thread_trampoline_addr") == 0) {
        internal_instruction(program, ENCODER_LABEL, entry->label, 0);
        internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
        emit_word(program, 0xd65f03c0u);
        return true;
    }
    if (strcmp(name, "darwin_errno") == 0) {
        int stub = darwin_arm64_import_label(program, "___error");
        internal_instruction(program, ENCODER_LABEL, entry->label, 0);
        emit_word(program, 0xa9bf7bfdu);
        internal_instruction(program, ENCODER_CALL, stub, 0);
        emit_word(program, 0xb9800000u);
        emit_word(program, 0xa8c17bfdu);
        emit_word(program, 0xd65f03c0u);
        return true;
    }
    if (strcmp(name, "darwin_open") == 0) {
        emit_variadic2(program, entry->label, "_open");
        return true;
    }
    if (strcmp(name, "darwin_fcntl") == 0) {
        emit_variadic2(program, entry->label, "_fcntl");
        return true;
    }
    static const struct {
        const char *fn_name;
        const char *c_sym;
        bool i32_ret;
    } map[] = {
        {"darwin_write", "_write", false},
        {"darwin_read", "_read", false},
        {"darwin_close", "_close", true},
        {"darwin_lseek", "_lseek", false},
        {"darwin_stat", "_stat", true},
        {"darwin_fstat", "_fstat", true},
        {"darwin_unlink", "_unlink", true},
        {"darwin_mkdir", "_mkdir", true},
        {"darwin_rmdir", "_rmdir", true},
        {"darwin_rename", "_rename", true},
        {"darwin_getcwd", "_getcwd", false},
        {"darwin_chdir", "_chdir", true},
        {"darwin_opendir", "_opendir", false},
        {"darwin_readdir", "_readdir", false},
        {"darwin_closedir", "_closedir", true},
        {"darwin_socket", "_socket", true},
        {"darwin_connect", "_connect", true},
        {"darwin_bind", "_bind", true},
        {"darwin_listen", "_listen", true},
        {"darwin_accept", "_accept", true},
        {"darwin_setsockopt", "_setsockopt", true},
        {"darwin_getsockopt", "_getsockopt", true},
        {"darwin_getsockname", "_getsockname", true},
        {"darwin_sendto", "_sendto", false},
        {"darwin_recvfrom", "_recvfrom", false},
        {"darwin_shutdown", "_shutdown", true},
        {"darwin_poll", "_poll", true},
        {"darwin_getaddrinfo", "_getaddrinfo", true},
        {"darwin_freeaddrinfo", "_freeaddrinfo", false},
        {"darwin_clock_gettime", "_clock_gettime", true},
        {"darwin_nanosleep", "_nanosleep", true},
        {"darwin_getentropy", "_getentropy", true},
        {"darwin_getpid", "_getpid", true},
        {"darwin_fork", "_fork", true},
        {"darwin_execve", "_execve", true},
        {"darwin_waitpid", "_waitpid", true},
        {"darwin_kill", "_kill", true},
        {"darwin_pipe", "_pipe", true},
        {"darwin_dup2", "_dup2", true},
        {"darwin_pthread_create", "_pthread_create", true},
        {"darwin_pthread_join", "_pthread_join", true},
        {"darwin_pthread_detach", "_pthread_detach", true},
        {"darwin_sched_yield", "_sched_yield", true},
        {"darwin_getenv", "_getenv", false},
        {"darwin_setenv", "_setenv", true},
        {"darwin_unsetenv", "_unsetenv", true},
        {"darwin_sysconf", "_sysconf", false},
        {"darwin_isatty", "_isatty", true},
        {"darwin_gethostname", "_gethostname", true},
        {"darwin_signal", "_signal", false},
        {"darwin_mmap", "_mmap", false},
        {"darwin_munmap", "_munmap", true},
        {"darwin_exit", "_exit", false},
    };
    for (size_t i = 0; i < sizeof map / sizeof map[0]; i++) {
        if (strcmp(name, map[i].fn_name) == 0) {
            int stub = darwin_arm64_import_label(program, map[i].c_sym);
            internal_instruction(program, ENCODER_LABEL, entry->label, 0);
            if (map[i].i32_ret) {
                emit_word(program, 0xa9bf7bfdu);
                internal_instruction(program, ENCODER_CALL, stub, 0);
                emit_word(program, 0x93407c00u);
                emit_word(program, 0xa8c17bfdu);
                emit_word(program, 0xd65f03c0u);
            } else {
                internal_instruction(program, ENCODER_JUMP, stub, 0);
            }
            return true;
        }
    }
    return false;
}
#endif
