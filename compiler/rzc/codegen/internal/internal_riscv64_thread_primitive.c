#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
#include <string.h>

bool internal_riscv64_thread_primitive(InternalProgram *program, const InternalFunction *entry) {
    static const char root[] = "<rzc>/libraries/threads/";
    const Function *function = entry->function;
    if (!function->is_library || strncmp(function->source_path, root, sizeof root - 1) != 0) {
        return false;
    }
    static const char *const paths[] = {
        "atomic/atomic_load.rz",
        "atomic/atomic_store.rz",
        "atomic/atomic_add.rz",
        "atomic/atomic_exchange.rz",
        "atomic/atomic_compare_exchange.rz",
        "system/linux/futex_load.rz",
        "system/linux/futex_exchange.rz",
        "system/linux/futex_compare_exchange.rz",
        "system/linux/futex_begin_wait.rz",
        "system/linux/futex_end_wait.rz",
        "system/linux/futex_advance_if_waiting.rz",
        "thread/linux/thread_clone.rz",
    };
    const char *path = function->source_path + sizeof root - 1;
    if (strcmp(path, "atomic/atomic_pause.rz") == 0) {
        internal_instruction(program, ENCODER_LABEL, entry->label, 0);
        internal_instruction(program, ENCODER_RET, 0, 0);
        return true;
    }
    for (size_t index = 0; index < sizeof paths / sizeof paths[0]; index++) {
        if (strcmp(path, paths[index]) == 0) {
            internal_instruction(program, ENCODER_LABEL, entry->label, 0);
            internal_instruction(program, ENCODER_RISCV64_THREAD_PRIMITIVE, (int)index, 0);
            return true;
        }
    }
    return false;
}
#endif
