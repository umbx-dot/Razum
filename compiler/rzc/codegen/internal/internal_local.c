#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
int internal_local(const InternalProgram *program, const Symbol *symbol) {
    if (symbol == NULL) {
        return -1;
    }
    int spill_width = 8;
    int parameters = 0;
#ifdef RAZUM_ARM64_ENCODER
    if (program->cpu == TARGET_CPU_ARM64) {
        if (!internal_arm64_scalar(symbol->type)) {
            return -1;
        }
        spill_width = 16;
        parameters = program->function->parameters.count;
        if (symbol->kind == SYMBOL_PARAMETER) {
            return symbol->parameter_number * 4 + program->spills * spill_width;
        }
    } else
#endif
    if (symbol->type != TYPE_INT) {
        return -1;
    }
    if (symbol->kind != SYMBOL_LOCAL) {
        return -1;
    }
    for (int index = 0; index < program->function->locals.count; index++) {
        if (program->function->locals.items[index] == symbol) {
            return (parameters + index) * 4 + program->spills * spill_width;
        }
    }
    return -1;
}
#endif
