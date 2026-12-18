#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
int internal_local(const InternalProgram *program, const Symbol *symbol) {
    if (symbol == NULL) {
        return -1;
    }
#ifdef RAZUM_ARM64_ENCODER
    if (program->cpu == TARGET_CPU_ARM64) {
        int offset = internal_arm64_slot(program->function, symbol);
        return offset < 0 ? -1 : offset + 16 * program->spills + program->arm64_temporary;
    }
#endif
#ifdef RAZUM_RISCV64_ENCODER
    if (program->cpu == TARGET_CPU_RISCV64) {
        int offset = internal_riscv64_slot(program->function, symbol);
        return offset < 0 ? -1 : offset + 16 * program->spills + program->riscv64_temporary;
    }
#endif
    if (symbol->type != TYPE_INT || symbol->kind != SYMBOL_LOCAL) {
        return -1;
    }
    for (int index = 0; index < program->function->locals.count; index++) {
        if (program->function->locals.items[index] == symbol) {
            return index * 4 + 8 * program->spills;
        }
    }
    return -1;
}
#endif
