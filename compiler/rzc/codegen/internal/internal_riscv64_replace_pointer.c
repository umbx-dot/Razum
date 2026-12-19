#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
bool internal_riscv64_replace_pointer(InternalProgram *program, const Symbol *symbol, const Expression *value) {
    int offset = internal_local(program, symbol);
    if (offset < 0 || !internal_riscv64_value(program, value, TYPE_POINTER)) {
        return false;
    }
    internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
    internal_riscv64_release(program, offset + 16);
    internal_instruction(program, ENCODER_POP, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_STORE_STACK64, ENCODER_RAX, (uint32_t)offset);
    return true;
}
#endif
