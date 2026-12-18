#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
bool internal_pair(InternalProgram *program, const Expression *left, const Expression *right, ValueType type) {
    if (program->spills == 32) {
        return false;
    }
#ifdef RAZUM_RISCV64_ENCODER
    bool riscv64 = program->cpu == TARGET_CPU_RISCV64;
    bool supported = riscv64 ? internal_riscv64_value(program, left, type) : internal_expression(program, left);
#else
    (void)type;
    bool supported = internal_expression(program, left);
#endif
    if (!supported) {
        return false;
    }
    internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
    program->spills++;
#ifdef RAZUM_RISCV64_ENCODER
    supported = riscv64 ? internal_riscv64_value(program, right, type) : internal_expression(program, right);
#else
    supported = internal_expression(program, right);
#endif
    program->spills--;
    if (supported) {
        internal_instruction(program, ENCODER_POP, ENCODER_RCX, 0);
    }
    return supported;
}
#endif
