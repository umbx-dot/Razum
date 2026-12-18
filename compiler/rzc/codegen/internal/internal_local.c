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
    bool riscv64 = program->cpu == TARGET_CPU_RISCV64;
    if (riscv64 ? (!internal_riscv64_scalar(symbol->type) || symbol->is_reference) : symbol->type != TYPE_INT) {
        return -1;
    }
    int spill_offset = (riscv64 ? 16 : 8) * program->spills;
    if (riscv64 && symbol->kind == SYMBOL_PARAMETER) {
        return symbol->parameter_number * 8 + spill_offset;
    }
    if (symbol->kind != SYMBOL_LOCAL) {
        return -1;
    }
    for (int index = 0; index < program->function->locals.count; index++) {
        if (program->function->locals.items[index] == symbol) {
            int parameters = riscv64 ? program->function->parameters.count : 0;
            return (parameters + index) * (riscv64 ? 8 : 4) + spill_offset;
        }
    }
    return -1;
}
#endif
