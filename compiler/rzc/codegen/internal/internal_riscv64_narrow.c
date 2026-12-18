#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
void internal_riscv64_narrow(InternalProgram *program, ValueType type) {
    const TypeInfo *info = type_info(type);
    if (info->size == 4) {
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RAX, ENCODER_RAX);
    } else if (info->size < 4) {
        internal_instruction_extra(program, ENCODER_RISCV64_NARROW, ENCODER_RAX, (uint32_t)info->size * 8, info->is_signed);
    }
}
#endif
