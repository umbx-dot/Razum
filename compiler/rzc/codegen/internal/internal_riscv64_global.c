#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
bool internal_riscv64_global(InternalProgram *program, const Symbol *symbol) {
    const InternalGlobal *global = internal_arm64_global_slot(program, symbol);
    if (global == NULL) {
        return false;
    }
    internal_instruction_extra(program, ENCODER_RISCV64_GLOBAL_ADDRESS, ENCODER_RAX, global->offset, global->zero_fill);
    return true;
}
#endif
