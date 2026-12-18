#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
void internal_riscv64_stack_value(InternalProgram *program, bool load, int reg, int offset, ValueType type) {
    if (type_info(type)->size < 4) {
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RISCV64_ADDRESS, (uint32_t)offset);
        internal_riscv64_memory(program, load, reg, ENCODER_RISCV64_ADDRESS, type);
        return;
    }
    bool wide = internal_riscv64_register64(type);
    EncoderOperation op = load ? (wide ? ENCODER_RISCV64_LOAD_STACK64 : ENCODER_LOAD_STACK32) :
                          (wide ? ENCODER_STORE_STACK64 : ENCODER_STORE_STACK32);
    internal_instruction(program, op, reg, (uint32_t)offset);
}
#endif
