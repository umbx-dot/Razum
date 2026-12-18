#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
void internal_riscv64_memory(InternalProgram *program, bool load, int reg, int address, ValueType type) {
    const TypeInfo *info = type_info(type);
    bool sign = load && info->is_signed;
    uint32_t format;
    switch (info->size) {
        case 1: format = sign ? 4 : 2; break;
        case 2: format = sign ? 5 : 3; break;
        case 8: format = 1; break;
        default: format = 0; break;
    }
    internal_instruction_extra(program, load ? ENCODER_RISCV64_LOAD_MEMORY : ENCODER_RISCV64_STORE_MEMORY, reg,
                               (uint32_t)address, format);
}
#endif
