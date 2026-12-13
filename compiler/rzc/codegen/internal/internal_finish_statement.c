#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
InternalFlow internal_finish_statement(InternalProgram *program, const Statement *statement, InternalFlow flow) {
#ifdef RAZUM_ARM64_ENCODER
    if (program->cpu == TARGET_CPU_ARM64 && flow == INTERNAL_CONTINUES &&
        !internal_arm64_drops(program, statement->owner_drops)) {
        return INTERNAL_UNSUPPORTED;
    }
#else
    (void)program;
    (void)statement;
#endif
    return flow;
}
#endif
