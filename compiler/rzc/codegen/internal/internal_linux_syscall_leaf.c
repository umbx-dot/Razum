#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <string.h>

bool internal_linux_syscall_leaf(InternalProgram *program, const InternalFunction *entry) {
    const Function *function = entry->function;
    if (!function->is_library) {
        return false;
    }
    bool riscv64 = program->cpu == TARGET_CPU_RISCV64;
    int number = riscv64 ? ENCODER_RISCV64_SYSCALL_NUMBER : ENCODER_ARM64_RESULT;
    EncoderOperation syscall_op = riscv64 ? ENCODER_SYSCALL : ENCODER_ARM64_SYSCALL;
    if (strcmp(function->source_path, "<rzc>/libraries/os/linux/read_clock.rz") == 0) {
        internal_instruction(program, ENCODER_LABEL, entry->label, 0);
        internal_instruction(program, ENCODER_MOV_IMM, number, 113);
        internal_instruction(program, syscall_op, 0, 0);
        internal_instruction(program, ENCODER_RET, 0, 0);
        return true;
    }
    if (strcmp(function->source_path, "<rzc>/libraries/os/linux/system_call.rz") != 0 &&
        strcmp(function->source_path, "<rzc>/libraries/os/linux/system_call6.rz") != 0) {
        return false;
    }
    int arguments = function->parameters.count - 1;
    int first = riscv64 ? ENCODER_RISCV64_FIRST_ARGUMENT : ENCODER_ARM64_FIRST_ARGUMENT;
    internal_instruction(program, ENCODER_LABEL, entry->label, 0);
    internal_instruction(program, ENCODER_MOV_REG64, number, (uint32_t)first);
    for (int index = 0; index < arguments; index++) {
        internal_instruction(program, ENCODER_MOV_REG64, first + index, (uint32_t)(first + index + 1));
    }
    for (int index = arguments; index < 6; index++) {
        internal_instruction(program, ENCODER_ZERO_REG32, first + index, 0);
    }
    internal_instruction(program, syscall_op, 0, 0);
    internal_instruction(program, ENCODER_RET, 0, 0);
    return true;
}
#endif
