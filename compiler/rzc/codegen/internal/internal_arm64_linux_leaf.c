#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
#include <string.h>

bool internal_arm64_linux_leaf(InternalProgram *program, const InternalFunction *entry) {
    const Function *function = entry->function;
    if (!function->is_library || strcmp(function->source_path, "<rzc>/libraries/linux/read_clock.rz") != 0) {
        return false;
    }
    const int clock_gettime = 113;
    internal_instruction(program, ENCODER_LABEL, entry->label, 0);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_ARM64_RESULT, clock_gettime);
    internal_instruction(program, ENCODER_ARM64_SYSCALL, 0, 0);
    internal_instruction(program, ENCODER_RET, 0, 0);
    return true;
}
#endif
