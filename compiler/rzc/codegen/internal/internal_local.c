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
#ifdef RAZUM_LINUX32_ENCODER
    if (linux32_cpu(program->cpu) && symbol->kind == SYMBOL_PARAMETER) {
        int count = program->function->parameters.count;
        int saved = program->cpu == TARGET_CPU_I386 || program->cpu == TARGET_CPU_M68K ? 4 : 8;
        for (int index = 0; index < count; index++) {
            if (LIST_AT(program->function->parameters, Parameter, index)->symbol == symbol) {
                return program->frame + program->linux32_temporary + saved + 8 * (program->spills + count - index - 1);
            }
        }
        return -1;
    }
    if (linux32_cpu(program->cpu) && symbol->kind == SYMBOL_LOCAL) {
        int offset = internal_linux32_slot(program->function, symbol);
        return offset < 0 ? -1 : offset + 8 * program->spills + program->linux32_temporary;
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
