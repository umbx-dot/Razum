#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
bool internal_riscv64_bind_array(InternalProgram *program, const Symbol *symbol, const Expression *value, bool replaces) {
    int offset = internal_local(program, symbol);
    if (offset < 0 || symbol->length_label == NULL || (replaces && program->spills > 30) || !internal_riscv64_array(program, value)) {
        return false;
    }
    if (replaces) {
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_PUSH, ENCODER_RISCV64_LENGTH, 0);
        internal_riscv64_release(program, offset + 32);
        internal_instruction(program, ENCODER_POP, ENCODER_RISCV64_LENGTH, 0);
        internal_instruction(program, ENCODER_POP, ENCODER_RAX, 0);
    }
    internal_instruction(program, ENCODER_STORE_STACK64, ENCODER_RAX, (uint32_t)offset);
    internal_instruction(program, ENCODER_STORE_STACK64, ENCODER_RISCV64_LENGTH, (uint32_t)offset + 8);
    return true;
}
#endif
