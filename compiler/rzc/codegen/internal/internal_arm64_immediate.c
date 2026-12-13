#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
void internal_arm64_immediate(InternalProgram *program, int reg, uint64_t bits) {
    if (bits <= UINT32_MAX) {
        internal_instruction(program, ENCODER_MOV_IMM, reg, (uint32_t)bits);
    } else {
        internal_instruction_extra(program, ENCODER_MOV_LITERAL, reg, (uint32_t)bits, (uint32_t)(bits >> 32));
    }
}
#endif
