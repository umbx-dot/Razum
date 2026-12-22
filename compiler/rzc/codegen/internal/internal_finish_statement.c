#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
InternalFlow internal_finish_statement(InternalProgram *program, const Statement *statement, InternalFlow flow) {
#ifdef RAZUM_ARM64_ENCODER
    if (program->cpu == TARGET_CPU_ARM64 && flow == INTERNAL_CONTINUES &&
        !internal_arm64_drops(program, statement->owner_drops)) {
        return INTERNAL_UNSUPPORTED;
    }
#endif
#ifdef RAZUM_RISCV64_ENCODER
    if (program->cpu == TARGET_CPU_RISCV64 && flow == INTERNAL_CONTINUES &&
        !internal_riscv64_drops(program, statement->owner_drops)) {
        return INTERNAL_UNSUPPORTED;
    }
#endif
#if !defined(RAZUM_ARM64_ENCODER) && !defined(RAZUM_RISCV64_ENCODER)
    (void)program;
    (void)statement;
#endif
#ifdef RAZUM_LINUX32_ENCODER
    if (linux32_cpu(program->cpu) && flow == INTERNAL_CONTINUES &&
        !internal_linux32_drops(program, statement->owner_drops)) {
        return INTERNAL_UNSUPPORTED;
    }
#endif
    return flow;
}
#endif
